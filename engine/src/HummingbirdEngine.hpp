// HummingbirdSRC - top-level engine facade
// Owns the WebGL2 renderer, input, dialogue, spatial audio and ECS, and runs
// the browser main loop (requestAnimationFrame via Emscripten).
#pragma once
#include "audio/SpatialAudio.hpp"
#include "core/ECS.hpp"
#include "core/InputManager.hpp"
#include "renderer/WebGL3DRenderer.hpp"
#include "ui/DialogueSystem.hpp"
#include <emscripten/html5.h>
#include <functional>
#include <string>

namespace hb {

struct EngineConfig {
    const char* canvasSelector = "#canvas";
    bool enableAudio = true;
};

class HummingbirdEngine {
public:
    bool Init(const EngineConfig& config = EngineConfig());
    void Shutdown();

    // Starts the main loop. `update(dt)` runs game logic, `render()` submits
    // and renders the frame.
    void Run(std::function<void(float)> update, std::function<void()> render);

    WebGL3DRenderer& Renderer() { return renderer_; }
    InputManager& Input() { return input_; }
    DialogueSystem& Dialogue() { return dialogue_; }
    SpatialAudio& Audio() { return audio_; }
    ECS::Registry& Entities() { return ecs_; }
    const std::string& CanvasSelector() const { return canvasSelector_; }

    void RequestResize() { resizePending_ = true; }
    int DrawingWidth() const { return canvasW_; }
    int DrawingHeight() const { return canvasH_; }
    static double NowSeconds();

private:
    static void LoopThunk(void* arg);
    static bool OnResize(int eventType, const EmscriptenUiEvent* e, void* userData);
    void Loop();
    void HandleResize(bool force);

    std::string canvasSelector_ = "#canvas";
    WebGL3DRenderer renderer_;
    InputManager input_;
    DialogueSystem dialogue_;
    SpatialAudio audio_;
    ECS::Registry ecs_;
    std::function<void(float)> update_;
    std::function<void()> render_;
    bool resizePending_ = true;
    int canvasW_ = 0;
    int canvasH_ = 0;
    double lastTime_ = 0.0;
    bool firstFrame_ = true;
    bool running_ = false;
};

} // namespace hb
