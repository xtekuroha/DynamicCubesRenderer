#include "dcr/rendering/framebuffer.hpp"

#include <algorithm>
#include <limits>
#include <new>
#include <utility>

namespace dcr {
namespace {

[[nodiscard]] bool checkedArea(int width, int height, std::size_t& area) noexcept {
    if (width <= 0 || height <= 0) {
        area = 0U;
        return true;
    }
    const auto unsignedWidth = static_cast<std::size_t>(width);
    const auto unsignedHeight = static_cast<std::size_t>(height);
    if (unsignedWidth > Framebuffer::kMaximumCells / unsignedHeight) {
        return false;
    }
    area = unsignedWidth * unsignedHeight;
    return area <= Framebuffer::kMaximumCells;
}

} // namespace

Framebuffer::Framebuffer(int width, int height) {
    static_cast<void>(resize(width, height));
}

bool Framebuffer::resize(int width, int height) {
    if (width <= 0 || height <= 0) {
        width_ = 0;
        height_ = 0;
        pixels_.clear();
        depth_.clear();
        return true;
    }

    std::size_t area = 0U;
    if (!checkedArea(width, height, area)) {
        return false;
    }

    try {
        std::vector<Cell> nextPixels(area);
        std::vector<float> nextDepth(area, std::numeric_limits<float>::infinity());
        pixels_ = std::move(nextPixels);
        depth_ = std::move(nextDepth);
    } catch (const std::bad_alloc&) {
        return false;
    }
    width_ = width;
    height_ = height;
    return true;
}

void Framebuffer::clear() noexcept {
    std::fill(pixels_.begin(), pixels_.end(), Cell{});
    std::fill(depth_.begin(), depth_.end(), std::numeric_limits<float>::infinity());
}

Cell* Framebuffer::cellAt(int x, int y) noexcept {
    return contains(x, y)
               ? &pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)]
               : nullptr;
}

const Cell* Framebuffer::cellAt(int x, int y) const noexcept {
    return contains(x, y)
               ? &pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)]
               : nullptr;
}

float* Framebuffer::depthAt(int x, int y) noexcept {
    return contains(x, y)
               ? &depth_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)]
               : nullptr;
}

const float* Framebuffer::depthAt(int x, int y) const noexcept {
    return contains(x, y)
               ? &depth_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)]
               : nullptr;
}

void Framebuffer::setCell(int x, int y, Cell cell) noexcept {
    if (Cell* target = cellAt(x, y); target != nullptr) {
        *target = cell;
    }
}

float Framebuffer::depth(int x, int y) const noexcept {
    const float* value = depthAt(x, y);
    return value != nullptr ? *value : std::numeric_limits<float>::infinity();
}

} // namespace dcr
