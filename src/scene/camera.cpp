#include "dcr/scene/camera.hpp"

#include <cmath>

namespace dcr {
namespace {

constexpr float kMaximumPitch = radians(89.0F);

} // namespace

Vec3 Camera::forward() const noexcept {
    const float cosinePitch = std::cos(pitchRadians);
    return {
        cosinePitch * std::sin(yawRadians),
        std::sin(pitchRadians),
        -cosinePitch * std::cos(yawRadians),
    };
}

Vec3 Camera::right() const noexcept {
    return normalizeOr(cross(forward(), {0.0F, 1.0F, 0.0F}), {1.0F, 0.0F, 0.0F});
}

Vec3 Camera::up() const noexcept {
    return cross(right(), forward());
}

Mat4 Camera::viewMatrix() const noexcept {
    return dcr::lookAt(position, position + forward(), {0.0F, 1.0F, 0.0F});
}

Mat4 Camera::projectionMatrix(float aspect) const noexcept {
    if (projection == ProjectionMode::Perspective) {
        return perspective(verticalFovRadians, aspect, nearPlane, farPlane);
    }
    return orthographic(orthographicHalfHeight, aspect, nearPlane, farPlane);
}

void Camera::rotate(float yawDeltaRadians, float pitchDeltaRadians) noexcept {
    yawRadians = std::fmod(yawRadians + yawDeltaRadians, kTwoPi);
    pitchRadians = clamp(pitchRadians + pitchDeltaRadians, -kMaximumPitch, kMaximumPitch);
}

void Camera::moveLocal(float forwardAmount, float rightAmount, float upAmount) noexcept {
    position += forward() * forwardAmount;
    position += right() * rightAmount;
    position += up() * upAmount;
}

void Camera::lookAt(const Vec3& target) noexcept {
    const Vec3 direction = normalizeOr(target - position, {0.0F, 0.0F, -1.0F});
    pitchRadians = std::asin(clamp(direction.y, -1.0F, 1.0F));
    yawRadians = std::atan2(direction.x, -direction.z);
}

void Camera::toggleProjection() noexcept {
    projection = projection == ProjectionMode::Perspective ? ProjectionMode::Orthographic : ProjectionMode::Perspective;
}

} // namespace dcr
