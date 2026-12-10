#include "dcr/terminal/frame_clock.hpp"
#include "dcr/terminal/terminal.hpp"

#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <string>
#include <sys/ioctl.h>
#include <termios.h>
#include <thread>
#include <unistd.h>

namespace dcr {
namespace {

volatile std::sig_atomic_t gInterrupted = 0;

extern "C" void handleTerminationSignal(int) {
    gInterrupted = 1;
}

using SignalHandler = void (*)(int);

[[nodiscard]] bool containsEnvironmentVariable(const char* name) noexcept {
    return std::getenv(name) != nullptr;
}

} // namespace

void waitUntilFrame(FrameClock::TimePoint deadline) {
    std::this_thread::sleep_until(deadline);
}

struct TerminalSession::Impl {
    termios originalTermios{};
    bool hasTermios{};
    int originalFileFlags{};
    bool hasFileFlags{};
    SignalHandler previousInterrupt{};
    SignalHandler previousTerminate{};
    SignalHandler previousHangup{};
    bool handlersInstalled{};
    std::string pendingInput;
    std::chrono::steady_clock::time_point escapeSeen{};
    bool escapePending{};
};

bool isInteractiveTerminal() noexcept {
    return ::isatty(STDIN_FILENO) != 0 && ::isatty(STDOUT_FILENO) != 0;
}

bool terminalSupportsColor() noexcept {
    if (!isInteractiveTerminal() || containsEnvironmentVariable("NO_COLOR")) {
        return false;
    }
    const char* term = std::getenv("TERM");
    if (term != nullptr && std::strcmp(term, "dumb") == 0) {
        return false;
    }
    return true;
}

TerminalSize queryTerminalSize() noexcept {
    winsize windowSize{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &windowSize) == 0 && windowSize.ws_col > 0 && windowSize.ws_row > 0) {
        return {static_cast<int>(windowSize.ws_col), static_cast<int>(windowSize.ws_row)};
    }
    return {80, 24};
}

TerminalSession::TerminalSession() : impl_(std::make_unique<Impl>()) {
    if (!isInteractiveTerminal()) {
        throw std::runtime_error("interactive mode requires stdin and stdout to be terminals");
    }

    if (::tcgetattr(STDIN_FILENO, &impl_->originalTermios) != 0) {
        throw std::runtime_error("failed to read terminal attributes");
    }
    impl_->hasTermios = true;

    termios raw = impl_->originalTermios;
    raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO | IEXTEN));
    raw.c_iflag &= static_cast<tcflag_t>(~(IXON | ICRNL));
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (::tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) {
        throw std::runtime_error("failed to enable non-canonical terminal input");
    }

    impl_->originalFileFlags = ::fcntl(STDIN_FILENO, F_GETFL, 0);
    if (impl_->originalFileFlags < 0 || ::fcntl(STDIN_FILENO, F_SETFL, impl_->originalFileFlags | O_NONBLOCK) != 0) {
        static_cast<void>(::tcsetattr(STDIN_FILENO, TCSANOW, &impl_->originalTermios));
        throw std::runtime_error("failed to enable non-blocking terminal input");
    }
    impl_->hasFileFlags = true;

    impl_->previousInterrupt = std::signal(SIGINT, handleTerminationSignal);
    impl_->previousTerminate = std::signal(SIGTERM, handleTerminationSignal);
    impl_->previousHangup = std::signal(SIGHUP, handleTerminationSignal);
    impl_->handlersInstalled = true;

    static_cast<void>(std::fputs("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J\x1b[H", stdout));
    static_cast<void>(std::fflush(stdout));
}

TerminalSession::~TerminalSession() {
    static_cast<void>(std::fputs("\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l", stdout));
    static_cast<void>(std::fflush(stdout));

    if (impl_->hasFileFlags) {
        static_cast<void>(::fcntl(STDIN_FILENO, F_SETFL, impl_->originalFileFlags));
    }
    if (impl_->hasTermios) {
        static_cast<void>(::tcsetattr(STDIN_FILENO, TCSANOW, &impl_->originalTermios));
    }
    if (impl_->handlersInstalled) {
        static_cast<void>(std::signal(SIGINT, impl_->previousInterrupt));
        static_cast<void>(std::signal(SIGTERM, impl_->previousTerminate));
        static_cast<void>(std::signal(SIGHUP, impl_->previousHangup));
    }
}

