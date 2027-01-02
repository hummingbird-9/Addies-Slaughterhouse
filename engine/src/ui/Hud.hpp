// HummingbirdSRC - HUD overlay (title, crosshair, interaction prompt, hints)
#pragma once
#include <string>

namespace hb {

// All HUD elements live in a single full-screen overlay with
// `pointer-events: none`, so clicks always reach the WebGL canvas.
class Hud {
public:
    static void Init();
    static void SetTitle(const std::string& title, const std::string& subtitle);
    static void SetPrompt(bool visible, const std::string& text, const std::string& key = "E");
    static void SetHint(bool visible, const std::string& text);
    static void SetLockHint(bool visible, const std::string& text);
    static void SetCrosshair(bool visible);
    static void SetStats(const std::string& text);
    static void SetVisible(bool visible);
};

} // namespace hb
