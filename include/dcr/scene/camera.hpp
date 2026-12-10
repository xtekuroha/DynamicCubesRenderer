#pragma once

#include "dcr/math/mat.hpp"

namespace dcr {

enum class ProjectionMode {
    Perspective,
    Orthographic,
};

struct Camera {
    Vec3 position{0.0F, 0.7F, 12.0F};
    float yawRadians{};
    float pitchRadians{};
    float verticalFovRadians{radians(55.0F)};
    float nearPlane{0.1F};
    float farPlane{100.0F};
    float orthographicHalfHeight{6.2F};
    ProjectionMode projection{ProjectionMode::Perspective};

    [[nodiscard]] Vec3 forward() const noexcept;
    [[nodiscard]] Vec3 right() const noexcept;
    [[nodiscard]] Vec3 up() const noexcept;
    [[nodiscard]] Mat4 viewMatrix() const noexcept;
    [[nodiscard]] Mat4 projectionMatrix(float aspect) const noexcept;

    void rotate(float yawDeltaRadians, float pitchDeltaRadians) noexcept;
    void moveLocal(float forwardAmount, float rightAmount, float upAmount) noexcept;
    void lookAt(const Vec3& target) noexcept;
    void toggleProjection() noexcept;
};

} // namespace dcr
