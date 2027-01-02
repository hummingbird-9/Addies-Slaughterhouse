#include "Hud.hpp"
#include "Dom.hpp"
#include "../core/Math.hpp"
#include <emscripten.h>

EM_JS(void, hb_hud_ensure_dom, (), {
    if (typeof document === 'undefined' || !document.body) return;
    if (!document.getElementById('hb-hud')) {
        const hud = document.createElement('div');
        hud.id = 'hb-hud';
        hud.innerHTML =
            '<div id="hb-hud-objective" class="hb-hidden"><span id="hb-hud-objective-tag"></span>' +
            '<span id="hb-hud-objective-text"></span></div>' +
            '<div id="hb-hud-crosshair"></div>' +
            '<div id="hb-hud-prompt" class="hb-hidden">' +
            '<span class="hb-pair"><span class="hb-key" id="hb-hud-prompt-key">E</span>' +
            '<span class="hb-plabel" id="hb-hud-prompt-text">TALK</span></span>' +
            '<span class="hb-pair hb-hidden" id="hb-hud-prompt-second"><span class="hb-key" id="hb-hud-prompt-key2">F</span>' +
            '<span class="hb-plabel" id="hb-hud-prompt-text2"></span></span></div>' +
            '<div id="hb-hud-stats"></div>';
        document.body.appendChild(hud);
    }
    if (!document.getElementById('hb-fade')) {
        const fade = document.createElement('div');
        fade.id = 'hb-fade';
        fade.innerHTML = '<div id="hb-fade-label"></div>';
        document.body.appendChild(fade);
    }
    if (!document.getElementById('hb-shout')) {
        const shout = document.createElement('div');
        shout.id = 'hb-shout';
        document.body.appendChild(shout);
    }
});

EM_JS(void, hb_hud_set_fade, (float alpha, const char* label), {
    const fade = document.getElementById('hb-fade');
    if (!fade) return;
    fade.style.opacity = String(alpha);
    const lab = document.getElementById('hb-fade-label');
    if (lab) {
        lab.textContent = UTF8ToString(label);
        lab.style.opacity = alpha > 0.35 ? '1' : '0';
    }
});

EM_JS(void, hb_hud_set_shout, (const char* text, float xPercent, float yPercent, float scale), {
    const el = document.getElementById('hb-shout');
    if (!el) return;
    el.textContent = UTF8ToString(text);
    el.style.left = String(xPercent) + '%';
    el.style.top = String(yPercent) + '%';
    el.style.transform = 'translate(-50%,-50%) rotate(-6deg) scale(' + String(scale) + ')';
    el.classList.add('show');
});

EM_JS(void, hb_hud_clear_shout, (), {
    const el = document.getElementById('hb-shout');
    if (el) {
        el.classList.remove('show');
        el.textContent = '';
    }
});

namespace hb {

void Hud::Init() {
    hb_hud_ensure_dom();
    SetObjective("", "");
    SetPrompt(false, "E", "");
    SetCrosshair(false);
    SetFade(0.0f, "");
    ClearShout();
}

void Hud::SetObjective(const std::string& tag, const std::string& text) {
    if (text.empty()) {
        Dom::SetVisible("hb-hud-objective", false);
        return;
    }
    Dom::SetText("hb-hud-objective-tag", tag);
    Dom::SetText("hb-hud-objective-text", text);
    Dom::SetVisible("hb-hud-objective", true);
}

void Hud::SetPrompt(bool visible, const std::string& key, const std::string& label, const std::string& key2,
                    const std::string& label2) {
    if (visible) {
        Dom::SetText("hb-hud-prompt-key", key);
        Dom::SetText("hb-hud-prompt-text", label);
        if (!key2.empty()) {
            Dom::SetText("hb-hud-prompt-key2", key2);
            Dom::SetText("hb-hud-prompt-text2", label2);
        }
        Dom::SetVisible("hb-hud-prompt-second", !key2.empty());
    }
    Dom::SetVisible("hb-hud-prompt", visible);
}

void Hud::SetCrosshair(bool visible) { Dom::SetVisible("hb-hud-crosshair", visible); }

void Hud::SetFade(float alpha, const std::string& label) { hb_hud_set_fade(Clampf(alpha, 0.0f, 1.0f), label.c_str()); }

void Hud::SetShout(const std::string& text, float ndcX, float ndcY, float scale) {
    float px = (ndcX * 0.5f + 0.5f) * 100.0f;
    float py = (1.0f - (ndcY * 0.5f + 0.5f)) * 100.0f;
    hb_hud_set_shout(text.c_str(), px, py, scale);
}

void Hud::ClearShout() { hb_hud_clear_shout(); }

void Hud::SetStats(const std::string& text) { Dom::SetText("hb-hud-stats", text); }

void Hud::SetVisible(bool visible) { Dom::SetVisible("hb-hud", visible); }

} // namespace hb
