#include "Game.hpp"
#include "BusScene.hpp"
#include "Classroom.hpp"
#include "Slaughterhouse.hpp"
#include "TitleScene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <emscripten.h>

namespace addies {

using namespace hb;

EM_JS(void, addies_hide_loading, (), {
    const l = document.getElementById('loading');
    if (l) {
        l.style.opacity = '0';
        window.setTimeout(function () { l.style.display = 'none'; }, 450);
    }
});

EM_JS(void, addies_debug_state, (const char* scene, const char* ui, float px, float py, float pz, float yaw, float pitch,
                                 int locked, int seated, int crouching, int dialogueOpen, const char* speaker, const char* text,
                                 int choices, int selected, int promptOn, const char* prompt, const char* objective, float alpha,
                                 int drawCalls, int triangles, int width, int height, int lowQuality, const char* extra), {
    window.__addie = {
        scene: UTF8ToString(scene), ui: UTF8ToString(ui),
        x: px, y: py, z: pz, yaw: yaw, pitch: pitch,
        locked: !!locked, seated: !!seated, crouching: !!crouching,
        dialogueOpen: !!dialogueOpen, speaker: UTF8ToString(speaker), text: UTF8ToString(text),
        choices: choices, selected: selected,
        promptVisible: !!promptOn, prompt: UTF8ToString(prompt), objective: UTF8ToString(objective),
        alpha: alpha, drawCalls: drawCalls, triangles: triangles, width: width, height: height, lowQuality: !!lowQuality,
        extra: UTF8ToString(extra)
    };
});

namespace {

const char* SceneName(SceneId id) {
    switch (id) {
        case SceneId::Title: return "title";
        case SceneId::Classroom: return "classroom";
        case SceneId::Bus: return "bus";
        case SceneId::Slaughterhouse: return "slaughterhouse";
        case SceneId::Ending: return "ending";
    }
    return "?";
}

const char* UiName(UiMode ui) {
    switch (ui) {
        case UiMode::None: return "none";
        case UiMode::Title: return "title";
        case UiMode::Help: return "help";
        case UiMode::Slip: return "slip";
        case UiMode::Ending: return "ending";
        case UiMode::Quit: return "quit";
    }
    return "?";
}

std::string SanitizeName(const std::string& raw, const std::string& fallback, size_t maxLen = 14) {
    std::string out;
    for (char c : raw) {
        unsigned char u = (unsigned char)c;
        if (u < 32 || u > 126) continue;
        if (out.size() >= maxLen) break;
        out.push_back(c);
    }
    size_t a = out.find_first_not_of(" \t");
    if (a == std::string::npos) return fallback;
    size_t b = out.find_last_not_of(" \t");
    out = out.substr(a, b - a + 1);
    return out.empty() ? fallback : out;
}

} // namespace

Game::Game() = default;
Game::~Game() = default;

float Game::Rand01() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return (float)(rng_ & 0xFFFFFFu) / (float)0x1000000u;
}

void Game::PlayBlip(float frequency, float duration, float volume) {
    if (engine_) engine_->Audio().Play2D(SpatialAudio::VoiceBlip, frequency, duration, volume);
}

void Game::PlayMenuClick() {
    if (engine_) {
        engine_->Audio().Resume();
        engine_->Audio().Play2D(SpatialAudio::Tone, 620.0f, 0.05f, 0.26f);
    }
}

void Game::Init(HummingbirdEngine& engine) {
    engine_ = &engine;
    Hud::Init();
    procTex_ = std::make_unique<ProceduralTextures>(engine.Renderer());
    textures_.Init(engine.Renderer(), *procTex_);

    title_ = std::make_unique<TitleScene>();
    classroom_ = std::make_unique<ClassroomScene>();
    bus_ = std::make_unique<BusScene>();
    slaughter_ = std::make_unique<SlaughterhouseScene>();
    title_->Build(*this);
    classroom_->Build(*this);
    bus_->Build(*this);
    slaughter_->Build(*this);

    Menu& m = engine.Menus();
    m.SetOnClick([this]() { PlayMenuClick(); });

    DialogueSystem& d = engine.Dialogue();
    d.SetOnOpen([this]() { PlayBlip(300.0f, 0.08f, 0.4f); });
    d.SetOnMove([this]() { Audio().Play2D(SpatialAudio::Tone, 520.0f, 0.04f, 0.2f); });
    d.SetOnClose([this]() { anchor_.active = false; });
    d.SetOnSelect([this](int index, const DialogueChoice& choice) {
        PlayBlip(330.0f + 40.0f * (float)index, 0.07f, 0.45f);
        DialogueSystem& dlg = Dialogue();
        if (choice.next == -2) {
            dlg.Close();
            FadeTo(SceneId::Ending, "CLOSING TIME", 0.9f, 0.25f);
        } else if (choice.next >= 0) {
            dlg.OpenNode(choice.next);
        } else {
            dlg.Close();
        }
    });

    scene_ = SceneId::Title;
    title_->Enter(*this);
    ShowTitleMenu();
    addies_hide_loading();
}

