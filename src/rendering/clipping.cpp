#include "dcr/rendering/clipping.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace dcr {
namespace {

using Plane = Vec4;

constexpr std::array<Plane, 6> kFrustumPlanes{{
    {1.0F, 0.0F, 0.0F, 1.0F},  // x >= -w
    {-1.0F, 0.0F, 0.0F, 1.0F}, // x <= w
    {0.0F, 1.0F, 0.0F, 1.0F},  // y >= -w
    {0.0F, -1.0F, 0.0F, 1.0F}, // y <= w
    {0.0F, 0.0F, 1.0F, 1.0F},  // z >= -w (near)
    {0.0F, 0.0F, -1.0F, 1.0F}, // z <= w (far)
}};

[[nodiscard]] float planeDistance(const Plane& plane, const Vec4& point) noexcept {
    return (plane.x * point.x) + (plane.y * point.y) + (plane.z * point.z) + (plane.w * point.w);
}

[[nodiscard]] ClipVertex interpolate(const ClipVertex& a, const ClipVertex& b, float t) noexcept {
    return {
        a.clipPosition + (b.clipPosition - a.clipPosition) * t,
        a.normal + (b.normal - a.normal) * t,
    };
}

} // namespace

const std::array<Vec4, 6>& frustumPlanes() noexcept {
    return kFrustumPlanes;
}

ClippedPolygon clipTriangleToFrustum(const std::array<ClipVertex, 3>& triangle) noexcept {
    std::array<ClipVertex, 12> input{};
    std::array<ClipVertex, 12> output{};
    std::copy(triangle.begin(), triangle.end(), input.begin());
    std::size_t inputCount = 3U;
    bool clipped = false;

    for (const Plane& plane : kFrustumPlanes) {
        if (inputCount == 0U) {
            break;
        }
        std::size_t outputCount = 0U;
        for (std::size_t index = 0U; index < inputCount; ++index) {
            const ClipVertex& current = input[index];
            const ClipVertex& next = input[(index + 1U) % inputCount];
            const float currentDistance = planeDistance(plane, current.clipPosition);
            const float nextDistance = planeDistance(plane, next.clipPosition);
            const bool currentInside = currentDistance >= 0.0F;
            const bool nextInside = nextDistance >= 0.0F;

            if (currentInside != nextInside) {
                const float denominator = currentDistance - nextDistance;
                if (std::abs(denominator) > kEpsilon) {
                    const float t = currentDistance / denominator;
                    output[outputCount++] = interpolate(current, next, clamp(t, 0.0F, 1.0F));
                }
                clipped = true;
            }
            if (currentInside && outputCount < output.size()) {
                output[outputCount++] = current;
            }
        }
        input = output;
        inputCount = outputCount;
    }

    ClippedPolygon result{};
    result.count = std::min(inputCount, result.vertices.size());
    for (std::size_t index = 0U; index < result.count; ++index) {
        result.vertices[index] = input[index];
    }
    result.clipped = clipped;
    return result;
}

std::optional<ClippedLine> clipLineToFrustum(const Vec4& start, const Vec4& end) noexcept {
    float tStart = 0.0F;
    float tEnd = 1.0F;
    bool clipped = false;

    for (const Plane& plane : kFrustumPlanes) {
        const float startDistance = planeDistance(plane, start);
        const float endDistance = planeDistance(plane, end);
        if (startDistance < 0.0F && endDistance < 0.0F) {
            return std::nullopt;
        }

        if (std::abs(endDistance - startDistance) <= kEpsilon) {
            if (startDistance < 0.0F) {
                return std::nullopt;
            }
            continue;
        }

        const float boundary = startDistance / (startDistance - endDistance);
        if (startDistance < 0.0F) {
            tStart = std::max(tStart, boundary);
            clipped = true;
        } else if (endDistance < 0.0F) {
            tEnd = std::min(tEnd, boundary);
            clipped = true;
        }

        if (tStart > tEnd) {
            return std::nullopt;
        }
    }

    return ClippedLine{
        start + (end - start) * tStart,
        start + (end - start) * tEnd,
        clipped,
    };
}

} // namespace dcr
