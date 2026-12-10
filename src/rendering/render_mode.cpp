#include "dcr/rendering/render_mode.hpp"

namespace dcr {

std::string_view renderModeName(RenderMode mode) noexcept {
    switch (mode) {
    case RenderMode::AsciiSolid:
        return "ASCII SOLID";
    case RenderMode::Wireframe:
        return "WIREFRAME";
    case RenderMode::FaceCharacters:
        return "FACE CHARACTERS";
    case RenderMode::AnsiColor:
        return "ANSI COLOR";
    case RenderMode::DepthVisualization:
        return "DEPTH";
    }
    return "UNKNOWN";
}

std::optional<RenderMode> parseRenderMode(std::string_view value) noexcept {
    if (value == "ascii") {
        return RenderMode::AsciiSolid;
    }
    if (value == "wireframe") {
        return RenderMode::Wireframe;
    }
    if (value == "faces") {
        return RenderMode::FaceCharacters;
    }
    if (value == "ansi") {
        return RenderMode::AnsiColor;
    }
    if (value == "depth") {
        return RenderMode::DepthVisualization;
    }
    return std::nullopt;
}

} // namespace dcr