TerminalSize TerminalSession::size() const noexcept {
    return queryTerminalSize();
}

bool TerminalSession::supportsKeyRelease() const noexcept {
    return false;
}

bool TerminalSession::interrupted() const noexcept {
    return gInterrupted != 0;
}

void TerminalSession::pollInput(std::vector<KeyEvent>& events) {
    std::array<char, 256> buffer{};
    for (;;) {
        const ssize_t readCount = ::read(STDIN_FILENO, buffer.data(), buffer.size());
        if (readCount > 0) {
            impl_->pendingInput.append(buffer.data(), static_cast<std::size_t>(readCount));
            continue;
        }
        if (readCount < 0 && errno == EINTR) {
            continue;
        }
        break;
    }

    const auto now = std::chrono::steady_clock::now();
    while (!impl_->pendingInput.empty()) {
        const unsigned char first = static_cast<unsigned char>(impl_->pendingInput.front());
        if (first == 0x1BU) {
            if (impl_->pendingInput.size() == 1U) {
                if (!impl_->escapePending) {
                    impl_->escapePending = true;
                    impl_->escapeSeen = now;
                    break;
                }
                if (now - impl_->escapeSeen < std::chrono::milliseconds(25)) {
                    break;
                }
                events.push_back({Key::Quit, true});
                impl_->pendingInput.clear();
                impl_->escapePending = false;
                continue;
            }

            impl_->escapePending = false;
            const unsigned char second = static_cast<unsigned char>(impl_->pendingInput[1]);
            if ((second == '[' || second == 'O') && impl_->pendingInput.size() < 3U) {
                break;
            }
            if (second == '[' || second == 'O') {
                switch (static_cast<unsigned char>(impl_->pendingInput[2])) {
                case 'A':
                    events.push_back({Key::LookUp, true});
                    break;
                case 'B':
                    events.push_back({Key::LookDown, true});
                    break;
                case 'C':
                    events.push_back({Key::LookRight, true});
                    break;
                case 'D':
                    events.push_back({Key::LookLeft, true});
                    break;
                default:
                    break;
                }
                impl_->pendingInput.erase(0U, 3U);
            } else {
                events.push_back({Key::Quit, true});
                impl_->pendingInput.erase(0U, 1U);
            }
            continue;
        }

        impl_->pendingInput.erase(0U, 1U);
        switch (first) {
        case ' ':
            events.push_back({Key::Pause, true});
            break;
        case 'q':
        case 'Q':
            events.push_back({Key::Quit, true});
            break;
        case 'm':
        case 'M':
            events.push_back({Key::CycleMode, true});
            break;
        case 'c':
        case 'C':
            events.push_back({Key::CycleScene, true});
            break;
        case 'r':
        case 'R':
            events.push_back({Key::ResetCamera, true});
            break;
        case 'h':
        case 'H':
            events.push_back({Key::ToggleHelp, true});
            break;
        case 'f':
        case 'F':
            events.push_back({Key::ToggleStats, true});
            break;
        case 'p':
        case 'P':
            events.push_back({Key::ToggleProjection, true});
            break;
        case '+':
        case '=':
            events.push_back({Key::SpeedUp, true});
            break;
        case '-':
        case '_':
            events.push_back({Key::SpeedDown, true});
            break;
        case 'w':
        case 'W':
            events.push_back({Key::MoveForward, true});
            break;
        case 's':
        case 'S':
            events.push_back({Key::MoveBackward, true});
            break;
        case 'a':
        case 'A':
            events.push_back({Key::MoveLeft, true});
            break;
        case 'd':
        case 'D':
            events.push_back({Key::MoveRight, true});
            break;
        default:
            break;
        }
    }
}

void TerminalSession::present(std::string_view frame) {
    if (!frame.empty()) {
        static_cast<void>(std::fwrite(frame.data(), 1U, frame.size(), stdout));
    }
    static_cast<void>(std::fflush(stdout));
}

} // namespace dcr
