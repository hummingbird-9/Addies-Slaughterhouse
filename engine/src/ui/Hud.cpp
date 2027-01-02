// HummingbirdSRC - HUD overlay
#include "Hud.hpp"
#include "Dom.hpp"
#include <emscripten.h>

EM_JS(void, hb_hud_ensure_dom, (), {
    if (typeof document === 'undefined' || !document.body) return;
    if (!document.getElementById('hb-hud-style')) {
        const st = document.createElement('style');
        st.id = 'hb-hud-style';
        st.textContent =
            '.hb-hidden{display:none !important;}' +
            '#hb-hud{position:fixed;left:0;top:0;right:0;bottom:0;pointer-events:none;z-index:10;' +
            'font-family:"Courier New",Courier,monospace;color:#efe2c6;user-select:none;-webkit-user-select:none;overflow:hidden;}' +
            '#hb-hud-title{position:absolute;left:22px;top:18px;line-height:1;}' +
            '#hb-hud-title-main{display:block;font-weight:700;font-size:20px;letter-spacing:4px;color:#f4e8cd;text-shadow:2px 2px 0 #1b120b;}' +
            '#hb-hud-title-sub{display:block;margin-top:5px;font-size:11px;letter-spacing:3px;color:#e25b32;text-shadow:1px 1px 0 #1b120b;}' +
            '#hb-hud-crosshair{position:absolute;left:50%;top:50%;width:6px;height:6px;margin-left:-3px;margin-top:-3px;' +
            'background:#f4e8cd;border:1px solid #120c08;opacity:.9;box-shadow:0 0 0 2px rgba(0,0,0,.35);}' +
            '#hb-hud-prompt{position:absolute;left:50%;top:61%;transform:translateX(-50%);display:flex;align-items:center;gap:9px;' +
            'background:rgba(12,8,6,.84);border:2px solid #e0c48a;border-radius:0;padding:8px 14px;font-size:14px;font-weight:700;' +
            'letter-spacing:2px;color:#f4e8cd;text-shadow:1px 1px 0 #000;white-space:nowrap;}' +
            '#hb-hud-prompt .hb-key{display:inline-block;background:#ffcf4a;color:#1a1208;padding:1px 7px;border:2px solid #fff2c0;' +
            'border-radius:0;text-shadow:none;}' +
            '#hb-hud-hint{position:absolute;left:0;right:0;bottom:14px;text-align:center;font-size:11px;letter-spacing:1px;' +
            'color:#c9b894;text-shadow:1px 1px 0 #000;padding:0 10px;}' +
            '#hb-hud-lock{position:absolute;left:50%;bottom:52px;transform:translateX(-50%);background:rgba(10,7,5,.84);' +
            'border:2px solid #e0c48a;border-radius:0;padding:8px 16px;font-size:13px;font-weight:700;letter-spacing:2px;' +
            'color:#ffcf4a;text-shadow:1px 1px 0 #000;white-space:nowrap;}' +
            '#hb-hud-stats{position:absolute;right:16px;top:16px;font-size:10px;letter-spacing:1px;color:#8f7f66;text-align:right;line-height:1.5;}';
        document.head.appendChild(st);
    }
    if (document.getElementById('hb-hud')) return;
    const hud = document.createElement('div');
    hud.id = 'hb-hud';
    hud.innerHTML =
        '<div id="hb-hud-title"><span id="hb-hud-title-main"></span><span id="hb-hud-title-sub"></span></div>' +
        '<div id="hb-hud-crosshair"></div>' +
        '<div id="hb-hud-prompt" class="hb-hidden"><span class="hb-key" id="hb-hud-prompt-key">E</span>' +
        '<span id="hb-hud-prompt-text">TALK</span></div>' +
        '<div id="hb-hud-hint" class="hb-hidden"></div>' +
        '<div id="hb-hud-lock" class="hb-hidden"></div>' +
        '<div id="hb-hud-stats"></div>';
    document.body.appendChild(hud);
});

namespace hb {

void Hud::Init() {
    hb_hud_ensure_dom();
    SetPrompt(false, "");
    SetHint(false, "");
    SetLockHint(false, "");
    SetCrosshair(true);
}

void Hud::SetTitle(const std::string& title, const std::string& subtitle) {
    Dom::SetText("hb-hud-title-main", title);
    Dom::SetText("hb-hud-title-sub", subtitle);
}

void Hud::SetPrompt(bool visible, const std::string& text, const std::string& key) {
    if (visible) {
        Dom::SetText("hb-hud-prompt-key", key);
        Dom::SetText("hb-hud-prompt-text", text);
    }
    Dom::SetVisible("hb-hud-prompt", visible);
}

void Hud::SetHint(bool visible, const std::string& text) {
    if (visible) Dom::SetText("hb-hud-hint", text);
    Dom::SetVisible("hb-hud-hint", visible);
}

void Hud::SetLockHint(bool visible, const std::string& text) {
    if (visible) Dom::SetText("hb-hud-lock", text);
    Dom::SetVisible("hb-hud-lock", visible);
}

void Hud::SetCrosshair(bool visible) { Dom::SetVisible("hb-hud-crosshair", visible); }

void Hud::SetStats(const std::string& text) { Dom::SetText("hb-hud-stats", text); }

void Hud::SetVisible(bool visible) { Dom::SetVisible("hb-hud", visible); }

} // namespace hb
