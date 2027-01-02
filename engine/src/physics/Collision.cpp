// HummingbirdSRC - AABB / capsule collision detection and resolution
#include "Collision.hpp"
#include <cmath>

namespace hb {
namespace Physics {

namespace {

// Closest-point test between the capsule's vertical axis segment and the box.
bool CapsuleAABB(const Vec3& feet, float radius, float height, const AABB& box, Vec3& outNormal,
                 float& outPenetration) {
    float s0 = feet.y + radius;
    float s1 = feet.y + std::max(height - radius, radius);

    // Closest point on the box to the vertical segment (feet.x, *, feet.z).
    float qx = Clampf(feet.x, box.min.x, box.max.x);
    float qz = Clampf(feet.z, box.min.z, box.max.z);
    float segY, qy;
    if (s1 < box.min.y) {
        segY = s1;
        qy = box.min.y;
    } else if (s0 > box.max.y) {
        segY = s0;
        qy = box.max.y;
    } else {
        // The segment overlaps the box vertically: closest points share a y.
        segY = Clampf(box.min.y, s0, s1);
        qy = segY;
    }

    Vec3 segPoint(feet.x, segY, feet.z);
    Vec3 boxPoint(qx, qy, qz);
    Vec3 d = segPoint - boxPoint;
    float distSq = d.LengthSq();

    if (distSq >= radius * radius) return false;

    if (distSq > 1e-10f) {
        float dist = std::sqrt(distSq);
        outNormal = d / dist;
        outPenetration = radius - dist;
        return true;
    }

    // The capsule axis is inside the box. Push out along the least-penetrating
    // face (including up through the top and down through the bottom).
    float candidates[6] = {
        segPoint.x - box.min.x + radius, // -X
        box.max.x - segPoint.x + radius, // +X
        segPoint.z - box.min.z + radius, // -Z
        box.max.z - segPoint.z + radius, // +Z
        box.max.y - feet.y,              // +Y (lift the whole capsule onto the box top)
        feet.y + height - box.min.y      // -Y
    };
    const Vec3 normals[6] = {{-1, 0, 0}, {1, 0, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, -1, 0}};
    int best = 0;
    for (int i = 1; i < 6; ++i) {
        if (candidates[i] < candidates[best]) best = i;
    }
    outNormal = normals[best];
    outPenetration = std::max(candidates[best], 0.0f);
    return true;
}

} // namespace

bool OverlapCapsuleAABB(const Vec3& feet, float radius, float height, const AABB& box, Vec3& outNormal,
                        float& outPenetration) {
    return CapsuleAABB(feet, radius, height, box, outNormal, outPenetration);
}

bool ResolveCapsule(const Vec3& feet, float radius, float height, const std::vector<AABB>& colliders,
                    Vec3& outResolved, bool& outGrounded, Vec3* outNormal) {
    Vec3 pos = feet;
    bool grounded = false;
    Vec3 lastNormal(0.0f, 1.0f, 0.0f);
    bool hadContact = false;

    for (int iter = 0; iter < 8; ++iter) {
        float deepest = 0.0f;
        Vec3 bestNormal(0.0f, 1.0f, 0.0f);
        for (const AABB& box : colliders) {
            Vec3 n;
            float pen = 0.0f;
            if (CapsuleAABB(pos, radius, height, box, n, pen) && pen > deepest) {
                deepest = pen;
                bestNormal = n;
            }
        }
        if (deepest <= 0.0f) break;
        pos += bestNormal * (deepest + 1e-4f);
        lastNormal = bestNormal;
        hadContact = true;
        if (bestNormal.y > 0.6f) grounded = true;
    }

    if (!grounded) grounded = IsGrounded(pos, radius, height, colliders, 0.05f);
    outResolved = pos;
    outGrounded = grounded;
    if (outNormal) *outNormal = lastNormal;
    return hadContact;
}

bool IsGrounded(const Vec3& feet, float radius, float height, const std::vector<AABB>& colliders, float probe) {
    Vec3 probeFeet = feet - Vec3(0.0f, probe, 0.0f);
    for (const AABB& box : colliders) {
        Vec3 n;
        float pen = 0.0f;
        if (CapsuleAABB(probeFeet, radius, height, box, n, pen) && n.y > 0.6f) return true;
    }
    return false;
}

CollisionResult MoveCapsule(const Capsule& capsule, const Vec3& displacement, const std::vector<AABB>& colliders,
                            int /*maxIterations*/) {
    CollisionResult result;
    Vec3 target = capsule.feet + displacement;
    bool grounded = false;
    Vec3 pos = target;
    for (int iter = 0; iter < 8; ++iter) {
        float deepest = 0.0f;
        Vec3 bestNormal(0.0f, 1.0f, 0.0f);
        for (const AABB& box : colliders) {
            Vec3 n;
            float pen = 0.0f;
            if (CapsuleAABB(pos, capsule.radius, capsule.height, box, n, pen) && pen > deepest) {
                deepest = pen;
                bestNormal = n;
            }
        }
        if (deepest <= 0.0f) break;
        pos += bestNormal * (deepest + 1e-4f);
        if (bestNormal.y > 0.6f) grounded = true;
        result.contacts++;
        result.lastNormal = bestNormal;
    }
    if (!grounded) grounded = IsGrounded(pos, capsule.radius, capsule.height, colliders, 0.05f);
    result.position = pos;
    result.grounded = grounded;
    return result;
}

} // namespace Physics
} // namespace hb
