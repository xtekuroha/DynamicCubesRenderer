#include "test_harness.hpp"

#include "dcr/app/cli.hpp"
#include "dcr/rendering/framebuffer.hpp"
#include "dcr/scene/scenes.hpp"
#include "dcr/terminal/frame_clock.hpp"
#include "dcr/terminal/frame_composer.hpp"
#include "dcr/terminal/keys.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

using namespace dcr;

namespace {

CliParseResult parseArguments(std::initializer_list<std::string_view> values) {
    const std::vector<std::string_view> arguments(values);
    return parseCommandLine(arguments);
}

} // namespace

DCR_TEST_CASE(cli_defaults_are_interactive_and_conservative) {
    const CliParseResult parsed = parseArguments({});
    DCR_CHECK(parsed.options.has_value());
    DCR_CHECK(parsed.error.empty());
    const CliOptions options = parsed.options.value_or(CliOptions{});
    DCR_CHECK(options.mode == RenderMode::AsciiSolid);
    DCR_CHECK(options.scene == SceneId::ClassicCubes);
    DCR_CHECK(options.targetFps == 60);
    DCR_CHECK(!options.headless);
    DCR_CHECK(!options.benchmark);
    DCR_CHECK(options.colorPolicy == ColorPolicy::Auto);
}

DCR_TEST_CASE(cli_parses_supported_headless_configuration) {
    const CliParseResult parsed = parseArguments({
        "--headless",
        "--scene",
        "stress",
        "--mode",
        "wireframe",
        "--fps",
        "0",
        "--frames",
        "90",
        "--width",
        "160",
        "--height",
        "44",
        "--no-color",
        "--cell-aspect",
        "1.8",
        "--output",
        "frame.txt",
    });
    DCR_CHECK(parsed.options.has_value());
    const CliOptions options = parsed.options.value_or(CliOptions{});
    DCR_CHECK(options.headless);
    DCR_CHECK(options.scene == SceneId::StressTest);
    DCR_CHECK(options.mode == RenderMode::Wireframe);
    DCR_CHECK(options.targetFps == 0);
    DCR_CHECK(options.frames.value_or(0) == 90);
    DCR_CHECK(options.width.value_or(0) == 160);
    DCR_CHECK(options.height.value_or(0) == 44);
    DCR_CHECK(options.colorPolicy == ColorPolicy::Never);
    DCR_CHECK_NEAR(options.cellAspect, 1.8, 1.0e-6);
    DCR_CHECK(options.outputPath.has_value());
}

DCR_TEST_CASE(cli_rejects_invalid_options_and_ranges) {
    DCR_CHECK(!parseArguments({"--fps", "1001"}).error.empty());
    DCR_CHECK(!parseArguments({"--fps", "nope"}).error.empty());
    DCR_CHECK(!parseArguments({"--mode", "unknown"}).error.empty());
    DCR_CHECK(!parseArguments({"--scene", "unknown"}).error.empty());
    DCR_CHECK(!parseArguments({"--frames", "0", "--headless"}).error.empty());
    DCR_CHECK(!parseArguments({"--width", "15", "--headless"}).error.empty());
    DCR_CHECK(!parseArguments({"--height", "5", "--headless"}).error.empty());
    DCR_CHECK(!parseArguments({"--cell-aspect", "9", "--headless"}).error.empty());
    DCR_CHECK(!parseArguments({"--fps"}).error.empty());
    DCR_CHECK(!parseArguments({"--unknown"}).error.empty());
}

DCR_TEST_CASE(cli_allows_help_and_version_without_other_arguments) {
    const CliParseResult help = parseArguments({"--help"});
    DCR_CHECK(help.showHelp);
    DCR_CHECK(!help.options.has_value());
    const CliParseResult version = parseArguments({"-v"});
    DCR_CHECK(version.showVersion);
    DCR_CHECK(!version.options.has_value());
    DCR_CHECK(version.error.empty());
}

