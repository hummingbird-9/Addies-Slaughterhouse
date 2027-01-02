#include "TitleScene.hpp"
#include "Game.hpp"
#include "Models.hpp"
#include "Rig.hpp"
#include "Textures.hpp"
#include <cmath>

namespace addies {

using namespace hb;

namespace {

Mesh* UploadMesh(std::vector<std::unique_ptr<Mesh>>& store, const MeshBuilder& builder) {
    auto mesh = std::make_unique<Mesh>();
    builder.UploadTo(*mesh);
    Mesh* raw = mesh.get();
    store.push_back(std::move(mesh));
    return raw;
}

} // namespace

void TitleScene::Build(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    TextureLib& lib = g.Textures();

    bus_ = g.Models().Load(r, "bus");
    addie_ = g.Models().Load(r, "addie");
    pine_ = g.Models().Load(r, "tree_pine");
    dead_ = g.Models().Load(r, "tree_dead");

    Material* mGrass = lib.Surface("t_grass", "grass", 0.95f, Vec3(0.62f, 0.67f, 0.58f));
    Material* mGrassDead = lib.Surface("t_grass_dead", "grass_dead", 0.95f, Vec3(0.66f, 0.67f, 0.58f));
    Material* mDirt = lib.Surface("t_dirt", "dirt", 0.95f, Vec3(0.78f, 0.74f, 0.68f));
    Material* mRoad = lib.Surface("t_road", "road", 0.92f, Vec3(0.60f, 0.63f, 0.68f));
    Material* mWallPale = lib.Surface("t_wall_pale", "wood_pale", 0.9f, Vec3(0.78f, 0.77f, 0.72f));
    Material* mWoodSlats = lib.Surface("t_wood_slats", "wood_slats", 0.92f, Vec3(0.70f, 0.68f, 0.64f));
    Material* mWoodDark = lib.Surface("t_wood_dark", "wood_dark", 0.95f, Vec3(0.58f, 0.57f, 0.58f));
    Material* mRoof = lib.Surface("t_roof", "wood_dark", 0.95f, Vec3(0.44f, 0.45f, 0.48f), 1.4f);
    Material* mBarnDoor = lib.Surface("t_barn_door", "barn_door", 0.9f, Vec3(0.85f, 0.82f, 0.78f));
    Material* mFence = lib.Surface("t_fence", "fence_pale", 0.92f, Vec3(0.82f, 0.80f, 0.74f));
    Material* mConcrete = lib.Surface("t_concrete_dirty", "concrete_dirty", 0.95f, Vec3(0.70f, 0.70f, 0.68f));
    Material* mPole = lib.Surface("t_pole", "barn_floor", 0.95f, Vec3(0.50f, 0.45f, 0.40f));

    Texture* signTex = lib.Sign("title_sign", "ADDIE'S SLAUGHTERHOUSE", 1024, 150, Vec3(0.035f, 0.028f, 0.022f),
                                Vec3(0.94f, 0.86f, 0.66f), Vec3(1.0f, 0.26f, 0.12f), 0.85f);
    Material* mSign = lib.GlowTex("t_glow_sign", signTex, Vec3(1.0f, 0.86f, 0.68f), 0.62f);
    Texture* roadSign = lib.Sign("title_road", "ADDIE'S SLAUGHTERHOUSE  -  2 MI", 768, 180, Vec3(0.60f, 0.58f, 0.48f),
                                 Vec3(0.09f, 0.07f, 0.05f), Vec3(0.3f, 0.25f, 0.15f), 0.1f);
    Material* mRoadSign = lib.GlowTex("t_glow_roadsign", roadSign, Vec3(0.62f, 0.60f, 0.5f), 0.16f);
    Material* mWindowGlow = lib.Flat("t_window_glow", Vec3(0.30f, 0.24f, 0.14f), 0.6f, Vec3(0.95f, 0.68f, 0.36f), 1.0f);
    Material* mLantern = lib.Flat("t_lantern", Vec3(0.4f, 0.3f, 0.15f), 0.5f, Vec3(1.0f, 0.68f, 0.34f), 7.0f);
    Material* mDark = lib.Flat("t_dark_metal", Vec3(0.09f, 0.09f, 0.085f), 0.55f);

    auto add = [&](std::unique_ptr<MeshBuilder>& b, const Material* mat, bool cast = true, bool recv = true) {
        if (!b || b->Empty()) return;
        DrawItem item;
        item.mesh = UploadMesh(meshes_, *b);
        item.material = mat;
        item.castShadow = cast;
        item.receiveShadow = recv;
        items_.push_back(item);
    };

    // ------------------------------------------------------------------ ground
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddPlane(Mat4::Identity(), 260.0f, 260.0f, 0.30f);
        b->AddPlane(Mat4::Translation(-22.0f, 0.006f, -14.0f), 50.0f, 44.0f, 0.26f, Vec3(0.86f, 0.84f, 0.80f));
        b->AddPlane(Mat4::Translation(26.0f, 0.006f, -20.0f), 44.0f, 40.0f, 0.26f, Vec3(0.86f, 0.84f, 0.80f));
        add(b, mGrass, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddPlane(Mat4::Translation(0.0f, 0.012f, 2.2f), 5.2f, 9.0f, 0.30f);
        b->AddPlane(Mat4::Translation(3.7f, 0.010f, 2.6f), 6.0f, 9.5f, 0.30f, Vec3(0.92f, 0.90f, 0.86f));
        b->AddPlane(Mat4::Translation(0.0f, 0.008f, -1.3f), 15.0f, 3.0f, 0.30f, Vec3(0.88f, 0.86f, 0.82f));
        b->AddPlane(Mat4::Translation(0.0f, 0.016f, 6.2f), 260.0f, 1.0f, 0.30f, Vec3(0.80f, 0.78f, 0.74f));
        b->AddPlane(Mat4::Translation(0.0f, 0.016f, 14.8f), 260.0f, 1.0f, 0.30f, Vec3(0.80f, 0.78f, 0.74f));
        add(b, mGrassDead, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddPlane(Mat4::Translation(0.0f, 0.02f, 10.5f), 260.0f, 7.5f, 0.25f);
        add(b, mRoad, false, true);
    }

    // ----------------------------------------------------------------- building
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 2.6f, -2.62f), Vec3(14.0f, 5.2f, 0.25f), 0.36f);
        b->AddBoxAt(Vec3(0.0f, 2.6f, -9.38f), Vec3(14.0f, 5.2f, 0.25f), 0.36f);
        b->AddBoxAt(Vec3(-7.06f, 2.6f, -6.0f), Vec3(0.25f, 5.2f, 7.0f), 0.36f);
        b->AddBoxAt(Vec3(7.06f, 2.6f, -6.0f), Vec3(0.25f, 5.2f, 7.0f), 0.36f);
        add(b, mWallPale);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 0.21f, -2.42f), Vec3(14.6f, 0.42f, 0.30f), 0.4f);
        b->AddBoxAt(Vec3(-7.20f, 0.21f, -6.0f), Vec3(0.30f, 0.42f, 7.4f), 0.4f);
        b->AddBoxAt(Vec3(7.20f, 0.21f, -6.0f), Vec3(0.30f, 0.42f, 7.4f), 0.4f);
        add(b, mConcrete);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        float u = 0.36f;
        b->AddTriangle(Vec3(7.2f, 5.2f, -2.5f), Vec3(7.2f, 5.2f, -9.5f), Vec3(7.2f, 7.15f, -6.0f), Vec2(0.0f, 5.2f * u),
                       Vec2(7.0f * u, 5.2f * u), Vec2(3.5f * u, 7.15f * u));
        b->AddTriangle(Vec3(-7.2f, 5.2f, -9.5f), Vec3(-7.2f, 5.2f, -2.5f), Vec3(-7.2f, 7.15f, -6.0f), Vec2(0.0f, 5.2f * u),
                       Vec2(7.0f * u, 5.2f * u), Vec2(3.5f * u, 7.15f * u));
        add(b, mWoodSlats);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        float ang = std::atan2(2.0f, 3.5f);
        float slope = std::sqrt(3.5f * 3.5f + 2.0f * 2.0f) + 0.35f;
        b->AddBox(Mat4::Translation(0.0f, 6.2f, -4.25f) * Mat4::RotationX(ang), Vec3(15.2f, 0.22f, slope), 0.35f);
        b->AddBox(Mat4::Translation(0.0f, 6.2f, -7.75f) * Mat4::RotationX(-ang), Vec3(15.2f, 0.22f, slope), 0.35f);
        b->AddBoxAt(Vec3(0.0f, 7.28f, -6.0f), Vec3(15.35f, 0.20f, 0.5f), 0.5f);
        add(b, mRoof);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(0.0f, 2.0f, -2.46f), 3.0f, 3.4f, Vec2(0.0f, 0.0f), Vec2(1.0f, 1.0f));
        add(b, mBarnDoor, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(-1.62f, 2.1f, -2.42f), Vec3(0.24f, 3.9f, 0.22f), 0.8f);
        b->AddBoxAt(Vec3(1.62f, 2.1f, -2.42f), Vec3(0.24f, 3.9f, 0.22f), 0.8f);
        b->AddBoxAt(Vec3(0.0f, 4.10f, -2.42f), Vec3(3.6f, 0.26f, 0.24f), 0.8f);
        for (float wx : {-3.9f, 3.9f}) {
            b->AddBoxAt(Vec3(wx, 3.56f, -2.44f), Vec3(1.39f, 0.12f, 0.16f), 0.8f);
            b->AddBoxAt(Vec3(wx, 2.14f, -2.44f), Vec3(1.39f, 0.12f, 0.16f), 0.8f);
            b->AddBoxAt(Vec3(wx - 0.64f, 2.85f, -2.44f), Vec3(0.12f, 1.54f, 0.16f), 0.8f);
            b->AddBoxAt(Vec3(wx + 0.64f, 2.85f, -2.44f), Vec3(0.12f, 1.54f, 0.16f), 0.8f);
            b->AddBoxAt(Vec3(wx, 2.85f, -2.44f), Vec3(0.07f, 1.42f, 0.12f), 0.8f);
            b->AddBoxAt(Vec3(wx, 2.85f, -2.44f), Vec3(1.2f, 0.07f, 0.12f), 0.8f);
        }
        for (float wz : {-4.3f, -7.5f}) {
            b->AddBoxAt(Vec3(7.21f, 3.52f, wz), Vec3(0.16f, 0.12f, 1.3f), 0.8f);
            b->AddBoxAt(Vec3(7.21f, 2.18f, wz), Vec3(0.16f, 0.12f, 1.3f), 0.8f);
            b->AddBoxAt(Vec3(7.21f, 2.85f, wz - 0.6f), Vec3(0.16f, 1.46f, 0.12f), 0.8f);
            b->AddBoxAt(Vec3(7.21f, 2.85f, wz + 0.6f), Vec3(0.16f, 1.46f, 0.12f), 0.8f);
            b->AddBoxAt(Vec3(7.21f, 3.25f, wz), Vec3(0.10f, 0.10f, 1.14f), 0.8f);
        }
        add(b, mWoodDark);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(0.0f, 4.72f, -2.45f), 7.2f, 1.0f, Vec2(0.0f, 0.0f), Vec2(1.0f, 1.0f));
        add(b, mSign, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        for (float wx : {-3.9f, 3.9f}) b->AddQuadUV(Mat4::Translation(wx, 2.85f, -2.46f), 1.16f, 1.30f, Vec2(0, 0), Vec2(1, 1));
        for (float wz : {-4.3f, -7.5f})
            b->AddQuadUV(Mat4::Translation(7.20f, 2.85f, wz) * Mat4::RotationY(PI * 0.5f), 1.08f, 1.22f, Vec2(0, 0), Vec2(1, 1));
        add(b, mWindowGlow, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        for (float sx : {-1.0f, 1.0f}) {
            b->AddBoxAt(Vec3(sx * 2.25f, 3.30f, -2.36f), Vec3(0.18f, 0.28f, 0.16f), 1.0f);
            b->AddBoxAt(Vec3(sx * 2.25f, 3.47f, -2.38f), Vec3(0.28f, 0.06f, 0.24f), 1.0f);
        }
        add(b, mLantern, false, false);
    }

    // ------------------------------------------------------------------- fence
    {
        auto b = std::make_unique<MeshBuilder>();
        const float posts[] = {-12.0f, -10.5f, -9.0f, -7.5f, -6.0f, -4.5f, -3.0f, -2.25f, 2.25f, 3.0f, 4.5f, 6.0f, 7.5f, 9.0f, 10.5f, 12.0f};
        const int count = (int)(sizeof(posts) / sizeof(posts[0]));
        for (int i = 0; i < count; ++i) {
            bool gate = (posts[i] == -2.25f || posts[i] == 2.25f);
            float h = gate ? 1.5f : 1.24f;
            b->AddBoxAt(Vec3(posts[i], h * 0.5f, 0.9f), Vec3(0.15f, h, 0.15f), 1.2f);
            if (i + 1 < count) {
                float a = posts[i], c = posts[i + 1];
                if (c - a < 1.6f) {
                    for (float ry : {0.42f, 0.92f}) {
                        b->AddBoxAt(Vec3((a + c) * 0.5f, ry, 0.9f), Vec3(c - a, 0.14f, 0.07f), 1.2f);
                    }
                }
            }
        }
        add(b, mFence);
    }

    // ------------------------------------------------------- poles and road sign
    {
        auto b = std::make_unique<MeshBuilder>();
        const float polesX[] = {-4.2f, 15.5f, -17.0f, 23.0f};
        for (float px : polesX) {
            b->AddCylinder(Mat4::Translation(px, 0.0f, 7.9f), 0.10f, 0.14f, 6.8f, 8, 1.0f);
            b->AddBoxAt(Vec3(px, 6.25f, 7.9f), Vec3(1.7f, 0.11f, 0.11f), 1.0f);
        }
        add(b, mPole);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddCylinder(Mat4::Translation(4.48f, 0.0f, 6.26f), 0.05f, 0.05f, 2.45f, 8, 1.0f);
        add(b, mDark);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(4.55f, 2.62f, 6.30f) * Mat4::RotationY(1.02f), 2.9f, 0.70f, Vec2(0, 0), Vec2(1, 1));
        add(b, mRoadSign, false, false);
    }

    // ------------------------------------------------------------------ lights
    lights_.clear();
    {
        Light sun;
        sun.type = LightType::Directional;
        sun.color = Vec3(0.95f, 0.93f, 0.86f);
        sun.intensity = 2.65f;
        sun.position = Vec3(-3.0f, 12.0f, 5.0f);
        sun.direction = Vec3(0.30f, -1.0f, 0.42f).Normalized();
        sun.castShadow = true;
        sun.shadowBias = 0.0014f;
        lights_.push_back(sun);
    }
    {
        Light lantern;
        lantern.type = LightType::Point;
        lantern.color = Vec3(1.0f, 0.70f, 0.40f);
        lantern.intensity = 26.0f;
        lantern.position = Vec3(0.0f, 2.95f, -1.60f);
        lantern.range = 11.0f;
        lantern.flickerAmount = 0.16f;
        lantern.flickerSpeed = 2.1f;
        lantern.flickerPhase = 0.6f;
        lights_.push_back(lantern);
    }

    settings_.exposure = 1.0f;
    settings_.bloomThreshold = 0.86f;
    settings_.bloomStrength = 0.18f;
    settings_.vignette = 0.46f;
    settings_.ssaoEnabled = true;
    settings_.aoRadius = 0.8f;
    settings_.aoBias = 0.02f;
    settings_.aoIntensity = 1.25f;
    settings_.aoStrength = 0.72f;
    settings_.fogEnabled = true;
    settings_.fogSteps = 16;
    settings_.fogDensity = 0.046f;
    settings_.fogHeightFalloff = 0.10f;
    settings_.fogGroundY = 0.0f;
    settings_.fogScatterPower = 4.0f;
    settings_.fogColor = Vec3(0.42f, 0.45f, 0.45f);
    settings_.fogLightColor = Vec3(0.17f, 0.18f, 0.18f);
    settings_.fogLightDir = Vec3(0.32f, 0.80f, 0.42f).Normalized();
    settings_.ambientSky = Vec3(0.56f, 0.60f, 0.61f);
    settings_.ambientGround = Vec3(0.24f, 0.25f, 0.21f);
    settings_.ambientIntensity = 0.82f;
    settings_.bloomEnabled = true;
    settings_.vignetteEnabled = true;

    addieYaw_ = 0.15f;
}

