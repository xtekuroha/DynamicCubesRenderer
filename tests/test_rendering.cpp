#include "test_harness.hpp"

#include "dcr/geometry/primitives.hpp"
#include "dcr/math/mat.hpp"
#include "dcr/rendering/clipping.hpp"
#include "dcr/rendering/framebuffer.hpp"
#include "dcr/rendering/lighting.hpp"
#include "dcr/rendering/rasterizer.hpp"
#include "dcr/rendering/renderer.hpp"
#include "dcr/scene/scene.hpp"
#include "dcr/scene/scenes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace dcr;

namespace {

RasterTriangle makeScreenTriangle(float depth, char32_t glyph) {
    RasterTriangle triangle{};
    triangle.vertices[0] = {{2.0F, 2.0F}, depth, 1.0F, {0.0F, 0.0F, 1.0F}};
    triangle.vertices[1] = {{38.0F, 2.0F}, depth, 1.0F, {0.0F, 0.0F, 1.0F}};
    triangle.vertices[2] = {{2.0F, 38.0F}, depth, 1.0F, {0.0F, 0.0F, 1.0F}};
    triangle.faceCharacter = glyph;
    triangle.baseColor = {210, 180, 150};
    return triangle;
}

std::string glyphsOf(const Framebuffer& framebuffer) {
    std::string result;
    result.reserve(framebuffer.pixels().size());
    for (const Cell& cell : framebuffer.pixels()) {
        result.push_back(cell.glyph <= 0x7FU ? static_cast<char>(cell.glyph) : '?');
    }
    return result;
}

} // namespace

DCR_TEST_CASE(framebuffer_handles_zero_sizes_and_out_of_bounds_access) {
    Framebuffer empty;
    DCR_CHECK(empty.empty());
    DCR_CHECK(empty.cellAt(0, 0) == nullptr);
    DCR_CHECK(empty.depthAt(-1, 0) == nullptr);
    DCR_CHECK(empty.resize(-2, 10));
    DCR_CHECK(empty.empty());

    Framebuffer framebuffer(10, 5);
    DCR_CHECK(!framebuffer.empty());
    DCR_CHECK(framebuffer.cellCount() == 50U);
    DCR_CHECK(framebuffer.cellAt(9, 4) != nullptr);
    DCR_CHECK(framebuffer.cellAt(10, 4) == nullptr);
    framebuffer.setCell(3, 2, Cell{U'X', {10, 20, 30}});
    DCR_CHECK(framebuffer.cellAt(3, 2)->glyph == U'X');
    DCR_CHECK(std::isinf(framebuffer.depth(3, 2)));
    DCR_CHECK(framebuffer.resize(0, 5));
    DCR_CHECK(framebuffer.empty());
}

DCR_TEST_CASE(framebuffer_rejects_oversized_allocation) {
    Framebuffer framebuffer(8, 8);
    DCR_CHECK(!framebuffer.resize(static_cast<int>(Framebuffer::kMaximumCells + 1U), 1));
    DCR_CHECK(framebuffer.width() == 8);
    DCR_CHECK(framebuffer.height() == 8);
}

DCR_TEST_CASE(clipping_keeps_mesh_vertices_on_inside_of_every_frustum_plane) {
    std::array<ClipVertex, 3> triangle{{
        {{-1.0F, -1.0F, -2.0F, 1.0F}, {0.0F, 0.0F, 1.0F}},
        {{1.0F, -1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}},
        {{0.0F, 1.0F, 0.5F, 1.0F}, {0.0F, 0.0F, 1.0F}},
    }};
    const ClippedPolygon clipped = clipTriangleToFrustum(triangle);
    DCR_CHECK(clipped.clipped);
    DCR_CHECK(clipped.count >= 3U);
    for (std::size_t index = 0U; index < clipped.count; ++index) {
        const Vec4& position = clipped.vertices[index].clipPosition;
        for (const Vec4& plane : frustumPlanes()) {
            const float distance =
                plane.x * position.x + plane.y * position.y + plane.z * position.z + plane.w * position.w;
            DCR_CHECK(distance >= -1.0e-4F);
        }
    }
}

