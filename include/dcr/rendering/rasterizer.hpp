#pragma once

#include "dcr/math/vec.hpp"
#include "dcr/rendering/framebuffer.hpp"
#include "dcr/rendering/lighting.hpp"
#include "dcr/rendering/render_mode.hpp"
#include "dcr/rendering/render_stats.hpp"

#include <array>
#include <cstdint>

namespace dcr {

struct RasterVertex {
    Vec2 screen{};
    float depth{};
    float inverseW{1.0F};
    Vec3 normal{0.0F, 1.0F, 0.0F};
};

struct RasterTriangle {
    std::array<RasterVertex, 3> vertices{};
    char32_t faceCharacter{U'#'};
    Color baseColor{kSceneDefault};
};

struct RasterStyle {
    RenderMode mode{RenderMode::AsciiSolid};
    Lighting lighting{};
    float depthVisualizationMin{-1.0F};
    float depthVisualizationMax{1.0F};
};

class Rasterizer {
public:
    void depthOnlyTriangle(Framebuffer& framebuffer, const RasterTriangle& triangle, RenderStats& stats) const noexcept;
    void shadedTriangle(Framebuffer& framebuffer, const RasterTriangle& triangle, const RasterStyle& style,
                        RenderStats& stats) const noexcept;
    void line(Framebuffer& framebuffer, const RasterVertex& start, const RasterVertex& end, char32_t glyph, Color color,
              RenderStats& stats, float depthBias = 5.0e-3F) const noexcept;
};

} // namespace dcr
