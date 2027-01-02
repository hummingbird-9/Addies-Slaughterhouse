// Addie's Slaughterhouse - main game (built on the HummingbirdSRC C++ engine)
// First-person 3D WebGL2 scene: a walkable slaughterhouse room, Addie as a
// 3D extruded voxel character built from assets/addie.png, click-to-lock mouse
// look, WASD movement with capsule collision, E to talk, arrow-key dialogue.
#include "hummingbird.hpp"
#include "game/Level.hpp"
#include "game/Player.hpp"
#include "game/Story.hpp"

#include <emscripten.h>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

using namespace hb;

EM_JS(void, addie_hide_loading, (), {
    const l = document.getElementById('loading');
    if (l) {
        l.style.opacity = '0';
        window.setTimeout(function () { l.style.display = 'none'; }, 450);
    }
});

EM_JS(void, addie_debug_state, (float px, float py, float pz, float yaw, float pitch, int locked, int prompt,
                                int dialogueOpen, int dialogueNode, int dialogueSel, float addieYaw, int drawCalls,
                                int triangles, int width, int height, int lowQuality, const char* gpu), {
    window.__addie = {
        x: px, y: py, z: pz, yaw: yaw, pitch: pitch,
        locked: !!locked, prompt: !!prompt, dialogueOpen: !!dialogueOpen,
        dialogueNode: dialogueNode, dialogueSel: dialogueSel, addieYaw: addieYaw,
        drawCalls: drawCalls, triangles: triangles, width: width, height: height, lowQuality: !!lowQuality,
        gpu: UTF8ToString(gpu)
    };
});

namespace {

struct GameState {
    HummingbirdEngine engine;
    std::unique_ptr<ProceduralTextures> textures;
    addies::Level level;
    std::unique_ptr<SpriteMesh> addie;
    addies::Player player;
    RenderSettings settings;
    float time = 0.0f;
    float addieYaw = 0.0f;
    float addieBob = 0.0f;
    bool aiming = false;
    bool lastPrompt = false;
    bool lastLockHint = false;
    bool lastCrosshair = true;
    double creakTimer = 2.5;
    uint32_t rngState = 0x5EED1234u;
    int humHandle = 0;
    int roomHandle = 0;

