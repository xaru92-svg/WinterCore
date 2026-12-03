#pragma once
#include "SurfaceMesh.h"
#include <cstdint>
namespace wintercore {
struct CollisionSample {
 Vec3 position{};
 Vec3 normal{};
 std::uint8_t surfaceType=0;
};
class GameSurfaceSampler {
public:
 // Casts one vertical collision ray. Returns false for steep/vertical surfaces.
 bool Sample(float x,float y,float originZ,CollisionSample& out) const;
};
}