DCR_TEST_CASE(clipping_rejects_geometry_entirely_behind_camera) {
    const std::array<ClipVertex, 3> triangle{{
        {{0.0F, 0.0F, -2.0F, 1.0F}, {}},
        {{1.0F, 0.0F, -3.0F, 1.0F}, {}},
        {{0.0F, 1.0F, -4.0F, 1.0F}, {}},
    }};
    DCR_CHECK(clipTriangleToFrustum(triangle).count == 0U);

    const auto line = clipLineToFrustum({0.0F, 0.0F, -2.0F, 1.0F}, {0.0F, 0.0F, 0.0F, 1.0F});
    DCR_CHECK(line.has_value());
    const ClippedLine clippedLine = line.value_or(ClippedLine{});
    DCR_CHECK_NEAR(clippedLine.start.z, -1.0, 1.0e-5);
    DCR_CHECK_NEAR(clippedLine.end.z, 0.0, 1.0e-5);
}

DCR_TEST_CASE(solid_triangle_writes_depth_and_face_character) {
    Framebuffer framebuffer(40, 40);
    framebuffer.clear();
    Rasterizer rasterizer;
    RenderStats stats{};
    const RasterTriangle triangle = makeScreenTriangle(0.25F, U'X');
    rasterizer.shadedTriangle(framebuffer, triangle, RasterStyle{RenderMode::FaceCharacters, Lighting{}}, stats);
    const Cell* center = framebuffer.cellAt(10, 10);
    DCR_CHECK(center != nullptr);
    DCR_CHECK(center->glyph == U'X');
    DCR_CHECK_NEAR(framebuffer.depth(10, 10), 0.25, 1.0e-6);
    DCR_CHECK(stats.fragmentsShaded > 0U);
    DCR_CHECK(stats.fragmentsPassed >= stats.fragmentsShaded);
}

DCR_TEST_CASE(depth_test_keeps_nearer_overlapping_fragment) {
    Framebuffer framebuffer(40, 40);
    Rasterizer rasterizer;
    RenderStats stats{};
    rasterizer.shadedTriangle(framebuffer, makeScreenTriangle(0.8F, U'F'),
                              RasterStyle{RenderMode::FaceCharacters, Lighting{}}, stats);
    rasterizer.shadedTriangle(framebuffer, makeScreenTriangle(0.2F, U'N'),
                              RasterStyle{RenderMode::FaceCharacters, Lighting{}}, stats);
    const Cell* center = framebuffer.cellAt(10, 10);
    DCR_CHECK(center != nullptr);
    DCR_CHECK(center->glyph == U'N');
    DCR_CHECK_NEAR(framebuffer.depth(10, 10), 0.2, 1.0e-6);
}

DCR_TEST_CASE(degenerate_triangle_draws_nothing) {
    Framebuffer framebuffer(20, 20);
    Rasterizer rasterizer;
    RenderStats stats{};
    RasterTriangle triangle = makeScreenTriangle(0.5F, U'D');
    triangle.vertices[1] = triangle.vertices[0];
    triangle.vertices[2] = triangle.vertices[0];
    rasterizer.shadedTriangle(framebuffer, triangle, RasterStyle{RenderMode::FaceCharacters, Lighting{}}, stats);
    DCR_CHECK(stats.fragmentsShaded == 0U);
    DCR_CHECK(stats.fragmentsTested == 0U);
    for (const Cell& cell : framebuffer.pixels()) {
        DCR_CHECK(cell.glyph == U' ');
    }
}

DCR_TEST_CASE(wireframe_depth_prepass_hides_occluded_line) {
    Framebuffer framebuffer(40, 40);
    Rasterizer rasterizer;
    RenderStats stats{};
    rasterizer.depthOnlyTriangle(framebuffer, makeScreenTriangle(0.5F, U' '), stats);

    const RasterVertex hiddenStart{{10.0F, 10.0F}, 0.9F, 1.0F, {}};
    const RasterVertex hiddenEnd{{30.0F, 10.0F}, 0.9F, 1.0F, {}};
    rasterizer.line(framebuffer, hiddenStart, hiddenEnd, U'H', kWhite, stats);
    DCR_CHECK(framebuffer.cellAt(20, 10)->glyph == U' ');

    const RasterVertex visibleStart{{10.0F, 10.0F}, 0.2F, 1.0F, {}};
    const RasterVertex visibleEnd{{30.0F, 10.0F}, 0.2F, 1.0F, {}};
    rasterizer.line(framebuffer, visibleStart, visibleEnd, U'V', kWhite, stats);
    DCR_CHECK(framebuffer.cellAt(20, 10)->glyph == U'V');
}

