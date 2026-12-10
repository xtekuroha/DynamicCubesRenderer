#pragma once

#include "dcr/geometry/mesh.hpp"
#include "dcr/math/mat.hpp"
#include "dcr/rendering/color.hpp"
#include "dcr/rendering/lighting.hpp"
#include "dcr/scene/camera.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace dcr {

struct MotionBounds {
    Vec3 minimum{-100.0F, -100.0F, -100.0F};
    Vec3 maximum{100.0F, 100.0F, 100.0F};
    bool bounce{false};
};

struct TransformMatrices {
    Mat4 model{};
    Mat3 normal{};
};

struct Transform {
    Vec3 position{};
    Vec3 rotationRadians{};
    Vec3 scale{1.0F, 1.0F, 1.0F};

    [[nodiscard]] TransformMatrices matrices() const noexcept;
};

struct Renderable {
    std::shared_ptr<const Mesh> mesh;
    Transform transform{};
    Vec3 angularVelocityRadiansPerSecond{};
    Vec3 linearVelocityUnitsPerSecond{};
    MotionBounds motionBounds{};
    Color color{kSceneDefault};
    bool visible{true};
};

struct Scene {
    std::string name;
    Camera camera{};
    Camera defaultCamera{};
    std::vector<Renderable> objects;
    Lighting lighting{};

    [[nodiscard]] const Camera& currentCamera() const noexcept {
        return camera;
    }
    [[nodiscard]] Camera& currentCamera() noexcept {
        return camera;
    }
    void setCamera(const Camera& newCamera) noexcept;
    void resetCamera() noexcept;

    [[nodiscard]] Renderable& addObject(std::shared_ptr<const Mesh> mesh);
    [[nodiscard]] std::size_t triangleCount() const noexcept;
    void update(float deltaSeconds, float angularSpeedScale = 1.0F) noexcept;
};

} // namespace dcr
