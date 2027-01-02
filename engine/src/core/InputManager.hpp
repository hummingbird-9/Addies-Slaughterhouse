// HummingbirdSRC - input manager (pointer lock, mouse look, keyboard)
#pragma once
#include "Math.hpp"
#include <emscripten/html5.h>
#include <functional>
#include <string>
#include <unordered_set>

namespace hb {

// Handles browser input through Emscripten's HTML5 API:
//  - a direct 'click' listener on the WebGL canvas requests pointer lock,
//  - 'mousemove' (movementX/movementY) drives first-person yaw/pitch while
//    `document.pointerLockElement === canvas`,
//  - keyboard state with edge-triggered presses and a key interceptor so the
//    dialogue system can consume ArrowUp/ArrowDown/Enter first.
class InputManager {
public:
    bool Init(const char* canvasSelector = "#canvas");
    void Shutdown();

    void SetEnabled(bool enabled) { enabled_ = enabled; }
    bool IsEnabled() const { return enabled_; }
    void SetKeyInterceptor(std::function<bool(const std::string&)> fn) { keyInterceptor_ = std::move(fn); }
    void SetOnLockChange(std::function<void(bool)> fn) { onLockChange_ = std::move(fn); }
    bool IsLocked() const { return locked_; }
    bool HadLockError() const { return lockError_; }
    void ClearLockError() { lockError_ = false; }

    void RequestPointerLock();
    void ExitPointerLock();

    bool IsKeyDown(const std::string& key) const;
    bool WasKeyPressed(const std::string& key) const;
    Vec2 MoveAxis() const; // x = right(+)/left(-), y = forward(+)/back(-)

    float Yaw() const { return yaw_; }
    float Pitch() const { return pitch_; }
    void SetOrientation(float yaw, float pitch) { yaw_ = yaw; pitch_ = Clampf(pitch, -pitchLimit_, pitchLimit_); }
    void SetSensitivity(float s) { sensitivity_ = s; }
    void SetPitchLimit(float radians) { pitchLimit_ = radians; }
    void LookBy(float dx, float dy);

    void EndFrame();

    static std::string NormalizeKey(const char* key);

private:
    static bool OnKeyDown(int eventType, const EmscriptenKeyboardEvent* e, void* userData);
    static bool OnKeyUp(int eventType, const EmscriptenKeyboardEvent* e, void* userData);
    static bool OnMouseMove(int eventType, const EmscriptenMouseEvent* e, void* userData);
    static bool OnClick(int eventType, const EmscriptenMouseEvent* e, void* userData);
    static bool OnPointerLockChange(int eventType, const EmscriptenPointerlockChangeEvent* e, void* userData);
    static bool OnPointerLockError(int eventType, const void* e, void* userData);

    std::string canvasSelector_ = "#canvas";
    std::unordered_set<std::string> down_;
    std::unordered_set<std::string> pressed_;
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float sensitivity_ = 0.0022f;
    float pitchLimit_ = 1.45f;
    bool enabled_ = true;
    bool locked_ = false;
    bool lockError_ = false;
    bool initialized_ = false;
    std::function<bool(const std::string&)> keyInterceptor_;
    std::function<void(bool)> onLockChange_;
};

} // namespace hb
