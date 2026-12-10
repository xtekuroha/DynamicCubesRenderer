#pragma once

#include "dcr/rendering/color.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace dcr {

struct Cell {
    char32_t glyph{U' '};
    Color color{kSceneDefault};
};

class Framebuffer {
public:
    static constexpr std::size_t kMaximumCells = 16U * 1024U * 1024U;

    Framebuffer() = default;
    Framebuffer(int width, int height);

    [[nodiscard]] bool resize(int width, int height);
    void clear() noexcept;

    [[nodiscard]] int width() const noexcept {
        return width_;
    }
    [[nodiscard]] int height() const noexcept {
        return height_;
    }
    [[nodiscard]] bool empty() const noexcept {
        return width_ <= 0 || height_ <= 0;
    }
    [[nodiscard]] std::size_t cellCount() const noexcept {
        return pixels_.size();
    }

    [[nodiscard]] bool contains(int x, int y) const noexcept {
        return x >= 0 && y >= 0 && x < width_ && y < height_;
    }

    [[nodiscard]] Cell* cellAt(int x, int y) noexcept;
    [[nodiscard]] const Cell* cellAt(int x, int y) const noexcept;
    [[nodiscard]] float* depthAt(int x, int y) noexcept;
    [[nodiscard]] const float* depthAt(int x, int y) const noexcept;

    [[nodiscard]] std::span<Cell> pixels() noexcept {
        return pixels_;
    }
    [[nodiscard]] std::span<const Cell> pixels() const noexcept {
        return pixels_;
    }
    [[nodiscard]] std::span<float> depthBuffer() noexcept {
        return depth_;
    }
    [[nodiscard]] std::span<const float> depthBuffer() const noexcept {
        return depth_;
    }

    void setCell(int x, int y, Cell cell) noexcept;
    [[nodiscard]] float depth(int x, int y) const noexcept;

private:
    int width_{};
    int height_{};
    std::vector<Cell> pixels_;
    std::vector<float> depth_;
};

} // namespace dcr