DCR_TEST_CASE(cli_rejects_headless_only_options_in_interactive_mode) {
    DCR_CHECK(!parseArguments({"--frames", "10"}).error.empty());
    DCR_CHECK(!parseArguments({"--width", "120"}).error.empty());
    DCR_CHECK(!parseArguments({"--output", "frame.txt"}).error.empty());
    DCR_CHECK(parseArguments({"--headless", "--frames", "10"}).options.has_value());
}

DCR_TEST_CASE(layout_uses_real_terminal_dimensions_and_minimum_sizes) {
    const UiLayout normal = computeLayout({80, 24}, true);
    DCR_CHECK(!normal.tooSmall);
    DCR_CHECK(normal.renderX == 0);
    DCR_CHECK(normal.renderY == 1);
    DCR_CHECK(normal.renderWidth == 80);
    DCR_CHECK(normal.renderHeight == 22);

    const UiLayout noHud = computeLayout({16, 6}, false);
    DCR_CHECK(!noHud.tooSmall);
    DCR_CHECK(noHud.renderHeight == 6);

    const UiLayout tiny = computeLayout({39, 11}, true);
    DCR_CHECK(tiny.tooSmall);
    DCR_CHECK(tiny.renderWidth == 0);
    DCR_CHECK(tiny.minimumColumns == 40);
    DCR_CHECK(tiny.minimumRows == 12);
}

DCR_TEST_CASE(rotation_speed_multiplier_does_not_scale_linear_motion) {
    Scene normal = makeScene(SceneId::ClippingTest);
    Scene doubled = makeScene(SceneId::ClippingTest);
    normal.update(0.5F, 1.0F);
    doubled.update(0.5F, 2.0F);

    DCR_CHECK_NEAR(doubled.objects[2].transform.position.z, normal.objects[2].transform.position.z, 1.0e-5);
    DCR_CHECK_NEAR(doubled.objects[2].transform.rotationRadians.x, normal.objects[2].transform.rotationRadians.x * 2.0F,
                   1.0e-5);
    DCR_CHECK_NEAR(doubled.objects[2].transform.rotationRadians.y, normal.objects[2].transform.rotationRadians.y * 2.0F,
                   1.0e-5);
}

DCR_TEST_CASE(frame_clock_clamps_spikes_and_builds_deadline_without_busy_wait) {
    const auto start = FrameClock::Clock::time_point{};
    FrameClock clock(start);
    const FrameTick first = clock.tick(start);
    DCR_CHECK_NEAR(first.deltaSeconds, 0.0, 1.0e-9);
    const FrameTick normal = clock.tick(start + std::chrono::milliseconds(16));
    DCR_CHECK_NEAR(normal.deltaSeconds, 0.016, 1.0e-6);
    const FrameTick spike = clock.tick(start + std::chrono::seconds(10));
    DCR_CHECK_NEAR(spike.rawDeltaSeconds, 9.984, 1.0e-6);
    DCR_CHECK_NEAR(spike.deltaSeconds, FrameClock::kMaximumDeltaSeconds, 1.0e-9);

    const auto deadline = FrameClock::deadlineFor(start, 60);
    DCR_CHECK(deadline.has_value());
    const double delayMs = std::chrono::duration<double, std::milli>(*deadline - start).count();
    DCR_CHECK_NEAR(delayMs, 1000.0 / 60.0, 1.0e-3);
    DCR_CHECK(!FrameClock::deadlineFor(start, 0).has_value());
    DCR_CHECK(!FrameClock::deadlineFor(start, -1).has_value());
}

DCR_TEST_CASE(frame_clock_reports_measured_fps_and_frame_time) {
    FrameClock clock{};
    for (int index = 0; index < 100; ++index) {
        clock.recordFrameDuration(1.0 / 120.0);
    }
    DCR_CHECK_NEAR(clock.averageFps(), 120.0, 1.0e-3);
    DCR_CHECK_NEAR(clock.averageFrameMilliseconds(), 1000.0 / 120.0, 1.0e-3);
    DCR_CHECK(clock.sampleCount() == 100U);
}

