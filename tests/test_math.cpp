#include "test_harness.hpp"

#include "dcr/math/mat.hpp"
#include "dcr/math/vec.hpp"
#include "dcr/scene/camera.hpp"

#include <cmath>
#include <optional>

using namespace dcr;

DCR_TEST_CASE(vector_operations_cover_basic_algebra) {
    const Vec3 a{1.0F, 2.0F, 3.0F};
    const Vec3 b{-2.0F, 4.0F, 1.0F};
    DCR_CHECK_NEAR(dot(a, b), 9.0, 1.0e-6);
    const Vec3 crossProduct = cross(a, b);
    DCR_CHECK_NEAR(crossProduct.x, -10.0, 1.0e-6);
    DCR_CHECK_NEAR(crossProduct.y, -7.0, 1.0e-6);
    DCR_CHECK_NEAR(crossProduct.z, 8.0, 1.0e-6);
    DCR_CHECK_NEAR(length(Vec3{3.0F, 4.0F, 0.0F}), 5.0, 1.0e-6);
    DCR_CHECK_NEAR(length(Vec2{3.0F, 4.0F}), 5.0, 1.0e-6);
}

DCR_TEST_CASE(normalization_rejects_zero_without_dividing_by_zero) {
    DCR_CHECK(!normalized(Vec3{}).has_value());
    DCR_CHECK(!normalized(Vec2{}).has_value());
    const Vec3 fallback = normalizeOr(Vec3{}, {0.0F, 1.0F, 0.0F});
    DCR_CHECK_NEAR(fallback.x, 0.0, 1.0e-6);
    DCR_CHECK_NEAR(fallback.y, 1.0, 1.0e-6);
    const Vec3 unit = normalizeOr({9.0F, 0.0F, 0.0F});
    DCR_CHECK_NEAR(length(unit), 1.0, 1.0e-6);
}

DCR_TEST_CASE(matrix_multiplication_uses_column_vector_order) {
    const Mat4 translationMatrix = translation({3.0F, 0.0F, 0.0F});
    const Mat4 scaleMatrix = scaling({2.0F, 2.0F, 2.0F});
    const Vec3 scaledThenMoved = (translationMatrix * scaleMatrix).transformPoint({1.0F, 0.0F, 0.0F});
    DCR_CHECK_NEAR(scaledThenMoved.x, 5.0, 1.0e-6);
    const Vec3 movedThenScaled = (scaleMatrix * translationMatrix).transformPoint({1.0F, 0.0F, 0.0F});
    DCR_CHECK_NEAR(movedThenScaled.x, 8.0, 1.0e-6);
}

DCR_TEST_CASE(axis_rotations_follow_right_hand_rule) {
    const Vec3 rotatedX = rotationX(radians(90.0F)).transformPoint({0.0F, 1.0F, 0.0F});
    DCR_CHECK_NEAR(rotatedX.y, 0.0, 1.0e-5);
    DCR_CHECK_NEAR(rotatedX.z, 1.0, 1.0e-5);

    const Vec3 rotatedY = rotationY(radians(90.0F)).transformPoint({0.0F, 0.0F, 1.0F});
    DCR_CHECK_NEAR(rotatedY.x, 1.0, 1.0e-5);
    DCR_CHECK_NEAR(rotatedY.z, 0.0, 1.0e-5);

    const Vec3 rotatedZ = rotationZ(radians(90.0F)).transformPoint({1.0F, 0.0F, 0.0F});
    DCR_CHECK_NEAR(rotatedZ.x, 0.0, 1.0e-5);
    DCR_CHECK_NEAR(rotatedZ.y, 1.0, 1.0e-5);
}

DCR_TEST_CASE(rotation_wraps_and_matrix_round_trip_is_stable) {
    const Vec3 start{1.0F, -2.0F, 0.5F};
    const Mat4 rotation = rotationEulerXYZ({radians(25.0F), radians(-40.0F), radians(70.0F)});
    const Vec3 rotated = rotation.transformPoint(start);
    const Vec3 restored = rotation.transposed().transformPoint(rotated);
    DCR_CHECK_NEAR(restored.x, start.x, 1.0e-4);
    DCR_CHECK_NEAR(restored.y, start.y, 1.0e-4);
    DCR_CHECK_NEAR(restored.z, start.z, 1.0e-4);
}