DCR_TEST_CASE(line_rasterization_scissors_to_the_framebuffer) {
    Framebuffer framebuffer(40, 20);
    Rasterizer rasterizer;
    RenderStats stats{};
    const RasterVertex start{{-1000.0F, 10.0F}, 0.2F, 1.0F, {}};
    const RasterVertex end{{1000.0F, 10.0F}, 0.2F, 1.0F, {}};
    rasterizer.line(framebuffer, start, end, U'L', kWhite, stats);
    DCR_CHECK(stats.lineFragments > 0U);
    DCR_CHECK(stats.lineFragments <= static_cast<std::size_t>(framebuffer.width()));
    DCR_CHECK(framebuffer.cellAt(20, 10)->glyph == U'L');

    RenderStats outsideStats{};
    const RasterVertex outsideStart{{-30.0F, -30.0F}, 0.2F, 1.0F, {}};
    const RasterVertex outsideEnd{{-10.0F, -10.0F}, 0.2F, 1.0F, {}};
    rasterizer.line(framebuffer, outsideStart, outsideEnd, U'O', kWhite, outsideStats);
    DCR_CHECK(outsideStats.lineFragments == 0U);
}

DCR_TEST_CASE(lighting_is_orientation_dependent_and_ambient_is_nonzero) {
    Lighting lighting{};
    lighting.ambientColor = {40, 40, 40};
    lighting.keyLight.directionToLight = {0.0F, 1.0F, 0.0F};
    lighting.keyLight.intensity = 1.0F;
    const Color base{200, 180, 160};

    const float facing = diffuseFactor({0.0F, 1.0F, 0.0F}, lighting.keyLight);
    const float orthogonal = diffuseFactor({1.0F, 0.0F, 0.0F}, lighting.keyLight);
    const float opposite = diffuseFactor({0.0F, -1.0F, 0.0F}, lighting.keyLight);
    DCR_CHECK_NEAR(facing, 1.0, 1.0e-6);
    DCR_CHECK_NEAR(orthogonal, 0.0, 1.0e-6);
    DCR_CHECK_NEAR(opposite, 0.0, 1.0e-6);

    const ShadedColor lit = shadeSurface({0.0F, 1.0F, 0.0F}, base, lighting);
    const ShadedColor dark = shadeSurface({0.0F, -1.0F, 0.0F}, base, lighting);
    DCR_CHECK(lit.luminance > dark.luminance);
    DCR_CHECK(dark.luminance > 0.0F);
}

DCR_TEST_CASE(cube_mesh_is_shared_geometry_with_twelve_unique_edges) {
    const auto cube = makeCubeMesh();
    DCR_CHECK(cube->triangles.size() == 12U);
    DCR_CHECK(cube->faceCharacters.size() == 6U);
    DCR_CHECK(cube->edges.size() == 12U);
    for (const Edge& edge : cube->edges) {
        DCR_CHECK(edge.firstFace != 0xFFU);
        DCR_CHECK(edge.secondFace != 0xFFU);
    }
    for (const Vertex& vertex : cube->vertices) {
        DCR_CHECK(dot(vertex.position, vertex.normal) > 0.0F);
    }

    const auto octahedron = makeOctahedronMesh();
    DCR_CHECK(octahedron->triangles.size() == 8U);
    DCR_CHECK(octahedron->faceCharacters.size() == 8U);
    DCR_CHECK(octahedron->edges.size() == 12U);

    Scene scene;
    static_cast<void>(scene.addObject(cube));
    static_cast<void>(scene.addObject(cube));
    static_cast<void>(scene.addObject(cube));
    DCR_CHECK(scene.objects[0].mesh.get() == scene.objects[1].mesh.get());
    DCR_CHECK(scene.objects[1].mesh.get() == scene.objects[2].mesh.get());
    DCR_CHECK(scene.triangleCount() == 36U);
}