// ----------------------------------------------------------------------------- menus

void Game::ShowTitleMenu() {
    ui_ = UiMode::Title;
    Input().SetEnabled(false);
    Input().ExitPointerLock();
    TitleScene& dummy = *title_;
    (void)dummy;
    Menu& m = Menus();
    m.Begin("title");
    m.SetHeader("BUS 14  \xC2\xB7  HOMEROOM FIELD TRIP", "ADDIE'S<span>SLAUGHTERHOUSE</span>", "A FIELD TRIP YOU WILL SMELL FOREVER");
    m.AddButton("start", "SIGN THE PERMISSION SLIP", true, false);
    m.AddButton("help", "HOW TO SURVIVE", false, false);
    m.AddButton("quit", "STAY HOME", false, false);
    m.End("FRESH CUTS DAILY  \xC2\xB7  NO REFUNDS  \xC2\xB7  PLEASE WATCH YOUR STEP");
    m.Show();
}

void Game::ShowHelp() {
    ui_ = UiMode::Help;
    Input().SetEnabled(false);
    Input().ExitPointerLock();
    Menu& m = Menus();
    m.Begin("panel");
    m.SetHeader("FIELD TRIP SAFETY BRIEFING", "HOW TO SURVIVE", "Read it or don't. It's your field trip.");
    m.AddKbd("W A S D", "Walk.");
    m.AddKbd("MOUSE", "Look around. Click the screen once to lock the mouse to the game. Press Esc to let it go.");
    m.AddKbd("SHIFT", "Run. Running is encouraged.");
    m.AddKbd("C", "Hold to crouch. Good for small spaces and bad ideas.");
    m.AddKbd("SPACE", "Jump. Gravity is a suggestion.");
    m.AddKbd("E", "Talk to whoever the bottom of the screen says you can talk to.");
    m.AddKbd("1 - 9", "Pick an answer. You can keep walking and looking around while you talk.");
    m.AddKbd("F", "Sit down on the bus, or stand back up.");
    m.AddSection("BUS RULES");
    m.AddParagraph("Seats are first come, first served. If someone is already sitting where you want to sit, press F anyway. The seat is yours. They will cope.");
    m.AddSection("LUNCH");
    m.AddParagraph("Lunch is provided at Addie's. Please tell a staff member about any allergies. Please do not tell a staff member anything else.");
    m.AddButton("back", "BACK", true, false);
    m.End("MR. BARNABY  \xC2\xB7  BUS 14  \xC2\xB7  TWENTY YEARS WITHOUT A LOST STUDENT* (*some restrictions apply)");
    m.Show();
}

void Game::ShowSlip() {
    ui_ = UiMode::Slip;
    Input().SetEnabled(false);
    Input().ExitPointerLock();
    Menu& m = Menus();
    m.Begin("panel");
    m.SetHeader("SCHOOL DISTRICT FORM 14-B", "PERMISSION SLIP", "Field trip to Addie's Slaughterhouse - Bus 14 - Mr. Barnaby");
    m.AddParagraph("I, the undersigned, give permission for my child to visit a working meat processing facility, and I accept that things happen at meat processing facilities.");
    m.AddInput("player", "STUDENT NAME (YOURSELF)", names_.player);
    m.AddInput("friend", "BEST FRIEND'S NAME (SITS NEXT TO YOU)", names_.friendName);
    m.AddSection("WHAT YOU ARE AGREEING TO");
    m.AddParagraph("Closed-toe shoes, a buddy, and whatever Mr. Barnaby says. The school is not responsible for lost hats, lost phones, or lost students.");
    m.AddRowBegin();
    m.AddButton("back", "BACK", false, false);
    m.AddButton("start", "START THE FIELD TRIP", true, true);
    m.AddRowEnd();
    m.End("CLICK START TO LOCK THE MOUSE AND BEGIN  \xC2\xB7  ESC RELEASES IT");
    m.Show();
}

