#include "dcr/terminal/frame_composer.hpp"

#include "dcr/version.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <string>

namespace dcr {

UiLayout computeLayout(TerminalSize size, bool showHud) noexcept {
    UiLayout layout{};
    layout.columns = std::max(0, size.columns);
    layout.rows = std::max(0, size.rows);
    layout.showHud = showHud;
    layout.minimumColumns = showHud ? 40 : 16;
    layout.minimumRows = showHud ? 12 : 6;
    layout.tooSmall = layout.columns < layout.minimumColumns || layout.rows < layout.minimumRows;

    if (layout.tooSmall) {
        return layout;
    }

    if (showHud) {
        layout.renderX = 0;
        layout.renderY = 1;
        layout.renderWidth = layout.columns;
        layout.renderHeight = layout.rows - 2;
    } else {
        layout.renderX = 0;
        layout.renderY = 0;
        layout.renderWidth = layout.columns;
        layout.renderHeight = layout.rows;
    }
    return layout;
}

namespace {

constexpr Color kBorderColor{69, 88, 108};

void appendInteger(std::string& target, std::size_t value) {
    std::array<char, 24> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    if (result.ec == std::errc{}) {
        target.append(buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data()));
    }
}

void appendFixed(std::string& target, double value, int precision) {
    std::array<char, 32> buffer{};
    const int written = std::snprintf(buffer.data(), buffer.size(), "%.*f", precision, value);
    if (written > 0) {
        const auto safeWritten = std::min(static_cast<std::size_t>(written), buffer.size() - 1U);
        target.append(buffer.data(), safeWritten);
    }
}

[[nodiscard]] std::string_view shortProjectionName(ProjectionMode mode) noexcept {
    return mode == ProjectionMode::Perspective ? "PERSPECTIVE" : "ORTHOGRAPHIC";
}

} // namespace

void FrameComposer::resize(int columns, int rows) {
    const int safeColumns = std::max(0, columns);
    const int safeRows = std::max(0, rows);
    if (safeColumns == columns_ && safeRows == rows_) {
        return;
    }
    columns_ = safeColumns;
    rows_ = safeRows;
    const auto count = static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_);
    cells_.assign(count, ScreenCell{});
    output_.clear();
}

bool FrameComposer::contains(int x, int y) const noexcept {
    return x >= 0 && y >= 0 && x < columns_ && y < rows_;
}

void FrameComposer::clear() noexcept {
    std::fill(cells_.begin(), cells_.end(), ScreenCell{});
}

void FrameComposer::put(int x, int y, char32_t glyph, Color color, bool bold) noexcept {
    if (!contains(x, y)) {
        return;
    }
    cells_[static_cast<std::size_t>(y) * static_cast<std::size_t>(columns_) + static_cast<std::size_t>(x)] = {
        glyph, color, bold};
}

void FrameComposer::writeAscii(int x, int y, std::string_view text, Color color, bool bold) noexcept {
    if (y < 0 || y >= rows_) {
        return;
    }
    for (const char character : text) {
        if (x >= columns_) {
            break;
        }
        if (x >= 0) {
            put(x, y, static_cast<char32_t>(static_cast<unsigned char>(character)), color, bold);
        }
        ++x;
    }
}

namespace {

[[nodiscard]] std::string_view shortRenderModeName(RenderMode mode) noexcept {
    switch (mode) {
    case RenderMode::AsciiSolid:
        return "ASCII";
    case RenderMode::Wireframe:
        return "WIREFRAME";
    case RenderMode::FaceCharacters:
        return "FACES";
    case RenderMode::AnsiColor:
        return "ANSI";
    case RenderMode::DepthVisualization:
        return "DEPTH";
    }
    return "MODE";
}

} // namespace

void FrameComposer::drawBox(int x, int y, int width, int height, std::string_view title, Color borderColor) {
    if (width < 2 || height < 2) {
        return;
    }
    const int right = x + width - 1;
    const int bottom = y + height - 1;
    put(x, y, U'┌', borderColor);
    put(right, y, U'┐', borderColor);
    put(x, bottom, U'└', borderColor);
    put(right, bottom, U'┘', borderColor);
    for (int column = x + 1; column < right; ++column) {
        put(column, y, U'─', borderColor);
        put(column, bottom, U'─', borderColor);
    }
    for (int row = y + 1; row < bottom; ++row) {
        put(x, row, U'│', borderColor);
        put(right, row, U'│', borderColor);
    }
    if (!title.empty()) {
        lineBuffer_.clear();
        lineBuffer_.push_back(' ');
        lineBuffer_.append(title);
        lineBuffer_.push_back(' ');
        writeAscii(x + 2, y, lineBuffer_, borderColor);
    }
}

