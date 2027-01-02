#pragma once
#include <cmath>

namespace hb {
namespace Easing {

inline float Clamp01(float t) { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
inline float InQuad(float t) { t = Clamp01(t); return t * t; }
inline float OutQuad(float t) { t = Clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t); }
inline float InOutQuad(float t) {
    t = Clamp01(t);
    return t < 0.5f ? 2.0f * t * t : 1.0f - 0.5f * (2.0f - 2.0f * t) * (2.0f - 2.0f * t);
}
inline float InCubic(float t) { t = Clamp01(t); return t * t * t; }
inline float OutCubic(float t) { t = Clamp01(t); float u = 1.0f - t; return 1.0f - u * u * u; }
inline float InOutCubic(float t) {
    t = Clamp01(t);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - 0.5f * std::pow(2.0f - 2.0f * t, 3.0f);
}
inline float OutBack(float t) {
    t = Clamp01(t);
    const float c1 = 1.70158f, c3 = c1 + 1.0f;
    float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}
inline float OutBounce(float t) {
    t = Clamp01(t);
    const float n1 = 7.5625f, d1 = 2.75f;
    if (t < 1.0f / d1) return n1 * t * t;
    if (t < 2.0f / d1) { t -= 1.5f / d1; return n1 * t * t + 0.75f; }
    if (t < 2.5f / d1) { t -= 2.25f / d1; return n1 * t * t + 0.9375f; }
    t -= 2.625f / d1;
    return n1 * t * t + 0.984375f;
}
inline float Smooth(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }

} // namespace Easing
} // namespace hb
