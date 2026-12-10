#pragma once

#include "dcr/terminal/keys.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace dcr {

struct TerminalSize {
    int columns{80};
    int rows{24};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return columns > 0 && rows > 0;
    }
};

[[nodiscard]] bool isInteractiveTerminal() noexcept;
[[nodiscard]] bool terminalSupportsColor() noexcept;
[[nodiscard]] TerminalSize queryTerminalSize() noexcept;

class TerminalSession {
public:
    TerminalSession();
    ~TerminalSession();

    TerminalSession(const TerminalSession&) = delete;
    TerminalSession& operator=(const TerminalSession&) = delete;
    TerminalSession(TerminalSession&&) = delete;
    TerminalSession& operator=(TerminalSession&&) = delete;

    [[nodiscard]] TerminalSize size() const noexcept;
    [[nodiscard]] bool supportsKeyRelease() const noexcept;
    [[nodiscard]] bool interrupted() const noexcept;
    void pollInput(std::vector<KeyEvent>& events);
    void present(std::string_view frame);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace dcr
