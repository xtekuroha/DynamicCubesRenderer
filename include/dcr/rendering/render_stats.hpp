#pragma once

#include <cstddef>

namespace dcr {

struct RenderStats {
    int framebufferWidth{};
    int framebufferHeight{};
    std::size_t objectCount{};
    std::size_t triangleCount{};
    std::size_t culledBackfaces{};
    std::size_t rasterizedTriangles{};
    std::size_t lineFragments{};
    std::size_t fragmentsTested{};
    std::size_t fragmentsPassed{};
    std::size_t fragmentsShaded{};
    double geometryMilliseconds{};
    double rasterMilliseconds{};
    double totalMilliseconds{};
};

} // namespace dcr
