#pragma once
#include "../core/Math.hpp"

namespace hb {

class SpringDamper {
public:
    float Update(float target, float stiffness, float damping, float dt) {
        float acc = (target - value) * stiffness - velocity * damping;
        velocity += acc * dt;
        value += velocity * dt;
        return value;
    }
    void Reset() { value = 0.0f; velocity = 0.0f; }
    float value = 0.0f;
    float velocity = 0.0f;
};

struct VehicleConfig {
    float wheelBase = 2.8f;
    float maxSpeed = 26.0f;
    float accel = 10.0f;
    float brakeDecel = 22.0f;
    float coastDrag = 1.6f;
    float maxSteerRad = 0.55f;
    float steerRate = 3.2f;
    float wheelRadius = 0.34f;
    float drag = 0.02f;
};

// Arcade car/bus physics: throttle, brake, steering, heading and wheel spin.
// Models are authored facing +Z so BodyMatrix() can place them directly.
class VehicleBody {
public:
    void Configure(const VehicleConfig& cfg) { cfg_ = cfg; }
    void Reset(const Vec3& pos, float headingRad);
    void Update(float dt, float throttle, float steerInput, float handbrake = 0.0f);

    Vec3 Forward() const { return Vec3(std::sin(heading), 0.0f, std::cos(heading)); }
    Vec3 Right() const { return Vec3(-std::cos(heading), 0.0f, std::sin(heading)); }
    Mat4 BodyMatrix() const;
    float Speed() const { return speed; }

    Vec3 position{0.0f, 0.0f, 0.0f};
    float heading = 0.0f;
    float speed = 0.0f;
    float steer = 0.0f;
    float wheelSpin = 0.0f;

private:
    VehicleConfig cfg_;
};

} // namespace hb