void Game::ShowEndingMenu() {
    ui_ = UiMode::Ending;
    Input().SetEnabled(false);
    Input().ExitPointerLock();
    Menu& m = Menus();
    m.Begin("panel");
    m.SetHeader("END OF FIELD TRIP", "CLOSING TIME", "Bus 14 will not be making the return trip.");
    m.AddSection("THE TOUR SO FAR");
    m.AddParagraph("You visited Addie's Slaughterhouse. You asked what's for dinner. Dinner asked for you back.");
    m.AddParagraph("Jerbadyuh never put his phone away. His last message was 'bro'. Mr. Barnaby has been nominated for Teacher of the Month.");
    m.AddSection("SURVIVORS");
    m.AddParagraph("You. " + names_.friendName + ". A bus with one broken window. Somewhere out there, a phone is still glowing in a field.");
    m.AddRowBegin();
    m.AddButton("restart", "RIDE AGAIN", true, false);
    m.AddButton("quit", "STAY HOME", false, false);
    m.AddRowEnd();
    m.End("THANK YOU FOR CHOOSING ADDIE'S  \xC2\xB7  FRESH CUTS DAILY  \xC2\xB7  PLEASE WATCH YOUR STEP");
    m.Show();
}

void Game::ShowQuitScreen() {
    ui_ = UiMode::Quit;
    Input().SetEnabled(false);
    Input().ExitPointerLock();
    Menu& m = Menus();
    m.Begin("panel");
    m.SetHeader("BUS 14 DEPARTED WITHOUT YOU", "STAYED HOME", "Bold choice. The fog missed you.");
    m.AddParagraph("You stayed home. Somewhere out past the fence line, a yellow bus is rolling into the fog with one seat still warm.");
    m.AddParagraph("Addie will keep your portion warm. She's good like that.");
    m.AddButton("back", "BACK TO THE TITLE", true, false);
    m.End("ATTENDANCE IS MANDATORY* (*attendance is not mandatory)");
    m.Show();
}

void Game::UpdateUi() {
    if (fadePhase_ != 0) return;
    Menu& m = Menus();
    int clicked = m.Update();
    if (clicked < 0) return;
    std::string id = m.ClickedId();
    if (ui_ == UiMode::Title) {
        if (id == "start") ShowSlip();
        else if (id == "help") ShowHelp();
        else if (id == "quit") ShowQuitScreen();
    } else if (ui_ == UiMode::Help || ui_ == UiMode::Quit) {
        if (id == "back") ShowTitleMenu();
    } else if (ui_ == UiMode::Slip) {
        if (id == "back") {
            ShowTitleMenu();
        } else if (id == "start") {
            names_.player = SanitizeName(m.InputValue("player"), "Jesse");
            names_.friendName = SanitizeName(m.InputValue("friend"), "Sam");
            for (int i = 0; i < CHAR_COUNT; ++i) talks_[i] = 0;
            ui_ = UiMode::None;
            m.Hide();
            Input().SetEnabled(true);
            Audio().Resume();
            FadeTo(SceneId::Classroom, "HOMEROOM  \xC2\xB7  BUS 14", 0.55f, 0.55f);
        }
    } else if (ui_ == UiMode::Ending) {
        if (id == "restart") {
            ui_ = UiMode::None;
            m.Hide();
            FadeTo(SceneId::Title, "ADDIE'S SLAUGHTERHOUSE", 0.7f, 0.25f);
        } else if (id == "quit") {
            ShowQuitScreen();
        }
    }
}

// ---------------------------------------------------------------------------- fading & scenes

void Game::FadeTo(SceneId next, const std::string& label, float duration, float hold) {
    if (fadePhase_ != 0) return;
    fadePhase_ = 1;
    fadeT_ = 0.0f;
    fadeDur_ = std::max(0.05f, duration);
    fadeHold_ = std::max(0.0f, hold);
    fadeNext_ = next;
    fadeLabel_ = label;
}

void Game::UpdateFade(float dt) {
    if (fadePhase_ == 0) return;
    if (fadePhase_ == 1) {
        fadeT_ += dt;
        fadeAlpha_ = std::min(1.0f, fadeT_ / fadeDur_);
        Hud::SetFade(fadeAlpha_, fadeLabel_);
        if (fadeAlpha_ >= 1.0f) {
            fadePhase_ = 2;
            fadeT_ = 0.0f;
            EnterScene(fadeNext_);
        }
    } else if (fadePhase_ == 2) {
        fadeT_ += dt;
        if (fadeT_ >= fadeHold_) {
            fadePhase_ = 3;
            fadeT_ = 0.0f;
        }
    } else {
        fadeT_ += dt;
        fadeAlpha_ = std::max(0.0f, 1.0f - fadeT_ / fadeDur_);
        if (fadeAlpha_ <= 0.0f) {
            fadePhase_ = 0;
            fadeAlpha_ = 0.0f;
            Hud::SetFade(0.0f, "");
        } else {
            Hud::SetFade(fadeAlpha_, "");
        }
    }
}

