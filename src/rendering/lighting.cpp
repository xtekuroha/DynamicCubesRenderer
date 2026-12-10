#include "dcr/rendering/lighting.hpp"

#include <algorithm>
#include <cmath>

namespace dcr {
namespace {

[[nodiscard]] std::uint8_t toByte(float normalizedValue) noexcept {
    const float scaled = std::clamp(normalizedValue, 0.0F, 1.0F) * 255.0F;
    return static_cast<std::uint8_t>(std::lround(scaled));
}

} // namespace

float diffuseFactor(const Vec3& surfaceNormal, const DirectionalLight& light) noexcept {
    const Vec3 lightDirection = normalizeOr(light.directionToLight, {0.0F, 1.0F, 0.0F});
    const Vec3 normal = normalizeOr(surfaceNormal, {0.0F, 1.0F, 0.0F});
    return std::max(0.0F, dot(normal, lightDirection)) * std::clamp(light.intensity, 0.0F, 4.0F);
}

ShadedColor shadeSurface(const Vec3& surfaceNormal, const Color& baseColor, const Lighting& lighting) noexcept {
    const float diffuse = diffuseFactor(surfaceNormal, lighting.keyLight);
    const float ambientR = static_cast<float>(lighting.ambientColor.r) / 255.0F;
    const float ambientG = static_cast<float>(lighting.ambientColor.g) / 255.0F;
    const float ambientB = static_cast<float>(lighting.ambientColor.b) / 255.0F;
    const float lightR = static_cast<float>(lighting.keyLight.color.r) / 255.0F * diffuse;
    const float lightG = static_cast<float>(lighting.keyLight.color.g) / 255.0F * diffuse;
    const float lightB = static_cast<float>(lighting.keyLight.color.b) / 255.0F * diffuse;

    const float baseR = static_cast<float>(baseColor.r) / 255.0F;
    const float baseG = static_cast<float>(baseColor.g) / 255.0F;
    const float baseB = static_cast<float>(baseColor.b) / 255.0F;

    const Color result{
        toByte((ambientR + lightR) * baseR),
        toByte((ambientG + lightG) * baseG),
        toByte((ambientB + lightB) * baseB),
    };
    const float ambientLuminance = luminance(lighting.ambientColor);
    const float keyLuminance = luminance(lighting.keyLight.color) * diffuse;
    return {result, luminance(result), clamp(ambientLuminance + keyLuminance, 0.0F, 1.0F)};
}

} // namespace dcr