DCR_TEST_CASE(scene_rotation_is_independent_of_frame_rate) {
    Scene sixtyFps = makeScene(SceneId::ClassicCubes);
    Scene oneFortyFour = makeScene(SceneId::ClassicCubes);
    for (int frame = 0; frame < 60; ++frame) {
        sixtyFps.update(1.0F / 60.0F);
    }
    for (int frame = 0; frame < 144; ++frame) {
        oneFortyFour.update(1.0F / 144.0F);
    }

    DCR_CHECK(sixtyFps.objects.size() == oneFortyFour.objects.size());
    for (std::size_t index = 0U; index < sixtyFps.objects.size(); ++index) {
        const Vec3& a = sixtyFps.objects[index].transform.rotationRadians;
        const Vec3& b = oneFortyFour.objects[index].transform.rotationRadians;
        DCR_CHECK_NEAR(a.x, b.x, 2.0e-3);
        DCR_CHECK_NEAR(a.y, b.y, 2.0e-3);
        DCR_CHECK_NEAR(a.z, b.z, 2.0e-3);
    }
}

DCR_TEST_CASE(scene_linear_motion_is_independent_of_frame_rate) {
    Scene sixtyFps = makeScene(SceneId::ClippingTest);
    Scene oneFortyFour = makeScene(SceneId::ClippingTest);
    for (int frame = 0; frame < 60; ++frame) {
        sixtyFps.update(1.0F / 60.0F);
    }
    for (int frame = 0; frame < 144; ++frame) {
        oneFortyFour.update(1.0F / 144.0F);
    }
    DCR_CHECK_NEAR(sixtyFps.objects[2].transform.position.z, oneFortyFour.objects[2].transform.position.z, 2.0e-3);
}

DCR_TEST_CASE(scene_wraps_unusual_rotation_angles_and_bounces_within_bounds) {
    Scene scene = makeScene(SceneId::ClippingTest);
    for (int frame = 0; frame < 10000; ++frame) {
        scene.update(1.0F / 60.0F);
    }
    for (const Renderable& object : scene.objects) {
        DCR_CHECK(std::isfinite(object.transform.rotationRadians.x));
        DCR_CHECK(std::isfinite(object.transform.rotationRadians.y));
        DCR_CHECK(std::isfinite(object.transform.rotationRadians.z));
        DCR_CHECK(std::abs(object.transform.rotationRadians.x) <= 3.141593F + 1.0e-3F);
        DCR_CHECK(std::abs(object.transform.rotationRadians.y) <= 3.141593F + 1.0e-3F);
        DCR_CHECK(std::abs(object.transform.rotationRadians.z) <= 3.141593F + 1.0e-3F);
    }
    const Renderable& moving = scene.objects[2];
    DCR_CHECK(moving.transform.position.z >= moving.motionBounds.minimum.z - 1.0e-3F);
    DCR_CHECK(moving.transform.position.z <= moving.motionBounds.maximum.z + 1.0e-3F);
}

DCR_TEST_CASE(input_state_uses_release_edges_on_windows_style_input) {
    InputState input(true);
    const auto now = InputClock::time_point{};
    input.beginFrame(now);
    input.handle({Key::CycleMode, true}, now);
    DCR_CHECK(input.wasPressed(Key::CycleMode));
    DCR_CHECK(input.isHeld(Key::CycleMode));

    input.beginFrame(now + std::chrono::milliseconds(16));
    input.handle({Key::CycleMode, true}, now + std::chrono::milliseconds(16));
    DCR_CHECK(!input.wasPressed(Key::CycleMode));
    DCR_CHECK(input.isHeld(Key::CycleMode));

    input.handle({Key::CycleMode, false}, now + std::chrono::milliseconds(20));
    DCR_CHECK(!input.isHeld(Key::CycleMode));
    input.beginFrame(now + std::chrono::milliseconds(32));
    input.handle({Key::CycleMode, true}, now + std::chrono::milliseconds(32));
    DCR_CHECK(input.wasPressed(Key::CycleMode));
}