DCR_TEST_CASE(mat3_inverse_and_nonuniform_normal_matrix) {
    const Mat3 matrix{{2.0F, 0.5F, 0.0F, 0.0F, 3.0F, 0.25F, 0.0F, 0.0F, 4.0F}};
    const auto inverseMatrix = inverse(matrix);
    DCR_CHECK(inverseMatrix.has_value());
    const Mat3 product = matrix * *inverseMatrix;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            DCR_CHECK_NEAR(product(row, column), row == column ? 1.0 : 0.0, 1.0e-5);
        }
    }

    const Mat4 model = scaling({2.0F, 1.0F, 0.5F});
    const Vec3 tangent = normalizeOr({1.0F, -1.0F, 0.0F});
    const Vec3 normal = normalizeOr({1.0F, 1.0F, 0.0F});
    const Vec3 transformedTangent = normalizeOr(model.transformVector(tangent));
    const Vec3 transformedNormal = normalizeOr(normalMatrix(model) * normal);
    DCR_CHECK_NEAR(dot(transformedTangent, transformedNormal), 0.0, 1.0e-5);
}

DCR_TEST_CASE(perspective_maps_near_and_far_depths_to_ndc_range) {
    const Mat4 projection = perspective(radians(60.0F), 16.0F / 9.0F, 0.1F, 100.0F);
    const Vec4 nearClip = projection * Vec4{0.0F, 0.0F, -0.1F, 1.0F};
    const Vec4 farClip = projection * Vec4{0.0F, 0.0F, -100.0F, 1.0F};
    DCR_CHECK_NEAR(nearClip.z / nearClip.w, -1.0, 1.0e-4);
    DCR_CHECK_NEAR(farClip.z / farClip.w, 1.0, 1.0e-4);
    DCR_CHECK_NEAR(nearClip.w, 0.1, 1.0e-6);
}

DCR_TEST_CASE(orthographic_projection_and_look_at_are_well_formed) {
    const Mat4 projection = orthographic(5.0F, 16.0F / 9.0F, 0.1F, 200.0F);
    const Vec4 nearClip = projection * Vec4{0.0F, 0.0F, -0.1F, 1.0F};
    const Vec4 farClip = projection * Vec4{0.0F, 0.0F, -200.0F, 1.0F};
    DCR_CHECK_NEAR(nearClip.z, -1.0, 1.0e-5);
    DCR_CHECK_NEAR(farClip.z, 1.0, 1.0e-5);

    const Vec3 target{1.0F, 2.0F, -3.0F};
    const Vec3 eye{4.0F, 5.0F, 6.0F};
    const Vec3 cameraSpace = lookAt(eye, target, {0.0F, 1.0F, 0.0F}).transformPoint(target);
    DCR_CHECK_NEAR(cameraSpace.x, 0.0, 1.0e-4);
    DCR_CHECK_NEAR(cameraSpace.y, 0.0, 1.0e-4);
    DCR_CHECK(cameraSpace.z < 0.0F);
}

DCR_TEST_CASE(camera_basis_stays_orthonormal_after_extreme_pitch) {
    Camera camera{};
    camera.rotate(radians(37.0F), radians(1000.0F));
    const Vec3 forward = camera.forward();
    const Vec3 right = camera.right();
    const Vec3 up = camera.up();
    DCR_CHECK_NEAR(length(forward), 1.0, 1.0e-5);
    DCR_CHECK_NEAR(length(right), 1.0, 1.0e-5);
    DCR_CHECK_NEAR(length(up), 1.0, 1.0e-5);
    DCR_CHECK_NEAR(dot(forward, right), 0.0, 1.0e-5);
    DCR_CHECK_NEAR(dot(forward, up), 0.0, 1.0e-5);
    DCR_CHECK_NEAR(dot(right, up), 0.0, 1.0e-5);
    DCR_CHECK(std::abs(forward.y) < 1.0F);
}

DCR_TEST_CASE(degenerate_matrix_inputs_fail_safely) {
    DCR_CHECK(!inverse(Mat3{{0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F}}).has_value());
    const Mat4 invalidPerspective = perspective(radians(60.0F), 0.0F, 0.1F, 1.0F);
    const Vec4 transformed = invalidPerspective * Vec4{1.0F, 2.0F, 3.0F, 1.0F};
    DCR_CHECK_NEAR(transformed.w, 1.0, 1.0e-6);
}
