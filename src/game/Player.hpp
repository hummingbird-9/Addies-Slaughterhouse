// Addie's Slaughterhouse - first-person player controller
#pragma once
#include "hummingbird.hpp"
#include <vector>

namespace addies {

class Player {
public:
    void Spawn(const hb::Vec3& feet);
    void Update(float dt, hb::InputManager& input, const std::vector<hb::AABB>& colliders, hb::SpatialAudio& audio,
                bool allowInput);
    hb::Camera MakeCamera(hb::InputManager& input) const;

    hb::Vec3 Feet() const { return feet_; }
    bool Grounded() const { return grounded_; }

private:
    hb::Vec3 feet_{0.0f, 0.0f, 6.2f};
    hb::Vec3 velocity_{0.0f, 0.0f, 0.0f};
    float radius_ = 0.32f;
    float height_ = 1.72f;
    float eyeHeight_ = 1.62f;
    bool grounded_ = false;
    float bobPhase_ = 0.0f;
    float bobAmount_ = 0.0f;
    float bobOffset_ = 0.0f;
    float stepAccum_ = 0.0f;
    int stepCount_ = 0;
};

} // namespace addies
