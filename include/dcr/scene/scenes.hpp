#pragma once

#include "dcr/scene/scene.hpp"

#include <array>
#include <optional>
#include <string_view>

namespace dcr {

enum class SceneId {
    ClassicCubes,
    CubeGrid,
    DepthTest,
    LightingShowcase,
    ClippingTest,
    StressTest,
};

[[nodiscard]] std::string_view sceneName(SceneId scene) noexcept;
[[nodiscard]] std::optional<SceneId> parseSceneId(std::string_view value) noexcept;
[[nodiscard]] std::array<SceneId, 6> allSceneIds() noexcept;
[[nodiscard]] Scene makeScene(SceneId scene);

} // namespace dcr
