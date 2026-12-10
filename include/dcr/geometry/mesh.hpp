#pragma once

#include "dcr/math/vec.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace dcr {

struct Vertex {
    Vec3 position{};
    Vec3 normal{0.0F, 1.0F, 0.0F};
};

struct Triangle {
    std::array<std::uint32_t, 3> indices{};
    std::uint8_t faceIndex{};
};

struct Edge {
    std::array<Vec3, 2> positions{};
    std::uint8_t firstFace{0xFFU};
    std::uint8_t secondFace{0xFFU};
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<Triangle> triangles;
    std::vector<Edge> edges;
    std::vector<char32_t> faceCharacters;
};

} // namespace dcr
