#pragma once

#include "dcr/rendering/render_mode.hpp"
#include "dcr/rendering/render_stats.hpp"
#include "dcr/scene/scenes.hpp"

#include <cstddef>
#include <iosfwd>

namespace dcr {

struct BenchmarkConfig {
    SceneId scene{SceneId::ClassicCubes};
    RenderMode mode{RenderMode::AsciiSolid};
    bool colorEnabled{false};
    int width{160};
    int height{44};
    int frames{240};
    int warmupFrames{20};
    float cellAspect{2.0F};
};

struct TimingStats {
    double averageMs{};
    double medianMs{};
    double p95Ms{};
    double p99Ms{};
};

struct BenchmarkSummary {
    BenchmarkConfig config{};
    bool valid{};
    std::size_t measuredFrames{};
    TimingStats frame{};
    TimingStats simulation{};
    TimingStats renderer{};
    TimingStats geometry{};
    TimingStats rasterization{};
    TimingStats serialization{};
    double depthTestNanosecondsPerOperation{};
    double shadingNanosecondsPerCall{};
    double simulationNanosecondsPerUpdate{};
    RenderStats lastRenderStats{};
};

[[nodiscard]] BenchmarkSummary runBenchmark(const BenchmarkConfig& config);
void printBenchmarkSummary(const BenchmarkSummary& summary, std::ostream& output);

} // namespace dcr
