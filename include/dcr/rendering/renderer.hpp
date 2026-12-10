#pragma once

#include "dcr/rendering/framebuffer.hpp"
#include "dcr/rendering/rasterizer.hpp"
#include "dcr/rendering/render_mode.hpp"
#include "dcr/rendering/render_stats.hpp"
#include "dcr/scene/scene.hpp"

#include <cstdint>
#include <vector>

namespace dcr {

struct RenderSettings {
    RenderMode mode{RenderMode::AsciiSolid};
    bool colorEnabled{true};
    float cellAspect{2.0F};
};

class Renderer {
public:
    [[nodiscard]] bool resize(int width, int height);
    [[nodiscard]] const Framebuffer& framebuffer() const noexcept {
        return framebuffer_;
    }
    [[nodiscard]] RenderStats render(const Scene& scene, const RenderSettings& settings);

private:
    Framebuffer framebuffer_{};
    Rasterizer rasterizer_{};
    std::vector<RasterTriangle> triangles_;
    std::vector<RasterVertex> lineStarts_;
    std::vector<RasterVertex> lineEnds_;
    std::vector<Vec3> worldPositions_;
    std::vector<Vec3> worldNormals_;
    std::vector<std::uint8_t> visibleFaces_;
};

} // namespace dcr