void TitleScene::Enter(Game& /*g*/) { time_ = 0.0f; }

Camera TitleScene::CineCamera() const {
    float t = time_;
    Vec3 pos(10.8f + 0.9f * std::sin(t * 0.055f), 2.05f + 0.10f * std::sin(t * 0.09f + 1.0f), 10.6f + 0.5f * std::cos(t * 0.045f));
    Vec3 target(-3.6f, 2.45f, -3.7f);
    Vec3 d = (target - pos).Normalized();
    Camera cam;
    cam.position = pos;
    cam.pitch = std::asin(Clampf(d.y, -1.0f, 1.0f));
    cam.yaw = std::atan2(-d.x, -d.z);
    cam.fovDeg = 52.0f;
    cam.nearZ = 0.08f;
    cam.farZ = 160.0f;
    return cam;
}

void TitleScene::Update(Game& g, float dt) {
    time_ += dt;
    if (addie_) {
        // Addie watches whoever is standing in the yard (the camera).
        Camera cam = CineCamera();
        Vec3 to = cam.position - addiePos_;
        float target = std::atan2(to.x, to.z);
        float diff = target - addieYaw_;
        while (diff > PI) diff -= 2.0f * PI;
        while (diff < -PI) diff += 2.0f * PI;
        addieYaw_ += diff * std::min(1.0f, dt * 1.5f);
        ApplyPose(*addie_, PoseStand(time_, 0.7f));
    }
    if (bus_ && bus_->Node("WheelFL")) {
        // nothing spins on the parked bus
    }
    (void)g;
}

