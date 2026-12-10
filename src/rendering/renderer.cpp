#include "dcr/rendering/renderer.hpp"

#include "dcr/rendering/clipping.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <optional>

namespace dcr {
namespace {

using Clock = std::chrono::steady_clock;

[[nodiscard]] double elapsedMilliseconds(Clock::time_point start, Clock::time_point end) noexcept {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

[[nodiscard]] std::optional<RasterVertex> makeRasterVertex(const ClipVertex& vertex, int width, int height) noexcept {
    const float inverseW = 1.0F / vertex.clipPosition.w;
    if (!std::isfinite(inverseW) || vertex.clipPosition.w <= kEpsilon) {
        return std::nullopt;
    }
    const float normalizedX = vertex.clipPosition.x * inverseW;
    const float normalizedY = vertex.clipPosition.y * inverseW;
    const float normalizedZ = vertex.clipPosition.z * inverseW;
    if (!std::isfinite(normalizedX) || !std::isfinite(normalizedY) || !std::isfinite(normalizedZ)) {
        return std::nullopt;
    }
    return RasterVertex{
        {(normalizedX * 0.5F + 0.5F) * static_cast<float>(width),
         (0.5F - normalizedY * 0.5F) * static_cast<float>(height)},
        normalizedZ,
        inverseW,
        vertex.normal,
    };
}

} // namespace

bool Renderer::resize(int width, int height) {
    return framebuffer_.resize(width, height);
}

RenderStats Renderer::render(const Scene& scene, const RenderSettings& settings) {
    RenderStats stats{};
    stats.framebufferWidth = framebuffer_.width();
    stats.framebufferHeight = framebuffer_.height();
    stats.objectCount = static_cast<std::size_t>(
        std::count_if(scene.objects.begin(), scene.objects.end(),
                      [](const Renderable& object) { return object.visible && object.mesh != nullptr; }));

    if (framebuffer_.empty()) {
        return stats;
    }

    const auto renderStart = Clock::now();
    framebuffer_.clear();

    const float safeCellAspect =
        std::isfinite(settings.cellAspect) && settings.cellAspect > 0.01F ? settings.cellAspect : 2.0F;
    const float aspect =
        static_cast<float>(framebuffer_.width()) / (static_cast<float>(framebuffer_.height()) * safeCellAspect);
    const Mat4 view = scene.currentCamera().viewMatrix();
    const Mat4 projection = scene.currentCamera().projectionMatrix(aspect);
    const Mat4 viewProjection = projection * view;
    const RenderMode effectiveMode =
        settings.mode == RenderMode::AnsiColor && !settings.colorEnabled ? RenderMode::AsciiSolid : settings.mode;

    triangles_.clear();
    lineStarts_.clear();
    lineEnds_.clear();
    triangles_.reserve(scene.triangleCount() * 3U);

    const auto geometryStart = Clock::now();

    for (const Renderable& object : scene.objects) {
        if (!object.visible || !object.mesh) {
            continue;
        }
        const TransformMatrices matrices = object.transform.matrices();
        const Mesh& mesh = *object.mesh;
        worldPositions_.resize(mesh.vertices.size());
        worldNormals_.resize(mesh.vertices.size());
        visibleFaces_.assign(mesh.faceCharacters.size(), 0U);
        for (std::size_t index = 0U; index < mesh.vertices.size(); ++index) {
            worldPositions_[index] = matrices.model.transformPoint(mesh.vertices[index].position);
            worldNormals_[index] = normalizeOr(matrices.normal * mesh.vertices[index].normal, {0.0F, 1.0F, 0.0F});
        }

        for (const Triangle& triangle : mesh.triangles) {
            if (triangle.indices[0] >= mesh.vertices.size() || triangle.indices[1] >= mesh.vertices.size() ||
                triangle.indices[2] >= mesh.vertices.size()) {
                continue;
            }
            const Vec3& worldA = worldPositions_[triangle.indices[0]];
            const Vec3& worldB = worldPositions_[triangle.indices[1]];
            const Vec3& worldC = worldPositions_[triangle.indices[2]];
            const Vec3 geometricNormal = cross(worldB - worldA, worldC - worldA);
            const float normalLengthSquared = lengthSquared(geometricNormal);
            if (normalLengthSquared <= kEpsilon * kEpsilon) {
                continue;
            }

            const Vec3 centroid = (worldA + worldB + worldC) / 3.0F;
            const Vec3 towardViewer = scene.currentCamera().projection == ProjectionMode::Perspective
                                          ? scene.currentCamera().position - centroid
                                          : -scene.currentCamera().forward();
            if (dot(geometricNormal, towardViewer) <= 0.0F) {
                ++stats.culledBackfaces;
                continue;
            }
            if (triangle.faceIndex < visibleFaces_.size()) {
                visibleFaces_[triangle.faceIndex] = 1U;
            }

            const std::array<ClipVertex, 3> clipTriangle{{
                {viewProjection * Vec4{worldA.x, worldA.y, worldA.z, 1.0F}, worldNormals_[triangle.indices[0]]},
                {viewProjection * Vec4{worldB.x, worldB.y, worldB.z, 1.0F}, worldNormals_[triangle.indices[1]]},
                {viewProjection * Vec4{worldC.x, worldC.y, worldC.z, 1.0F}, worldNormals_[triangle.indices[2]]},
            }};

            const ClippedPolygon polygon = clipTriangleToFrustum(clipTriangle);
            if (polygon.count < 3U) {
                continue;
            }

            const std::size_t faceIndex = triangle.faceIndex;
            const char32_t faceCharacter =
                faceIndex < mesh.faceCharacters.size() ? mesh.faceCharacters[faceIndex] : U'#';

            for (std::size_t vertexIndex = 1U; vertexIndex + 1U < polygon.count; ++vertexIndex) {
                const auto a = makeRasterVertex(polygon.vertices[0], framebuffer_.width(), framebuffer_.height());
                const auto b =
                    makeRasterVertex(polygon.vertices[vertexIndex], framebuffer_.width(), framebuffer_.height());
                const auto c =
                    makeRasterVertex(polygon.vertices[vertexIndex + 1U], framebuffer_.width(), framebuffer_.height());
                if (!a.has_value() || !b.has_value() || !c.has_value()) {
                    continue;
                }
                triangles_.push_back(RasterTriangle{{*a, *b, *c}, faceCharacter, object.color});
            }
        }

        if (effectiveMode != RenderMode::DepthVisualization) {
            for (const Edge& edge : mesh.edges) {
                const auto faceIsVisible = [&](std::uint8_t faceIndex) {
                    return faceIndex == 0xFFU || faceIndex >= visibleFaces_.size() || visibleFaces_[faceIndex] != 0U;
                };
                if (!faceIsVisible(edge.firstFace) && !faceIsVisible(edge.secondFace)) {
                    continue;
                }
                const Vec3 worldA = matrices.model.transformPoint(edge.positions[0]);
                const Vec3 worldB = matrices.model.transformPoint(edge.positions[1]);
                const Vec4 clipA = viewProjection * Vec4{worldA.x, worldA.y, worldA.z, 1.0F};
                const Vec4 clipB = viewProjection * Vec4{worldB.x, worldB.y, worldB.z, 1.0F};
                const auto clippedLine = clipLineToFrustum(clipA, clipB);
                if (!clippedLine.has_value()) {
                    continue;
                }
                const ClipVertex startVertex{clippedLine->start, {0.0F, 1.0F, 0.0F}};
                const ClipVertex endVertex{clippedLine->end, {0.0F, 1.0F, 0.0F}};
                const auto start = makeRasterVertex(startVertex, framebuffer_.width(), framebuffer_.height());
                const auto end = makeRasterVertex(endVertex, framebuffer_.width(), framebuffer_.height());
                if (start.has_value() && end.has_value()) {
                    lineStarts_.push_back(*start);
                    lineEnds_.push_back(*end);
                }
            }
        }
    }
    const auto geometryEnd = Clock::now();
    stats.geometryMilliseconds = elapsedMilliseconds(geometryStart, geometryEnd);

    const auto rasterStart = Clock::now();
    if (effectiveMode == RenderMode::Wireframe) {
        for (const RasterTriangle& triangle : triangles_) {
            rasterizer_.depthOnlyTriangle(framebuffer_, triangle, stats);
        }
        for (std::size_t index = 0U; index < lineStarts_.size(); ++index) {
            rasterizer_.line(framebuffer_, lineStarts_[index], lineEnds_[index], U'#', kSceneDefault, stats);
        }
    } else {
        RasterStyle style{};
        style.mode = effectiveMode;
        style.lighting = scene.lighting;
        float nearestDepth = std::numeric_limits<float>::infinity();
        float farthestDepth = -std::numeric_limits<float>::infinity();
        for (const RasterTriangle& triangle : triangles_) {
            for (const RasterVertex& vertex : triangle.vertices) {
                nearestDepth = std::min(nearestDepth, vertex.depth);
                farthestDepth = std::max(farthestDepth, vertex.depth);
            }
        }
        if (std::isfinite(nearestDepth) && std::isfinite(farthestDepth)) {
            style.depthVisualizationMin = nearestDepth;
            style.depthVisualizationMax = farthestDepth;
        }
        for (const RasterTriangle& triangle : triangles_) {
            rasterizer_.shadedTriangle(framebuffer_, triangle, style, stats);
        }
        if (effectiveMode != RenderMode::DepthVisualization) {
            const Color edgeColor = effectiveMode == RenderMode::AnsiColor ? kWhite : kSceneDefault;
            for (std::size_t index = 0U; index < lineStarts_.size(); ++index) {
                rasterizer_.line(framebuffer_, lineStarts_[index], lineEnds_[index], U'+', edgeColor, stats);
            }
        }
    }
    const auto rasterEnd = Clock::now();
    stats.rasterMilliseconds = elapsedMilliseconds(rasterStart, rasterEnd);
    stats.totalMilliseconds = elapsedMilliseconds(renderStart, rasterEnd);
    stats.triangleCount = scene.triangleCount();
    return stats;
}

} // namespace dcr