DCR_TEST_CASE(renderer_is_deterministic_and_produces_visible_depth_tested_pixels) {
    Scene scene = makeScene(SceneId::ClassicCubes);
    Renderer renderer;
    DCR_CHECK(renderer.resize(80, 30));
    const RenderSettings settings{RenderMode::AsciiSolid, false, 2.0F};
    const RenderStats firstStats = renderer.render(scene, settings);
    const std::string firstGlyphs = glyphsOf(renderer.framebuffer());
    std::vector<float> firstDepth(renderer.framebuffer().depthBuffer().begin(),
                                  renderer.framebuffer().depthBuffer().end());

    const RenderStats secondStats = renderer.render(scene, settings);
    const std::string secondGlyphs = glyphsOf(renderer.framebuffer());
    DCR_CHECK(firstGlyphs == secondGlyphs);
    DCR_CHECK(firstDepth == std::vector<float>(renderer.framebuffer().depthBuffer().begin(),
                                               renderer.framebuffer().depthBuffer().end()));
    DCR_CHECK(firstStats.objectCount == 3U);
    DCR_CHECK(firstStats.triangleCount == 36U);
    DCR_CHECK(firstStats.rasterizedTriangles > 0U);
    DCR_CHECK(firstStats.fragmentsShaded > 0U);
    DCR_CHECK(std::count_if(firstGlyphs.begin(), firstGlyphs.end(), [](char value) { return value != ' '; }) > 0);
    DCR_CHECK(secondStats.fragmentsShaded > 0U);
}

DCR_TEST_CASE(renderer_clips_objects_behind_camera_without_invalid_depth) {
    Scene scene;
    const auto cube = makeCubeMesh();
    Camera camera;
    camera.position = {0.0F, 0.0F, 0.0F};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    scene.setCamera(camera);
    Renderable& behind = scene.addObject(cube);
    behind.transform.position = {0.0F, 0.0F, 8.0F};

    Renderer renderer;
    DCR_CHECK(renderer.resize(64, 32));
    const RenderStats stats = renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, false, 2.0F});
    DCR_CHECK(stats.fragmentsShaded == 0U);
    for (const float depth : renderer.framebuffer().depthBuffer()) {
        DCR_CHECK(std::isinf(depth));
    }
}

DCR_TEST_CASE(rasterizer_scissors_triangles_to_framebuffer_bounds) {
    Framebuffer framebuffer(24, 20);
    Rasterizer rasterizer;
    RenderStats stats{};

    RasterTriangle offscreen = makeScreenTriangle(0.5F, U'X');
    offscreen.vertices[0].screen = {-20.0F, -20.0F};
    offscreen.vertices[1].screen = {-2.0F, -20.0F};
    offscreen.vertices[2].screen = {-2.0F, -2.0F};
    rasterizer.shadedTriangle(framebuffer, offscreen, RasterStyle{RenderMode::FaceCharacters, Lighting{}}, stats);
    DCR_CHECK(stats.fragmentsShaded == 0U);
    for (const Cell& cell : framebuffer.pixels()) {
        DCR_CHECK(cell.glyph == U' ');
    }

    RasterTriangle partiallyVisible = makeScreenTriangle(0.4F, U'P');
    partiallyVisible.vertices[0].screen = {-10.0F, 5.0F};
    partiallyVisible.vertices[1].screen = {10.0F, 5.0F};
    partiallyVisible.vertices[2].screen = {0.0F, 18.0F};
    rasterizer.shadedTriangle(framebuffer, partiallyVisible, RasterStyle{RenderMode::FaceCharacters, Lighting{}},
                              stats);
    DCR_CHECK(stats.fragmentsShaded > 0U);
}

DCR_TEST_CASE(renderer_survives_clipping_scene_moving_through_near_plane) {
    Scene scene = makeScene(SceneId::ClippingTest);
    Renderer renderer;
    DCR_CHECK(renderer.resize(64, 28));
    const RenderSettings settings{RenderMode::Wireframe, false, 2.0F};

    bool sawGeometry = false;
    for (int frame = 0; frame < 360; ++frame) {
        scene.update(1.0F / 60.0F);
        const RenderStats stats = renderer.render(scene, settings);
        sawGeometry = sawGeometry || stats.lineFragments > 0U;
        for (const float depth : renderer.framebuffer().depthBuffer()) {
            DCR_CHECK(!std::isnan(depth));
        }
    }
    DCR_CHECK(sawGeometry);
}

