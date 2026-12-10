#include "dcr/scene/scenes.hpp"

#include "dcr/geometry/primitives.hpp"
#include "dcr/math/mat.hpp"

#include <array>

namespace dcr {
namespace {

constexpr std::array<Color, 8> kPalette{{
    {220, 94, 82},
    {224, 160, 70},
    {116, 190, 118},
    {80, 174, 214},
    {110, 132, 225},
    {188, 118, 205},
    {218, 218, 226},
    {91, 202, 178},
}};

void configureCamera(Scene& scene, const Vec3& position, const Vec3& target, float fovDegrees = 55.0F) {
    Camera camera;
    camera.position = position;
    camera.verticalFovRadians = radians(fovDegrees);
    camera.lookAt(target);
    scene.setCamera(camera);
}

void setSpin(Renderable& object, float x, float y, float z) {
    object.angularVelocityRadiansPerSecond = {x, y, z};
}

Scene makeClassicCubes() {
    Scene scene;
    scene.name = "Classic Cubes";
    const auto cube = makeCubeMesh();

    const std::array<Vec3, 3> positions{{{-4.1F, 0.0F, 0.0F}, {0.0F, 0.25F, 0.0F}, {4.1F, -0.05F, 0.0F}}};
    const std::array<Vec3, 3> scales{{{1.2F, 1.2F, 1.2F}, {0.72F, 0.72F, 0.72F}, {0.42F, 0.42F, 0.42F}}};
    const std::array<Color, 3> colors{{{214, 92, 80}, {92, 180, 208}, {214, 178, 86}}};
    const std::array<Vec3, 3> angular{{{0.42F, 0.64F, 0.18F}, {-0.56F, 0.78F, 0.32F}, {0.72F, -0.48F, 0.25F}}};

    for (std::size_t index = 0; index < positions.size(); ++index) {
        Renderable& object = scene.addObject(cube);
        object.transform.position = positions[index];
        object.transform.scale = scales[index];
        object.transform.rotationRadians = {0.35F * static_cast<float>(index), 0.22F * static_cast<float>(index + 1U),
                                            0.12F * static_cast<float>(index)};
        object.color = colors[index];
        setSpin(object, angular[index].x, angular[index].y, angular[index].z);
    }

    configureCamera(scene, {0.0F, 0.7F, 11.0F}, {0.0F, 0.0F, 0.0F}, 42.0F);
    scene.lighting.ambientColor = {46, 51, 62};
    scene.lighting.keyLight.directionToLight = normalizeOr({0.55F, 0.78F, 0.52F});
    return scene;
}

Scene makeCubeGrid() {
    Scene scene;
    scene.name = "Cube Grid";
    const auto cube = makeCubeMesh();
    std::size_t index = 0U;
    for (int zIndex = 0; zIndex < 4; ++zIndex) {
        for (int xIndex = 0; xIndex < 4; ++xIndex) {
            Renderable& object = scene.addObject(cube);
            object.transform.position = {-4.5F + 3.0F * static_cast<float>(xIndex), 0.0F,
                                         -4.5F + 3.0F * static_cast<float>(zIndex)};
            object.transform.scale = {0.58F, 0.58F, 0.58F};
            object.transform.rotationRadians = {0.2F * static_cast<float>(xIndex), 0.24F * static_cast<float>(zIndex),
                                                0.1F * static_cast<float>(index)};
            object.color = kPalette[index % kPalette.size()];
            setSpin(object, 0.35F + 0.07F * static_cast<float>(index % 5U),
                    0.55F - 0.04F * static_cast<float>(index % 4U), 0.18F * ((index % 2U) == 0U ? 1.0F : -1.0F));
            ++index;
        }
    }

    configureCamera(scene, {9.5F, 8.0F, 14.5F}, {0.0F, 0.0F, 0.0F}, 46.0F);
    scene.lighting.keyLight.directionToLight = normalizeOr({-0.35F, 0.82F, 0.46F});
    return scene;
}

Scene makeDepthTest() {
    Scene scene;
    scene.name = "Depth Test";
    const auto cube = makeCubeMesh();
    const std::array<Vec3, 3> positions{{{-0.65F, 0.0F, 0.65F}, {0.1F, 0.0F, -0.05F}, {0.85F, 0.0F, -0.8F}}};
    const std::array<Color, 3> colors{{{230, 98, 88}, {88, 188, 210}, {225, 182, 82}}};
    for (std::size_t index = 0; index < positions.size(); ++index) {
        Renderable& object = scene.addObject(cube);
        object.transform.position = positions[index];
        object.transform.scale = {0.9F, 0.9F, 0.9F};
        object.transform.rotationRadians = {0.15F, 0.45F * static_cast<float>(index), 0.05F};
        object.color = colors[index];
        setSpin(object, 0.2F, 0.25F - 0.15F * static_cast<float>(index), 0.0F);
    }
    configureCamera(scene, {3.4F, 2.1F, 7.8F}, {0.0F, 0.0F, 0.0F}, 45.0F);
    return scene;
}

Scene makeLightingShowcase() {
    Scene scene;
    scene.name = "Lighting Showcase";
    const auto cube = makeCubeMesh();
    const auto octahedron = makeOctahedronMesh();

    Renderable& center = scene.addObject(octahedron);
    center.transform.position = {0.0F, 0.35F, 0.0F};
    center.transform.scale = {1.06F, 1.06F, 1.06F};
    center.color = {202, 210, 224};
    setSpin(center, 0.18F, 0.52F, 0.12F);

    const std::array<Vec3, 3> positions{{{-3.05F, 0.0F, -0.55F}, {3.05F, 0.0F, -0.55F}, {0.0F, -2.35F, 0.5F}}};
    const std::array<Color, 3> colors{{{220, 92, 80}, {92, 178, 214}, {218, 184, 88}}};
    const std::array<Vec3, 3> scales{{{0.72F, 1.06F, 0.72F}, {0.72F, 1.06F, 0.72F}, {0.68F, 0.68F, 0.68F}}};
    for (std::size_t index = 0; index < positions.size(); ++index) {
        Renderable& object = scene.addObject(cube);
        object.transform.position = positions[index];
        object.transform.scale = scales[index];
        object.transform.rotationRadians = {0.25F, 0.55F * static_cast<float>(index), 0.35F};
        object.color = colors[index];
        setSpin(object, 0.42F, 0.55F * (index == 1U ? -1.0F : 1.0F), 0.2F);
    }

    configureCamera(scene, {0.0F, 2.1F, 11.0F}, {0.0F, -0.25F, 0.0F}, 45.0F);
    scene.lighting.ambientColor = {28, 33, 43};
    scene.lighting.keyLight.color = {255, 248, 228};
    scene.lighting.keyLight.intensity = 1.12F;
    scene.lighting.keyLight.directionToLight = normalizeOr({-0.58F, 0.7F, 0.46F});
    return scene;
}

Scene makeClippingTest() {
    Scene scene;
    scene.name = "Clipping Test";
    const auto cube = makeCubeMesh();

    Renderable& backgroundA = scene.addObject(cube);
    backgroundA.transform.position = {-2.4F, 0.0F, -3.6F};
    backgroundA.transform.scale = {0.65F, 0.65F, 0.65F};
    backgroundA.angularVelocityRadiansPerSecond = {0.15F, 0.2F, 0.0F};
    backgroundA.color = {92, 180, 208};

    Renderable& backgroundB = scene.addObject(cube);
    backgroundB.transform.position = {2.4F, 0.1F, -3.8F};
    backgroundB.transform.scale = {0.5F, 0.5F, 0.5F};
    backgroundB.angularVelocityRadiansPerSecond = {-0.18F, 0.16F, 0.1F};
    backgroundB.color = {218, 184, 88};

    Renderable& moving = scene.addObject(cube);
    moving.transform.position = {0.0F, 0.15F, -1.0F};
    moving.transform.scale = {1.1F, 1.1F, 1.1F};
    moving.angularVelocityRadiansPerSecond = {0.35F, 0.5F, 0.1F};
    moving.linearVelocityUnitsPerSecond = {0.0F, 0.0F, 1.5F};
    moving.motionBounds.minimum = {-0.1F, 0.15F, -2.0F};
    moving.motionBounds.maximum = {0.1F, 0.15F, 14.0F};
    moving.motionBounds.bounce = true;
    moving.color = {224, 94, 82};

    configureCamera(scene, {0.0F, 0.65F, 8.2F}, {0.0F, 0.0F, 0.0F}, 45.0F);
    scene.lighting.keyLight.directionToLight = normalizeOr({0.3F, 0.8F, 0.55F});
    return scene;
}

Scene makeStressTest() {
    Scene scene;
    scene.name = "Stress Test";
    const auto cube = makeCubeMesh();
    std::size_t index = 0U;
    for (int yIndex = 0; yIndex < 8; ++yIndex) {
        for (int xIndex = 0; xIndex < 15; ++xIndex) {
            Renderable& object = scene.addObject(cube);
            object.transform.position = {
                -10.15F + 1.45F * static_cast<float>(xIndex),
                -4.725F + 1.35F * static_cast<float>(yIndex),
                -0.35F + 0.35F * static_cast<float>(index % 3U),
            };
            object.transform.scale = {0.42F, 0.42F, 0.42F};
            object.transform.rotationRadians = {0.12F * static_cast<float>(yIndex), 0.09F * static_cast<float>(xIndex),
                                                0.04F * static_cast<float>(index % 3U)};
            object.color = kPalette[index % kPalette.size()];
            setSpin(object, 0.25F + 0.025F * static_cast<float>(index % 9U),
                    0.38F - 0.018F * static_cast<float>(index % 7U), 0.12F * ((index % 3U) == 0U ? 1.0F : -0.4F));
            ++index;
        }
    }

    configureCamera(scene, {0.0F, 1.0F, 18.0F}, {0.0F, 0.0F, 0.0F}, 45.0F);
    scene.lighting.keyLight.directionToLight = normalizeOr({-0.25F, 0.86F, 0.44F});
    return scene;
}

} // namespace

std::string_view sceneName(SceneId scene) noexcept {
    switch (scene) {
    case SceneId::ClassicCubes:
        return "Classic Cubes";
    case SceneId::CubeGrid:
        return "Cube Grid";
    case SceneId::DepthTest:
        return "Depth Test";
    case SceneId::LightingShowcase:
        return "Lighting Showcase";
    case SceneId::ClippingTest:
        return "Clipping Test";
    case SceneId::StressTest:
        return "Stress Test";
    }
    return "Unknown";
}

std::optional<SceneId> parseSceneId(std::string_view value) noexcept {
    if (value == "classic") {
        return SceneId::ClassicCubes;
    }
    if (value == "grid") {
        return SceneId::CubeGrid;
    }
    if (value == "depth") {
        return SceneId::DepthTest;
    }
    if (value == "lighting") {
        return SceneId::LightingShowcase;
    }
    if (value == "clipping") {
        return SceneId::ClippingTest;
    }
    if (value == "stress") {
        return SceneId::StressTest;
    }
    return std::nullopt;
}

std::array<SceneId, 6> allSceneIds() noexcept {
    return {SceneId::ClassicCubes,     SceneId::CubeGrid,     SceneId::DepthTest,
            SceneId::LightingShowcase, SceneId::ClippingTest, SceneId::StressTest};
}

Scene makeScene(SceneId scene) {
    switch (scene) {
    case SceneId::ClassicCubes:
        return makeClassicCubes();
    case SceneId::CubeGrid:
        return makeCubeGrid();
    case SceneId::DepthTest:
        return makeDepthTest();
    case SceneId::LightingShowcase:
        return makeLightingShowcase();
    case SceneId::ClippingTest:
        return makeClippingTest();
    case SceneId::StressTest:
        return makeStressTest();
    }
    return makeClassicCubes();
}

} // namespace dcr
