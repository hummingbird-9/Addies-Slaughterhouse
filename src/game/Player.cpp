// Addie's Slaughterhouse - first-person player controller
#include "Player.hpp"
#include <cmath>

namespace addies {

using namespace hb;

void Player::Spawn(const Vec3& feet) {
    feet_ = feet;
    velocity_ = Vec3(0.0f, 0.0f, 0.0f);
    grounded_ = false;
    bobPhase_ = 0.0f;
    bobAmount_ = 0.0f;
    bobOffset_ = 0.0f;
    stepAccum_ = 0.0f;
}

void Player::Update(float dt, InputManager& input, const std::vector<AABB>& colliders, SpatialAudio& audio,
                    bool allowInput) {
    Vec2 axis = allowInput ? input.MoveAxis() : Vec2(0.0f, 0.0f);
    float yaw = input.Yaw();
    Vec3 forward(-std::sin(yaw), 0.0f, -std::cos(yaw));
    Vec3 right(std::cos(yaw), 0.0f, -std::sin(yaw));
    Vec3 wish = forward * axis.y + right * axis.x;
    if (wish.LengthSq() > 1.0f) wish = wish.Normalized();

    float maxSpeed = input.IsKeyDown("shift") ? 5.1f : 3.6f;
    Vec3 targetVel = wish * maxSpeed;
    float accel = grounded_ ? 16.0f : 5.0f;
    float blend = std::min(1.0f, accel * dt);
    velocity_.x = Lerp(velocity_.x, targetVel.x, blend);
    velocity_.z = Lerp(velocity_.z, targetVel.z, blend);

    if (allowInput && grounded_ && input.WasKeyPressed(" ")) {
        velocity_.y = 6.1f;
        grounded_ = false;
    }
    velocity_.y -= 20.0f * dt;
    if (velocity_.y < -32.0f) velocity_.y = -32.0f;

    Capsule capsule;
    capsule.feet = feet_;
    capsule.radius = radius_;
    capsule.height = height_;
    CollisionResult result = Physics::MoveCapsule(capsule, velocity_ * dt, colliders);
    feet_ = result.position;
    if (result.grounded) {
        if (velocity_.y < 0.0f) velocity_.y = 0.0f;
    } else if (result.contacts > 0 && velocity_.y > 0.0f) {
        velocity_.y = 0.0f;
    }
    grounded_ = result.grounded;

    float horizSpeed = std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z);
    float targetBob = (grounded_ && horizSpeed > 0.4f) ? 1.0f : 0.0f;
    bobAmount_ = Lerp(bobAmount_, targetBob, std::min(1.0f, dt * 8.0f));
    bobPhase_ += dt * (5.5f + horizSpeed * 1.25f) * (bobAmount_ > 0.02f ? 1.0f : 0.0f);
    bobOffset_ = std::sin(bobPhase_ * 2.0f) * 0.032f * bobAmount_;

    if (grounded_ && horizSpeed > 0.6f) {
        stepAccum_ += horizSpeed * dt;
        if (stepAccum_ >= 0.64f) {
            stepAccum_ = 0.0f;
            stepCount_++;
            float pitch = 560.0f + 110.0f * std::sin((float)stepCount_ * 12.9f);
            audio.Play2D(SpatialAudio::NoiseBurst, pitch, 0.12f, 0.42f);
        }
    } else {
        stepAccum_ = 0.42f;
    }
}

Camera Player::MakeCamera(InputManager& input) const {
    Camera cam;
    cam.position = feet_ + Vec3(0.0f, eyeHeight_ + bobOffset_, 0.0f);
    cam.yaw = input.Yaw();
    cam.pitch = input.Pitch();
    cam.fovDeg = 72.0f;
    cam.nearZ = 0.05f;
    cam.farZ = 140.0f;
    return cam;
}

} // namespace addies
