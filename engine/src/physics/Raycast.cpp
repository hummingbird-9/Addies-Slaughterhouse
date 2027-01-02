// HummingbirdSRC - ray casting helpers for interaction
#include "Raycast.hpp"
#include <cmath>

namespace hb {
namespace Physics {

RayHit RayAABB(const Ray& ray, const AABB& box, float maxDistance) {
    RayHit result;
    Vec3 d = ray.direction;
    Vec3 o = ray.origin;
    float tmin = 0.0f;
    float tmax = maxDistance;
    Vec3 normal(0.0f, 0.0f, 0.0f);

    for (int axis = 0; axis < 3; ++axis) {
        float origin = axis == 0 ? o.x : (axis == 1 ? o.y : o.z);
        float dir = axis == 0 ? d.x : (axis == 1 ? d.y : d.z);
        float bmin = axis == 0 ? box.min.x : (axis == 1 ? box.min.y : box.min.z);
        float bmax = axis == 0 ? box.max.x : (axis == 1 ? box.max.y : box.max.z);
        if (std::fabs(dir) < 1e-8f) {
            if (origin < bmin || origin > bmax) return result;
            continue;
        }
        float t1 = (bmin - origin) / dir;
        float t2 = (bmax - origin) / dir;
        float sign = -1.0f;
        if (t1 > t2) {
            float tmp = t1;
            t1 = t2;
            t2 = tmp;
            sign = 1.0f;
        }
        if (t1 > tmin) {
            tmin = t1;
            normal = Vec3(0.0f, 0.0f, 0.0f);
            if (axis == 0) normal.x = sign;
            else if (axis == 1) normal.y = sign;
            else normal.z = sign;
        }
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return result;
    }
    if (tmin < 0.0f || tmin > maxDistance) return result;
    result.hit = true;
    result.distance = tmin;
    result.point = o + d * tmin;
    result.normal = normal.LengthSq() > 0.5f ? normal : -d.Normalized();
    return result;
}

RayHit RaySphere(const Ray& ray, const Vec3& center, float radius, float maxDistance) {
    RayHit result;
    Vec3 oc = ray.origin - center;
    Vec3 d = ray.direction.Normalized();
    float b = oc.Dot(d);
    float c = oc.Dot(oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return result;
    float t = -b - std::sqrt(disc);
    if (t < 0.0f) t = -b + std::sqrt(disc);
    if (t < 0.0f || t > maxDistance) return result;
    result.hit = true;
    result.distance = t;
    result.point = ray.origin + d * t;
    result.normal = (result.point - center).Normalized();
    return result;
}

} // namespace Physics
} // namespace hb