DCR_TEST_CASE(ansi_mode_emits_colored_scene_cells_and_ascii_mode_does_not) {
    Scene scene = makeScene(SceneId::ClassicCubes);
    Renderer renderer;
    DCR_CHECK(renderer.resize(80, 30));

    static_cast<void>(renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, true, 2.0F}));
    for (const Cell& cell : renderer.framebuffer().pixels()) {
        if (cell.glyph != U' ') {
            DCR_CHECK(cell.color == kSceneDefault);
        }
    }

    static_cast<void>(renderer.render(scene, RenderSettings{RenderMode::AnsiColor, true, 2.0F}));
    const bool hasColoredCell =
        std::any_of(renderer.framebuffer().pixels().begin(), renderer.framebuffer().pixels().end(),
                    [](const Cell& cell) { return cell.glyph != U' ' && cell.color != kSceneDefault; });
    DCR_CHECK(hasColoredCell);
}

DCR_TEST_CASE(renderer_supports_perspective_and_orthographic_cameras) {
    Scene scene = makeScene(SceneId::ClassicCubes);
    Renderer renderer;
    DCR_CHECK(renderer.resize(80, 30));

    const RenderStats perspectiveStats = renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, false, 2.0F});
    const std::string perspectiveFrame = glyphsOf(renderer.framebuffer());
    scene.currentCamera().toggleProjection();
    const RenderStats orthographicStats = renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, false, 2.0F});
    const std::string orthographicFrame = glyphsOf(renderer.framebuffer());

    DCR_CHECK(perspectiveStats.fragmentsShaded > 0U);
    DCR_CHECK(orthographicStats.fragmentsShaded > 0U);
    DCR_CHECK(perspectiveFrame != orthographicFrame);
}

DCR_TEST_CASE(renderer_skips_malformed_mesh_indices_without_out_of_bounds_access) {
    auto malformed = std::make_shared<Mesh>();
    malformed->vertices.push_back(Vertex{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}});
    malformed->faceCharacters.push_back(U'!');
    malformed->triangles.push_back(Triangle{{0U, 1U, 2U}, 0U});

    Scene scene;
    static_cast<void>(scene.addObject(malformed));
    scene.setCamera(Camera{});
    Renderer renderer;
    DCR_CHECK(renderer.resize(32, 20));
    const RenderStats stats = renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, false, 2.0F});
    DCR_CHECK(stats.fragmentsShaded == 0U);
}

DCR_TEST_CASE(ansi_mode_falls_back_to_ascii_when_color_is_disabled) {
    Scene scene = makeScene(SceneId::ClassicCubes);
    Renderer renderer;
    DCR_CHECK(renderer.resize(80, 30));

    static_cast<void>(renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, false, 2.0F}));
    const std::string asciiFrame = glyphsOf(renderer.framebuffer());
    static_cast<void>(renderer.render(scene, RenderSettings{RenderMode::AnsiColor, false, 2.0F}));
    const std::string fallbackFrame = glyphsOf(renderer.framebuffer());
    DCR_CHECK(asciiFrame == fallbackFrame);
}

DCR_TEST_CASE(render_modes_produce_distinct_pixels_on_same_scene) {
    Scene scene = makeScene(SceneId::LightingShowcase);
    Renderer renderer;
    DCR_CHECK(renderer.resize(100, 34));

    const RenderStats asciiStats = renderer.render(scene, RenderSettings{RenderMode::AsciiSolid, false, 2.0F});
    const std::string asciiFrame = glyphsOf(renderer.framebuffer());
    const RenderStats faceStats = renderer.render(scene, RenderSettings{RenderMode::FaceCharacters, false, 2.0F});
    const std::string faceFrame = glyphsOf(renderer.framebuffer());
    const RenderStats depthStats = renderer.render(scene, RenderSettings{RenderMode::DepthVisualization, false, 2.0F});
    const std::string depthFrame = glyphsOf(renderer.framebuffer());

    DCR_CHECK(asciiStats.fragmentsShaded > 0U);
    DCR_CHECK(faceStats.fragmentsShaded > 0U);
    DCR_CHECK(depthStats.fragmentsShaded > 0U);
    DCR_CHECK(asciiFrame != faceFrame);
    DCR_CHECK(asciiFrame != depthFrame);
    DCR_CHECK(faceFrame != depthFrame);
}