DCR_TEST_CASE(input_state_expires_posix_auto_repeat_keys) {
    InputState input(false);
    const auto now = InputClock::time_point{};
    input.beginFrame(now);
    input.handle({Key::MoveForward, true}, now);
    DCR_CHECK(input.wasPressed(Key::MoveForward));
    DCR_CHECK(input.isHeld(Key::MoveForward));

    input.beginFrame(now + std::chrono::milliseconds(100));
    DCR_CHECK(input.isHeld(Key::MoveForward));
    input.beginFrame(now + std::chrono::milliseconds(250));
    DCR_CHECK(!input.isHeld(Key::MoveForward));
    input.handle({Key::MoveForward, true}, now + std::chrono::milliseconds(250));
    DCR_CHECK(input.wasPressed(Key::MoveForward));
}

DCR_TEST_CASE(frame_composer_adapts_to_resize_and_serializes_plain_text) {
    Framebuffer scene(80, 22);
    scene.clear();
    scene.setCell(10, 5, Cell{U'X', {100, 200, 240}});

    FrameComposer composer;
    const UiLayout layout = computeLayout({80, 24}, true);
    HudState hud{};
    hud.sceneName = "Classic Cubes";
    hud.mode = RenderMode::AsciiSolid;
    hud.showStats = true;
    hud.renderStats.framebufferWidth = 80;
    hud.renderStats.framebufferHeight = 22;
    composer.compose(scene, layout, hud);

    const std::string plain = composer.plainText();
    DCR_CHECK(plain.find("DCR") != std::string::npos);
    DCR_CHECK(plain.find("Classic Cubes") != std::string::npos);
    DCR_CHECK(plain.find('\x1b') == std::string::npos);
    DCR_CHECK(plain.find('X') != std::string::npos);

    const std::string& ansi = composer.serialized(true);
    DCR_CHECK(ansi.find("\x1b[") != std::string::npos);
    DCR_CHECK(ansi.find("DCR") != std::string::npos);

    composer.resize(20, 5);
    const UiLayout tiny = computeLayout({20, 5}, true);
    composer.compose(scene, tiny, hud);
    DCR_CHECK(composer.plainText().find("Terminal too small") != std::string::npos);

    HudState helpHud = hud;
    helpHud.showHelp = true;
    composer.compose(scene, computeLayout({80, 24}, true), helpHud);
    DCR_CHECK(composer.plainText().find("CONTROLS") != std::string::npos);
}

DCR_TEST_CASE(frame_composer_does_not_overflow_narrow_layouts) {
    Framebuffer scene(40, 10);
    scene.clear();
    FrameComposer composer;
    const UiLayout layout = computeLayout({40, 12}, true);
    HudState hud{};
    hud.sceneName = "Stress Test";
    hud.showStats = true;
    hud.showHelp = true;
    hud.renderStats.framebufferWidth = 40;
    hud.renderStats.framebufferHeight = 10;
    composer.compose(scene, layout, hud);
    const std::string plain = composer.plainText();
    const auto lineCount = static_cast<std::size_t>(std::count(plain.begin(), plain.end(), '\n'));
    DCR_CHECK(lineCount == 12U);

    HudState compactHud = hud;
    compactHud.mode = RenderMode::Wireframe;
    compactHud.paused = true;
    compactHud.showHelp = false;
    composer.compose(scene, layout, compactHud);
    const std::string compact = composer.plainText();
    DCR_CHECK(compact.find("WIREFRAME") != std::string::npos);
    DCR_CHECK(compact.find("PAUSED") != std::string::npos);
    DCR_CHECK(compact.find("objects") != std::string::npos);
    DCR_CHECK(compact.find("buffer") != std::string::npos);
    DCR_CHECK(compact.find("Q quit") != std::string::npos);
}