void FrameComposer::drawHeader(const HudState& hud) {
    lineBuffer_.clear();
    if (columns_ < 112) {
        if (columns_ >= 64) {
            lineBuffer_.append(hud.sceneName);
            lineBuffer_.append("  |  ");
        }
        lineBuffer_.append(shortRenderModeName(hud.mode));
        lineBuffer_.append("  |  ");
        if (hud.headless) {
            lineBuffer_.append("HEADLESS");
        } else {
            appendFixed(lineBuffer_, hud.fps, 1);
            lineBuffer_.append(" FPS");
        }
        lineBuffer_.append("  |  ");
        lineBuffer_.append(hud.paused ? "PAUSED" : "RUNNING");
    } else {
        lineBuffer_.append("DynamicCubesRenderer  |  ");
        lineBuffer_.append(hud.sceneName);
        lineBuffer_.append("  |  ");
        lineBuffer_.append(renderModeName(hud.mode));
        if (columns_ >= 112) {
            lineBuffer_.append("  |  ");
            lineBuffer_.append(shortProjectionName(hud.projection));
        }
        if (hud.headless) {
            lineBuffer_.append("  |  HEADLESS");
        } else {
            lineBuffer_.append("  |  ");
            appendFixed(lineBuffer_, hud.fps, 1);
            lineBuffer_.append(" FPS");
        }
        lineBuffer_.append("  |  ");
        lineBuffer_.append(hud.paused ? "PAUSED" : "RUNNING");
    }

    writeAscii(0, 0, " DCR ", kAccent, true);
    writeAscii(5, 0, lineBuffer_, hud.paused ? kWarning : kMuted);
}

void FrameComposer::drawStatus(const HudState& hud) {
    std::string_view controls = " M mode  C scene  H help  Q quit ";
    if (columns_ >= 112) {
        controls = " SPACE pause  M mode  C scene  P projection  +/- speed  WASD/ARROWS camera  R reset  H help  F "
                   "stats  Q quit ";
    } else if (columns_ >= 74) {
        controls = " SPACE pause  M mode  C scene  P proj  +/- speed  H help  F stats  Q quit ";
    }
    writeAscii(0, rows_ - 1, controls, kMuted);
    lineBuffer_.clear();
    appendFixed(lineBuffer_, hud.frameMilliseconds, 2);
    lineBuffer_.append(" ms/frame");
    const int rightX = columns_ - static_cast<int>(lineBuffer_.size()) - 1;
    if (!hud.headless && rightX > static_cast<int>(controls.size()) + 2) {
        writeAscii(rightX, rows_ - 1, lineBuffer_, kAccent);
    }
}

