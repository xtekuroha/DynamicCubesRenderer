#include "dcr/scene/scene.hpp"

#include <cmath>
#include <utility>

namespace dcr {

TransformMatrices Transform::matrices() const noexcept {
    const Mat3 rotation = rotation3EulerXYZ(rotationRadians);
    Mat4 rotation4 = Mat4::identity();
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            rotation4(row, column) = rotation(row, column);
        }
    }

    const Mat4 model = translation(position) * rotation4 * scaling(scale);
    const Vec3 safeScale{
        std::abs(scale.x) > kEpsilon ? scale.x : 1.0F,
        std::abs(scale.y) > kEpsilon ? scale.y : 1.0F,
        std::abs(scale.z) > kEpsilon ? scale.z : 1.0F,
    };
    const Mat3 inverseScale = Mat3::diagonal({1.0F / safeScale.x, 1.0F / safeScale.y, 1.0F / safeScale.z});
    return {model, rotation * inverseScale};
}

void Scene::setCamera(const Camera& newCamera) noexcept {
    camera = newCamera;
    defaultCamera = newCamera;
}

void Scene::resetCamera() noexcept {
    camera = defaultCamera;
}

Renderable& Scene::addObject(std::shared_ptr<const Mesh> mesh) {
    Renderable object;
    object.mesh = std::move(mesh);
    objects.push_back(std::move(object));
    return objects.back();
}

std::size_t Scene::triangleCount() const noexcept {
    std::size_t count = 0U;
    for (const Renderable& object : objects) {
        if (object.visible && object.mesh) {
            count += object.mesh->triangles.size();
        }
    }
    return count;
}

void Scene::update(float deltaSeconds, float angularSpeedScale) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F) {
        return;
    }

    for (Renderable& object : objects) {
        if (!object.visible) {
            continue;
        }
        object.transform.rotationRadians += object.angularVelocityRadiansPerSecond * (deltaSeconds * angularSpeedScale);
        object.transform.rotationRadians.x = std::remainder(object.transform.rotationRadians.x, kTwoPi);
        object.transform.rotationRadians.y = std::remainder(object.transform.rotationRadians.y, kTwoPi);
        object.transform.rotationRadians.z = std::remainder(object.transform.rotationRadians.z, kTwoPi);
        object.transform.position += object.linearVelocityUnitsPerSecond * deltaSeconds;

        if (object.motionBounds.bounce) {
            auto bounceAxis = [&](float& position, float& velocity, float minimum, float maximum) {
                if (position < minimum) {
                    position = minimum;
                    velocity = std::abs(velocity);
                } else if (position > maximum) {
                    position = maximum;
                    velocity = -std::abs(velocity);
                }
            };
            bounceAxis(object.transform.position.x, object.linearVelocityUnitsPerSecond.x,
                       object.motionBounds.minimum.x, object.motionBounds.maximum.x);
            bounceAxis(object.transform.position.y, object.linearVelocityUnitsPerSecond.y,
                       object.motionBounds.minimum.y, object.motionBounds.maximum.y);
            bounceAxis(object.transform.position.z, object.linearVelocityUnitsPerSecond.z,
                       object.motionBounds.minimum.z, object.motionBounds.maximum.z);
        }
    }
}

} // namespace dcr
