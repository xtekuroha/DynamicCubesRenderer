#include "dcr/app/benchmark.hpp"

#include "dcr/rendering/framebuffer.hpp"
#include "dcr/rendering/renderer.hpp"
#include "dcr/scene/scenes.hpp"
#include "dcr/terminal/frame_composer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <numeric>
#include <ostream>
#include <string_view>
#include <utility>
#include <vector>

namespace dcr {
namespace {

using Clock = std::chrono::steady_clock;

[[nodiscard]] double elapsedMilliseconds(Clock::time_point start, Clock::time_point end) noexcept {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

[[nodiscard]] TimingStats summarize(std::vector<double> samples) {
    TimingStats result{};
    if (samples.empty()) {
        return result;
    }
    std::sort(samples.begin(), samples.end());
    const auto average = std::accumulate(samples.begin(), samples.end(), 0.0) / static_cast<double>(samples.size());
    const auto percentile = [&](double fraction) -> double {
        const double position = fraction * static_cast<double>(samples.size() - 1U);
        const auto lower = static_cast<std::size_t>(std::floor(position));
        const auto upper = static_cast<std::size_t>(std::ceil(position));
        if (lower == upper) {
            return samples[lower];
        }
        const double weight = position - static_cast<double>(lower);
        return samples[lower] + (samples[upper] - samples[lower]) * weight;
    };
    result.averageMs = average;
    result.medianMs = percentile(0.50);
    result.p95Ms = percentile(0.95);
    result.p99Ms = percentile(0.99);
    return result;
}

[[nodiscard]] double benchmarkDepthTesting() noexcept {
    constexpr std::size_t kDepthValues = 4096U;
    constexpr std::size_t kIterations = 2ULL * 1024ULL * 1024ULL;
    std::vector<float> depth(kDepthValues, std::numeric_limits<float>::infinity());
    volatile std::uint64_t sink = 0U;
    const auto start = Clock::now();
    for (std::size_t index = 0; index < kIterations; ++index) {
        const std::size_t slot = index & (kDepthValues - 1U);
        const float candidate = static_cast<float>(index % 10007U) * 1.0e-6F;
        if (candidate < depth[slot]) {
            depth[slot] = candidate;
            sink += static_cast<std::uint64_t>(slot + 1U);
        }
    }
    const auto end = Clock::now();
    static_cast<void>(sink);
    return std::chrono::duration<double, std::nano>(end - start).count() / static_cast<double>(kIterations);
}

[[nodiscard]] double benchmarkShading() noexcept {
    constexpr std::size_t kIterations = 1ULL * 1024ULL * 1024ULL;
    constexpr std::size_t kNormalCount = 256U;
    std::array<Vec3, kNormalCount> normals{};
    for (std::size_t index = 0; index < kNormalCount; ++index) {
        const float angle = kTwoPi * static_cast<float>(index) / static_cast<float>(kNormalCount);
        normals[index] = normalizeOr({std::cos(angle), std::sin(angle * 0.7F), std::sin(angle)}, {0.0F, 1.0F, 0.0F});
    }
    Lighting lighting{};
    const Color material{190, 170, 140};
    volatile std::uint64_t sink = 0U;
    const auto start = Clock::now();
    for (std::size_t index = 0; index < kIterations; ++index) {
        const ShadedColor shaded = shadeSurface(normals[index & (kNormalCount - 1U)], material, lighting);
        sink += static_cast<std::uint64_t>(shaded.color.r) + static_cast<std::uint64_t>(shaded.color.g) +
                static_cast<std::uint64_t>(shaded.color.b);
    }
    const auto end = Clock::now();
    static_cast<void>(sink);
    return std::chrono::duration<double, std::nano>(end - start).count() / static_cast<double>(kIterations);
}

[[nodiscard]] double benchmarkSimulationUpdates() {
    constexpr std::size_t kIterations = 100ULL * 1000ULL;
    Scene scene = makeScene(SceneId::StressTest);
    volatile float sink = 0.0F;
    const auto start = Clock::now();
    for (std::size_t iteration = 0; iteration < kIterations; ++iteration) {
        scene.update(1.0F / 60.0F);
        sink += scene.objects[iteration % scene.objects.size()].transform.rotationRadians.x;
    }
    const auto end = Clock::now();
    static_cast<void>(sink);
    return std::chrono::duration<double, std::nano>(end - start).count() / static_cast<double>(kIterations);
}

void appendTimingLine(std::ostream& output, std::string_view label, const TimingStats& timing) {
    output << std::left << std::setw(17) << label << std::right << std::fixed << std::setprecision(3) << "avg "
           << std::setw(9) << timing.averageMs << " ms   med " << std::setw(9) << timing.medianMs << "   p95 "
           << std::setw(9) << timing.p95Ms << "   p99 " << std::setw(9) << timing.p99Ms << " ms\n";
}

} // namespace

BenchmarkSummary runBenchmark(const BenchmarkConfig& config) {
    BenchmarkSummary summary{};
    summary.config = config;
    summary.measuredFrames = static_cast<std::size_t>(std::max(1, config.frames));

    Scene scene = makeScene(config.scene);
    Renderer renderer;
    const UiLayout layout = computeLayout({config.width, config.height}, false);
    if (layout.tooSmall || !renderer.resize(layout.renderWidth, layout.renderHeight)) {
        return summary;
    }

    const RenderSettings settings{config.mode, config.colorEnabled, config.cellAspect};
    FrameComposer composer;
    composer.resize(config.width, config.height);

    const int warmup = std::max(0, config.warmupFrames);
    for (int frame = 0; frame < warmup; ++frame) {
        scene.update(1.0F / 60.0F);
        static_cast<void>(renderer.render(scene, settings));
        composer.compose(renderer.framebuffer(), layout, HudState{});
        static_cast<void>(composer.serialized(config.colorEnabled));
    }

    std::vector<double> frameSamples;
    std::vector<double> simulationSamples;
    std::vector<double> rendererSamples;
    std::vector<double> geometrySamples;
    std::vector<double> rasterSamples;
    std::vector<double> serializationSamples;
    frameSamples.reserve(summary.measuredFrames);
    simulationSamples.reserve(summary.measuredFrames);
    rendererSamples.reserve(summary.measuredFrames);
    geometrySamples.reserve(summary.measuredFrames);
    rasterSamples.reserve(summary.measuredFrames);
    serializationSamples.reserve(summary.measuredFrames);

    for (std::size_t frame = 0; frame < summary.measuredFrames; ++frame) {
        const auto frameStart = Clock::now();
        const auto simulationStart = Clock::now();
        scene.update(1.0F / 60.0F);
        const auto simulationEnd = Clock::now();

        const auto rendererStart = Clock::now();
        summary.lastRenderStats = renderer.render(scene, settings);
        const auto rendererEnd = Clock::now();

        const auto serializationStart = Clock::now();
        composer.compose(renderer.framebuffer(), layout, HudState{});
        static_cast<void>(composer.serialized(config.colorEnabled));
        const auto serializationEnd = Clock::now();

        frameSamples.push_back(elapsedMilliseconds(frameStart, serializationEnd));
        simulationSamples.push_back(elapsedMilliseconds(simulationStart, simulationEnd));
        rendererSamples.push_back(elapsedMilliseconds(rendererStart, rendererEnd));
        geometrySamples.push_back(summary.lastRenderStats.geometryMilliseconds);
        rasterSamples.push_back(summary.lastRenderStats.rasterMilliseconds);
        serializationSamples.push_back(elapsedMilliseconds(serializationStart, serializationEnd));
    }

    summary.frame = summarize(std::move(frameSamples));
    summary.simulation = summarize(std::move(simulationSamples));
    summary.renderer = summarize(std::move(rendererSamples));
    summary.geometry = summarize(std::move(geometrySamples));
    summary.rasterization = summarize(std::move(rasterSamples));
    summary.serialization = summarize(std::move(serializationSamples));
    summary.valid = true;
    summary.depthTestNanosecondsPerOperation = benchmarkDepthTesting();
    summary.shadingNanosecondsPerCall = benchmarkShading();
    summary.simulationNanosecondsPerUpdate = benchmarkSimulationUpdates();
    return summary;
}

void printBenchmarkSummary(const BenchmarkSummary& summary, std::ostream& output) {
    output << "DynamicCubesRenderer benchmark\n";
    output << "Scene: " << sceneName(summary.config.scene) << "\n";
    output << "Mode: " << renderModeName(summary.config.mode) << "\n";
    output << "Framebuffer: " << summary.config.width << " x " << summary.config.height << " cells, cell aspect "
           << std::fixed << std::setprecision(2) << summary.config.cellAspect << "\n";
    output << "Frames: " << summary.measuredFrames << " measured, " << summary.config.warmupFrames << " warmup\n";
    output << "Color serialization: " << (summary.config.colorEnabled ? "ANSI RGB" : "plain") << "\n\n";
    output << "Wall frame time and stages\n";
    appendTimingLine(output, "frame total", summary.frame);
    appendTimingLine(output, "simulation", summary.simulation);
    appendTimingLine(output, "renderer", summary.renderer);
    appendTimingLine(output, "geometry", summary.geometry);
    appendTimingLine(output, "rasterization", summary.rasterization);
    appendTimingLine(output, "serialization", summary.serialization);
    output << "\nHeadless throughput: " << std::fixed << std::setprecision(1)
           << (summary.frame.averageMs > 0.0 ? 1000.0 / summary.frame.averageMs : 0.0)
           << " frames/s (headless pipeline; not terminal presentation FPS)\n";
    output << "Depth-test microbenchmark: " << std::fixed << std::setprecision(2)
           << summary.depthTestNanosecondsPerOperation << " ns/operation\n";
    output << "Shading microbenchmark: " << std::fixed << std::setprecision(2) << summary.shadingNanosecondsPerCall
           << " ns/call\n";
    output << "Simulation microbenchmark (Stress Test, 120 objects): " << std::fixed << std::setprecision(2)
           << summary.simulationNanosecondsPerUpdate << " ns/update\n";
    output << "Last frame counters: objects " << summary.lastRenderStats.objectCount << ", triangles "
           << summary.lastRenderStats.triangleCount << ", rasterized " << summary.lastRenderStats.rasterizedTriangles
           << ", shaded fragments " << summary.lastRenderStats.fragmentsShaded << ", culled backfaces "
           << summary.lastRenderStats.culledBackfaces << "\n";
    output << "Terminal presentation time is measured by the interactive HUD; headless benchmarks do not claim it.\n";
}

} // namespace dcr
