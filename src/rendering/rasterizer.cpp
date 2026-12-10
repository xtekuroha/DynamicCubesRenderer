#include "dcr/rendering/rasterizer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace dcr {
namespace {

constexpr float kCoverageEpsilon = 1.0e-6F;
constexpr float kMinimumTriangleArea = 1.0e-7F;
constexpr std::string_view kAsciiRamp = ".:-=+*#%@";
constexpr std::string_view kDepthRamp = "@%#*+=-:.";

[[nodiscard]] float edgeFunction(const Vec2& a, const Vec2& b, const Vec2& point) noexcept {
    return (point.x - a.x) * (b.y - a.y) - (point.y - a.y) * (b.x - a.x);
}

struct CoverageBounds {
    int minX{};
    int maxX{};
    int minY{};
    int maxY{};
};

[[nodiscard]] CoverageBounds coverageBounds(const RasterTriangle& triangle, int width, int height) noexcept {
    const float minimumX =
        std::min({triangle.vertices[0].screen.x, triangle.vertices[1].screen.x, triangle.vertices[2].screen.x});
    const float maximumX =
        std::max({triangle.vertices[0].screen.x, triangle.vertices[1].screen.x, triangle.vertices[2].screen.x});
    const float minimumY =
        std::min({triangle.vertices[0].screen.y, triangle.vertices[1].screen.y, triangle.vertices[2].screen.y});
    const float maximumY =
        std::max({triangle.vertices[0].screen.y, triangle.vertices[1].screen.y, triangle.vertices[2].screen.y});

    const float clampedMinX = clamp(std::floor(minimumX), 0.0F, static_cast<float>(width - 1));
    const float clampedMaxX = clamp(std::ceil(maximumX), 0.0F, static_cast<float>(width - 1));
    const float clampedMinY = clamp(std::floor(minimumY), 0.0F, static_cast<float>(height - 1));
    const float clampedMaxY = clamp(std::ceil(maximumY), 0.0F, static_cast<float>(height - 1));
    return {
        static_cast<int>(clampedMinX),
        static_cast<int>(clampedMaxX),
        static_cast<int>(clampedMinY),
        static_cast<int>(clampedMaxY),
    };
}

[[nodiscard]] char32_t glyphForLuminance(float value) noexcept {
    const float clamped = clamp(value, 0.0F, 1.0F);
    const auto index = static_cast<std::size_t>(std::lround(clamped * static_cast<float>(kAsciiRamp.size() - 1U)));
    return static_cast<char32_t>(kAsciiRamp[std::min(index, kAsciiRamp.size() - 1U)]);
}

[[nodiscard]] char32_t glyphForDepth(float normalizedDepth) noexcept {
    const float normalized = clamp(normalizedDepth, 0.0F, 1.0F);
    const auto index = static_cast<std::size_t>(std::lround(normalized * static_cast<float>(kDepthRamp.size() - 1U)));
    return static_cast<char32_t>(kDepthRamp[std::min(index, kDepthRamp.size() - 1U)]);
}

[[nodiscard]] float normalizedScreenDepth(float depth, const RasterStyle& style) noexcept {
    const float range = style.depthVisualizationMax - style.depthVisualizationMin;
    if (!std::isfinite(range) || range <= kEpsilon) {
        return 0.5F;
    }
    return clamp((depth - style.depthVisualizationMin) / range, 0.0F, 1.0F);
}

struct TriangleSetup {
    Vec2 a{};
    Vec2 b{};
    Vec2 c{};
    float orientation{};
    float inverseArea{};
};

[[nodiscard]] std::optional<TriangleSetup> setupTriangle(const RasterTriangle& triangle) noexcept {
    const Vec2 a = triangle.vertices[0].screen;
    const Vec2 b = triangle.vertices[1].screen;
    const Vec2 c = triangle.vertices[2].screen;
    const float area = edgeFunction(a, b, c);
    if (!std::isfinite(area) || std::abs(area) < kMinimumTriangleArea) {
        return std::nullopt;
    }
    return TriangleSetup{a, b, c, area > 0.0F ? 1.0F : -1.0F, 1.0F / std::abs(area)};
}

struct Fragment {
    float depth{};
    std::array<float, 3> weights{};
    bool valid{};
};

[[nodiscard]] Fragment fragmentAt(const RasterTriangle& triangle, const TriangleSetup& setup, float sampleX,
                                  float sampleY) noexcept {
    const Vec2 point{sampleX, sampleY};
    const float weight0 = setup.orientation * edgeFunction(setup.b, setup.c, point);
    const float weight1 = setup.orientation * edgeFunction(setup.c, setup.a, point);
    const float weight2 = setup.orientation * edgeFunction(setup.a, setup.b, point);
    if (weight0 < -kCoverageEpsilon || weight1 < -kCoverageEpsilon || weight2 < -kCoverageEpsilon) {
        return {};
    }

    const float barycentric0 = weight0 * setup.inverseArea;
    const float barycentric1 = weight1 * setup.inverseArea;
    const float barycentric2 = weight2 * setup.inverseArea;
    const float depth = barycentric0 * triangle.vertices[0].depth + barycentric1 * triangle.vertices[1].depth +
                        barycentric2 * triangle.vertices[2].depth;
    return {depth, {barycentric0, barycentric1, barycentric2}, std::isfinite(depth)};
}

} // namespace

