// Addie's Slaughterhouse - a field trip in 3D, built on the HummingbirdSRC engine.
#include "hummingbird.hpp"
#include "game/Game.hpp"
#include <cstdio>

namespace {
hb::HummingbirdEngine g_engine;
addies::Game g_game;
} // namespace

int main() {
    hb::EngineConfig cfg;
    cfg.canvasSelector = "#canvas";
    cfg.enableAudio = true;
    if (!g_engine.Init(cfg)) {
        printf("[addies] engine init failed\n");
        return 1;
    }
    g_game.Init(g_engine);
    g_engine.Run([](float dt) { g_game.Update(dt); }, []() { g_game.Render(); });
    return 0;
}
