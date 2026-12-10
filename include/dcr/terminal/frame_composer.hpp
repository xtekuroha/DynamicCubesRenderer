#pragma once

#include "dcr/rendering/color.hpp"
#include "dcr/rendering/framebuffer.hpp"
#include "dcr/rendering/render_mode.hpp"
#include "dcr/rendering/render_stats.hpp"
#include "dcr/scene/camera.hpp"
#include "dcr/terminal/terminal.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace dcr {

struct UiLayout {
    int columns{};
    int rows{};
    int renderX{};
    int renderY{};
    int renderWidth{};
    int renderHeight{};
    bool tooSmall{};
    bool showHud{};
    int minimumColumns{};
    int minimumRows{};
};

[[nodiscard]] UiLayout computeLayout(TerminalSize size, bool showHud) noexcept;

struct HudState {
    std::string_view sceneName;
    RenderMode mode{RenderMode::AsciiSolid};
    ProjectionMode projection{ProjectionMode::Perspective};
    bool paused{};
    bool showStats{true};
    bool showHelp{};
    bool headless{};
    int targetFps{60};
    float speedMultiplier{1.0F};
    float cellAspect{2.0F};
    double fps{};
    double frameMilliseconds{};
    double renderMilliseconds{};
    double serializationMilliseconds{};
    double presentationMilliseconds{};
    RenderStats renderStats{};
};

class FrameComposer {
public:
    void resize(int columns, int rows);
    void compose(const Framebuffer& scene, const UiLayout& layout, const HudState& hud);
    [[nodiscard]] const std::string& serialized(bool colorEnabled) const;
    [[nodiscard]] const std::string& plainText() const;

private:
    struct ScreenCell {
        char32_t glyph{U' '};
        Color color{kSceneDefault};
        bool bold{};
    };

    [[nodiscard]] bool contains(int x, int y) const noexcept;
    void clear() noexcept;
    void put(int x, int y, char32_t glyph, Color color = kSceneDefault, bool bold = false) noexcept;
    void writeAscii(int x, int y, std::string_view text, Color color = kSceneDefault, bool bold = false) noexcept;
    void drawBox(int x, int y, int width, int height, std::string_view title, Color borderColor);
    void drawHeader(const HudState& hud);
    void drawStatus(const HudState& hud);
    void drawStatsPanel(const UiLayout& layout, const HudState& hud);
    void drawHelpPanel(const UiLayout& layout);
    void drawTooSmall(const UiLayout& layout);
    void appendUtf8(char32_t glyph) const;

    int columns_{};
    int rows_{};
    std::vector<ScreenCell> cells_;
    mutable std::string output_;
    std::string lineBuffer_;
    std::array<std::string, 7> statsLines_;
};

} // namespace dcr
