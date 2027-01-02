// HummingbirdSRC - top-level engine facade implementation
#include "HummingbirdEngine.hpp"
#include "ui/Theme.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <emscripten.h>

namespace hb {

double HummingbirdEngine::NowSeconds() { return emscripten_get_now() * 0.001; }

bool HummingbirdEngine::Init(const EngineConfig& config) {
    canvasSelector_ = config.canvasSelector ? config.canvasSelector : "#canvas";
    if (!renderer_.Init(canvasSelector_.c_str())) return false;
    HandleResize(true);
    Theme::Apply();
    if (!input_.Init(canvasSelector_.c_str())) return false;
    dialogue_.Init();
    menu_.Init(&input_);
    input_.SetKeyInterceptor([this](const std::string& key) {
        if (menu_.HandleKey(key)) return true;
        return dialogue_.HandleKey(key);
    });
    if (config.enableAudio) audio_.Init();
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, EM_TRUE, OnResize);
    return true;
}

void HummingbirdEngine::Shutdown() {
    dialogue_.Shutdown();
    input_.Shutdown();
    renderer_.Shutdown();
}

bool HummingbirdEngine::OnResize(int /*eventType*/, const EmscriptenUiEvent* /*e*/, void* userData) {
    HummingbirdEngine* self = static_cast<HummingbirdEngine*>(userData);
    if (self) self->resizePending_ = true;
    return false;
}

void HummingbirdEngine::HandleResize(bool force) {
    double cssW = 0.0, cssH = 0.0;
    emscripten_get_element_css_size(canvasSelector_.c_str(), &cssW, &cssH);
    if (cssW < 1.0 || cssH < 1.0) {
        cssW = 1280.0;
        cssH = 720.0;
    }
    double dpr = emscripten_get_device_pixel_ratio();
    if (dpr <= 0.0) dpr = 1.0;
    bool reduced = renderer_.QualityReduced();
    double scale = reduced ? 0.60 : 1.0;
    double dprCap = reduced ? 1.0 : std::min(dpr, 2.0);
    double maxW = reduced ? 960.0 : 1920.0;
    double maxH = reduced ? 540.0 : 1080.0;
    double w = cssW * dprCap * scale;
    double h = cssH * dprCap * scale;
    if (w > maxW) {
        h *= maxW / w;
        w = maxW;
    }
    if (h > maxH) {
        w *= maxH / h;
        h = maxH;
    }
    int iw = std::max(64, (int)std::lround(w));
    int ih = std::max(64, (int)std::lround(h));
    if (!force && iw == canvasW_ && ih == canvasH_) return;
    canvasW_ = iw;
    canvasH_ = ih;
    emscripten_set_canvas_element_size(canvasSelector_.c_str(), iw, ih);
    renderer_.Resize(iw, ih);
}

void HummingbirdEngine::Run(std::function<void(float)> update, std::function<void()> render) {
    update_ = std::move(update);
    render_ = std::move(render);
    running_ = true;
    emscripten_set_main_loop_arg(&HummingbirdEngine::LoopThunk, this, 0, 1);
}

void HummingbirdEngine::LoopThunk(void* arg) { static_cast<HummingbirdEngine*>(arg)->Loop(); }

void HummingbirdEngine::Loop() {
    if (!running_) return;
    double now = emscripten_get_now() * 0.001;
    float dt = firstFrame_ ? (1.0f / 60.0f) : (float)std::min(std::max(now - lastTime_, 0.0), 0.1);
    firstFrame_ = false;
    lastTime_ = now;

    if (resizePending_) {
        resizePending_ = false;
        HandleResize(false);
    }
    if (update_) update_(dt);
    if (render_) render_();
    input_.EndFrame();
}

} // namespace hb
