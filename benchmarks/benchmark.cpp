#include "dcr/app/benchmark.hpp"

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct BenchmarkCase {
    const char* label;
    dcr::SceneId scene;
    dcr::RenderMode mode;
    int width;
    int height;
    int frames;
};

void printCsvHeader() {
    std::cout << "case,scene,mode,width,height,frames,frame_avg_ms,frame_median_ms,frame_p95_ms,frame_p99_ms,"
                 "renderer_avg_ms,geometry_avg_ms,raster_avg_ms,serialization_avg_ms,frames_per_second\n";
}

void printCsvRow(const BenchmarkCase& benchmarkCase) {
    dcr::BenchmarkConfig config{};
    config.scene = benchmarkCase.scene;
    config.mode = benchmarkCase.mode;
    config.width = benchmarkCase.width;
    config.height = benchmarkCase.height;
    config.frames = benchmarkCase.frames;
    config.warmupFrames = 10;
    config.colorEnabled = benchmarkCase.mode == dcr::RenderMode::AnsiColor;

    const dcr::BenchmarkSummary summary = dcr::runBenchmark(config);
    const double fps = summary.frame.averageMs > 0.0 ? 1000.0 / summary.frame.averageMs : 0.0;
    std::cout << benchmarkCase.label << ',' << dcr::sceneName(benchmarkCase.scene) << ','
              << dcr::renderModeName(benchmarkCase.mode) << ',' << benchmarkCase.width << ',' << benchmarkCase.height
              << ',' << benchmarkCase.frames << ',' << summary.frame.averageMs << ',' << summary.frame.medianMs << ','
              << summary.frame.p95Ms << ',' << summary.frame.p99Ms << ',' << summary.renderer.averageMs << ','
              << summary.geometry.averageMs << ',' << summary.rasterization.averageMs << ','
              << summary.serialization.averageMs << ',' << fps << '\n';
}

} // namespace

int main(int argc, char** argv) {
    const bool quick = argc > 1 && std::string_view(argv[1]) == "--quick";
    const int frames = quick ? 60 : 180;

    const std::vector<BenchmarkCase> cases{
        {"classic-ascii", dcr::SceneId::ClassicCubes, dcr::RenderMode::AsciiSolid, 160, 44, frames},
        {"classic-wireframe", dcr::SceneId::ClassicCubes, dcr::RenderMode::Wireframe, 160, 44, frames},
        {"classic-faces", dcr::SceneId::ClassicCubes, dcr::RenderMode::FaceCharacters, 160, 44, frames},
        {"classic-ansi", dcr::SceneId::ClassicCubes, dcr::RenderMode::AnsiColor, 160, 44, frames},
        {"classic-depth", dcr::SceneId::ClassicCubes, dcr::RenderMode::DepthVisualization, 160, 44, frames},
        {"grid-ascii", dcr::SceneId::CubeGrid, dcr::RenderMode::AsciiSolid, 160, 44, frames},
        {"stress-small", dcr::SceneId::StressTest, dcr::RenderMode::AsciiSolid, 80, 24, frames},
        {"stress-medium", dcr::SceneId::StressTest, dcr::RenderMode::AsciiSolid, 160, 44, frames},
        {"stress-large", dcr::SceneId::StressTest, dcr::RenderMode::AsciiSolid, 240, 60, frames},
    };

    printCsvHeader();
    for (const BenchmarkCase& benchmarkCase : cases) {
        printCsvRow(benchmarkCase);
    }
    return 0;
}
