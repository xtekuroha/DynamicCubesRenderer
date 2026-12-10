#pragma once

#include "dcr/rendering/render_mode.hpp"
#include "dcr/scene/scenes.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dcr {

enum class ColorPolicy {
    Auto,
    Always,
    Never,
};

struct CliOptions {
    RenderMode mode{RenderMode::AsciiSolid};
    SceneId scene{SceneId::ClassicCubes};
    ColorPolicy colorPolicy{ColorPolicy::Auto};
    int targetFps{60};
    float cellAspect{2.0F};
    bool noHud{};
    bool headless{};
    bool benchmark{};
    std::optional<int> frames{};
    std::optional<int> width{};
    std::optional<int> height{};
    std::optional<std::string> outputPath{};
};

struct CliParseResult {
    std::optional<CliOptions> options{};
    std::string error{};
    bool showHelp{};
    bool showVersion{};
};

[[nodiscard]] CliParseResult parseCommandLine(std::span<const std::string_view> arguments);
[[nodiscard]] std::string_view helpText() noexcept;
[[nodiscard]] std::string versionText();

} // namespace dcr
