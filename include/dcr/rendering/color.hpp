#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace dcr {

struct Color {
    std::uint8_t r{235};
    std::uint8_t g{238};
    std::uint8_t b{242};

    [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;
};

inline constexpr Color kWhite{235, 238, 242};
inline constexpr Color kMuted{128, 138, 150};
inline constexpr Color kAccent{86, 196, 214};
inline constexpr Color kWarning{241, 184, 92};
inline constexpr Color kSceneDefault{220, 226, 232};

[[nodiscard]] constexpr Color lerpColor(const Color& a, const Color& b, float t) noexcept {
    const float clamped = std::clamp(t, 0.0F, 1.0F);
    const auto channel = [clamped](std::uint8_t from, std::uint8_t to) -> std::uint8_t {
        return static_cast<std::uint8_t>(static_cast<float>(from) +
                                         (static_cast<float>(to) - static_cast<float>(from)) * clamped);
    };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}

[[nodiscard]] inline float luminance(const Color& color) noexcept {
    return (0.2126F * static_cast<float>(color.r) + 0.7152F * static_cast<float>(color.g) +
            0.0722F * static_cast<float>(color.b)) /
           255.0F;
}

} // namespace dcr
