#include "VehicleBody.hpp"
#include <cmath>

namespace hb {

void VehicleBody::Reset(const Vec3& pos, float headingRad) {
    position = pos;
    heading = headingRad;
    speed = 0.0f;
    steer = 0.0f;
    wheelSpin = 0.0f;
}

void VehicleBody::Update(float dt, float throttle, float steerInput, float handbrake) {
    throttle = Clampf(throttle, -1.0f, 1.0f);
    steerInput = Clampf(steerInput, -1.0f, 1.0f);
    if (throttle > 0.01f) {
        speed += throttle * cfg_.accel * dt;
    } else if (throttle < -0.01f) {
        speed -= (speed > 0.1f ? cfg_.brakeDecel : cfg_.accel * 0.6f) * (-throttle) * dt;
    } else {
        float dragDecel = cfg_.coastDrag + std::fabs(speed) * cfg_.drag;
        if (std::fabs(speed) <= dragDecel * dt) speed = 0.0f;
        else speed -= (speed > 0.0f ? 1.0f : -1.0f) * dragDecel * dt;
    }
    if (handbrake > 0.01f) {
        float decel = cfg_.brakeDecel * 1.2f * handbrake * dt;
        if (std::fabs(speed) <= decel) speed = 0.0f;
        else speed -= (speed > 0.0f ? 1.0f : -1.0f) * decel;
    }
    speed = Clampf(speed, -cfg_.maxSpeed * 0.35f, cfg_.maxSpeed);

    float targetSteer = steerInput * cfg_.maxSteerRad;
    steer = Lerp(steer, targetSteer, std::min(1.0f, cfg_.steerRate * dt));

    float yawRate = (std::fabs(speed) > 0.05f) ? (speed / cfg_.wheelBase) * std::tan(steer) : 0.0f;
    heading += yawRate * dt;
    position += Forward() * (speed * dt);
    wheelSpin += (speed * dt) / cfg_.wheelRadius;
}

Mat4 VehicleBody::BodyMatrix() const {
    return Mat4::Translation(position) * Mat4::RotationY(heading);
}

} // namespace hb
