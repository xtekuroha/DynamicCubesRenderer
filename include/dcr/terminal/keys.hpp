#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <vector>

namespace dcr {

enum class Key {
    Quit,
    Pause,
    CycleMode,
    CycleScene,
    ResetCamera,
    ToggleHelp,
    ToggleStats,
    ToggleProjection,
    SpeedUp,
    SpeedDown,
    MoveForward,
    MoveBackward,
    MoveLeft,
    MoveRight,
    LookUp,
    LookDown,
    LookLeft,
    LookRight,
    Count,
};

struct KeyEvent {
    Key key{Key::Count};
    bool pressed{};
};

using InputClock = std::chrono::steady_clock;

class InputState {
public:
    explicit InputState(bool receivesReleaseEvents) noexcept;

    void beginFrame(InputClock::time_point now) noexcept;
    void handle(const KeyEvent& event, InputClock::time_point now) noexcept;
    [[nodiscard]] bool wasPressed(Key key) const noexcept;
    [[nodiscard]] bool isHeld(Key key) const noexcept;

private:
    static constexpr std::size_t kKeyCount = static_cast<std::size_t>(Key::Count);
    static constexpr std::chrono::milliseconds kRepeatHoldWindow{180};

    [[nodiscard]] static std::size_t indexOf(Key key) noexcept;

    bool receivesReleaseEvents_{};
    std::array<bool, kKeyCount> held_{};
    std::array<bool, kKeyCount> pressedEdges_{};
    std::array<InputClock::time_point, kKeyCount> lastPressed_{};
};

} // namespace dcr