void Game::EnterScene(SceneId id) {
    if ((scene_ == SceneId::Slaughterhouse || scene_ == SceneId::Ending) && id != SceneId::Slaughterhouse &&
        id != SceneId::Ending) {
        slaughter_->Exit(*this);
    }
    scene_ = id;
    sceneTime_ = 0.0f;
    Dialogue().Close();
    lines_.clear();
    anchor_.active = false;
    shoutActive_ = false;
    Hud::ClearShout();
    SetPrompt(false, "E", "");
    objTag_.clear();
    objText_.clear();
    debugExtra_.clear();

    switch (id) {
        case SceneId::Title:
            title_->Enter(*this);
            ShowTitleMenu();
            break;
        case SceneId::Classroom:
            ui_ = UiMode::None;
            Menus().Hide();
            classroom_->Enter(*this);
            Input().SetEnabled(true);
            break;
        case SceneId::Bus:
            ui_ = UiMode::None;
            Menus().Hide();
            bus_->Enter(*this);
            Input().SetEnabled(true);
            break;
        case SceneId::Slaughterhouse:
            ui_ = UiMode::None;
            Menus().Hide();
            slaughter_->Enter(*this);
            Input().SetEnabled(true);
            break;
        case SceneId::Ending:
            ui_ = UiMode::None;
            Menus().Hide();
            Input().SetEnabled(false);
    Input().ExitPointerLock();
            slaughter_->EnterCinematic(*this);
            ShowEndingMenu();
            break;
    }
}

// ---------------------------------------------------------------------------- HUD & dialogue

void Game::SetObjective(const std::string& tag, const std::string& text) {
    if (tag == objTag_ && text == objText_) return;
    objTag_ = tag;
    objText_ = text;
    Hud::SetObjective(tag, text);
}

void Game::SetPrompt(bool visible, const std::string& key, const std::string& label, const std::string& key2,
                     const std::string& label2) {
    if (visible == promptVisible_ && key == promptKey_ && label == promptLabel_ && key2 == promptKey2_ && label2 == promptLabel2_)
        return;
    promptVisible_ = visible;
    promptKey_ = key;
    promptLabel_ = label;
    promptKey2_ = key2;
    promptLabel2_ = label2;
    Hud::SetPrompt(visible, key, label, key2, label2);
}

void Game::StartTalk(int charId, int place, const Vec3& anchor, float range, bool busAddie) {
    int talks = talks_[charId]++;
    std::vector<DialogueNode> nodes;
    int start = 0;
    if (charId == CHAR_BARNABY) nodes = BuildBarnabyDialogue(place, talks, names_, start);
    else if (busAddie) nodes = BuildBusAddieDialogue(talks, names_, start);
    else if (place == 2 && charId == CHAR_ADDIE) nodes = BuildAddieDialogue(names_, start);
    else nodes = BuildClassmateDialogue(charId, talks, names_, start);
    StartTalkNodes(std::move(nodes), start, anchor, range);
}

void Game::StartTalkNodes(std::vector<DialogueNode> nodes, int startIndex, const Vec3& anchor, float range) {
    lines_.clear(); // the player asked something; drop queued chatter instead of talking over them
    Dialogue().SetNodes(std::move(nodes), startIndex);
    Dialogue().OpenNode(startIndex);
    anchor_.active = true;
    anchor_.pos = anchor;
    anchor_.range = range;
}

void Game::QueueLine(const std::string& speaker, const std::string& text, float seconds, bool urgent) {
    DialogueSystem& d = Dialogue();
    if (urgent) {
        lines_.clear();
        if (d.IsOpen()) d.Close();
        anchor_.active = false;
    }
    if (lines_.size() >= 6) lines_.pop_front();
    PendingLine l;
    l.speaker = speaker;
    l.text = text;
    l.seconds = seconds;
    lines_.push_back(l);
}

void Game::Shout(const Vec3& worldPos, const std::string& text, float seconds, float scale) {
    shoutActive_ = true;
    shoutPos_ = worldPos;
    shoutText_ = text;
    shoutT_ = seconds;
    shoutDur_ = seconds;
    shoutScale_ = scale;
}