void TitleScene::Render(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    Camera cam = CineCamera();
    r.Begin(cam, settings_);
    for (const DrawItem& item : items_) r.Submit(item);

    // Extra props are resubmitted per frame because their transforms are cheap to compute here.
    Mat4 busRoot = Mat4::Translation(-4.5f, 0.0f, 3.15f) * Mat4::RotationY(2.85f);
    if (bus_) SubmitModel(r, *bus_, busRoot, true, true);
    if (addie_) SubmitModel(r, *addie_, Mat4::Translation(addiePos_ + Vec3(0.0f, 0.0f, 0.0f)) * Mat4::RotationY(addieYaw_), true, true);

    struct TreeInst { Model* model; float x, z, yaw, scale; };
    const TreeInst trees[] = {
        {pine_, -11.5f, 1.5f, 0.3f, 1.7f},  {pine_, -10.2f, -5.5f, 1.4f, 1.9f}, {pine_, -12.5f, -11.0f, 2.2f, 1.6f},
        {pine_, 10.8f, -2.5f, 0.8f, 1.75f}, {pine_, 15.5f, -7.0f, 1.9f, 1.9f},  {pine_, 15.0f, 13.5f, 2.6f, 1.9f},
        {pine_, 9.5f, -10.5f, 0.4f, 2.0f},  {pine_, -4.5f, -13.5f, 1.1f, 1.8f}, {pine_, 3.5f, -14.5f, 2.9f, 1.7f},
        {pine_, -15.0f, -3.0f, 0.9f, 1.8f}, {pine_, -18.0f, 9.5f, 1.5f, 2.0f},  {pine_, 17.5f, 3.0f, 0.2f, 1.9f},
        {dead_, 5.4f, 1.0f, 0.4f, 1.35f},   {dead_, -8.2f, 4.6f, 1.7f, 1.3f},
        {dead_, -1.5f, -11.5f, 0.9f, 1.4f}, {dead_, 12.0f, -13.0f, 2.0f, 1.6f}, {dead_, -13.0f, 6.5f, 1.2f, 1.4f},
    };
    for (const TreeInst& t : trees) {
        if (!t.model) continue;
        Mat4 m = Mat4::Translation(t.x, 0.0f, t.z) * Mat4::RotationY(t.yaw) * Mat4::Scale(Vec3(t.scale, t.scale, t.scale));
        SubmitModel(r, *t.model, m, true, true);
    }

    r.SetLights(lights_);
    r.RenderFrame();
}

} // namespace addies
