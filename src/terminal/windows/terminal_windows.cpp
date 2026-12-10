#include "dcr/terminal/frame_clock.hpp"
#include "dcr/terminal/terminal.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <windows.h>

namespace dcr {
namespace {

volatile std::sig_atomic_t gInterrupted = 0;

BOOL WINAPI consoleControlHandler(DWORD controlType) {
    if (controlType == CTRL_C_EVENT || controlType == CTRL_BREAK_EVENT || controlType == CTRL_CLOSE_EVENT ||
        controlType == CTRL_LOGOFF_EVENT || controlType == CTRL_SHUTDOWN_EVENT) {
        gInterrupted = 1;
        return TRUE;
    }
    return FALSE;
}

[[nodiscard]] bool environmentVariableExists(const char* name) noexcept {
    if (name == nullptr) {
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    const DWORD required = GetEnvironmentVariableA(name, nullptr, 0);
    return required > 0U || GetLastError() == ERROR_SUCCESS;
}

[[nodiscard]] std::optional<Key> mapVirtualKey(WORD virtualKey, wchar_t character) noexcept {
    switch (virtualKey) {
    case VK_ESCAPE:
        return Key::Quit;
    case VK_SPACE:
        return Key::Pause;
    case VK_LEFT:
        return Key::LookLeft;
    case VK_RIGHT:
        return Key::LookRight;
    case VK_UP:
        return Key::LookUp;
    case VK_DOWN:
        return Key::LookDown;
    case VK_ADD:
        return Key::SpeedUp;
    case VK_SUBTRACT:
        return Key::SpeedDown;
    case VK_OEM_PLUS:
        return Key::SpeedUp;
    case VK_OEM_MINUS:
        return Key::SpeedDown;
    default:
        break;
    }

    switch (character) {
    case L'q':
    case L'Q':
        return Key::Quit;
    case L'm':
    case L'M':
        return Key::CycleMode;
    case L'c':
    case L'C':
        return Key::CycleScene;
    case L'r':
    case L'R':
        return Key::ResetCamera;
    case L'h':
    case L'H':
        return Key::ToggleHelp;
    case L'f':
    case L'F':
        return Key::ToggleStats;
    case L'p':
    case L'P':
        return Key::ToggleProjection;
    case L'+':
    case L'=':
        return Key::SpeedUp;
    case L'-':
    case L'_':
        return Key::SpeedDown;
    case L'w':
    case L'W':
        return Key::MoveForward;
    case L's':
    case L'S':
        return Key::MoveBackward;
    case L'a':
    case L'A':
        return Key::MoveLeft;
    case L'd':
    case L'D':
        return Key::MoveRight;
    default:
        return std::nullopt;
    }
}

class WaitableTimer {
public:
    WaitableTimer() noexcept {
        timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (timer_ == nullptr || timer_ == INVALID_HANDLE_VALUE) {
            timer_ = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        }
    }

    ~WaitableTimer() {
        if (timer_ != nullptr && timer_ != INVALID_HANDLE_VALUE) {
            static_cast<void>(CloseHandle(timer_));
        }
    }

    WaitableTimer(const WaitableTimer&) = delete;
    WaitableTimer& operator=(const WaitableTimer&) = delete;
    WaitableTimer(WaitableTimer&&) = delete;
    WaitableTimer& operator=(WaitableTimer&&) = delete;

    [[nodiscard]] bool waitUntil(FrameClock::TimePoint deadline) noexcept {
        if (timer_ == nullptr || timer_ == INVALID_HANDLE_VALUE) {
            return false;
        }

        const auto now = FrameClock::Clock::now();
        if (deadline <= now) {
            return true;
        }

        using HundredNanoseconds = std::chrono::duration<long long, std::ratio<1, 10000000>>;
        const long long remaining = std::chrono::duration_cast<HundredNanoseconds>(deadline - now).count();
        if (remaining <= 0) {
            return true;
        }

        LARGE_INTEGER dueTime{};
        dueTime.QuadPart = -remaining;
        return SetWaitableTimer(timer_, &dueTime, 0, nullptr, nullptr, FALSE) != 0 &&
               WaitForSingleObject(timer_, INFINITE) == WAIT_OBJECT_0;
    }

private:
    HANDLE timer_{INVALID_HANDLE_VALUE};
};

} // namespace

void waitUntilFrame(FrameClock::TimePoint deadline) {
    static WaitableTimer timer;
    if (!timer.waitUntil(deadline)) {
        std::this_thread::sleep_until(deadline);
    }
}

struct TerminalSession::Impl {
    HANDLE input{INVALID_HANDLE_VALUE};
    HANDLE output{INVALID_HANDLE_VALUE};
    DWORD originalInputMode{};
    DWORD originalOutputMode{};
    bool inputModeSaved{};
    bool outputModeSaved{};
    UINT originalOutputCodePage{};
    UINT originalInputCodePage{};
    bool codePagesSaved{};
    CONSOLE_CURSOR_INFO originalCursorInfo{};
    bool cursorInfoSaved{};
    bool controlHandlerInstalled{};
};

bool isInteractiveTerminal() noexcept {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    return input != INVALID_HANDLE_VALUE && output != INVALID_HANDLE_VALUE && GetConsoleMode(input, &mode) != 0 &&
           GetConsoleMode(output, &mode) != 0;
}

bool terminalSupportsColor() noexcept {
    return isInteractiveTerminal() && !environmentVariableExists("NO_COLOR");
}

TerminalSize queryTerminalSize() noexcept {
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (output != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(output, &info) != 0) {
        const int columns = info.srWindow.Right - info.srWindow.Left + 1;
        const int rows = info.srWindow.Bottom - info.srWindow.Top + 1;
        if (columns > 0 && rows > 0) {
            return {columns, rows};
        }
    }
    return {80, 24};
}

TerminalSession::TerminalSession() : impl_(std::make_unique<Impl>()) {
    impl_->input = GetStdHandle(STD_INPUT_HANDLE);
    impl_->output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!isInteractiveTerminal()) {
        throw std::runtime_error("interactive mode requires a Windows console");
    }