void FrameComposer::drawStatsPanel(const UiLayout& layout, const HudState& hud) {
    constexpr int panelWidth = 35;
    constexpr int panelHeight = 9;
    if (layout.renderWidth < panelWidth + 4 || layout.renderHeight < panelHeight + 1) {
        return;
    }
    const int x = layout.renderX + layout.renderWidth - panelWidth - 1;
    const int y = layout.renderY + 1;
    drawBox(x, y, panelWidth, panelHeight, "STATS [F]", kBorderColor);

    std::array<std::string, 7>& lines = statsLines_;
    for (std::string& line : lines) {
        line.clear();
    }
    if (hud.headless) {
        lines[0] = "HEADLESS CAPTURE";
        lines[1] = "timings supplied by benchmark";
        lines[2] = "objects ";
        appendInteger(lines[2], hud.renderStats.objectCount);
        lines[2].append("  triangles ");
        appendInteger(lines[2], hud.renderStats.triangleCount);
        lines[3] = "buffer ";
        appendInteger(lines[3], static_cast<std::size_t>(hud.renderStats.framebufferWidth));
        lines[3].push_back('x');
        appendInteger(lines[3], static_cast<std::size_t>(hud.renderStats.framebufferHeight));
        lines[3].append("  cap ");
        if (hud.targetFps == 0) {
            lines[3].append("uncapped");
        } else {
            appendInteger(lines[3], static_cast<std::size_t>(hud.targetFps));
            lines[3].append(" fps");
        }
        lines[4] = "shaded ";
        appendInteger(lines[4], hud.renderStats.fragmentsShaded);
        lines[4].append("  depth ");
        appendInteger(lines[4], hud.renderStats.fragmentsTested);
        lines[4].append(" tests");
        lines[5] = "culled backfaces ";
        appendInteger(lines[5], hud.renderStats.culledBackfaces);
        lines[6] = "cell aspect ";
        appendFixed(lines[6], static_cast<double>(hud.cellAspect), 2);
        lines[6].append(":1");
    } else {
        lines[0] = "FPS ";
        appendFixed(lines[0], hud.fps, 1);
        lines[0].append("   frame ");
        appendFixed(lines[0], hud.frameMilliseconds, 2);
        lines[0].append(" ms");

        lines[1] = "render ";
        appendFixed(lines[1], hud.renderMilliseconds, 2);
        lines[1].append(" ms  present ");
        appendFixed(lines[1], hud.presentationMilliseconds, 2);
        lines[1].append(" ms");

        lines[2] = "serialize ";
        appendFixed(lines[2], hud.serializationMilliseconds, 2);
        lines[2].append(" ms  cell ");
        appendFixed(lines[2], static_cast<double>(hud.cellAspect), 2);
        lines[2].append(":1");

        lines[3] = "objects ";
        appendInteger(lines[3], hud.renderStats.objectCount);
        lines[3].append("  triangles ");
        appendInteger(lines[3], hud.renderStats.triangleCount);

        lines[4] = "buffer ";
        appendInteger(lines[4], static_cast<std::size_t>(hud.renderStats.framebufferWidth));
        lines[4].push_back('x');
        appendInteger(lines[4], static_cast<std::size_t>(hud.renderStats.framebufferHeight));
        lines[4].append("  cap ");
        if (hud.targetFps == 0) {
            lines[4].append("uncapped");
        } else {
            appendInteger(lines[4], static_cast<std::size_t>(hud.targetFps));
            lines[4].append(" fps");
        }

        lines[5] = "shaded ";
        appendInteger(lines[5], hud.renderStats.fragmentsShaded);
        lines[5].append("  depth ");
        appendInteger(lines[5], hud.renderStats.fragmentsTested);
        lines[5].append(" tests");

        lines[6] = "speed ";
        appendFixed(lines[6], static_cast<double>(hud.speedMultiplier), 2);
        lines[6].append("x  culled ");
        appendInteger(lines[6], hud.renderStats.culledBackfaces);
    }

    for (int row = 0; row < static_cast<int>(lines.size()); ++row) {
        if (row + 1 < panelHeight - 1) {
            writeAscii(x + 2, y + 1 + row, lines[static_cast<std::size_t>(row)], kWhite);
        }
    }
}

void FrameComposer::drawHelpPanel(const UiLayout& layout) {
    const int panelWidth = std::min(62, layout.renderWidth - 2);
    const int panelHeight = std::min(10, layout.renderHeight - 2);
    if (panelWidth < 30 || panelHeight < 7) {
        return;
    }
    const int x = layout.renderX + (layout.renderWidth - panelWidth) / 2;
    const int y = layout.renderY + (layout.renderHeight - panelHeight) / 2;
    drawBox(x, y, panelWidth, panelHeight, "CONTROLS [H] close", kAccent);

    constexpr std::array<std::string_view, 6> helpLines{{
        "SPACE  pause / resume          M  cycle render mode",
        "C      next scene               P  perspective / ortho",
        "WASD   move camera              ARROWS  look around",
        "R      reset camera             +/-  rotation speed",
        "F      toggle statistics        Q / ESC  quit",
        "H      close help                FPS cap: --fps N",
    }};
    const std::size_t maximumTextWidth = static_cast<std::size_t>(panelWidth - 4);
    for (std::size_t row = 0U; row < helpLines.size(); ++row) {
        const std::string_view line = helpLines[row].substr(0U, maximumTextWidth);
        writeAscii(x + 2, y + 1 + static_cast<int>(row), line, kWhite);
    }
}

void FrameComposer::drawTooSmall(const UiLayout& layout) {
    clear();
    lineBuffer_.clear();
    lineBuffer_.append("Terminal too small for DynamicCubesRenderer");
    const int titleX = std::max(0, (layout.columns - static_cast<int>(lineBuffer_.size())) / 2);
    const int centerY = layout.rows / 2;
    writeAscii(titleX, centerY - 1, lineBuffer_, kWarning);

    lineBuffer_.clear();
    lineBuffer_.append("Minimum ");
    appendInteger(lineBuffer_, static_cast<std::size_t>(layout.minimumColumns));
    lineBuffer_.append(" x ");
    appendInteger(lineBuffer_, static_cast<std::size_t>(layout.minimumRows));
    lineBuffer_.append("; current ");
    appendInteger(lineBuffer_, static_cast<std::size_t>(layout.columns));
    lineBuffer_.push_back(' ');
    lineBuffer_.push_back('x');
    lineBuffer_.push_back(' ');
    appendInteger(lineBuffer_, static_cast<std::size_t>(layout.rows));
    const int detailX = std::max(0, (layout.columns - static_cast<int>(lineBuffer_.size())) / 2);
    writeAscii(detailX, centerY, lineBuffer_, kMuted);
}

