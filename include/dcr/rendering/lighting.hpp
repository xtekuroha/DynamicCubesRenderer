#pragma once

#include "dcr/math/vec.hpp"
#include "dcr/rendering/color.hpp"

namespace dcr {

struct DirectionalLight {
    Vec3 directionToLight{0.45F, 0.82F, 0.36F};
    Color color{255, 246, 226};
    float intensity{0.82F};
};

struct Lighting {
    Color ambientColor{42, 48, 58};
    DirectionalLight keyLight{};
};

struct ShadedColor {
    Color color{};
    float luminance{};
    float illumination{};
};

[[nodiscard]] float diffuseFactor(const Vec3& surfaceNormal, const DirectionalLight& light) noexcept;
[[nodiscard]] ShadedColor shadeSurface(const Vec3& surfaceNormal, const Color& baseColor,
                                       const Lighting& lighting) noexcept;

} // namespace dcr
