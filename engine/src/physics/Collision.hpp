// HummingbirdSRC - AABB / capsule collision detection and resolution
#pragma once
#include "../core/Math.hpp"
#include <vector>

namespace hb {

struct AABB {
    Vec3 min{-1.0f, -1.0f, -1.0f};
    Vec3 max{1.0f, 1.0f, 1.0f};

    Vec3 Center() const { return (min + max) * 0.5f; }
    Vec3 Size() const { return max - min; }
    AABB Expanded(float amount) const { return AABB{min - Vec3(amount), max + Vec3(amount)}; }

    bool Contains(const Vec3& p) const {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
    }
    bool Intersects(const AABB& o) const {
        return min.x <= o.max.x && max.x >= o.min.x && min.y <= o.max.y && max.y >= o.min.y && min.z <= o.max.z &&
               max.z >= o.min.z;
    }
};

// Upright capsule: `feet` is the bottom point on the ground plane, the
// capsule extends upward by `height`.
struct Capsule {
    Vec3 feet{0.0f, 0.0f, 0.0f};
    float radius = 0.32f;
    float height = 1.72f;
};

struct CollisionResult {
    Vec3 position{0.0f, 0.0f, 0.0f};
    bool grounded = false;
    int contacts = 0;
    Vec3 lastNormal{0.0f, 1.0f, 0.0f};
};

namespace Physics {

// Tests an upright capsule against a box. On overlap returns true and fills
// the contact normal (pointing out of the box toward the capsule) and the
// penetration depth.
bool OverlapCapsuleAABB(const Vec3& feet, float radius, float height, const AABB& box, Vec3& outNormal,
                        float& outPenetration);

// Pushes a capsule out of every overlapping collider (deepest first, iterative).
bool ResolveCapsule(const Vec3& feet, float radius, float height, const std::vector<AABB>& colliders,
                    Vec3& outResolved, bool& outGrounded, Vec3* outNormal = nullptr);

// True when a collider top is within `probe` metres below the capsule.
bool IsGrounded(const Vec3& feet, float radius, float height, const std::vector<AABB>& colliders,
                float probe = 0.05f);

// Moves the capsule by `displacement` and resolves collisions against every
// collider. Sets grounded/contacts on the result.
CollisionResult MoveCapsule(const Capsule& capsule, const Vec3& displacement, const std::vector<AABB>& colliders,
                            int maxIterations = 8);

} // namespace Physics
} // namespace hb