void FrameComposer::compose(const Framebuffer& scene, const UiLayout& layout, const HudState& hud) {
    resize(layout.columns, layout.rows);
    if (columns_ <= 0 || rows_ <= 0) {
        return;
    }
    if (layout.tooSmall) {
        drawTooSmall(layout);
        return;
    }

    clear();
    const int copyWidth = std::min(layout.renderWidth, scene.width());
    const int copyHeight = std::min(layout.renderHeight, scene.height());
    for (int y = 0; y < copyHeight; ++y) {
        for (int x = 0; x < copyWidth; ++x) {
            const Cell* cell = scene.cellAt(x, y);
            if (cell != nullptr) {
                put(layout.renderX + x, layout.renderY + y, cell->glyph, cell->color);
            }
        }
    }

    if (layout.showHud) {
        drawHeader(hud);
        drawStatus(hud);
        if (hud.showStats) {
            drawStatsPanel(layout, hud);
        }
        if (hud.showHelp) {
            drawHelpPanel(layout);
        }
    }
}

void FrameComposer::appendUtf8(char32_t glyph) const {
    if (glyph <= 0x7FU) {
        output_.push_back(static_cast<char>(glyph));
    } else if (glyph <= 0x7FFU) {
        output_.push_back(static_cast<char>(0xC0U | (glyph >> 6U)));
        output_.push_back(static_cast<char>(0x80U | (glyph & 0x3FU)));
    } else if (glyph <= 0xFFFFU) {
        output_.push_back(static_cast<char>(0xE0U | (glyph >> 12U)));
        output_.push_back(static_cast<char>(0x80U | ((glyph >> 6U) & 0x3FU)));
        output_.push_back(static_cast<char>(0x80U | (glyph & 0x3FU)));
    } else {
        output_.push_back(static_cast<char>(0xF0U | (glyph >> 18U)));
        output_.push_back(static_cast<char>(0x80U | ((glyph >> 12U) & 0x3FU)));
        output_.push_back(static_cast<char>(0x80U | ((glyph >> 6U) & 0x3FU)));
        output_.push_back(static_cast<char>(0x80U | (glyph & 0x3FU)));
    }
}

const std::string& FrameComposer::plainText() const {
    output_.clear();
    output_.reserve(static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_) * 3U);
    for (int row = 0; row < rows_; ++row) {
        for (int column = 0; column < columns_; ++column) {
            appendUtf8(cells_[static_cast<std::size_t>(row) * static_cast<std::size_t>(columns_) +
                              static_cast<std::size_t>(column)]
                           .glyph);
        }
        output_.push_back('\n');
    }
    return output_;
}
const std::string& FrameComposer::serialized(bool colorEnabled) const {
    output_.clear();
    const auto approximateCharacters = static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_);
    output_.reserve(approximateCharacters * 4U + static_cast<std::size_t>(rows_) * 24U);

    for (int row = 0; row < rows_; ++row) {
        output_.append("\x1b[");
        appendInteger(output_, static_cast<std::size_t>(row) + 1U);
        output_.append(";1H");
        bool haveColor = false;
        bool previousBold = false;
        Color previousColor{};
        for (int column = 0; column < columns_; ++column) {
            const ScreenCell& cell = cells_[static_cast<std::size_t>(row) * static_cast<std::size_t>(columns_) +
                                            static_cast<std::size_t>(column)];
            if (colorEnabled && cell.glyph != U' ' &&
                (!haveColor || cell.color != previousColor || cell.bold != previousBold)) {
                output_.append(cell.bold ? "\x1b[1;38;2;" : "\x1b[22;38;2;");
                appendInteger(output_, cell.color.r);
                output_.push_back(';');
                appendInteger(output_, cell.color.g);
                output_.push_back(';');
                appendInteger(output_, cell.color.b);
                output_.push_back('m');
                previousColor = cell.color;
                previousBold = cell.bold;
                haveColor = true;
            }
            appendUtf8(cell.glyph);
        }
        if (colorEnabled && haveColor) {
            output_.append("\x1b[0m");
        }
        output_.append("\x1b[K");
    }
    return output_;
}

} // namespace dcr