    if (GetConsoleMode(impl_->input, &impl_->originalInputMode) == 0 ||
        GetConsoleMode(impl_->output, &impl_->originalOutputMode) == 0) {
        throw std::runtime_error("failed to read Windows console modes");
    }
    impl_->inputModeSaved = true;
    impl_->outputModeSaved = true;

    DWORD outputMode = impl_->originalOutputMode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    if (SetConsoleMode(impl_->output, outputMode) == 0) {
        static_cast<void>(SetConsoleMode(impl_->input, impl_->originalInputMode));
        throw std::runtime_error("Windows console does not support ANSI virtual terminal sequences");
    }

    DWORD inputMode = impl_->originalInputMode;
    inputMode &= ~static_cast<DWORD>(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_QUICK_EDIT_MODE);
    inputMode |= ENABLE_EXTENDED_FLAGS | ENABLE_PROCESSED_INPUT | ENABLE_WINDOW_INPUT;
    if (SetConsoleMode(impl_->input, inputMode) == 0) {
        static_cast<void>(SetConsoleMode(impl_->output, impl_->originalOutputMode));
        throw std::runtime_error("failed to configure non-blocking Windows console input");
    }

    impl_->originalOutputCodePage = GetConsoleOutputCP();
    impl_->originalInputCodePage = GetConsoleCP();
    impl_->codePagesSaved = true;
    static_cast<void>(SetConsoleOutputCP(CP_UTF8));
    static_cast<void>(SetConsoleCP(CP_UTF8));

    if (GetConsoleCursorInfo(impl_->output, &impl_->originalCursorInfo) != 0) {
        impl_->cursorInfoSaved = true;
        CONSOLE_CURSOR_INFO hidden = impl_->originalCursorInfo;
        hidden.bVisible = FALSE;
        static_cast<void>(SetConsoleCursorInfo(impl_->output, &hidden));
    }

    impl_->controlHandlerInstalled = SetConsoleCtrlHandler(consoleControlHandler, TRUE) != 0;
    static_cast<void>(std::fputs("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J\x1b[H", stdout));
    static_cast<void>(std::fflush(stdout));
}

TerminalSession::~TerminalSession() {
    static_cast<void>(std::fputs("\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l", stdout));
    static_cast<void>(std::fflush(stdout));

    if (impl_->cursorInfoSaved) {
        static_cast<void>(SetConsoleCursorInfo(impl_->output, &impl_->originalCursorInfo));
    }
    if (impl_->outputModeSaved) {
        static_cast<void>(SetConsoleMode(impl_->output, impl_->originalOutputMode));
    }
    if (impl_->inputModeSaved) {
        static_cast<void>(SetConsoleMode(impl_->input, impl_->originalInputMode));
    }
    if (impl_->codePagesSaved) {
        static_cast<void>(SetConsoleOutputCP(impl_->originalOutputCodePage));
        static_cast<void>(SetConsoleCP(impl_->originalInputCodePage));
    }
    if (impl_->controlHandlerInstalled) {
        static_cast<void>(SetConsoleCtrlHandler(consoleControlHandler, FALSE));
    }
}

TerminalSize TerminalSession::size() const noexcept {
    return queryTerminalSize();
}

bool TerminalSession::supportsKeyRelease() const noexcept {
    return true;
}

bool TerminalSession::interrupted() const noexcept {
    return gInterrupted != 0;
}

void TerminalSession::pollInput(std::vector<KeyEvent>& events) {
    for (int pass = 0; pass < 8; ++pass) {
        DWORD available = 0;
        if (GetNumberOfConsoleInputEvents(impl_->input, &available) == 0 || available == 0) {
            break;
        }
        std::array<INPUT_RECORD, 128> records{};
        DWORD recordsRead = 0;
        const DWORD requestCount = std::min<DWORD>(available, static_cast<DWORD>(records.size()));
        if (ReadConsoleInputW(impl_->input, records.data(), requestCount, &recordsRead) == 0) {
            break;
        }
        for (DWORD index = 0; index < recordsRead; ++index) {
            if (records[index].EventType != KEY_EVENT) {
                continue;
            }
            const KEY_EVENT_RECORD& key = records[index].Event.KeyEvent;
            const auto mapped = mapVirtualKey(key.wVirtualKeyCode, key.uChar.UnicodeChar);
            if (mapped.has_value()) {
                events.push_back({*mapped, key.bKeyDown != FALSE});
            }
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
