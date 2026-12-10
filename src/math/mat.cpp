#include "dcr/math/mat.hpp"

#include <cmath>

namespace dcr {
namespace {

[[nodiscard]] bool finiteNonZero(float value) noexcept {
    return std::isfinite(value) && std::abs(value) > kEpsilon;
}

} // namespace

std::optional<Mat3> inverse(const Mat3& matrix, float epsilon) noexcept {
    const float determinant = matrix.determinant();
    if (!std::isfinite(determinant) || std::abs(determinant) <= epsilon) {
        return std::nullopt;
    }

    const float inverseDeterminant = 1.0F / determinant;
    Mat3 result{};
    result(0, 0) = (matrix(1, 1) * matrix(2, 2) - matrix(1, 2) * matrix(2, 1)) * inverseDeterminant;
    result(0, 1) = (matrix(0, 2) * matrix(2, 1) - matrix(0, 1) * matrix(2, 2)) * inverseDeterminant;
    result(0, 2) = (matrix(0, 1) * matrix(1, 2) - matrix(0, 2) * matrix(1, 1)) * inverseDeterminant;
    result(1, 0) = (matrix(1, 2) * matrix(2, 0) - matrix(1, 0) * matrix(2, 2)) * inverseDeterminant;
    result(1, 1) = (matrix(0, 0) * matrix(2, 2) - matrix(0, 2) * matrix(2, 0)) * inverseDeterminant;
    result(1, 2) = (matrix(0, 2) * matrix(1, 0) - matrix(0, 0) * matrix(1, 2)) * inverseDeterminant;
    result(2, 0) = (matrix(1, 0) * matrix(2, 1) - matrix(1, 1) * matrix(2, 0)) * inverseDeterminant;
    result(2, 1) = (matrix(0, 1) * matrix(2, 0) - matrix(0, 0) * matrix(2, 1)) * inverseDeterminant;
    result(2, 2) = (matrix(0, 0) * matrix(1, 1) - matrix(0, 1) * matrix(1, 0)) * inverseDeterminant;
    return result;
}

Mat3 normalMatrix(const Mat4& model, float epsilon) noexcept {
    const Mat3 linear{{{model(0, 0), model(0, 1), model(0, 2), model(1, 0), model(1, 1), model(1, 2), model(2, 0),
                        model(2, 1), model(2, 2)}}};
    const auto inverseLinear = inverse(linear, epsilon);
    return inverseLinear.has_value() ? inverseLinear->transposed() : Mat3::identity();
}

Mat4 Mat4::transposed() const noexcept {
    Mat4 result{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            result(row, column) = operator()(column, row);
        }
    }
    return result;
}

Mat4 operator*(const Mat4& lhs, const Mat4& rhs) noexcept {
    Mat4 result{};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0F;
            for (int inner = 0; inner < 4; ++inner) {
                sum += lhs(row, inner) * rhs(inner, column);
            }
            result(row, column) = sum;
        }
    }
    return result;
}

Mat4 translation(const Vec3& offset) noexcept {
    Mat4 result = Mat4::identity();
    result(0, 3) = offset.x;
    result(1, 3) = offset.y;
    result(2, 3) = offset.z;
    return result;
}

Mat4 scaling(const Vec3& scale) noexcept {
    Mat4 result = Mat4::identity();
    result(0, 0) = scale.x;
    result(1, 1) = scale.y;
    result(2, 2) = scale.z;
    return result;
}

Mat4 rotationX(float angleRadians) noexcept {
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    Mat4 result = Mat4::identity();
    result(1, 1) = cosine;
    result(1, 2) = -sine;
    result(2, 1) = sine;
    result(2, 2) = cosine;
    return result;
}

Mat4 rotationY(float angleRadians) noexcept {
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    Mat4 result = Mat4::identity();
    result(0, 0) = cosine;
    result(0, 2) = sine;
    result(2, 0) = -sine;
    result(2, 2) = cosine;
    return result;
}

