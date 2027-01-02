#include "Theme.hpp"
#include <emscripten.h>

namespace {
const char* const kThemeCss = R"HBCSS(
:root{
  --hb-ink:#1b140d; --hb-pale:#cfc3a6; --hb-pale-hi:#e8dfc8; --hb-ash:#a99c80; --hb-grey:#7d735b;
  --hb-dark:#272017; --hb-deep:#130e09; --hb-mold:#6e725a; --hb-mold-hi:#9aa17d; --hb-blood:#7a2418; --hb-blood-hi:#a5382a;
  --hb-serif:Georgia,"Palatino Linotype","Book Antiqua","Times New Roman",serif;
  --hb-mono:"Courier New",Courier,monospace;
}
.hb-hidden{display:none !important;}
#canvas{cursor:crosshair;}

/* ---------- HUD ---------- */
#hb-hud{position:fixed;left:0;top:0;right:0;bottom:0;pointer-events:none;z-index:10;font-family:var(--hb-serif);color:var(--hb-pale-hi);user-select:none;-webkit-user-select:none;overflow:hidden;}
#hb-hud-objective{position:absolute;left:16px;top:14px;display:flex;align-items:stretch;max-width:min(78vw,640px);border:2px solid #17110b;box-shadow:0 3px 0 rgba(8,6,4,.6);background-color:#b3a587;background-image:radial-gradient(60px 18px at 90% 90%, rgba(70,78,56,.38), rgba(70,78,56,0) 70%), url('assets/textures/ui_wood.png');background-size:auto,100% 100%;background-repeat:no-repeat;color:#1b140d;text-shadow:none;}
#hb-hud-objective-tag{flex:none;background:#231b12;color:#ddd1b5;padding:8px 10px 7px;font:700 11px/1 var(--hb-mono);letter-spacing:2px;text-transform:uppercase;white-space:nowrap;}
#hb-hud-objective-text{padding:7px 12px 6px;font:700 12.5px/1.1 var(--hb-serif);letter-spacing:1.6px;text-transform:uppercase;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;}
#hb-hud-crosshair{position:absolute;left:50%;top:50%;width:5px;height:5px;margin-left:-2.5px;margin-top:-2.5px;background:#f0e7cf;border:1px solid #120c07;box-shadow:0 0 0 2px rgba(8,6,4,.35);opacity:.86;}
#hb-hud-prompt{position:absolute;left:50%;bottom:32px;transform:translateX(-50%);display:flex;align-items:center;gap:16px;padding:7px 13px 7px 8px;background:rgba(15,11,7,.84);border:2px solid #b6a888;box-shadow:0 3px 0 rgba(8,6,4,.6), inset 0 0 0 2px rgba(18,13,8,.9);white-space:nowrap;}
#hb-hud-prompt .hb-pair{display:inline-flex;align-items:center;gap:8px;}
#hb-hud-prompt .hb-plabel{font:700 13px/1 var(--hb-serif);letter-spacing:2.4px;color:#efe4ca;text-transform:uppercase;text-shadow:1px 1px 0 #000;}
.hb-key{display:inline-block;min-width:20px;text-align:center;box-sizing:border-box;padding:4px 7px 3px;background:#d6c9aa;background-image:linear-gradient(180deg,#ece3cc,#b9ab8b);color:#1b140d;border:2px solid #1b140d;box-shadow:0 2px 0 #0c0805;font:700 13px/1 var(--hb-mono);text-shadow:none;}
#hb-hud-stats{position:absolute;right:12px;top:12px;font:700 10px/1.5 var(--hb-mono);letter-spacing:1px;color:#b9ac8e;text-align:right;text-shadow:1px 1px 0 #000;opacity:.75;}
#hb-shout{position:fixed;left:50%;top:50%;z-index:35;pointer-events:none;transform:translate(-50%,-50%) rotate(-6deg);font:900 clamp(28px,5.2vw,58px)/1 var(--hb-serif);letter-spacing:2px;color:#f2e8d0;text-transform:uppercase;-webkit-text-stroke:2px #17100a;text-shadow:4px 4px 0 #17100a, 0 0 22px rgba(0,0,0,.6);display:none;white-space:nowrap;}
#hb-shout.show{display:block;}

/* ---------- Fade / cards ---------- */
#hb-fade{position:fixed;left:0;top:0;right:0;bottom:0;z-index:45;pointer-events:none;background:#0a0705;opacity:0;display:flex;align-items:center;justify-content:center;}
#hb-fade-label{font:700 clamp(18px,3.2vw,34px)/1.25 var(--hb-serif);letter-spacing:6px;color:#d8cbae;text-transform:uppercase;text-align:center;text-shadow:2px 2px 0 #1b0f0a;padding:0 24px;}

/* ---------- Dialogue (non-modal) ---------- */
#hb-dialogue{position:fixed;left:50%;bottom:86px;transform:translateX(-50%);width:min(720px,calc(100vw - 22px));z-index:30;display:none;pointer-events:none;font-family:var(--hb-serif);color:#efe5cd;}
#hb-dialogue.open{display:block;}
#hb-dialogue .hb-dlg-board{border:3px solid #17110b;background-color:#b5a788;background-image:radial-gradient(90px 26px at 88% 92%, rgba(68,76,54,.4), rgba(68,76,54,0) 72%), url('assets/textures/ui_wood.png');background-size:auto,100% 100%;background-repeat:no-repeat;box-shadow:0 4px 0 rgba(8,6,4,.75), inset 0 0 0 2px rgba(236,226,200,.25);}
#hb-dialogue .hb-dlg-head{display:flex;justify-content:space-between;align-items:center;gap:10px;background:#231b12;border-bottom:2px solid #120d08;padding:8px 12px 7px 14px;}
#hb-dialogue-speaker{font:700 15px/1 var(--hb-serif);letter-spacing:4px;color:#e9dfc6;text-transform:uppercase;text-shadow:1px 1px 0 #000;}
#hb-dialogue-hint{font:700 10px/1 var(--hb-mono);letter-spacing:2px;color:#b3a583;white-space:nowrap;}
#hb-dialogue .hb-dlg-body{padding:11px 14px 11px;background:rgba(21,16,11,.92);margin:8px 8px 0;border:2px solid #19130d;}
#hb-dialogue-text{font-size:17px;line-height:1.42;color:#eee3cb;white-space:pre-wrap;text-shadow:1px 1px 0 #000;}
#hb-dialogue-choices{display:flex;flex-direction:column;gap:6px;margin:9px 8px 9px;}
.hb-dialogue-choice{display:flex;align-items:center;gap:10px;width:100%;text-align:left;padding:8px 10px 7px;border:2px solid #1b140d;border-radius:0;background-color:#a99b7e;background-image:url('assets/textures/ui_wood.png');background-size:100% 100%;color:#1b140d;font:700 14px/1.15 var(--hb-serif);letter-spacing:1.5px;text-transform:uppercase;cursor:pointer;outline:none;box-sizing:border-box;box-shadow:0 2px 0 rgba(10,7,4,.6), inset 0 -2px 0 rgba(40,30,20,.28);pointer-events:auto;}
.hb-dialogue-choice .num{display:inline-block;flex:none;min-width:20px;text-align:center;padding:3px 4px 2px;background:#241c13;color:#e2d6ba;border:1px solid #120d08;font:700 12px/1 var(--hb-mono);letter-spacing:0;}
.hb-dialogue-choice:hover{filter:brightness(1.1);}
.hb-dialogue-choice.active{background-color:#e2d7bc;color:#150f09;border-color:#120d08;box-shadow:0 2px 0 rgba(10,7,4,.7), inset 6px 0 0 var(--hb-blood);}
.hb-dialogue-choice.active .num{background:var(--hb-blood);color:#f2e6cd;}
#hb-dialogue-choices:empty{display:none;}
#hb-dialogue.auto{bottom:30px;width:min(680px,calc(100vw - 22px));}
#hb-dialogue.auto .hb-dlg-body{margin-top:0;padding:8px 12px;}
#hb-dialogue.auto .hb-dlg-board{border-width:2px;}
#hb-dialogue.auto .hb-dlg-head{padding:6px 12px 5px;}
#hb-dialogue.auto #hb-dialogue-speaker{font-size:12.5px;letter-spacing:3px;}
#hb-dialogue.auto #hb-dialogue-text{font-size:14.5px;line-height:1.35;}

/* ---------- Menus ---------- */
#hb-menu{position:fixed;left:0;top:0;right:0;bottom:0;z-index:50;display:none;overflow-y:auto;overflow-x:hidden;font-family:var(--hb-serif);color:#efe4cb;}
#hb-menu.open{display:block;}
#hb-menu.hb-menu-title{background:linear-gradient(90deg, rgba(9,7,5,.92) 0%, rgba(9,7,5,.84) 34%, rgba(9,7,5,.30) 62%, rgba(9,7,5,0) 84%);}
#hb-menu.hb-menu-panel{background:rgba(10,8,6,.66);}
.hb-title-col{min-height:100%;box-sizing:border-box;padding:clamp(20px,5vh,54px) clamp(18px,5vw,72px) 26px;display:flex;flex-direction:column;justify-content:center;max-width:860px;}
.hb-kicker{font:700 clamp(10px,1.3vw,12px)/1.4 var(--hb-mono);letter-spacing:3px;color:#a9b08e;text-transform:uppercase;margin-bottom:14px;text-shadow:1px 1px 0 #000;}
.hb-logo{font-family:var(--hb-serif);font-weight:900;font-size:clamp(42px,8.6vw,104px);line-height:.88;letter-spacing:-1px;color:#e7dec6;text-transform:uppercase;margin:0 0 4px;text-shadow:4px 4px 0 #241811, 7px 7px 0 #110b07, 0 0 36px rgba(0,0,0,.55);}
.hb-logo span{display:block;color:#8f2b1d;font-size:.5em;letter-spacing:2px;line-height:1.02;margin-top:.14em;text-shadow:3px 3px 0 #241811, 5px 5px 0 #110b07;}
.hb-tagline{display:inline-block;align-self:flex-start;margin:14px 0 26px;padding:8px 14px 7px;border:2px solid #1a130d;background-color:#b3a587;background-image:url('assets/textures/ui_wood.png');background-size:100% 100%;color:#1c150e;font:700 clamp(11px,1.5vw,14px)/1 var(--hb-serif);letter-spacing:3px;text-transform:uppercase;box-shadow:0 3px 0 rgba(8,6,4,.65);}
.hb-actions{display:flex;flex-direction:column;gap:12px;width:min(430px,86vw);}
.hb-btn{position:relative;display:block;width:100%;box-sizing:border-box;text-align:left;padding:14px 18px 13px 22px;border:3px solid #17110b;border-radius:0;color:#1b140d;font:700 17px/1.15 var(--hb-serif);letter-spacing:3px;text-transform:uppercase;cursor:pointer;text-shadow:0 1px 0 rgba(255,248,232,.35);background-color:#b5a788;background-image:radial-gradient(70px 22px at 84% 86%, rgba(72,80,58,.42), rgba(72,80,58,0) 72%), radial-gradient(46px 16px at 8% 12%, rgba(60,66,46,.32), rgba(60,66,46,0) 70%), url('assets/textures/ui_wood.png');background-size:auto,auto,100% 100%;background-repeat:no-repeat;box-shadow:0 3px 0 #120d08, inset 0 1px 0 rgba(255,250,236,.42), inset 0 -3px 0 rgba(38,29,19,.34);outline:none;-webkit-appearance:none;appearance:none;}
.hb-btn:hover,.hb-btn:focus,.hb-btn.hb-focus{filter:brightness(1.09);border-color:#0e0a06;box-shadow:0 3px 0 #120d08, 0 0 0 2px #98a07c, inset 0 1px 0 rgba(255,250,236,.5), inset 0 -3px 0 rgba(38,29,19,.34);}
.hb-btn:hover::before,.hb-btn.hb-focus::before{content:"";position:absolute;left:0;top:0;bottom:0;width:7px;background:#7a2418;}
.hb-btn:active{transform:translateY(3px);box-shadow:0 0 0 #120d08, inset 0 2px 0 rgba(20,14,9,.4);}
.hb-btn.hb-primary{background-color:#cbbc9d;}
.hb-btn.hb-primary::after{content:"";position:absolute;right:0;top:0;bottom:0;width:9px;background:repeating-linear-gradient(180deg, rgba(36,28,19,.72) 0 6px, rgba(36,28,19,0) 6px 12px);}
.hb-note{margin-top:16px;font:700 11px/1.5 var(--hb-mono);letter-spacing:1.5px;color:#b6a98a;max-width:500px;text-shadow:1px 1px 0 #000;}
.hb-panel-wrap{min-height:100%;box-sizing:border-box;display:flex;flex-direction:column;align-items:center;justify-content:center;padding:20px 12px;}
.hb-board{width:min(780px,95vw);max-height:calc(100vh - 40px);overflow-y:auto;border:4px solid #17110b;background-color:#b7a98b;background-image:radial-gradient(120px 40px at 92% 96%, rgba(68,76,54,.4), rgba(68,76,54,0) 72%), url('assets/textures/ui_wood.png');background-size:auto,100% 100%;background-repeat:no-repeat;box-shadow:0 6px 0 rgba(6,4,3,.8), 0 24px 60px rgba(0,0,0,.6), inset 0 0 0 2px rgba(236,226,200,.28);}
.hb-board-head{padding:18px 24px 15px;background:linear-gradient(180deg, rgba(30,23,15,.94), rgba(45,35,24,.90));border-bottom:3px solid #17110b;}
.hb-board-head .hb-kicker{margin-bottom:8px;color:#9fa680;}
.hb-board-title{font:900 clamp(22px,4.4vw,36px)/1.02 var(--hb-serif);letter-spacing:2px;color:#e8dec5;text-transform:uppercase;text-shadow:2px 2px 0 #0d0906;}
.hb-board-sub{margin-top:8px;font:700 12px/1.45 var(--hb-mono);letter-spacing:1.6px;color:#b9aa8b;text-transform:uppercase;}
.hb-board-body{padding:16px 24px 6px;color:#221a11;}
.hb-board-body p{margin:0 0 10px;font:600 15px/1.5 var(--hb-serif);color:#221a11;text-shadow:none;}
.hb-section{margin:12px 0 8px;padding:5px 9px 4px;display:inline-block;background:#231b12;color:#e4d8bc;font:700 11px/1 var(--hb-mono);letter-spacing:2px;text-transform:uppercase;}
.hb-board-note{margin:2px 24px 18px;padding:9px 12px 8px;background:rgba(23,17,11,.88);color:#dacfb5;font:700 12px/1.45 var(--hb-mono);letter-spacing:1.1px;border:2px solid #17110b;}
.hb-field{display:flex;flex-direction:column;gap:6px;margin:0 0 12px;}
.hb-field span{font:700 11px/1 var(--hb-mono);letter-spacing:2px;color:#241b11;text-transform:uppercase;}
.hb-input{width:100%;box-sizing:border-box;padding:11px 12px 10px;border:2px solid #221a11;border-radius:0;background-color:#e7ddc6;background-image:linear-gradient(180deg, rgba(255,250,236,.65), rgba(190,178,150,.45));color:#1b140d;font:700 19px/1.1 var(--hb-serif);letter-spacing:1.5px;outline:none;box-shadow:inset 0 3px 0 rgba(40,30,20,.28), inset 0 -1px 0 rgba(255,255,255,.35);}
.hb-input:focus{box-shadow:inset 0 3px 0 rgba(40,30,20,.28), 0 0 0 3px #6c7257;}
.hb-row{display:flex;gap:12px;flex-wrap:wrap;align-items:stretch;margin-top:6px;}
.hb-row .hb-btn{flex:1 1 190px;width:auto;}
.hb-board-body .hb-btn{margin-top:10px;}
.hb-kbd{display:inline-block;padding:2px 6px 1px;background:#231b12;color:#eee3c8;border:1px solid #120d08;font:700 12px/1.3 var(--hb-mono);letter-spacing:1px;}
.hb-board-body .hb-btn + p{margin-top:12px;}
)HBCSS";

EM_JS(void, hb_theme_apply_css, (const char* css), {
    if (typeof document === 'undefined' || !document.head) return;
    if (document.getElementById('hb-theme-style')) return;
    const st = document.createElement('style');
    st.id = 'hb-theme-style';
    st.textContent = UTF8ToString(css);
    document.head.appendChild(st);
});
} // namespace

namespace hb {
namespace Theme {
void Apply() { hb_theme_apply_css(kThemeCss); }
} // namespace Theme
} // namespace hb