void Rasterizer::depthOnlyTriangle(Framebuffer& framebuffer, const RasterTriangle& triangle,
                                   RenderStats& stats) const noexcept {
    if (framebuffer.empty()) {
        return;
    }
    const auto setup = setupTriangle(triangle);
    if (!setup.has_value()) {
        return;
    }
    const CoverageBounds bounds = coverageBounds(triangle, framebuffer.width(), framebuffer.height());
    auto depthBuffer = framebuffer.depthBuffer();
    const auto width = static_cast<std::size_t>(framebuffer.width());
    ++stats.rasterizedTriangles;

    for (int y = bounds.minY; y <= bounds.maxY; ++y) {
        for (int x = bounds.minX; x <= bounds.maxX; ++x) {
            const Fragment fragment =
                fragmentAt(triangle, *setup, static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F);
            if (!fragment.valid) {
                continue;
            }
            ++stats.fragmentsTested;
            const std::size_t index = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            if (fragment.depth < depthBuffer[index]) {
                depthBuffer[index] = fragment.depth;
                ++stats.fragmentsPassed;
            }
        }
    }
}

void Rasterizer::shadedTriangle(Framebuffer& framebuffer, const RasterTriangle& triangle, const RasterStyle& style,
                                RenderStats& stats) const noexcept {
    if (framebuffer.empty()) {
        return;
    }
    const auto setup = setupTriangle(triangle);
    if (!setup.has_value()) {
        return;
    }
    const CoverageBounds bounds = coverageBounds(triangle, framebuffer.width(), framebuffer.height());
    auto pixels = framebuffer.pixels();
    auto depthBuffer = framebuffer.depthBuffer();
    const auto width = static_cast<std::size_t>(framebuffer.width());
    ++stats.rasterizedTriangles;

    for (int y = bounds.minY; y <= bounds.maxY; ++y) {
        for (int x = bounds.minX; x <= bounds.maxX; ++x) {
            const Fragment fragment =
                fragmentAt(triangle, *setup, static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F);
            if (!fragment.valid) {
                continue;
            }
            ++stats.fragmentsTested;
            const std::size_t index = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            if (fragment.depth >= depthBuffer[index]) {
                continue;
            }

            const float inverseWeights = fragment.weights[0] * triangle.vertices[0].inverseW +
                                         fragment.weights[1] * triangle.vertices[1].inverseW +
                                         fragment.weights[2] * triangle.vertices[2].inverseW;
            std::array<float, 3> perspectiveWeights{fragment.weights[0], fragment.weights[1], fragment.weights[2]};
            if (std::isfinite(inverseWeights) && inverseWeights > kEpsilon) {
                perspectiveWeights[0] = fragment.weights[0] * triangle.vertices[0].inverseW / inverseWeights;
                perspectiveWeights[1] = fragment.weights[1] * triangle.vertices[1].inverseW / inverseWeights;
                perspectiveWeights[2] = fragment.weights[2] * triangle.vertices[2].inverseW / inverseWeights;
            }

            const Vec3 interpolatedNormal = triangle.vertices[0].normal * perspectiveWeights[0] +
                                            triangle.vertices[1].normal * perspectiveWeights[1] +
                                            triangle.vertices[2].normal * perspectiveWeights[2];
            const Vec3 surfaceNormal = normalizeOr(interpolatedNormal, {0.0F, 1.0F, 0.0F});
            const ShadedColor shaded = shadeSurface(surfaceNormal, triangle.baseColor, style.lighting);

            Cell cell{};
            switch (style.mode) {
            case RenderMode::AsciiSolid:
                cell.glyph = glyphForLuminance(shaded.illumination);
                cell.color = kSceneDefault;
                break;
            case RenderMode::FaceCharacters:
                cell.glyph = triangle.faceCharacter;
                cell.color = kSceneDefault;
                break;
            case RenderMode::AnsiColor:
                cell.glyph = glyphForLuminance(shaded.illumination);
                cell.color = shaded.color;
                break;
            case RenderMode::DepthVisualization: {
                const float normalizedDepth = normalizedScreenDepth(fragment.depth, style);
                cell.glyph = glyphForDepth(normalizedDepth);
                cell.color = lerpColor({100, 220, 235}, {38, 56, 72}, normalizedDepth);
                break;
            }
            case RenderMode::Wireframe:
                continue;
            }

            depthBuffer[index] = fragment.depth;
            pixels[index] = cell;
            ++stats.fragmentsPassed;
            ++stats.fragmentsShaded;
        }
    }
}

