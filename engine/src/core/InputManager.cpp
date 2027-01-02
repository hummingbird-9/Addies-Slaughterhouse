// HummingbirdSRC - input manager implementation
#include "InputManager.hpp"
#include <algorithm>
#include <cstdio>
#include <emscripten.h>

namespace hb {

std::string InputManager::NormalizeKey(const char* key) {
    if (!key) return std::string();
    std::string k(key);
    for (char& c : k) {
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    if (k == "numpadenter") k = "enter";
    if (k == "esc") k = "escape";
    return k;
}

bool InputManager::Init(const char* canvasSelector) {
    canvasSelector_ = canvasSelector ? canvasSelector : "#canvas";
    EMSCRIPTEN_RESULT r1 = emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, EM_TRUE, OnKeyDown);
    EMSCRIPTEN_RESULT r2 = emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, EM_TRUE, OnKeyUp);
    EMSCRIPTEN_RESULT r3 = emscripten_set_mousemove_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, this, EM_TRUE, OnMouseMove);
    EMSCRIPTEN_RESULT r4 = emscripten_set_click_callback(canvasSelector_.c_str(), this, EM_TRUE, OnClick);
    EMSCRIPTEN_RESULT r5 = emscripten_set_pointerlockchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, this, EM_TRUE,
                                                                     OnPointerLockChange);
    EMSCRIPTEN_RESULT r6 = emscripten_set_pointerlockerror_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, this, EM_TRUE,
                                                                    OnPointerLockError);
    if (r1 != EMSCRIPTEN_RESULT_SUCCESS || r2 != EMSCRIPTEN_RESULT_SUCCESS || r3 != EMSCRIPTEN_RESULT_SUCCESS) {
        printf("[hb][input] failed to register keyboard/mouse callbacks (%d, %d, %d)\n", (int)r1, (int)r2, (int)r3);
        return false;
    }
    if (r4 != EMSCRIPTEN_RESULT_SUCCESS) {
        printf("[hb][input] warning: canvas click callback registration returned %d\n", (int)r4);
    }
    if (r5 != EMSCRIPTEN_RESULT_SUCCESS) {
        printf("[hb][input] warning: pointerlockchange callback registration returned %d\n", (int)r5);
    }
    (void)r6;
    initialized_ = true;
    return true;
}

void InputManager::Shutdown() {
    down_.clear();
    pressed_.clear();
    initialized_ = false;
}

bool InputManager::OnKeyDown(int /*eventType*/, const EmscriptenKeyboardEvent* e, void* userData) {
    InputManager* self = static_cast<InputManager*>(userData);
    if (!self || !e) return false;
    std::string key = NormalizeKey(e->key);
    if (self->keyInterceptor_ && self->keyInterceptor_(key)) {
        return true; // consumed (preventDefault + stopPropagation)
    }
    if (!self->enabled_) return false;
    self->down_.insert(key);
    if (!e->repeat) self->pressed_.insert(key);
    // Keep the page from scrolling on gameplay keys.
    if (key == " " || key == "arrowup" || key == "arrowdown" || key == "arrowleft" || key == "arrowright" ||
        key == "tab") {
        return true;
    }
    return false;
}

bool InputManager::OnKeyUp(int /*eventType*/, const EmscriptenKeyboardEvent* e, void* userData) {
    InputManager* self = static_cast<InputManager*>(userData);
    if (!self || !e) return false;
    self->down_.erase(NormalizeKey(e->key));
    return false;
}

bool InputManager::OnMouseMove(int /*eventType*/, const EmscriptenMouseEvent* e, void* userData) {
    InputManager* self = static_cast<InputManager*>(userData);
    if (!self || !e) return false;
    if (self->locked_ && self->enabled_) {
        self->LookBy((float)e->movementX, (float)e->movementY);
        return true;
    }
    return false;
}

bool InputManager::OnClick(int /*eventType*/, const EmscriptenMouseEvent* /*e*/, void* userData) {
    InputManager* self = static_cast<InputManager*>(userData);
    if (!self) return false;
    if (self->enabled_ && !self->locked_) {
        self->RequestPointerLock();
    }
    return false;
}

bool InputManager::OnPointerLockChange(int /*eventType*/, const EmscriptenPointerlockChangeEvent* e, void* userData) {
    InputManager* self = static_cast<InputManager*>(userData);
    if (!self || !e) return false;
    self->locked_ = e->isActive;
    if (self->locked_) self->lockError_ = false;
    if (self->onLockChange_) self->onLockChange_(self->locked_);
    return true;
}

bool InputManager::OnPointerLockError(int /*eventType*/, const void* /*e*/, void* userData) {
    InputManager* self = static_cast<InputManager*>(userData);
    if (!self) return false;
    self->locked_ = false;
    self->lockError_ = true;
    if (self->onLockChange_) self->onLockChange_(false);
    return true;
}

void InputManager::RequestPointerLock() {
    if (!enabled_) return;
    // Deferring until the next event handler is only used when we are not
    // already inside one (e.g. request after dialogue closes on Enter).
    EMSCRIPTEN_RESULT r = emscripten_request_pointerlock(canvasSelector_.c_str(), true);
    if (r != EMSCRIPTEN_RESULT_SUCCESS && r != EMSCRIPTEN_RESULT_DEFERRED) {
        lockError_ = true;
    }
}

void InputManager::ExitPointerLock() {
    if (locked_) {
        emscripten_exit_pointerlock();
        locked_ = false;
    }
}

bool InputManager::IsKeyDown(const std::string& key) const {
    return down_.find(key) != down_.end();
}

bool InputManager::WasKeyPressed(const std::string& key) const {
    return pressed_.find(key) != pressed_.end();
}

Vec2 InputManager::MoveAxis() const {
    float x = 0.0f, y = 0.0f;
    if (IsKeyDown("w") || IsKeyDown("arrowup")) y += 1.0f;
    if (IsKeyDown("s") || IsKeyDown("arrowdown")) y -= 1.0f;
    if (IsKeyDown("d") || IsKeyDown("arrowright")) x += 1.0f;
    if (IsKeyDown("a") || IsKeyDown("arrowleft")) x -= 1.0f;
    return Vec2(x, y);
}

void InputManager::LookBy(float dx, float dy) {
    yaw_ -= dx * sensitivity_;
    pitch_ -= dy * sensitivity_;
    pitch_ = Clampf(pitch_, -pitchLimit_, pitchLimit_);
    // Keep yaw in a sane range.
    if (yaw_ > PI * 4.0f || yaw_ < -PI * 4.0f) yaw_ = std::fmod(yaw_, PI * 2.0f);
}

void InputManager::EndFrame() {
    pressed_.clear();
}

} // namespace hb
