#include "dcr/terminal/keys.hpp"

namespace dcr {

InputState::InputState(bool receivesReleaseEvents) noexcept : receivesReleaseEvents_(receivesReleaseEvents) {}

std::size_t InputState::indexOf(Key key) noexcept {
    return static_cast<std::size_t>(key);
}

void InputState::beginFrame(InputClock::time_point now) noexcept {
    pressedEdges_.fill(false);
    if (receivesReleaseEvents_) {
        return;
    }
    for (std::size_t index = 0U; index < kKeyCount; ++index) {
        if (held_[index] && now - lastPressed_[index] > kRepeatHoldWindow) {
            held_[index] = false;
        }
    }
}

void InputState::handle(const KeyEvent& event, InputClock::time_point now) noexcept {
    if (event.key == Key::Count || event.key < Key::Quit) {
        return;
    }
    const std::size_t index = indexOf(event.key);
    if (index >= kKeyCount) {
        return;
    }

    if (event.pressed) {
        if (!held_[index]) {
            pressedEdges_[index] = true;
        }
        held_[index] = true;
        lastPressed_[index] = now;
    } else if (receivesReleaseEvents_) {
        held_[index] = false;
    }
}

bool InputState::wasPressed(Key key) const noexcept {
    const std::size_t index = indexOf(key);
    return index < kKeyCount && pressedEdges_[index];
}

bool InputState::isHeld(Key key) const noexcept {
    const std::size_t index = indexOf(key);
    return index < kKeyCount && held_[index];
}

} // namespace dcr
