#pragma once

#include <optional>
#include <string_view>

namespace dcr {

enum class RenderMode {
    AsciiSolid,
    Wireframe,
    FaceCharacters,
    AnsiColor,
    DepthVisualization,
};

[[nodiscard]] std::string_view renderModeName(RenderMode mode) noexcept;
[[nodiscard]] std::optional<RenderMode> parseRenderMode(std::string_view value) noexcept;

} // namespace dcr
