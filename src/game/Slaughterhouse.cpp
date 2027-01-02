#include "Slaughterhouse.hpp"
#include "Game.hpp"
#include "Models.hpp"
#include "Textures.hpp"
#include <cmath>
#include <cstdio>

namespace addies {

using namespace hb;

void SlaughterhouseScene::Build(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    level_.Build(r, g.ProcTex());

    addie_ = g.Models().Load(r, "addie");
    npcs_.clear();
    npcs_.push_back(Npc{CHAR_BARNABY, g.Models().Load(r, "barnaby"), Vec3(-2.05f, 0.0f, 6.35f), 0.55f, 0.3f});
    npcs_.push_back(Npc{CHAR_SAM, g.Models().Load(r, "sam"), Vec3(1.75f, 0.0f, 5.95f), PI - 0.35f, 1.4f});
    npcs_.push_back(Npc{CHAR_MAYA, g.Models().Load(r, "maya"), Vec3(2.95f, 0.0f, 6.75f), PI + 0.15f, 2.2f});

    colliders_ = level_.Colliders();
    for (const Npc& n : npcs_) {
        colliders_.push_back(AABB{n.pos + Vec3(-0.32f, 0.0f, -0.32f), n.pos + Vec3(0.32f, 1.75f, 0.32f)});
    }
}

void SlaughterhouseScene::Enter(Game& g) {
    time_ = 0.0f;
    metAddie_ = false;
    addieYaw_ = PI; // start facing the entrance
    addieBob_ = 0.0f;
    creakTimer_ = 2.5;

    FirstPersonController& p = g.Player();
    CharacterConfig cfg;
    cfg.radius = 0.32f;
    cfg.standHeight = 1.72f;
    cfg.crouchHeight = 1.02f;
    cfg.standEye = 1.62f;
    cfg.crouchEye = 0.94f;
    cfg.walkSpeed = 3.4f;
    cfg.runSpeed = 5.0f;
    cfg.crouchSpeed = 1.8f;
    cfg.stepVolume = 0.40f;
    cfg.fovDeg = 72.0f;
    cfg.farZ = 140.0f;
    p.Configure(cfg);
    p.Spawn(Vec3(0.0f, 0.0f, 4.9f));
    g.Input().SetOrientation(0.0f, -0.015f);
    g.Dialogue().Close();

    if (!loopStarted_) {
        loopStarted_ = true;
        humHandle_ = g.Audio().PlaySynth(SpatialAudio::Hum, 46.0f, 0.0f, true, Vec3(0.0f, 3.0f, -4.5f), 0.55f, true, 3.0f, 26.0f);
        roomHandle_ = g.Audio().Play2D(SpatialAudio::RoomTone, 240.0f, 0.0f, 0.32f, true);
    }
}

void SlaughterhouseScene::Exit(Game& g) {
    if (!loopStarted_) return;
    loopStarted_ = false;
    g.Audio().Stop(humHandle_);
    g.Audio().Stop(roomHandle_);
    humHandle_ = 0;
    roomHandle_ = 0;
}

void SlaughterhouseScene::PoseActors(float t) {
    if (addie_) {
        Pose ap = PoseStand(t, 0.7f);
        ap.headDown = 0.04f + 0.03f * std::sin(t * 0.9f);
        ap.headYaw = 0.10f * std::sin(t * 0.42f);
        ApplyPose(*addie_, ap);
    }
    for (const Npc& n : npcs_) {
        if (!n.model) continue;
        Pose p = PoseStand(t, n.seed);
        if (n.charId == CHAR_BARNABY) {
            // nervous tour-guide sway
            p.headYaw = 0.3f * std::sin(t * 0.8f + 0.4f);
            p.armLForward = 0.25f + 0.2f * std::sin(t * 1.3f);
            p.foreLForward = 0.7f;
        } else if (n.charId == CHAR_MAYA) {
            p.headYaw = 0.35f * std::sin(t * 1.1f + n.seed);
        }
        ApplyPose(*n.model, p);
    }
}

void SlaughterhouseScene::Update(Game& g, float dt) {
    time_ += dt;
    InputManager& input = g.Input();
    SpatialAudio& audio = g.Audio();
    FirstPersonController& p = g.Player();
    DialogueSystem& dlg = g.Dialogue();

    level_.Update(time_);
    PoseActors(time_);
    p.Update(dt, input, colliders_, &audio, g.AllowPlayerInput());

    Vec3 addiePos = level_.AddieStandPos();
    Vec3 feet = p.Feet();
    Vec3 toPlayer = feet - addiePos;
    float targetYaw = std::atan2(toPlayer.x, toPlayer.z);
    float diff = targetYaw - addieYaw_;
    while (diff > PI) diff -= 2.0f * PI;
    while (diff < -PI) diff += 2.0f * PI;
    addieYaw_ += diff * std::min(1.0f, dt * 5.0f);
    addieBob_ = std::sin(time_ * 1.7f) * 0.011f + std::sin(time_ * 0.6f) * 0.006f;

    // ---- pick a talk target: Addie in her spot, or either chaperone near the entrance.
    int candChar = -1;
    Vec3 candAnchor(0.0f, 0.0f, 0.0f);
    float candRange = 2.4f;

    float adx = feet.x - addiePos.x, adz = feet.z - addiePos.z;
    float addieDist = std::sqrt(adx * adx + adz * adz);
    if (addieDist < 4.3f && feet.z > -3.2f) {
        Vec3 toAddie = (addiePos + Vec3(0.0f, 1.0f, 0.0f)) - p.Eye();
        float facing = p.MakeCamera(input).Forward().Dot(toAddie.Normalized());
        if (facing > 0.35f || addieDist < 2.6f) {
            candChar = CHAR_ADDIE;
            candAnchor = addiePos;
            candRange = 5.2f;
        }
    }
    Camera lookCam = p.MakeCamera(input);
    Vec3 fwdNow = lookCam.Forward();
    for (const Npc& n : npcs_) {
        float dx = feet.x - n.pos.x, dz = feet.z - n.pos.z;
        float d = std::sqrt(dx * dx + dz * dz);
        Vec3 toN = (n.pos + Vec3(0.0f, 1.25f, 0.0f)) - p.Eye();
        bool looking = fwdNow.Dot(toN.Normalized()) > 0.15f;
        if (d < 2.15f && (looking || d < 1.0f) && (candChar < 0 || d < 1.3f)) {
            candChar = n.charId;
            candAnchor = n.pos;
            candRange = 2.5f;
        }
    }

    bool dlgOpen = dlg.IsOpen();
    if (candChar >= 0 && !dlgOpen) {
        g.SetPrompt(true, "E", "TALK TO " + CharacterName(candChar, g.NamesRef()));
    } else {
        g.SetPrompt(false, "E", "");
    }

    if (g.AllowPlayerInput() && input.WasKeyPressed("e") && !dlgOpen && candChar >= 0) {
        if (candChar == CHAR_ADDIE) metAddie_ = true;
        g.StartTalk(candChar, 2, candAnchor, candRange);
    }

    if (metAddie_) g.SetObjective("TOUR", "ASK ADDIE WHAT'S FOR DINNER");
    else g.SetObjective("TOUR", "FIND ADDIE - SHE'S BY THE HOOKS");

    // ---- ambience: chain creaks along the rail.
    creakTimer_ -= dt;
    if (creakTimer_ <= 0.0) {
        creakTimer_ = 2.6 + 4.2 * g.Rand01();
        const auto& spots = level_.PipeSpots();
        if (!spots.empty()) {
            size_t pick = (size_t)(g.Rand01() * (float)spots.size()) % spots.size();
            const AudioSpot& s = spots[pick];
            audio.PlaySynth(SpatialAudio::Creak, 120.0f + 90.0f * g.Rand01(), 0.45f + 0.35f * g.Rand01(), true, s.position, 0.5f, false,
                            s.refDistance, s.maxDistance);
        }
    }

    Camera cam = p.MakeCamera(input);
    audio.UpdateListener(cam.position, cam.Forward(), cam.Up());

    char extra[128];
    std::snprintf(extra, sizeof(extra), "metAddie=%d cand=%d addieDist=%.2f", metAddie_ ? 1 : 0, candChar, addieDist);
    g.SetDebugExtra(extra);
}

void SlaughterhouseScene::Render(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    Camera cam = g.Player().MakeCamera(g.Input());

    r.Begin(cam, level_.DefaultSettings());
    for (const DrawItem& item : level_.Items()) r.Submit(item);
    if (addie_) {
        Mat4 model = Mat4::Translation(level_.AddieStandPos() + Vec3(0.0f, addieBob_, 0.0f)) * Mat4::RotationY(addieYaw_);
        SubmitModel(r, *addie_, model, true, true);
    }
    for (const Npc& n : npcs_) {
        if (!n.model) continue;
        SubmitModel(r, *n.model, Mat4::Translation(n.pos) * Mat4::RotationY(n.yaw), true, true);
    }
    r.SetLights(level_.Lights());
    r.RenderFrame();
}

void SlaughterhouseScene::EnterCinematic(Game& g) {
    cineTime_ = 0.0f;
    cineAddieYawSet_ = false;
    if (!loopStarted_) {
        loopStarted_ = true;
        humHandle_ = g.Audio().PlaySynth(SpatialAudio::Hum, 46.0f, 0.0f, true, Vec3(0.0f, 3.0f, -4.5f), 0.5f, true, 3.0f, 26.0f);
        roomHandle_ = g.Audio().Play2D(SpatialAudio::RoomTone, 240.0f, 0.0f, 0.3f, true);
    }
}

void SlaughterhouseScene::UpdateCinematic(Game& g, float dt) {
    cineTime_ += dt;
    level_.Update(time_ + cineTime_);
    PoseActors(time_ + cineTime_);
    float targetYaw = 0.10f; // facing the camera in the aisle
    if (!cineAddieYawSet_) {
        addieYaw_ = targetYaw;
        cineAddieYawSet_ = true;
    }
    addieBob_ = std::sin((time_ + cineTime_) * 1.7f) * 0.008f;
    g.SetPrompt(false, "E", "");
}

void SlaughterhouseScene::RenderCinematic(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    Camera cam;
    float push = std::min(1.4f, cineTime_ * 0.09f);
    cam.position = Vec3(0.55f - 0.1f * push, 1.72f, 4.9f - push);
    Vec3 target(0.0f, 1.22f, level_.AddieStandPos().z);
    Vec3 d = (target - cam.position).Normalized();
    cam.pitch = std::asin(Clampf(d.y, -1.0f, 1.0f));
    cam.yaw = std::atan2(-d.x, -d.z);
    cam.fovDeg = 50.0f;
    cam.nearZ = 0.05f;
    cam.farZ = 140.0f;

    RenderSettings st = level_.DefaultSettings();
    st.exposure = 1.12f;
    st.vignette = 0.58f;
    r.Begin(cam, st);
    for (const DrawItem& item : level_.Items()) r.Submit(item);
    if (addie_) {
        Mat4 model = Mat4::Translation(level_.AddieStandPos() + Vec3(0.0f, addieBob_, 0.0f)) * Mat4::RotationY(addieYaw_);
        SubmitModel(r, *addie_, model, true, true);
    }
    for (const Npc& n : npcs_) {
        if (!n.model) continue;
        SubmitModel(r, *n.model, Mat4::Translation(n.pos) * Mat4::RotationY(n.yaw), true, true);
    }
    r.SetLights(level_.Lights());
    r.RenderFrame();
}

} // namespace addies
