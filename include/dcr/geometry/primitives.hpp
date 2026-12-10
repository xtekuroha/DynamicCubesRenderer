#pragma once

#include "dcr/geometry/mesh.hpp"

#include <memory>

namespace dcr {

[[nodiscard]] std::shared_ptr<const Mesh> makeCubeMesh();
[[nodiscard]] std::shared_ptr<const Mesh> makeOctahedronMesh();

} // namespace dcr