Mat4 rotationZ(float angleRadians) noexcept {
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    Mat4 result = Mat4::identity();
    result(0, 0) = cosine;
    result(0, 1) = -sine;
    result(1, 0) = sine;
    result(1, 1) = cosine;
    return result;
}

Mat4 rotationEulerXYZ(const Vec3& anglesRadians) noexcept {
    return rotationZ(anglesRadians.z) * rotationY(anglesRadians.y) * rotationX(anglesRadians.x);
}

Mat3 rotation3X(float angleRadians) noexcept {
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    return {{1.0F, 0.0F, 0.0F, 0.0F, cosine, -sine, 0.0F, sine, cosine}};
}

Mat3 rotation3Y(float angleRadians) noexcept {
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    return {{cosine, 0.0F, sine, 0.0F, 1.0F, 0.0F, -sine, 0.0F, cosine}};
}

Mat3 rotation3Z(float angleRadians) noexcept {
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    return {{cosine, -sine, 0.0F, sine, cosine, 0.0F, 0.0F, 0.0F, 1.0F}};
}

Mat3 rotation3EulerXYZ(const Vec3& anglesRadians) noexcept {
    return rotation3Z(anglesRadians.z) * rotation3Y(anglesRadians.y) * rotation3X(anglesRadians.x);
}

Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) noexcept {
    const Vec3 forward = normalizeOr(target - eye, {0.0F, 0.0F, -1.0F});
    const Vec3 right = normalizeOr(cross(forward, up), {1.0F, 0.0F, 0.0F});
    const Vec3 cameraUp = cross(right, forward);

    Mat4 result = Mat4::identity();
    result(0, 0) = right.x;
    result(0, 1) = right.y;
    result(0, 2) = right.z;
    result(0, 3) = -dot(right, eye);
    result(1, 0) = cameraUp.x;
    result(1, 1) = cameraUp.y;
    result(1, 2) = cameraUp.z;
    result(1, 3) = -dot(cameraUp, eye);
    result(2, 0) = -forward.x;
    result(2, 1) = -forward.y;
    result(2, 2) = -forward.z;
    result(2, 3) = dot(forward, eye);
    return result;
}

Mat4 perspective(float verticalFovRadians, float aspect, float nearPlane, float farPlane) noexcept {
    if (!finiteNonZero(aspect) || !finiteNonZero(nearPlane) || !finiteNonZero(farPlane) || farPlane <= nearPlane) {
        return Mat4::identity();
    }

    const float focalLength = 1.0F / std::tan(verticalFovRadians * 0.5F);
    const float depthScale = (farPlane + nearPlane) / (nearPlane - farPlane);
    const float depthOffset = (2.0F * farPlane * nearPlane) / (nearPlane - farPlane);

    Mat4 result{};
    result(0, 0) = focalLength / aspect;
    result(1, 1) = focalLength;
    result(2, 2) = depthScale;
    result(2, 3) = depthOffset;
    result(3, 2) = -1.0F;
    return result;
}

Mat4 orthographic(float left, float right, float bottom, float top, float nearPlane, float farPlane) noexcept {
    const float width = right - left;
    const float height = top - bottom;
    const float depth = farPlane - nearPlane;
    if (!finiteNonZero(width) || !finiteNonZero(height) || !finiteNonZero(depth)) {
        return Mat4::identity();
    }

    Mat4 result = Mat4::identity();
    result(0, 0) = 2.0F / width;
    result(1, 1) = 2.0F / height;
    result(2, 2) = -2.0F / depth;
    result(0, 3) = -(right + left) / width;
    result(1, 3) = -(top + bottom) / height;
    result(2, 3) = -(farPlane + nearPlane) / depth;
    return result;
}

Mat4 orthographic(float verticalHalfHeight, float aspect, float nearPlane, float farPlane) noexcept {
    if (!finiteNonZero(aspect) || !finiteNonZero(verticalHalfHeight)) {
        return Mat4::identity();
    }
    const float halfWidth = verticalHalfHeight * aspect;
    return orthographic(-halfWidth, halfWidth, -verticalHalfHeight, verticalHalfHeight, nearPlane, farPlane);
}

} // namespace dcr
