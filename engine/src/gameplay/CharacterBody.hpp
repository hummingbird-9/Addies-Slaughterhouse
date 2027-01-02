#pragma once
#include "../audio/SpatialAudio.hpp"
#include "../core/InputManager.hpp"
#include "../physics/Collision.hpp"
#include <vector>

namespace hb {

struct CharacterConfig {
    float radius = 0.32f;
    float standHeight = 1.72f;
    float crouchHeight = 1.02f;
    float standEye = 1.62f;
    float crouchEye = 0.92f;
    float walkSpeed = 3.4f;
    float runSpeed = 5.0f;
    float crouchSpeed = 1.8f;
    float jumpSpeed = 6.1f;
    float gravity = 20.0f;
    float stepVolume = 0.40f;
    float fovDeg = 72.0f;
    float farZ = 140.0f;
};

// First-person capsule character: walk, run (Shift), jump (Space), crouch (hold C)
// and sit at a spot (used by the bus seats). Camera bobs and footsteps are built in.
class FirstPersonController {
public:
    void Configure(const CharacterConfig& cfg);
    void Spawn(const Vec3& feet);
    void SitAt(const Vec3& seatFeet, float eyeOffset);
    void StandFrom(const Vec3& feet);
    void Update(float dt, InputManager& input, const std::vector<AABB>& colliders, SpatialAudio* audio, bool allowInput);
    Camera MakeCamera(InputManager& input) const;

    Vec3 Feet() const { return feet_; }
    Vec3 Eye() const { return feet_ + Vec3(0.0f, eye_, 0.0f); }
    bool Grounded() const { return grounded_; }
    bool Crouching() const { return crouching_; }
    bool Seated() const { return seated_; }
    float Speed() const { return horizontalSpeed_; }
    CharacterConfig& Config() { return cfg_; }

private:
    CharacterConfig cfg_;
    Vec3 feet_{0.0f, 0.0f, 0.0f};
    Vec3 velocity_{0.0f, 0.0f, 0.0f};
    float radius_ = 0.32f;
    float height_ = 1.72f;
    float eye_ = 1.62f;
    bool grounded_ = false;
    bool crouching_ = false;
    bool seated_ = false;
    float bobPhase_ = 0.0f;
    float bobAmount_ = 0.0f;
    float bobOffset_ = 0.0f;
    float stepAccum_ = 0.0f;
    int stepCount_ = 0;
    float horizontalSpeed_ = 0.0f;
};

} // namespace hb
