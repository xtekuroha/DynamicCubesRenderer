#include "dcr/geometry/primitives.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace dcr {
namespace {

void addQuad(Mesh& mesh, const Vec3& normal, const Vec3& p00, const Vec3& p10, const Vec3& p11, const Vec3& p01,
             char32_t faceCharacter) {
    const auto firstVertex = static_cast<std::uint32_t>(mesh.vertices.size());
    const std::array<Vec3, 4> corners{p00, p10, p11, p01};
    for (const Vec3& corner : corners) {
        mesh.vertices.push_back(Vertex{corner, normal});
    }

    const auto faceIndex = static_cast<std::uint8_t>(mesh.faceCharacters.size());
    mesh.faceCharacters.push_back(faceCharacter);
    mesh.triangles.push_back(Triangle{{firstVertex, firstVertex + 1U, firstVertex + 2U}, faceIndex});
    mesh.triangles.push_back(Triangle{{firstVertex, firstVertex + 2U, firstVertex + 3U}, faceIndex});

    mesh.edges.push_back(Edge{{p00, p10}, faceIndex});
    mesh.edges.push_back(Edge{{p10, p11}, faceIndex});
    mesh.edges.push_back(Edge{{p11, p01}, faceIndex});
    mesh.edges.push_back(Edge{{p01, p00}, faceIndex});
}

void addTriangle(Mesh& mesh, const Vec3& a, const Vec3& b, const Vec3& c, char32_t faceCharacter) {
    const Vec3 normal = normalizeOr(cross(b - a, c - a), {0.0F, 1.0F, 0.0F});
    const auto firstVertex = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vertex{a, normal});
    mesh.vertices.push_back(Vertex{b, normal});
    mesh.vertices.push_back(Vertex{c, normal});

    const auto faceIndex = static_cast<std::uint8_t>(mesh.faceCharacters.size());
    mesh.faceCharacters.push_back(faceCharacter);
    mesh.triangles.push_back(Triangle{{firstVertex, firstVertex + 1U, firstVertex + 2U}, faceIndex});
    mesh.edges.push_back(Edge{{a, b}, faceIndex});
    mesh.edges.push_back(Edge{{b, c}, faceIndex});
    mesh.edges.push_back(Edge{{c, a}, faceIndex});
}

void addAdjacentFace(Edge& edge, std::uint8_t faceIndex) noexcept {
    if (faceIndex == 0xFFU) {
        return;
    }
    if (edge.firstFace == 0xFFU) {
        edge.firstFace = faceIndex;
    } else if (edge.firstFace != faceIndex && edge.secondFace == 0xFFU) {
        edge.secondFace = faceIndex;
    }
}

void removeDuplicateEdges(std::vector<Edge>& edges) {
    std::vector<Edge> uniqueEdges;
    uniqueEdges.reserve(edges.size());
    for (const Edge& candidate : edges) {
        auto existing = std::find_if(uniqueEdges.begin(), uniqueEdges.end(), [&](const Edge& current) {
            const bool same = lengthSquared(current.positions[0] - candidate.positions[0]) <= kEpsilon * kEpsilon &&
                              lengthSquared(current.positions[1] - candidate.positions[1]) <= kEpsilon * kEpsilon;
            const bool reversed = lengthSquared(current.positions[0] - candidate.positions[1]) <= kEpsilon * kEpsilon &&
                                  lengthSquared(current.positions[1] - candidate.positions[0]) <= kEpsilon * kEpsilon;
            return same || reversed;
        });
        if (existing == uniqueEdges.end()) {
            uniqueEdges.push_back(candidate);
        } else {
            addAdjacentFace(*existing, candidate.firstFace);
            addAdjacentFace(*existing, candidate.secondFace);
        }
    }
    edges = std::move(uniqueEdges);
}

} // namespace

std::shared_ptr<const Mesh> makeCubeMesh() {
    auto mesh = std::make_shared<Mesh>();

    constexpr float h = 1.0F;
    addQuad(*mesh, {1.0F, 0.0F, 0.0F}, {h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, U'@');
    addQuad(*mesh, {-1.0F, 0.0F, 0.0F}, {-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, U'$');
    addQuad(*mesh, {0.0F, 1.0F, 0.0F}, {-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, U'~');
    addQuad(*mesh, {0.0F, -1.0F, 0.0F}, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, U'#');
    addQuad(*mesh, {0.0F, 0.0F, 1.0F}, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, U';');
    addQuad(*mesh, {0.0F, 0.0F, -1.0F}, {h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, U'+');

    removeDuplicateEdges(mesh->edges);
    return mesh;
}

std::shared_ptr<const Mesh> makeOctahedronMesh() {
    auto mesh = std::make_shared<Mesh>();

    const Vec3 top{0.0F, 1.2F, 0.0F};
    const Vec3 bottom{0.0F, -1.2F, 0.0F};
    const Vec3 front{0.0F, 0.0F, 1.2F};
    const Vec3 back{0.0F, 0.0F, -1.2F};
    const Vec3 right{1.2F, 0.0F, 0.0F};
    const Vec3 left{-1.2F, 0.0F, 0.0F};

    constexpr std::array<char32_t, 8> faceCharacters{U'@', U'$', U'~', U'#', U';', U'+', U'*', U'%'};
    addTriangle(*mesh, top, front, right, faceCharacters[0]);
    addTriangle(*mesh, top, right, back, faceCharacters[1]);
    addTriangle(*mesh, top, back, left, faceCharacters[2]);
    addTriangle(*mesh, top, left, front, faceCharacters[3]);
    addTriangle(*mesh, bottom, right, front, faceCharacters[4]);
    addTriangle(*mesh, bottom, back, right, faceCharacters[5]);
    addTriangle(*mesh, bottom, left, back, faceCharacters[6]);
    addTriangle(*mesh, bottom, front, left, faceCharacters[7]);
    removeDuplicateEdges(mesh->edges);
    return mesh;
}

} // namespace dcr