void Game::UpdateDialogue(float dt) {
    DialogueSystem& d = Dialogue();
    d.Update(dt);

    if (anchor_.active && d.IsOpen()) {
        Vec3 feet = player_.Feet();
        float dx = feet.x - anchor_.pos.x;
        float dz = feet.z - anchor_.pos.z;
        if (std::sqrt(dx * dx + dz * dz) > anchor_.range + 0.7f) {
            d.Close();
            anchor_.active = false;
        }
    }
    if (!lines_.empty() && !d.IsOpen()) {
        PendingLine l = lines_.front();
        lines_.pop_front();
        anchor_.active = false;
        d.OpenLine(l.speaker, l.text, l.seconds);
    }
}

void Game::UpdateShout(float dt, const Camera& cam) {
    if (!shoutActive_) return;
    shoutT_ -= dt;
    if (shoutT_ <= 0.0f) {
        shoutActive_ = false;
        Hud::ClearShout();
        return;
    }
    Vec3 d = shoutPos_ - cam.position;
    float z = d.Dot(cam.Forward());
    if (z < 0.25f) {
        Hud::ClearShout();
        return;
    }
    float half = std::tan(Radians(cam.fovDeg) * 0.5f);
    float aspect = (float)Renderer().Width() / (float)std::max(1, Renderer().Height());
    float ndcX = d.Dot(cam.Right()) / (z * half * aspect);
    float ndcY = d.Dot(cam.Up()) / (z * half);
    Hud::SetShout(shoutText_, Clampf(ndcX, -1.3f, 1.3f), Clampf(ndcY, -1.15f, 1.35f), shoutScale_);
}

// ---------------------------------------------------------------------------- frame

void Game::Update(float dt) {
    if (!engine_) return;
    time_ += dt;
    viewCamValid_ = false;

    UpdateFade(dt);
    UpdateUi();

    bool wantHud = InGameplay() && ui_ == UiMode::None;
    if (wantHud != hudVisible_) {
        hudVisible_ = wantHud;
        Hud::SetVisible(wantHud);
    }
    bool wantCross = wantHud && fadePhase_ == 0 && Input().IsLocked();
    if (wantCross != crosshairVisible_) {
        crosshairVisible_ = wantCross;
        Hud::SetCrosshair(wantCross);
    }

    sceneTime_ += dt;
    if (fadePhase_ != 2) {
        switch (scene_) {
            case SceneId::Title: title_->Update(*this, dt); break;
            case SceneId::Classroom: classroom_->Update(*this, dt); break;
            case SceneId::Bus: bus_->Update(*this, dt); break;
            case SceneId::Slaughterhouse: slaughter_->Update(*this, dt); break;
            case SceneId::Ending: slaughter_->UpdateCinematic(*this, dt); break;
        }
    }
    if (!wantHud) SetPrompt(false, "E", "");

    UpdateDialogue(dt);

    Camera cam = viewCamValid_ ? viewCam_ : player_.MakeCamera(Input());
    UpdateShout(dt, cam);

    if ((debugFrame_++ & 1) == 0) PublishDebug();
}

void Game::Render() {
    if (!engine_) return;
    switch (scene_) {
        case SceneId::Title: title_->Render(*this); break;
        case SceneId::Classroom: classroom_->Render(*this); break;
        case SceneId::Bus: bus_->Render(*this); break;
        case SceneId::Slaughterhouse: slaughter_->Render(*this); break;
        case SceneId::Ending: slaughter_->RenderCinematic(*this); break;
    }
}

void Game::PublishDebug() {
    RenderStats st = Renderer().LastStats();
    DialogueSystem& d = Dialogue();
    std::string prompt;
    if (promptVisible_) {
        prompt = promptKey_ + " " + promptLabel_;
        if (!promptKey2_.empty()) prompt += " | " + promptKey2_ + " " + promptLabel2_;
    }
    Vec3 feet = player_.Feet();
    addies_debug_state(SceneName(scene_), UiName(ui_), feet.x, feet.y, feet.z, Input().Yaw(), Input().Pitch(),
                       Input().IsLocked() ? 1 : 0, player_.Seated() ? 1 : 0, player_.Crouching() ? 1 : 0, d.IsOpen() ? 1 : 0,
                       d.Speaker().c_str(), d.Text().c_str(), (int)d.ChoiceCount(), d.SelectedIndex(), promptVisible_ ? 1 : 0,
                       prompt.c_str(), objText_.c_str(), fadeAlpha_, st.drawCalls, st.triangles, Renderer().Width(),
                       Renderer().Height(), Renderer().QualityReduced() ? 1 : 0, debugExtra_.c_str());
}

} // namespace addies
