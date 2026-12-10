#pragma once

#include "dcr/math/mat.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace dcr {

struct ClipVertex {
    Vec4 clipPosition{};
    Vec3 normal{};
};

struct ClippedPolygon {
    std::array<ClipVertex, 12> vertices{};
    std::size_t count{};
    bool clipped{false};
};

struct ClippedLine {
    Vec4 start{};
    Vec4 end{};
    bool clipped{false};
};

[[nodiscard]] ClippedPolygon clipTriangleToFrustum(const std::array<ClipVertex, 3>& triangle) noexcept;
[[nodiscard]] std::optional<ClippedLine> clipLineToFrustum(const Vec4& start, const Vec4& end) noexcept;
[[nodiscard]] const std::array<Vec4, 6>& frustumPlanes() noexcept;

} // namespace dcr