void Rasterizer::line(Framebuffer& framebuffer, const RasterVertex& start, const RasterVertex& end, char32_t glyph,
                      Color color, RenderStats& stats, float depthBias) const noexcept {
    if (framebuffer.empty()) {
        return;
    }
    if (!std::isfinite(start.screen.x) || !std::isfinite(start.screen.y) || !std::isfinite(start.depth) ||
        !std::isfinite(end.screen.x) || !std::isfinite(end.screen.y) || !std::isfinite(end.depth)) {
        return;
    }

    const float deltaX = end.screen.x - start.screen.x;
    const float deltaY = end.screen.y - start.screen.y;
    const float maximumX = static_cast<float>(framebuffer.width() - 1);
    const float maximumY = static_cast<float>(framebuffer.height() - 1);
    float firstParameter = 0.0F;
    float lastParameter = 1.0F;
    const auto clipAgainstBoundary = [&](float direction, float distance) noexcept {
        if (std::abs(direction) <= kEpsilon) {
            return distance >= 0.0F;
        }
        const float parameter = distance / direction;
        if (direction < 0.0F) {
            if (parameter > lastParameter) {
                return false;
            }
            firstParameter = std::max(firstParameter, parameter);
        } else {
            if (parameter < firstParameter) {
                return false;
            }
            lastParameter = std::min(lastParameter, parameter);
        }
        return firstParameter <= lastParameter;
    };
    if (!clipAgainstBoundary(-deltaX, start.screen.x) || !clipAgainstBoundary(deltaX, maximumX - start.screen.x) ||
        !clipAgainstBoundary(-deltaY, start.screen.y) || !clipAgainstBoundary(deltaY, maximumY - start.screen.y)) {
        return;
    }

    const float clippedStartX = lerp(start.screen.x, end.screen.x, firstParameter);
    const float clippedStartY = lerp(start.screen.y, end.screen.y, firstParameter);
    const float clippedEndX = lerp(start.screen.x, end.screen.x, lastParameter);
    const float clippedEndY = lerp(start.screen.y, end.screen.y, lastParameter);
    const float clippedStartDepth = lerp(start.depth, end.depth, firstParameter);
    const float clippedEndDepth = lerp(start.depth, end.depth, lastParameter);
    const int steps = std::max(1, static_cast<int>(std::ceil(std::max(std::abs(clippedEndX - clippedStartX),
                                                                      std::abs(clippedEndY - clippedStartY)))));
    auto pixels = framebuffer.pixels();
    auto depthBuffer = framebuffer.depthBuffer();
    const auto width = static_cast<std::size_t>(framebuffer.width());

    for (int step = 0; step <= steps; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        const int x = static_cast<int>(std::lround(lerp(clippedStartX, clippedEndX, t)));
        const int y = static_cast<int>(std::lround(lerp(clippedStartY, clippedEndY, t)));
        ++stats.lineFragments;
        const std::size_t index = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
        const float depth = lerp(clippedStartDepth, clippedEndDepth, t);
        if (depth <= depthBuffer[index] + depthBias) {
            pixels[index] = Cell{glyph, color};
            ++stats.fragmentsPassed;
        }
    }
}

} // namespace dcr