    float Rand01() {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return (float)(rngState & 0xFFFFFFu) / (float)0x1000000u;
    }
};

GameState g;

void Setup() {
    EngineConfig cfg;
    cfg.canvasSelector = "#canvas";
    cfg.enableAudio = true;
    if (!g.engine.Init(cfg)) {
        printf("[addies] engine init failed\n");
        return;
    }

    WebGL3DRenderer& renderer = g.engine.Renderer();
    g.textures = std::make_unique<ProceduralTextures>(renderer);
    g.level.Build(renderer, *g.textures);
    g.settings = g.level.DefaultSettings();

    // HUD overlay (pointer-events: none, so clicks always reach the canvas).
    Hud::Init();
    Hud::SetTitle("ADDIE'S SLAUGHTERHOUSE", "NIGHT SHIFT  \xC2\xB7  FRESH CUTS DAILY");
    Hud::SetHint(true, "WASD WALK  \xC2\xB7  MOUSE LOOK  \xC2\xB7  E TALK  \xC2\xB7  SHIFT RUN");
    Hud::SetLockHint(true, "CLICK TO LOOK AROUND");
    Hud::SetCrosshair(true);
    Hud::SetPrompt(false, "");

    // Addie: extrude the existing 2D sprite into a real 3D mesh.
    g.addie = std::make_unique<SpriteMesh>();
    SpriteMeshOptions opts;
    opts.height = 1.74f;
    opts.depth = 0.22f;
    opts.bulge = 0.17f;
    opts.alphaThreshold = 128;
    opts.edgeFalloffPx = 7.5f;
    std::string err;
    if (SpriteTo3DMesh::Load(renderer, "assets/addie.png", opts, *g.addie, &err)) {
        const SpriteMeshStats& s = g.addie->stats;
        printf("[addies] Addie: %dx%d sprite -> %d opaque pixels, %d vertices, %d triangles, %.2f m wide, %.2f m tall\n",
               s.width, s.height, s.opaquePixels, s.vertices, s.triangles, s.worldWidth, s.worldHeight);
    } else {
        printf("[addies] ERROR: could not build Addie from sprite: %s\n", err.c_str());
    }

    g.player.Spawn(Vec3(0.0f, 0.0f, 4.9f));
    InputManager& input = g.engine.Input();
    input.SetOrientation(0.0f, -0.015f);
    input.SetSensitivity(0.0022f);

    // Dialogue graph. Arrow keys move the highlight, Enter confirms.
    DialogueSystem& dlg = g.engine.Dialogue();
    dlg.SetNodes(addies::BuildStory(), addies::NodeStart);
    dlg.SetOnOpen([]() { g.engine.Audio().Play2D(SpatialAudio::VoiceBlip, 300.0f, 0.08f, 0.45f); });
    dlg.SetOnMove([]() { g.engine.Audio().Play2D(SpatialAudio::Tone, 520.0f, 0.04f, 0.22f); });
    dlg.SetOnSelect([](int index, const DialogueChoice& choice) {
        g.engine.Audio().Play2D(SpatialAudio::VoiceBlip, 330.0f + 40.0f * (float)index, 0.07f, 0.45f);
        DialogueSystem& d = g.engine.Dialogue();
        if (choice.next >= 0) d.OpenNode(choice.next);
        else d.Close();
    });

    // Looping ambience: spatial meat-rail hum + 2D room tone.
    g.humHandle = g.engine.Audio().PlaySynth(SpatialAudio::Hum, 46.0f, 0.0f, true, Vec3(0.0f, 3.0f, -4.5f), 0.55f, true,
                                             3.0f, 26.0f);
    g.roomHandle = g.engine.Audio().Play2D(SpatialAudio::RoomTone, 240.0f, 0.0f, 0.32f, true);

    addie_hide_loading();
}

void Update(float dt) {
    g.time += dt;
    InputManager& input = g.engine.Input();
    SpatialAudio& audio = g.engine.Audio();
    DialogueSystem& dlg = g.engine.Dialogue();

    dlg.Update();
    bool dialogueOpen = dlg.IsOpen();
    g.level.Update(g.time);

    // Addie turns smoothly to face the player (her model's front is +Z).
    Vec3 addiePos = g.level.AddieStandPos();
    Vec3 toPlayer = g.player.Feet() - addiePos;
    float targetYaw = std::atan2(toPlayer.x, toPlayer.z);
    float diff = targetYaw - g.addieYaw;
    while (diff > PI) diff -= 2.0f * PI;
    while (diff < -PI) diff += 2.0f * PI;
    g.addieYaw += diff * std::min(1.0f, dt * 6.0f);
    g.addieBob = std::sin(g.time * 1.7f) * 0.011f + std::sin(g.time * 0.6f) * 0.006f;

    g.player.Update(dt, input, g.level.Colliders(), audio, !dialogueOpen);
    Camera cam = g.player.MakeCamera(input);
    Vec3 fwd = cam.Forward();

    // Interaction: look at Addie within reach and press E.
    Vec3 chest = addiePos + Vec3(0.0f, 1.05f, 0.0f);
    Vec3 toAddie = chest - cam.position;
    float dist = toAddie.Length();
    Physics::Ray ray{cam.position, fwd};
    Physics::RayHit hit = Physics::RayAABB(ray, g.level.AddieBounds().Expanded(0.12f), 4.6f);
    bool aimed = !dialogueOpen && hit.hit && dist < 4.3f && fwd.Dot(toAddie.Normalized()) > 0.84f;
    g.aiming = aimed;
    if (aimed != g.lastPrompt) {
        g.lastPrompt = aimed;
        Hud::SetPrompt(aimed, "TALK TO ADDIE");
    }
    if (aimed && input.WasKeyPressed("e")) {
        dlg.OpenNode(addies::NodeStart);
        dialogueOpen = true;
        if (g.lastPrompt) {
            g.lastPrompt = false;
            Hud::SetPrompt(false, "");
        }
    }

    bool showLockHint = !dialogueOpen && !input.IsLocked();
    if (showLockHint != g.lastLockHint) {
        g.lastLockHint = showLockHint;
        Hud::SetLockHint(showLockHint, "CLICK TO LOOK AROUND");
    }
    bool showCrosshair = !dialogueOpen;
    if (showCrosshair != g.lastCrosshair) {
        g.lastCrosshair = showCrosshair;
        Hud::SetCrosshair(showCrosshair);
    }
    if (dialogueOpen && g.lastPrompt) {
        g.lastPrompt = false;
        Hud::SetPrompt(false, "");
    }

    // Spatial audio listener follows the camera.
    audio.UpdateListener(cam.position, fwd, cam.Up());

    // Occasional chain creak from a random point along the rail.
    g.creakTimer -= dt;
    if (g.creakTimer <= 0.0) {
        g.creakTimer = 2.6 + 4.2 * g.Rand01();
        const auto& spots = g.level.PipeSpots();
        if (!spots.empty()) {
            size_t pick = (size_t)(g.Rand01() * (float)spots.size()) % spots.size();
            const addies::AudioSpot& s = spots[pick];
            audio.PlaySynth(SpatialAudio::Creak, 120.0f + 90.0f * g.Rand01(), 0.45f + 0.35f * g.Rand01(), true, s.position,
                            0.5f, false, s.refDistance, s.maxDistance);
        }
    }
}

void Render() {
    WebGL3DRenderer& r = g.engine.Renderer();
    InputManager& input = g.engine.Input();
    Camera cam = g.player.MakeCamera(input);

    r.Begin(cam, g.settings);
    for (const DrawItem& item : g.level.Items()) r.Submit(item);
    if (g.addie && g.addie->mesh.Valid()) {
        Mat4 model = Mat4::Translation(g.level.AddieStandPos() + Vec3(0.0f, g.addieBob, 0.0f)) * Mat4::RotationY(g.addieYaw);
        r.Submit(g.addie->mesh, g.addie->material, model, true, true);
    }
    r.SetLights(g.level.Lights());
    r.RenderFrame();

    RenderStats st = r.LastStats();
    DialogueSystem& dlg = g.engine.Dialogue();
    addie_debug_state(cam.position.x, cam.position.y, cam.position.z, input.Yaw(), input.Pitch(),
                      input.IsLocked() ? 1 : 0, g.aiming ? 1 : 0, dlg.IsOpen() ? 1 : 0, dlg.CurrentNode(),
                      dlg.SelectedIndex(), g.addieYaw, st.drawCalls, st.triangles, r.Width(), r.Height(),
                      r.QualityReduced() ? 1 : 0, r.GpuRendererName());
}

} // namespace

int main() {
    Setup();
    g.engine.Run(Update, Render);
    return 0;
}
