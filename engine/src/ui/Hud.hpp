#pragma once
#include <string>

namespace hb {

// Screen-space HUD overlay (pointer-events: none): objective strip, crosshair,
// bottom-of-screen interaction prompt, fade card, world-projected shout and stats.
class Hud {
public:
    static void Init();
    static void SetObjective(const std::string& tag, const std::string& text);
    static void SetPrompt(bool visible, const std::string& key, const std::string& label,
                          const std::string& key2 = "", const std::string& label2 = "");
    static void SetCrosshair(bool visible);
    static void SetFade(float alpha, const std::string& label = "");
    static void SetShout(const std::string& text, float ndcX, float ndcY, float scale = 1.0f);
    static void ClearShout();
    static void SetStats(const std::string& text);
    static void SetVisible(bool visible);
};

} // namespace hb
