// HummingbirdSRC - ray casting helpers for interaction
#pragma once
#include "../core/Math.hpp"
#include "Collision.hpp"

namespace hb {
namespace Physics {

struct Ray {
    Vec3 origin{0.0f, 0.0f, 0.0f};
    Vec3 direction{0.0f, 0.0f, -1.0f};
};

struct RayHit {
    bool hit = false;
    float distance = 0.0f;
    Vec3 point{0.0f, 0.0f, 0.0f};
    Vec3 normal{0.0f, 0.0f, 1.0f};
};

RayHit RayAABB(const Ray& ray, const AABB& box, float maxDistance);
RayHit RaySphere(const Ray& ray, const Vec3& center, float radius, float maxDistance);

} // namespace Physics
} // namespace hb
