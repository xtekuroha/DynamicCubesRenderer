#include "dcr/app/application.hpp"

#include "dcr/app/benchmark.hpp"
#include "dcr/rendering/renderer.hpp"
#include "dcr/scene/scenes.hpp"
#include "dcr/terminal/frame_clock.hpp"
#include "dcr/terminal/frame_composer.hpp"
#include "dcr/terminal/keys.hpp"
#include "dcr/terminal/terminal.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace dcr {
namespace {

using Clock = std::chrono::steady_clock;

constexpr std::array<RenderMode, 5> kRenderModes{{
    RenderMode::AsciiSolid,
    RenderMode::Wireframe,
    RenderMode::FaceCharacters,
    RenderMode::AnsiColor,
    RenderMode::DepthVisualization,
}};

constexpr float kCameraMoveSpeed = 6.0F;
constexpr float kCameraLookSpeed = 1.7F;
constexpr float kMinimumSpeedMultiplier = 0.1F;
constexpr float kMaximumSpeedMultiplier = 4.0F;
constexpr float kSpeedStep = 0.25F;
constexpr int kPausedFps = 15;

[[nodiscard]] double elapsedMilliseconds(Clock::time_point start, Clock::time_point end) noexcept {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

[[nodiscard]] bool resolveColor(const CliOptions& options, bool interactive) noexcept {
    switch (options.colorPolicy) {
    case ColorPolicy::Always:
        return true;
    case ColorPolicy::Never:
        return false;
    case ColorPolicy::Auto:
        return interactive && terminalSupportsColor();
    }
    return false;
}

[[nodiscard]] RenderMode effectiveMode(RenderMode selected, bool colorEnabled) noexcept {
    return selected == RenderMode::AnsiColor && !colorEnabled ? RenderMode::AsciiSolid : selected;
}

[[nodiscard]] int movementDirection(const InputState& input, Key positive, Key negative) noexcept {
    return (input.isHeld(positive) ? 1 : 0) - (input.isHeld(negative) ? 1 : 0);
}

void writeHeadlessFrame(std::string_view frame, const std::optional<std::string>& outputPath, bool ansiEncoded) {
    if (outputPath.has_value()) {
        std::ofstream output(*outputPath, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("could not open output file: " + *outputPath);
        }
        output.write(frame.data(), static_cast<std::streamsize>(frame.size()));
        if (ansiEncoded) {
            output.put('\n');
        }
        if (!output) {
            throw std::runtime_error("failed to write output file: " + *outputPath);
        }
        return;
    }

    std::cout.write(frame.data(), static_cast<std::streamsize>(frame.size()));
    if (ansiEncoded) {
        std::cout.put('\n');
    }
    std::cout.flush();
    if (!std::cout) {
        throw std::runtime_error("failed to write frame to stdout");
    }
}

int runHeadless(const CliOptions& options) {
    const bool colorEnabled = resolveColor(options, false);
    const RenderMode mode = effectiveMode(options.mode, colorEnabled);
    const int width = options.width.value_or(120);
    const int height = options.height.value_or(40);
    const int frameCount = options.frames.value_or(1);

    Scene scene = makeScene(options.scene);
    for (int frame = 1; frame < frameCount; ++frame) {
        scene.update(1.0F / 60.0F);
    }

    const UiLayout layout = computeLayout({width, height}, !options.noHud);
    Renderer renderer;
    RenderStats stats{};
    if (!layout.tooSmall) {
        if (!renderer.resize(layout.renderWidth, layout.renderHeight)) {
            throw std::runtime_error("failed to allocate headless framebuffer");
        }
        stats = renderer.render(scene, RenderSettings{mode, colorEnabled, options.cellAspect});
    }

    FrameComposer composer;
    composer.resize(width, height);
    HudState hud{};
    hud.sceneName = scene.name;
    hud.mode = mode;
    hud.projection = scene.currentCamera().projection;
    hud.showStats = !options.noHud;
    hud.headless = true;
    hud.targetFps = options.targetFps;
    hud.speedMultiplier = 1.0F;
    hud.cellAspect = options.cellAspect;
    hud.renderStats = stats;
    composer.compose(renderer.framebuffer(), layout, hud);

    const std::string& frame = colorEnabled ? composer.serialized(true) : composer.plainText();
    writeHeadlessFrame(frame, options.outputPath, colorEnabled);
    return 0;
}

int runBenchmarkMode(const CliOptions& options) {
    BenchmarkConfig config{};
    config.scene = options.scene;
    config.mode = options.mode;
    config.colorEnabled = resolveColor(options, false);
    config.width = options.width.value_or(160);
    config.height = options.height.value_or(44);
    config.frames = options.frames.value_or(240);
    config.cellAspect = options.cellAspect;

    const BenchmarkSummary summary = runBenchmark(config);
    printBenchmarkSummary(summary, std::cout);
    return summary.valid ? 0 : 1;
}

int runInteractive(const CliOptions& options) {
    TerminalSession session;
    const bool colorEnabled = resolveColor(options, true);

    std::vector<Scene> scenes;
    const auto sceneIds = allSceneIds();
    scenes.reserve(sceneIds.size());
    for (const SceneId sceneId : sceneIds) {
        scenes.push_back(makeScene(sceneId));
    }
    const auto selectedScene = std::find(sceneIds.begin(), sceneIds.end(), options.scene);
    std::size_t sceneIndex =
        selectedScene == sceneIds.end() ? 0U : static_cast<std::size_t>(std::distance(sceneIds.begin(), selectedScene));

    const auto selectedMode = std::find(kRenderModes.begin(), kRenderModes.end(), options.mode);
    std::size_t modeIndex = selectedMode == kRenderModes.end()
                                ? 0U
                                : static_cast<std::size_t>(std::distance(kRenderModes.begin(), selectedMode));

    InputState input(session.supportsKeyRelease());
    Renderer renderer;
    FrameComposer composer;
    FrameClock frameClock;
    std::vector<KeyEvent> events;
    events.reserve(32);

    bool paused = false;
    bool showStats = true;
    bool showHelp = false;
    bool running = true;
    float speedMultiplier = 1.0F;
    double measuredFps = 0.0;
    double measuredFrameMs = 0.0;
    double measuredRenderMs = 0.0;
    double measuredSerializationMs = 0.0;
    double measuredPresentationMs = 0.0;
    RenderStats lastStats{};

    while (running) {
        const Clock::time_point frameStart = Clock::now();
        const FrameTick tick = frameClock.tick(frameStart);
        input.beginFrame(frameStart);

        events.clear();
        session.pollInput(events);
        for (const KeyEvent& event : events) {
            input.handle(event, frameStart);
        }

        if (session.interrupted()) {
            break;
        }

        if (input.wasPressed(Key::Quit)) {
            break;
        }
        if (input.wasPressed(Key::Pause)) {
            paused = !paused;
        }
        if (input.wasPressed(Key::CycleMode)) {
            std::size_t next = (modeIndex + 1U) % kRenderModes.size();
            if (!colorEnabled) {
                while (kRenderModes[next] == RenderMode::AnsiColor) {
                    next = (next + 1U) % kRenderModes.size();
                }
            }
            modeIndex = next;
        }
        if (input.wasPressed(Key::CycleScene)) {
            sceneIndex = (sceneIndex + 1U) % scenes.size();
        }
        if (input.wasPressed(Key::ResetCamera)) {
            scenes[sceneIndex].resetCamera();
        }
        if (input.wasPressed(Key::ToggleHelp)) {
            showHelp = !showHelp;
        }
        if (input.wasPressed(Key::ToggleStats)) {
            showStats = !showStats;
        }
        if (input.wasPressed(Key::ToggleProjection)) {
            scenes[sceneIndex].currentCamera().toggleProjection();
        }
        if (input.wasPressed(Key::SpeedUp)) {
            speedMultiplier = std::min(kMaximumSpeedMultiplier, speedMultiplier + kSpeedStep);
        }
        if (input.wasPressed(Key::SpeedDown)) {
            speedMultiplier = std::max(kMinimumSpeedMultiplier, speedMultiplier - kSpeedStep);
        }

        Scene& scene = scenes[sceneIndex];
        const TerminalSize terminalSize = session.size();
        const UiLayout layout = computeLayout(terminalSize, !options.noHud);
        if (layout.tooSmall) {
            if (!renderer.framebuffer().empty()) {
                static_cast<void>(renderer.resize(0, 0));
            }
            lastStats = {};
        } else if (renderer.framebuffer().width() != layout.renderWidth ||
                   renderer.framebuffer().height() != layout.renderHeight) {
            if (!renderer.resize(layout.renderWidth, layout.renderHeight)) {
                throw std::runtime_error("failed to resize terminal framebuffer");
            }
        }

        const float deltaSeconds = static_cast<float>(tick.deltaSeconds);
        if (!paused) {
            Camera& camera = scene.currentCamera();
            const float yawDelta = static_cast<float>(movementDirection(input, Key::LookRight, Key::LookLeft)) *
                                   kCameraLookSpeed * deltaSeconds;
            const float pitchDelta = static_cast<float>(movementDirection(input, Key::LookUp, Key::LookDown)) *
                                     kCameraLookSpeed * deltaSeconds;
            camera.rotate(yawDelta, pitchDelta);

            const float forwardAmount =
                static_cast<float>(movementDirection(input, Key::MoveForward, Key::MoveBackward)) * kCameraMoveSpeed *
                deltaSeconds;
            const float rightAmount = static_cast<float>(movementDirection(input, Key::MoveRight, Key::MoveLeft)) *
                                      kCameraMoveSpeed * deltaSeconds;
            camera.moveLocal(forwardAmount, rightAmount, 0.0F);
            scene.update(deltaSeconds, speedMultiplier);
        }

        const RenderMode mode = effectiveMode(kRenderModes[modeIndex], colorEnabled);
        RenderStats renderStats{};
        if (!layout.tooSmall) {
            renderStats = renderer.render(scene, RenderSettings{mode, colorEnabled, options.cellAspect});
        }
        lastStats = renderStats;

        HudState hud{};
        hud.sceneName = scene.name;
        hud.mode = mode;
        hud.projection = scene.currentCamera().projection;
        hud.paused = paused;
        hud.showStats = showStats;
        hud.showHelp = showHelp;
        hud.targetFps = options.targetFps;
        hud.speedMultiplier = speedMultiplier;
        hud.cellAspect = options.cellAspect;
        hud.fps = measuredFps;
        hud.frameMilliseconds = measuredFrameMs;
        hud.renderMilliseconds = measuredRenderMs;
        hud.serializationMilliseconds = measuredSerializationMs;
        hud.presentationMilliseconds = measuredPresentationMs;
        hud.renderStats = lastStats;

        composer.compose(renderer.framebuffer(), layout, hud);
        const Clock::time_point serializationStart = Clock::now();
        const std::string& output = composer.serialized(colorEnabled);
        const Clock::time_point serializationEnd = Clock::now();

        const Clock::time_point presentationStart = Clock::now();
        session.present(output);
        const Clock::time_point presentationEnd = Clock::now();

        int pacingFps = options.targetFps;
        if (paused || layout.tooSmall) {
            pacingFps = std::min(options.targetFps > 0 ? options.targetFps : kPausedFps, kPausedFps);
        }
        if (const auto deadline = FrameClock::deadlineFor(frameStart, pacingFps); deadline.has_value()) {
            waitUntilFrame(*deadline);
        }
        const Clock::time_point frameEnd = Clock::now();
        frameClock.recordFrameDuration(std::chrono::duration<double>(frameEnd - frameStart).count());

        measuredFps = frameClock.averageFps();
        measuredFrameMs = frameClock.averageFrameMilliseconds();
        measuredRenderMs = lastStats.totalMilliseconds;
        measuredSerializationMs = elapsedMilliseconds(serializationStart, serializationEnd);
        measuredPresentationMs = elapsedMilliseconds(presentationStart, presentationEnd);

        if (session.interrupted()) {
            break;
        }
    }

    return 0;
}

} // namespace

int runApplication(const CliOptions& options) {
    if (options.benchmark) {
        return runBenchmarkMode(options);
    }
    if (options.headless) {
        return runHeadless(options);
    }
    if (!isInteractiveTerminal()) {
        std::cerr << "DynamicCubesRenderer: interactive mode requires a terminal on stdin and stdout.\n"
                  << "Use --headless for reproducible frame output or --help for options.\n";
        return 2;
    }
    return runInteractive(options);
}

} // namespace dcr
