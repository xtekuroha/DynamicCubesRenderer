#pragma once

#include <algorithm>
#include <cmath>
#include <optional>

namespace dcr {

inline constexpr float kPi = 3.14159265358979323846F;
inline constexpr float kTwoPi = 2.0F * kPi;
inline constexpr float kEpsilon = 1.0e-6F;

[[nodiscard]] constexpr float radians(float degreesValue) noexcept {
    return degreesValue * (kPi / 180.0F);
}

[[nodiscard]] constexpr float degrees(float radiansValue) noexcept {
    return radiansValue * (180.0F / kPi);
}

[[nodiscard]] constexpr float clamp(float value, float low, float high) noexcept {
    return std::min(high, std::max(low, value));
}

[[nodiscard]] constexpr float lerp(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

} // namespace dcr
