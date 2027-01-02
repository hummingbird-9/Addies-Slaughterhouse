#include "CharacterBody.hpp"
#include <cmath>

namespace hb {

void FirstPersonController::Configure(const CharacterConfig& cfg) {
    cfg_ = cfg;
    radius_ = cfg.radius;
    height_ = cfg.standHeight;
    eye_ = cfg.standEye;
}

void FirstPersonController::Spawn(const Vec3& feet) {
    feet_ = feet;
    velocity_ = Vec3(0.0f, 0.0f, 0.0f);
    grounded_ = false;
    seated_ = false;
    crouching_ = false;
    height_ = cfg_.standHeight;
    eye_ = cfg_.standEye;
    bobPhase_ = bobAmount_ = bobOffset_ = stepAccum_ = 0.0f;
    horizontalSpeed_ = 0.0f;
}

void FirstPersonController::SitAt(const Vec3& seatFeet, float eyeOffset) {
    seated_ = true;
    feet_ = seatFeet;
    velocity_ = Vec3(0.0f, 0.0f, 0.0f);
    eye_ = eyeOffset;
    bobOffset_ = 0.0f;
    bobAmount_ = 0.0f;
    horizontalSpeed_ = 0.0f;
    crouching_ = false;
}

void FirstPersonController::StandFrom(const Vec3& feet) {
    seated_ = false;
    feet_ = feet;
    velocity_ = Vec3(0.0f, 0.0f, 0.0f);
    height_ = cfg_.standHeight;
    eye_ = cfg_.standEye;
    grounded_ = true;
}

void FirstPersonController::Update(float dt, InputManager& input, const std::vector<AABB>& colliders,
                                   SpatialAudio* audio, bool allowInput) {
    if (seated_) {
        horizontalSpeed_ = 0.0f;
        return;
    }

    bool wantCrouch = allowInput && input.IsKeyDown("c");
    crouching_ = wantCrouch;
    float targetHeight = crouching_ ? cfg_.crouchHeight : cfg_.standHeight;
    float targetEye = crouching_ ? cfg_.crouchEye : cfg_.standEye;
    float blendShape = std::min(1.0f, dt * 12.0f);
    height_ = Lerp(height_, targetHeight, blendShape);
    eye_ = Lerp(eye_, targetEye, blendShape);

    Vec2 axis = allowInput ? input.MoveAxis() : Vec2(0.0f, 0.0f);
    float yaw = input.Yaw();
    Vec3 forward(-std::sin(yaw), 0.0f, -std::cos(yaw));
    Vec3 right(std::cos(yaw), 0.0f, -std::sin(yaw));
    Vec3 wish = forward * axis.y + right * axis.x;
    if (wish.LengthSq() > 1.0f) wish = wish.Normalized();

    float maxSpeed = cfg_.walkSpeed;
    if (crouching_) maxSpeed = cfg_.crouchSpeed;
    else if (input.IsKeyDown("shift")) maxSpeed = cfg_.runSpeed;
    Vec3 targetVel = wish * maxSpeed;
    float accel = grounded_ ? 16.0f : 5.0f;
    float blend = std::min(1.0f, accel * dt);
    velocity_.x = Lerp(velocity_.x, targetVel.x, blend);
    velocity_.z = Lerp(velocity_.z, targetVel.z, blend);

    if (allowInput && grounded_ && !crouching_ && input.WasKeyPressed(" ")) {
        velocity_.y = cfg_.jumpSpeed;
        grounded_ = false;
    }
    velocity_.y -= cfg_.gravity * dt;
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

    horizontalSpeed_ = std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z);
    float targetBob = (grounded_ && horizontalSpeed_ > 0.4f) ? 1.0f : 0.0f;
    bobAmount_ = Lerp(bobAmount_, targetBob, std::min(1.0f, dt * 8.0f));
    bobPhase_ += dt * (5.5f + horizontalSpeed_ * 1.25f) * (bobAmount_ > 0.02f ? 1.0f : 0.0f);
    bobOffset_ = std::sin(bobPhase_ * 2.0f) * 0.032f * bobAmount_ * (crouching_ ? 0.6f : 1.0f);

    if (grounded_ && horizontalSpeed_ > 0.6f) {
        stepAccum_ += horizontalSpeed_ * dt;
        if (stepAccum_ >= (crouching_ ? 0.5f : 0.64f)) {
            stepAccum_ = 0.0f;
            stepCount_++;
            if (audio) {
                float pitch = 560.0f + 110.0f * std::sin((float)stepCount_ * 12.9f);
                audio->Play2D(SpatialAudio::NoiseBurst, pitch, 0.12f, cfg_.stepVolume * (crouching_ ? 0.35f : 1.0f));
            }
        }
    } else {
        stepAccum_ = 0.42f;
    }
}

Camera FirstPersonController::MakeCamera(InputManager& input) const {
    Camera cam;
    cam.position = feet_ + Vec3(0.0f, eye_ + bobOffset_, 0.0f);
    cam.yaw = input.Yaw();
    cam.pitch = input.Pitch();
    cam.fovDeg = cfg_.fovDeg;
    cam.nearZ = 0.05f;
    cam.farZ = cfg_.farZ;
    return cam;
}

} // namespace hb
