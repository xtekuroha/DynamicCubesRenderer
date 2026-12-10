#include "dcr/app/cli.hpp"

#include "dcr/version.hpp"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>

namespace dcr {
namespace {

[[nodiscard]] bool parseInteger(std::string_view value, int& result) noexcept {
    if (value.empty()) {
        return false;
    }
    int parsed = 0;
    const auto conversion = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (conversion.ec != std::errc{} || conversion.ptr != value.data() + value.size()) {
        return false;
    }
    result = parsed;
    return true;
}

[[nodiscard]] bool parseFloat(std::string_view value, float& result) {
    if (value.empty()) {
        return false;
    }
    const std::string text(value);
    char* end = nullptr;
    errno = 0;
    const float parsed = std::strtof(text.c_str(), &end);
    if (errno == ERANGE || end == text.c_str() || end != text.c_str() + text.size() || !std::isfinite(parsed)) {
        return false;
    }
    result = parsed;
    return true;
}

[[nodiscard]] std::string missingValueMessage(std::string_view option) {
    std::string message{"missing value for "};
    message.append(option);
    return message;
}

} // namespace

CliParseResult parseCommandLine(std::span<const std::string_view> arguments) {
    CliParseResult result{};
    CliOptions options{};

    for (std::size_t index = 0U; index < arguments.size(); ++index) {
        const std::string_view argument = arguments[index];
        if (argument == "--help" || argument == "-h") {
            result.showHelp = true;
            return result;
        }
        if (argument == "--version" || argument == "-v") {
            result.showVersion = true;
            return result;
        }
        if (argument == "--no-color") {
            options.colorPolicy = ColorPolicy::Never;
            continue;
        }
        if (argument == "--color") {
            options.colorPolicy = ColorPolicy::Always;
            continue;
        }
        if (argument == "--no-hud") {
            options.noHud = true;
            continue;
        }
        if (argument == "--headless") {
            options.headless = true;
            continue;
        }
        if (argument == "--benchmark") {
            options.benchmark = true;
            options.headless = true;
            continue;
        }

        const auto requireValue = [&](std::string_view option) -> std::optional<std::string_view> {
            if (index + 1U >= arguments.size()) {
                result.error = missingValueMessage(option);
                return std::nullopt;
            }
            ++index;
            return arguments[index];
        };

        if (argument == "--fps") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            if (!parseInteger(*value, options.targetFps) || options.targetFps < 0 || options.targetFps > 1000) {
                result.error = "--fps expects an integer in the range 0..1000 (0 means uncapped)";
                return result;
            }
            continue;
        }
        if (argument == "--mode") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            const auto mode = parseRenderMode(*value);
            if (!mode.has_value()) {
                result.error = "unknown render mode; expected one of: ascii, wireframe, faces, ansi, depth";
                return result;
            }
            options.mode = *mode;
            continue;
        }
        if (argument == "--scene") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            const auto scene = parseSceneId(*value);
            if (!scene.has_value()) {
                result.error = "unknown scene; expected one of: classic, grid, depth, lighting, clipping, stress";
                return result;
            }
            options.scene = *scene;
            continue;
        }
        if (argument == "--cell-aspect") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            float aspect = 0.0F;
            if (!parseFloat(*value, aspect) || aspect < 0.5F || aspect > 4.0F) {
                result.error = "--cell-aspect expects a number in the range 0.5..4.0";
                return result;
            }
            options.cellAspect = aspect;
            continue;
        }
        if (argument == "--frames") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            int frames = 0;
            if (!parseInteger(*value, frames) || frames < 1 || frames > 100000) {
                result.error = "--frames expects an integer in the range 1..100000";
                return result;
            }
            options.frames = frames;
            continue;
        }
        if (argument == "--width") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            int width = 0;
            if (!parseInteger(*value, width) || width < 16 || width > 4096) {
                result.error = "--width expects an integer in the range 16..4096";
                return result;
            }
            options.width = width;
            continue;
        }
        if (argument == "--height") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            int height = 0;
            if (!parseInteger(*value, height) || height < 6 || height > 4096) {
                result.error = "--height expects an integer in the range 6..4096";
                return result;
            }
            options.height = height;
            continue;
        }
        if (argument == "--output" || argument == "-o") {
            const auto value = requireValue(argument);
            if (!value.has_value()) {
                return result;
            }
            if (value->empty()) {
                result.error = "--output expects a non-empty path";
                return result;
            }
            options.outputPath = std::string(*value);
            continue;
        }

        result.error = "unknown argument: ";
        result.error.append(argument);
        return result;
    }

    if (!options.headless && options.frames.has_value()) {
        result.error = "--frames is only valid with --headless or --benchmark";
        return result;
    }
    if (!options.headless && options.width.has_value()) {
        result.error = "--width is only valid with --headless or --benchmark";
        return result;
    }
    if (!options.headless && options.height.has_value()) {
        result.error = "--height is only valid with --headless or --benchmark";
        return result;
    }
    if (!options.headless && options.outputPath.has_value()) {
        result.error = "--output is only valid with --headless";
        return result;
    }
    if (options.benchmark && options.outputPath.has_value()) {
        result.error = "--output is not supported with --benchmark";
        return result;
    }

    result.options = options;
    return result;
}

std::string_view helpText() noexcept {
    return R"(DynamicCubesRenderer - CPU software renderer for the terminal

Usage:
  dynamic-cubes-renderer [options]
  dynamic-cubes-renderer --headless [options]
  dynamic-cubes-renderer --benchmark [options]

Options:
  -h, --help              Show this help and exit
  -v, --version           Show version and exit
      --fps <0..1000>     Frame cap; 0 runs uncapped (default: 60)
      --mode <name>       ascii, wireframe, faces, ansi, depth (default: ascii)
      --scene <name>      classic, grid, depth, lighting, clipping, stress
      --no-color          Disable all ANSI colors (auto fallback for ansi mode)
      --color             Force ANSI colors when the terminal can render them
      --no-hud            Render only the scene, without header/status panels
      --cell-aspect <n>   Terminal cell height/width ratio (default: 2.0)
      --headless          Render a deterministic frame without a terminal
      --frames <n>        Simulation frames before the final frame (default: 1)
      --width <n>         Headless screen width in cells (default: 120)
      --height <n>        Headless screen height in cells (default: 40)
  -o, --output <path>     Write the headless frame to a file
      --benchmark         Run the reproducible benchmark and exit

Interactive controls:
  Space pause/resume   M render mode       C scene
  P projection         +/- rotation speed  R reset camera
  WASD move camera     Arrow keys look    H help
  F statistics         Q / Esc quit

Examples:
  dynamic-cubes-renderer --scene classic --fps 60
  dynamic-cubes-renderer --mode ansi --scene lighting
  dynamic-cubes-renderer --headless --mode depth --frames 90 --width 140 --height 40 --color -o frame.ansi
  dynamic-cubes-renderer --benchmark --scene stress --frames 300 --width 160 --height 44
)";
}

std::string versionText() {
    std::string text{kProjectName};
    text.append(" ");
    text.append(kVersion);
    return text;
}

} // namespace dcr
