#include "BusScene.hpp"
#include "Game.hpp"
#include "Models.hpp"
#include "Textures.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace addies {

using namespace hb;

namespace {

const float kRows[6] = {2.10f, 1.05f, 0.0f, -1.05f, -2.10f, -3.15f};
const float kFloorY = 0.55f;
const float kSeatX = 0.80f;
const float kSeatZOff = 0.02f;
const float kHip = 0.48f;
const float kPeriod = 32.0f;
const float kArriveStart = 74.0f;
const float kArriveDone = 78.2f;
const float kCruise = 13.5f;

struct ChatDef {
    float t;
    int who;
    const char* text;
};

const ChatDef kChatter[] = {
    {1.6f, CHAR_BARNABY, "Bus 14, doors are closed! Hands and feet inside the vehicle, permission slips where I can see them!"},
    {7.2f, CHAR_BARNABY, "Look alive, class! A field trip is a classroom with worse air conditioning!"},
    {27.5f, CHAR_MAYA, "Is it just me or is this fog getting thicker? It's like a blanket. A wet blanket. That wants to eat us."},
    {35.0f, CHAR_DIEGO, "Fun fact: the average slaughterhouse tour lasts forty minutes. The average student remembers it forever. For legal reasons that's a joke."},
    {42.5f, CHAR_OTIS, "Mr. Barnaby, are there vegan options at the slaughterhouse? ... Sir? ... He's just gripping the wheel harder."},
    {49.5f, CHAR_ROSA, "I posted a photo of the fog. Three people commented 'rest in peace'. Why would they say that?"},
    {56.0f, CHAR_ELI, "The cows stopped chewing. They all looked at the bus. I don't think this place likes visitors."},
    {61.0f, CHAR_JUNE, "I can see a sign! 'Addie's Slaughterhouse: Fresh Cuts Daily'. Cute. Very reassuring. Love that for us."},
    {65.5f, CHAR_OTIS, "Wait. Did anyone else see her? The lady on the porch. She waved at me with... was that a knife?"},
    {69.0f, CHAR_SAM, "Yo, {name}. Whatever happens in there, don't say 'what's for dinner'. My cousin said that and now he's a vegetarian."},
};
const int kChatterCount = (int)(sizeof(kChatter) / sizeof(kChatter[0]));

Mesh* UploadMesh(std::vector<std::unique_ptr<Mesh>>& store, const MeshBuilder& builder) {
    auto mesh = std::make_unique<Mesh>();
    builder.UploadTo(*mesh);
    Mesh* raw = mesh.get();
    store.push_back(std::move(mesh));
    return raw;
}

float Smooth(float t) {
    t = Clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float EaseOut(float t) {
    t = Clampf(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t);
}

float AngleTo(float from, float to, float maxStep) {
    float d = to - from;
    while (d > PI) d -= 2.0f * PI;
    while (d < -PI) d += 2.0f * PI;
    if (d > maxStep) d = maxStep;
    if (d < -maxStep) d = -maxStep;
    return from + d;
}

Pose PointPose() {
    Pose p;
    p.armRForward = 1.50f;
    p.armROut = 0.06f;
    p.foreRForward = 0.04f;
    p.armLForward = 0.10f;
    p.armLOut = 0.10f;
    p.foreLForward = 0.20f;
    p.torsoDown = 0.05f;
    p.torsoYaw = -0.12f;
    p.headDown = 0.02f;
    return p;
}

Pose ReachPose() {
    Pose p;
    p.armLForward = p.armRForward = 1.32f;
    p.armLOut = p.armROut = 0.10f;
    p.foreLForward = p.foreRForward = 0.18f;
    p.torsoDown = 0.32f;
    p.headDown = 0.12f;
    return p;
}

Pose HoistPose() {
    Pose p;
    p.armLForward = p.armRForward = 2.55f;
    p.armLOut = p.armROut = 0.20f;
    p.foreLForward = p.foreRForward = 0.10f;
    p.torsoDown = -0.08f;
    p.headDown = -0.30f;
    return p;
}

Pose WindupPose() {
    Pose p = HoistPose();
    p.armLForward = p.armRForward = 2.85f;
    p.torsoDown = -0.14f;
    return p;
}

Pose FollowPose() {
    Pose p;
    p.armLForward = p.armRForward = 0.80f;
    p.armLOut = p.armROut = 0.12f;
    p.foreLForward = p.foreRForward = 0.15f;
    p.torsoDown = 0.36f;
    p.headDown = 0.10f;
    return p;
}

Pose KidGrabbedPose() {
    Pose p = PoseSit(kHip, 0.5f, 0.4f);
    p.torsoDown = 0.18f;
    p.headDown = -0.18f;
    p.armLOut = p.armROut = 0.32f;
    p.armLForward = p.armRForward = 0.45f;
    p.foreLForward = p.foreRForward = 0.35f;
    return p;
}

Pose KidTurnedPose() {
    Pose p = PoseSit(kHip, 0.30f, 0.8f);
    p.torsoYaw = -0.72f;
    p.headYaw = -0.85f;
    p.torsoDown = 0.04f;
    return p;
}

} // namespace

Vec3 BusScene::SeatFeet(int row, int sideIdx) {
    float x = sideIdx == 0 ? kSeatX : -kSeatX;
    return Vec3(x, kFloorY, kRows[row] + kSeatZOff);
}

std::vector<AABB> BusScene::BuildColliders() const {
    std::vector<AABB> c;
    c.push_back(AABB{Vec3(-1.5f, -1.0f, -4.9f), Vec3(1.5f, kFloorY, 4.9f)});
    c.push_back(AABB{Vec3(-1.5f, 2.52f, -4.9f), Vec3(1.5f, 3.4f, 4.9f)});
    c.push_back(AABB{Vec3(1.18f, kFloorY, -4.9f), Vec3(1.6f, 3.0f, 4.9f)});
    c.push_back(AABB{Vec3(-1.6f, kFloorY, -4.9f), Vec3(-1.18f, 3.0f, 4.9f)});
    c.push_back(AABB{Vec3(-1.6f, kFloorY, -4.9f), Vec3(1.6f, 3.0f, -4.42f)});
    c.push_back(AABB{Vec3(-1.6f, kFloorY, 2.80f), Vec3(1.6f, 3.0f, 4.9f)});
    for (int r = 0; r < 6; ++r) {
        float z = kRows[r];
        c.push_back(AABB{Vec3(0.38f, kFloorY, z - 0.32f), Vec3(1.22f, 1.34f, z + 0.32f)});
        c.push_back(AABB{Vec3(-1.22f, kFloorY, z - 0.32f), Vec3(-0.38f, 1.34f, z + 0.32f)});
    }
    c.push_back(AABB{Vec3(-1.22f, kFloorY, -4.45f), Vec3(1.22f, 1.45f, -3.96f)});
    return c;
}

void BusScene::Build(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    TextureLib& lib = g.Textures();

    busModel_ = g.Models().Load(r, "bus");
    pine_ = g.Models().Load(r, "tree_pine");
    dead_ = g.Models().Load(r, "tree_dead");
    for (int i = 0; i < CHAR_COUNT; ++i) {
        if (i == CHAR_BARNABY) continue;
        charModels_[i] = g.Models().Load(r, CharDef(i).model);
    }
    charModels_[CHAR_BARNABY] = g.Models().Load(r, "barnaby");
    colliders_ = BuildColliders();

    // ----------------------------------------------------------- materials
    Material* mGrass = lib.Surface("b_grass", "grass", 0.95f, Vec3(0.60f, 0.66f, 0.57f));
    Material* mGrassDead = lib.Surface("b_grass_dead", "grass_dead", 0.95f, Vec3(0.62f, 0.64f, 0.56f));
    Material* mRoad = lib.Surface("b_road", "road", 0.92f, Vec3(0.58f, 0.61f, 0.66f));
    Material* mDirt = lib.Surface("b_dirt", "dirt", 0.95f, Vec3(0.78f, 0.74f, 0.68f));
    Material* mFence = lib.Surface("b_fence", "fence_pale", 0.92f, Vec3(0.78f, 0.76f, 0.70f));
    Material* mPole = lib.Surface("b_pole", "barn_floor", 0.95f, Vec3(0.46f, 0.41f, 0.36f));
    Material* mBarn = lib.Surface("b_barn", "brick_grey", 0.95f, Vec3(0.52f, 0.36f, 0.30f), 1.2f);
    Material* mRoof = lib.Surface("b_roof", "wood_dark", 0.95f, Vec3(0.42f, 0.43f, 0.46f), 1.3f);
    Material* mHay = lib.Flat("b_hay", Vec3(0.55f, 0.46f, 0.26f), 0.95f);
    Material* mMark = lib.Flat("b_mark", Vec3(0.62f, 0.55f, 0.30f), 0.85f);
    Material* mPost = lib.Flat("b_post", Vec3(0.78f, 0.77f, 0.70f), 0.8f);
    Material* mRed = lib.Flat("b_post_red", Vec3(0.42f, 0.07f, 0.05f), 0.7f);
    Material* mSilo = lib.Flat("b_silo", Vec3(0.42f, 0.44f, 0.44f), 0.8f);
    Texture* roadSignTex = lib.Sign("b_road_sign", "ADDIE'S SLAUGHTERHOUSE\nNEXT RIGHT", 512, 300, Vec3(0.52f, 0.48f, 0.36f),
                                    Vec3(0.08f, 0.06f, 0.04f), Vec3(0.3f, 0.25f, 0.15f), 0.15f);
    Material* mRoadSign = lib.GlowTex("b_road_sign_m", roadSignTex, Vec3(0.62f, 0.60f, 0.5f), 0.22f);
    shardMat_ = lib.Flat("b_shard", Vec3(0.62f, 0.74f, 0.78f), 0.05f, Vec3(0.35f, 0.42f, 0.45f), 0.55f, 0.62f, true);

    auto submitBuilder = [&](std::unique_ptr<MeshBuilder>& b, const Material* mat, bool cast, bool recv) {
        if (!b || b->Empty()) return;
        DrawItem item;
        item.mesh = UploadMesh(meshes_, *b);
        item.material = mat;
        item.castShadow = cast;
        item.receiveShadow = recv;
        loopItems_.push_back(item);
    };

    staticWorld_.clear();
    loopItems_.clear();

    // ------------------------------------------------------------ ground (static)
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddPlane(Mat4::Translation(0.0f, 0.0f, -60.0f), 360.0f, 420.0f, 0.30f);
        b->AddPlane(Mat4::Translation(-22.0f, 0.004f, -30.0f), 30.0f, 120.0f, 0.24f, Vec3(0.86f, 0.84f, 0.80f));
        b->AddPlane(Mat4::Translation(16.0f, 0.004f, -20.0f), 24.0f, 100.0f, 0.24f, Vec3(0.86f, 0.84f, 0.80f));
        DrawItem item;
        item.mesh = UploadMesh(meshes_, *b);
        item.material = mGrass;
        item.castShadow = false;
        item.receiveShadow = true;
        staticWorld_.push_back(item);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        // Road centre at x = -1.7 so the bus sits in the right-hand lane.
        b->AddPlane(Mat4::Translation(-1.7f, 0.02f, -60.0f), 8.6f, 420.0f, 0.25f);
        DrawItem item;
        item.mesh = UploadMesh(meshes_, *b);
        item.material = mRoad;
        item.castShadow = false;
        item.receiveShadow = true;
        staticWorld_.push_back(item);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddPlane(Mat4::Translation(2.75f, 0.012f, -60.0f), 0.8f, 420.0f, 0.32f);
        b->AddPlane(Mat4::Translation(-6.15f, 0.012f, -60.0f), 0.8f, 420.0f, 0.32f);
        DrawItem item;
        item.mesh = UploadMesh(meshes_, *b);
        item.material = mGrassDead;
        item.castShadow = false;
        item.receiveShadow = true;
        staticWorld_.push_back(item);
    }

    // ------------------------------------------------------ one 32 m world period
    {
        auto b = std::make_unique<MeshBuilder>();
        // Left fence (close, +X side).
        for (int i = 0; i < 8; ++i) {
            float z = (float)i * 4.0f;
            b->AddBoxAt(Vec3(3.05f, 0.62f, z), Vec3(0.14f, 1.24f, 0.14f), 1.2f);
            if (i + 1 < 8) {
                b->AddBoxAt(Vec3(3.05f, 0.46f, z + 2.0f), Vec3(0.07f, 0.15f, 4.0f), 1.2f);
                b->AddBoxAt(Vec3(3.05f, 0.92f, z + 2.0f), Vec3(0.07f, 0.15f, 4.0f), 1.2f);
            }
        }
        // Right fence (farther out).
        for (int i = 0; i < 6; ++i) {
            float z = (float)i * 5.333f;
            b->AddBoxAt(Vec3(-9.8f, 0.62f, z), Vec3(0.15f, 1.24f, 0.15f), 1.2f);
            b->AddBoxAt(Vec3(-9.8f, 0.46f, z + 2.666f), Vec3(0.07f, 0.15f, 5.333f), 1.2f);
            b->AddBoxAt(Vec3(-9.8f, 0.92f, z + 2.666f), Vec3(0.07f, 0.15f, 5.333f), 1.2f);
        }
        submitBuilder(b, mFence, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        // Lane dashes.
        for (int i = 0; i < 6; ++i) {
            b->AddBoxAt(Vec3(-1.7f, 0.032f, (float)i * 5.333f), Vec3(0.16f, 0.012f, 2.6f), 1.0f);
        }
        // Reflector posts along both shoulders.
        for (int i = 0; i < 4; ++i) {
            float z = 2.0f + (float)i * 8.0f;
            b->AddBoxAt(Vec3(2.32f, 0.42f, z), Vec3(0.07f, 0.84f, 0.07f), 1.0f);
            b->AddBoxAt(Vec3(-5.72f, 0.42f, z + 4.0f), Vec3(0.07f, 0.84f, 0.07f), 1.0f);
        }
        submitBuilder(b, mPost, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        for (int i = 0; i < 4; ++i) {
            float z = 2.0f + (float)i * 8.0f;
            b->AddBoxAt(Vec3(2.32f, 0.74f, z), Vec3(0.075f, 0.14f, 0.075f), 1.0f);
            b->AddBoxAt(Vec3(-5.72f, 0.74f, z + 4.0f), Vec3(0.075f, 0.14f, 0.075f), 1.0f);
        }
        submitBuilder(b, mRed, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        // Utility poles on the right side of the road.
        for (float pz : {5.0f, 21.0f}) {
            b->AddCylinder(Mat4::Translation(-6.8f, 0.0f, pz), 0.11f, 0.15f, 7.6f, 8, 1.0f);
            b->AddBoxAt(Vec3(-6.8f, 7.0f, pz), Vec3(1.9f, 0.12f, 0.12f), 1.0f);
            b->AddBoxAt(Vec3(-6.8f, 6.6f, pz), Vec3(1.2f, 0.08f, 0.08f), 1.0f);
        }
        submitBuilder(b, mPole, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        // A farmhouse silhouette far on the left and a hay barn on the right.
        b->AddBoxAt(Vec3(14.5f, 2.0f, 13.0f), Vec3(7.0f, 4.0f, 5.0f), 0.5f);
        b->AddBox(Mat4::Translation(14.5f, 4.9f, 13.0f) * Mat4::RotationX(0.50f), Vec3(7.5f, 0.2f, 3.2f), 0.7f);
        b->AddBox(Mat4::Translation(14.5f, 4.9f, 13.0f) * Mat4::RotationX(-0.50f), Vec3(7.5f, 0.2f, 3.2f), 0.7f);
        b->AddBoxAt(Vec3(-17.5f, 2.2f, 18.0f), Vec3(8.0f, 4.4f, 6.0f), 0.5f);
        b->AddBox(Mat4::Translation(-17.5f, 5.5f, 18.0f) * Mat4::RotationX(0.42f), Vec3(8.6f, 0.22f, 3.8f), 0.7f);
        b->AddBox(Mat4::Translation(-17.5f, 5.5f, 18.0f) * Mat4::RotationX(-0.42f), Vec3(8.6f, 0.22f, 3.8f), 0.7f);
        submitBuilder(b, mBarn, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddCylinder(Mat4::Translation(10.0f, 0.0f, 9.0f), 1.25f, 1.25f, 7.5f, 14, 0.6f);
        b->AddSphere(Mat4::Translation(10.0f, 7.5f, 9.0f), 1.25f, 14, 6, 0.6f);
        submitBuilder(b, mSilo, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        for (int i = 0; i < 3; ++i) {
            float hz = 4.0f + (float)i * 9.0f;
            b->AddCylinder(Mat4::Translation(5.6f, 0.55f, hz), 0.62f, 0.62f, 1.1f, 14, 0.8f);
        }
        submitBuilder(b, mHay, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddCylinder(Mat4::Translation(4.5f, 0.0f, 25.0f), 0.07f, 0.07f, 2.6f, 8, 1.0f);
        b->AddCylinder(Mat4::Translation(6.1f, 0.0f, 25.0f), 0.07f, 0.07f, 2.6f, 8, 1.0f);
        submitBuilder(b, mPole, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(5.3f, 2.85f, 24.96f), 3.2f, 1.9f, Vec2(0, 0), Vec2(1, 1));
        b->AddQuadUV(Mat4::Translation(5.3f, 2.85f, 25.04f) * Mat4::RotationY(PI), 3.2f, 1.9f, Vec2(0, 0), Vec2(1, 1));
        submitBuilder(b, mRoadSign, false, false);
    }

    trees_.clear();
    trees_ = {
        {false, 7.0f, 3.0f, 1.5f, 0.4f},   {false, 10.5f, 15.0f, 1.9f, 1.3f}, {false, 16.0f, 24.0f, 1.7f, 2.5f},
        {false, -13.5f, 8.0f, 1.7f, 0.9f}, {false, -15.0f, 26.0f, 2.0f, 1.8f}, {true, -11.5f, 20.0f, 1.4f, 0.6f},
        {true, 6.2f, 21.5f, 1.25f, 2.1f},  {true, -13.0f, 2.0f, 1.5f, 1.2f},   {false, 8.8f, 30.0f, 1.6f, 0.2f},
        {false, -20.0f, 14.0f, 2.2f, 2.2f},
    };

    // Shatter mesh: a handful of thin glass triangles around the origin.
    {
        MeshBuilder b;
        const Vec3 a(0.0f, 0.0f, 0.0f), c(0.22f, 0.02f, 0.05f), d(0.05f, 0.2f, -0.04f);
        b.AddTriangle(a, c, d, Vec2(0, 0), Vec2(0.4f, 0), Vec2(0.1f, 0.4f));
        b.AddTriangle(a, Vec3(-0.12f, 0.2f, 0.02f), Vec3(0.15f, 0.06f, -0.05f), Vec2(0, 0), Vec2(0.3f, 0.5f), Vec2(0.5f, 0.1f));
        b.AddTriangle(Vec3(0.02f, 0.02f, 0.02f), Vec3(0.18f, -0.14f, 0.05f), Vec3(-0.08f, -0.1f, 0.03f), Vec2(0, 0), Vec2(0.4f, 0), Vec2(0.1f, 0.4f));
        shardMesh_ = UploadMesh(meshes_, b);
    }

    // ------------------------------------------------------------------ lights
    lights_.clear();
    {
        Light sun;
        sun.type = LightType::Directional;
        sun.color = Vec3(0.95f, 0.93f, 0.86f);
        sun.intensity = 2.65f;
        sun.position = Vec3(-3.0f, 11.0f, 2.0f);
        sun.direction = Vec3(0.26f, -1.0f, 0.36f).Normalized();
        sun.castShadow = true;
        sun.shadowBias = 0.0014f;
        lights_.push_back(sun);
    }
    {
        Light a;
        a.type = LightType::Point;
        a.color = Vec3(1.0f, 0.80f, 0.58f);
        a.intensity = 3.6f;
        a.position = Vec3(0.0f, 2.28f, 1.1f);
        a.range = 5.5f;
        a.flickerAmount = 0.05f;
        a.flickerSpeed = 5.0f;
        a.flickerPhase = 0.4f;
        lights_.push_back(a);
    }
    {
        Light b;
        b.type = LightType::Point;
        b.color = Vec3(1.0f, 0.80f, 0.58f);
        b.intensity = 3.6f;
        b.position = Vec3(0.0f, 2.28f, -1.9f);
        b.range = 5.5f;
        b.flickerAmount = 0.05f;
        b.flickerSpeed = 4.1f;
        b.flickerPhase = 2.2f;
        lights_.push_back(b);
    }

    settings_.exposure = 1.0f;
    settings_.bloomThreshold = 0.86f;
    settings_.bloomStrength = 0.16f;
    settings_.vignette = 0.44f;
    settings_.ssaoEnabled = true;
    settings_.aoRadius = 0.7f;
    settings_.aoBias = 0.02f;
    settings_.aoIntensity = 1.2f;
    settings_.aoStrength = 0.7f;
    settings_.fogEnabled = true;
    settings_.fogSteps = 16;
    settings_.fogDensity = 0.045f;
    settings_.fogHeightFalloff = 0.10f;
    settings_.fogGroundY = 0.0f;
    settings_.fogScatterPower = 4.0f;
    settings_.fogColor = Vec3(0.42f, 0.45f, 0.45f);
    settings_.fogLightColor = Vec3(0.17f, 0.18f, 0.18f);
    settings_.fogLightDir = Vec3(0.30f, 0.80f, 0.45f).Normalized();
    settings_.ambientSky = Vec3(0.56f, 0.60f, 0.61f);
    settings_.ambientGround = Vec3(0.25f, 0.26f, 0.22f);
    settings_.ambientIntensity = 0.82f;
    settings_.bloomEnabled = true;
    settings_.vignetteEnabled = true;
}

Mat4 BusScene::BusMatrix() const {
    float moving = Clampf(speed_ / 8.0f, 0.0f, 1.0f);
    float y = (0.012f * std::sin(time_ * 9.1f) + 0.008f * std::sin(time_ * 13.7f + 1.0f)) * (0.35f + 0.65f * moving);
    float roll = (0.0035f * std::sin(time_ * 1.9f) + 0.002f * std::sin(time_ * 5.3f)) * moving;
    float pitch = 0.0025f * std::sin(time_ * 2.3f + 0.7f) * moving;
    if (stompT_ > 0.0f) {
        float k = Clampf(stompT_ / 0.45f, 0.0f, 1.0f);
        y += std::sin(stompT_ * 34.0f) * 0.05f * k;
        roll += std::sin(stompT_ * 27.0f) * 0.014f * k;
    }
    return Mat4::Translation(0.0f, y, 0.0f) * Mat4::RotationZ(roll) * Mat4::RotationX(pitch);
}

void BusScene::ResetActors(Game& g) {
    (void)g;
    for (int r = 0; r < 6; ++r)
        for (int s = 0; s < 2; ++s) occ_[r][s] = -1;
    occ_[0][0] = CHAR_ADDIE;
    occ_[1][0] = CHAR_MAYA;
    occ_[1][1] = CHAR_PHONEKID;
    occ_[2][1] = CHAR_OTIS;
    occ_[3][0] = CHAR_SAM;
    occ_[4][0] = CHAR_DIEGO;
    occ_[4][1] = CHAR_ROSA;
    occ_[5][0] = CHAR_ELI;
    occ_[5][1] = CHAR_JUNE;

    for (int i = 0; i < CHAR_COUNT; ++i) {
        actors_[i] = Actor();
        actors_[i].charId = i;
        actors_[i].seed = 1.7f + 1.3f * (float)i;
        actors_[i].active = false;
    }
    for (int r = 0; r < 6; ++r) {
        for (int s = 0; s < 2; ++s) {
            int id = occ_[r][s];
            if (id < 0) continue;
            Actor& a = actors_[id];
            a.active = true;
            a.seated = true;
            a.row = r;
            a.sideIdx = s;
            a.mode = 0;
            a.pos = SeatFeet(r, s);
            a.yaw = 0.0f;
        }
    }
}

void BusScene::Enter(Game& g) {
    time_ = 0.0f;
    rideT_ = 0.0f;
    rideDist_ = 0.0f;
    speed_ = 0.0f;
    arrived_ = false;
    arrLine1_ = arrLine2_ = arrLine3_ = false;
    chatterIdx_ = 0;
    stage_ = 0;
    stageT_ = 0.0f;
    hasSat_ = false;
    sitLerp_ = 1.0f;
    glassBroken_ = false;
    liftShout_ = false;
    kidFlying_ = false;
    kidFlightT_ = -1.0f;
    shards_.clear();
    shakeT_ = 0.0f;
    stompT_ = 0.0f;
    camAssist_ = false;
    barnabyPos_ = Vec3(0.78f, kFloorY, 3.52f);
    barnabyYaw_ = 0.0f;
    barnabyPath_.clear();
    barnabyPathIdx_ = 0;
    lastDebugStage_ = -1;

    if (busModel_) {
        busModel_->ResetToRest();
        ModelNode* g1 = busModel_->Node("GlassR1");
        if (g1) g1->visible = true;
        ModelNode* ga = busModel_->Node("GlassAll");
        if (ga) ga->visible = true;
        busModel_->UpdateWorld();
    }
    ResetActors(g);

    FirstPersonController& p = g.Player();
    CharacterConfig cfg;
    cfg.radius = 0.20f;
    cfg.standHeight = 1.70f;
    cfg.crouchHeight = 1.00f;
    cfg.standEye = 1.60f;
    cfg.crouchEye = 0.90f;
    cfg.walkSpeed = 2.6f;
    cfg.runSpeed = 3.4f;
    cfg.crouchSpeed = 1.4f;
    cfg.jumpSpeed = 4.2f;
    cfg.stepVolume = 0.26f;
    cfg.fovDeg = 74.0f;
    cfg.farZ = 150.0f;
    p.Configure(cfg);
    p.Spawn(Vec3(0.0f, kFloorY, 2.58f));
    g.Input().SetOrientation(0.0f, -0.02f);
    g.Dialogue().Close();
}

void BusScene::SitPlayer(Game& g, int row, int sideIdx) {
    FirstPersonController& p = g.Player();
    p.SitAt(SeatFeet(row, sideIdx), 1.01f);
    occ_[row][sideIdx] = -2;
    sitRow_ = row;
    sitSide_ = sideIdx;
    sitLerp_ = 0.0f;
    hasSat_ = true;
    g.Audio().Play2D(SpatialAudio::NoiseBurst, 150.0f, 0.14f, 0.5f);
}

void BusScene::StandPlayer(Game& g) {
    FirstPersonController& p = g.Player();
    p.StandFrom(Vec3(0.0f, kFloorY, kRows[sitRow_] + kSeatZOff));
    if (occ_[sitRow_][sitSide_] == -2) occ_[sitRow_][sitSide_] = -1;
    g.Audio().Play2D(SpatialAudio::NoiseBurst, 190.0f, 0.1f, 0.35f);
}

void BusScene::StartPull(Game& g, Actor& a) {
    int row = a.row;
    int sideIdx = a.sideIdx;
    occ_[row][sideIdx] = -1;
    a.from = SeatFeet(row, sideIdx);
    a.to = Vec3(sideIdx == 0 ? 0.07f : -0.07f, kFloorY, kRows[row] + 0.30f);
    a.mode = 1;
    a.t = 0.0f;
    a.yellDone = false;
    a.seated = false;
    a.yaw = 0.0f;

    // Reserve the player's new seat (-2) before searching so the displaced classmate picks another one.
    occ_[row][sideIdx] = -2;
    int fr = -1, fs = 0;
    for (int r = 5; r >= 0 && fr < 0; --r) {
        for (int s = 0; s < 2; ++s) {
            if (occ_[r][s] == -1) {
                fr = r;
                fs = s;
                break;
            }
        }
    }
    a.path.clear();
    a.pathIdx = 0;
    a.targetRow = fr;
    a.targetSide = fs;
    if (fr >= 0) {
        float tx = fs == 0 ? kSeatX : -kSeatX;
        a.path.push_back(Vec3(0.0f, kFloorY, kRows[fr] + 0.30f));
        a.path.push_back(Vec3(tx, kFloorY, kRows[fr] + kSeatZOff));
    }

    g.Audio().Play2D(SpatialAudio::VoiceBlip, 380.0f, 0.12f, 0.65f);
    g.Audio().Play2D(SpatialAudio::Tone, 170.0f, 0.1f, 0.4f);
    // The yeller ends up right where the player now sits, so pin the banner in front of the new seat instead of on their old head.
    Vec3 yellPos(sideIdx == 0 ? 0.15f : -0.15f, kFloorY + 1.42f, kRows[row] - 0.55f);
    g.Shout(BusMatrix().TransformPoint(yellPos), "HEY!", 0.95f, 1.0f);
    std::string who = CharacterName(a.charId, g.NamesRef());
    std::string line = fr >= 0 ? "HEY! What is your problem, {name}?! ...Fine! I'm sitting somewhere else!"
                               : "HEY! What is your problem, {name}?! ...There's nowhere else to sit! I'm standing!";
    g.QueueLine(who, FormatLine(line, g.NamesRef()), 2.6f, true);
}

void BusScene::StartIncident(Game& g) {
    stage_ = 1;
    stageT_ = 0.0f;
    barnabyPath_.clear();
    barnabyPathIdx_ = 0;
    FirstPersonController& p = g.Player();
    if (p.Seated()) {
        camAssist_ = true;
        assistTime_ = 0.0f;
        lastYaw_ = g.Input().Yaw();
    }
    // The phone kid is always in row 1 on the right; the seat cannot be taken before the lesson.
    kidStart_ = SeatFeet(1, 1);
    barnabyPath_ = {Vec3(0.42f, kFloorY, 3.15f), Vec3(0.0f, kFloorY, 2.84f), Vec3(0.0f, kFloorY, 1.50f),
                    Vec3(-0.10f, kFloorY, 0.95f),  standPos_};
    g.Audio().Play2D(SpatialAudio::Tone, 230.0f, 0.16f, 0.45f);
    g.QueueLine("MR. BARNABY", "Jerbadyuh! Phone away! Whip that device out again and I'll give you a wedgie with my TEACHER OF THE YEAR hands!",
                3.0f, true);
    g.QueueLine(CharacterName(CHAR_PHONEKID, g.NamesRef()), "Bro, it's one text. You're acting very unskibidi right now.", 2.4f, true);
}

void BusScene::SpawnShards(Game& g) {
    (void)g;
    shards_.clear();
    auto rnd = [&]() {
        rng_ = rng_ * 1664525u + 1013904223u;
        return (float)((rng_ >> 8) & 0xFFFFu) / 65535.0f;
    };
    for (int i = 0; i < 20; ++i) {
        Shard s;
        s.pos = Vec3(-1.24f + (rnd() - 0.5f) * 0.05f, 2.03f + (rnd() - 0.5f) * 0.6f, 1.05f + (rnd() - 0.5f) * 0.62f);
        float vx = (i < 13) ? -(1.2f + 3.4f * rnd()) : (0.5f + 1.4f * rnd()); // most fly outward, a few inward
        s.vel = Vec3(vx, 0.4f + 2.6f * rnd(), (rnd() - 0.5f) * 2.2f);
        s.rot = Vec3(rnd() * 6.0f, rnd() * 6.0f, rnd() * 6.0f);
        s.spin = Vec3((rnd() - 0.5f) * 14.0f, (rnd() - 0.5f) * 14.0f, (rnd() - 0.5f) * 14.0f);
        s.life = 1.1f + rnd() * 0.7f;
        s.scale = 0.8f + rnd() * 0.9f;
        shards_.push_back(s);
    }
}

void BusScene::BreakGlass(Game& g) {
    if (glassBroken_) return;
    glassBroken_ = true;
    if (busModel_) {
        ModelNode* pane = busModel_->Node("GlassR1");
        if (pane) pane->visible = false;
        busModel_->UpdateWorld();
    }
    SpawnShards(g);
    SpatialAudio& audio = g.Audio();
    Mat4 busM = BusMatrix();
    Vec3 winWorld = busM.TransformPoint(Vec3(-1.3f, 2.05f, 1.05f));
    audio.Play2D(SpatialAudio::NoiseBurst, 1000.0f, 0.32f, 0.85f);
    audio.PlaySynth(SpatialAudio::NoiseBurst, 420.0f, 0.5f, true, winWorld, 0.8f, false, 2.0f, 20.0f);
    audio.Play2D(SpatialAudio::Tone, 140.0f, 0.22f, 0.5f);
    shakeT_ = shakeDur_ = 0.55f;
    shakeAmp_ = 0.05f;
    stompT_ = 0.45f;
}

void BusScene::UpdateIncident(Game& g, float dt) {
    SpatialAudio& audio = g.Audio();
    Actor& kid = actors_[CHAR_PHONEKID];
    Model* kidModel = charModels_[CHAR_PHONEKID];
    stageT_ += dt;

    switch (stage_) {
        case 1: { // rise from the driver seat
            float k = Smooth(stageT_ / 0.65f);
            barnabyPos_ = Lerp(Vec3(0.78f, kFloorY, 3.52f), Vec3(0.52f, kFloorY, 3.28f), k);
            barnabyYaw_ = 0.0f;
            barnabyPose_ = LerpPose(PoseSit(kHip, 1.12f, 0.42f), PoseWalk(0.0f, 0.0f), k);
            barnabyPose_.armRForward = Lerp(1.12f, 0.2f, k);
            barnabyPose_.armLForward = Lerp(1.12f, 0.2f, k);
            if (stageT_ >= 0.65f) {
                stage_ = 2;
                stageT_ = 0.0f;
                barnabyPathIdx_ = 0;
                barnabyWalkPhase_ = 0.0f;
            }
            break;
        }
        case 2: { // stomp down the aisle
            if (barnabyPathIdx_ < barnabyPath_.size()) {
                Vec3 target = barnabyPath_[barnabyPathIdx_];
                Vec3 d = target - barnabyPos_;
                float dist = std::sqrt(d.x * d.x + d.z * d.z);
                float step = 1.05f * dt;
                if (dist <= step) {
                    barnabyPos_ = target;
                    barnabyPathIdx_++;
                } else {
                    barnabyPos_.x += d.x / dist * step;
                    barnabyPos_.z += d.z / dist * step;
                    float want = std::atan2(d.x, d.z);
                    barnabyYaw_ = AngleTo(barnabyYaw_, want, dt * 7.0f);
                }
                barnabyWalkPhase_ += dt * 8.0f;
                float amount = Clampf(1.2f, 0.4f, 1.3f);
                barnabyPose_ = PoseWalk(barnabyWalkPhase_, amount);
                barnabyPose_.torsoDown = 0.12f;
                barnabyPose_.armLForward = 0.15f + 0.45f * std::sin(barnabyWalkPhase_);
                barnabyPose_.armRForward = 0.15f - 0.45f * std::sin(barnabyWalkPhase_);
            } else {
                stage_ = 3;
                stageT_ = 0.0f;
                barnabyYawStart_ = barnabyYaw_;
                float want = std::atan2(kidStart_.x - barnabyPos_.x, kidStart_.z - barnabyPos_.z);
                barnabyYawStart_ = want;
                g.QueueLine("MR. BARNABY", "I said put it away! Look at me when I'm talking! I mastered the intense stare in 1987!", 2.8f,
                            true);
                g.QueueLine(CharacterName(CHAR_PHONEKID, g.NamesRef()), "Okay, okay! It's going away! ...Eventually!", 2.2f, true);
            }
            break;
        }
        case 3: { // the stare
            barnabyYaw_ = AngleTo(barnabyYaw_, barnabyYawStart_, dt * 8.0f);
            Pose pt = PointPose();
            float jab = std::sin(stageT_ * 9.0f) > 0.6f ? 0.08f : 0.0f;
            pt.armRForward += jab;
            pt.torsoDown += 0.02f * std::sin(stageT_ * 5.0f);
            barnabyPose_ = pt;
            // kid turns around, phone still in hand but lowering.
            float turn = Smooth((stageT_ - 0.35f) / 0.45f);
            Pose turned = KidTurnedPose();
            kid.pose = LerpPose(PosePhone(kHip, time_), turned, turn);
            kid.pose.torsoDown += 0.03f * std::sin(stageT_ * 20.0f) * turn;
            if (stageT_ >= 2.5f) {
                stage_ = 4;
                stageT_ = 0.0f;
            }
            break;
        }
        case 4: { // grab
            float k = Smooth(stageT_ / 0.62f);
            barnabyPos_ = Lerp(standPos_, grabPos_, k);
            barnabyYaw_ = AngleTo(barnabyYaw_, std::atan2(kidStart_.x - grabPos_.x, kidStart_.z - grabPos_.z), dt * 9.0f);
            barnabyPose_ = LerpPose(PointPose(), ReachPose(), k);
            kid.pose = LerpPose(KidTurnedPose(), KidGrabbedPose(), k);
            if (stageT_ >= 0.62f) {
                stage_ = 5;
                stageT_ = 0.0f;
                occ_[1][1] = -1;
                kid.mode = 4;
                kid.seated = false;
            }
            break;
        }
        case 5: { // hoist him overhead
            float dur = 1.05f;
            float raw = Clampf(stageT_ / dur, 0.0f, 1.0f);
            float k = Smooth(raw);
            barnabyPos_ = Lerp(grabPos_, Vec3(-0.34f, kFloorY, 0.72f), k);
            barnabyYaw_ = AngleTo(barnabyYaw_, -1.30f, dt * 5.5f);
            barnabyPose_ = LerpPose(ReachPose(), HoistPose(), k);
            barnabyPose_.torsoDown += -0.03f * std::sin(raw * PI);
            kid.yaw = Lerp(0.0f, -PI * 0.5f, k);
            kid.tilt = Lerp(0.0f, PI * 0.5f, k);
            Vec3 p = Lerp(kidStart_, heldPos_, k);
            p.y += 0.22f * std::sin(raw * PI);
            kid.pos = p;
            kid.pose = LerpPose(KidGrabbedPose(), PoseFlail(stageT_ * 1.1f), Smooth(raw * 1.6f));
            if (!liftShout_ && raw > 0.12f) {
                liftShout_ = true;
                Mat4 busM = BusMatrix();
                Vec3 headWorld = busM.TransformPoint(Vec3(kid.pos.x - 0.35f, kid.pos.y + 0.25f, kid.pos.z));
                g.Shout(headWorld, "HEY!", 1.05f, 1.15f);
                audio.Play2D(SpatialAudio::VoiceBlip, 430.0f, 0.13f, 0.7f);
                g.QueueLine(CharacterName(CHAR_PHONEKID, g.NamesRef()), "HEY! HEY! PUT ME DOWN! I'M TELLING MY DAD'S GUY!", 2.4f);
            }
            if (raw >= 1.0f) {
                stage_ = 6;
                stageT_ = 0.0f;
                kidFlying_ = false;
                kidFlightT_ = -1.0f;
            }
            break;
        }
        case 6: { // throw and follow-through
            const float tRel = 0.14f;
            float wind = Clampf(stageT_ / tRel, 0.0f, 1.0f);
            barnabyYaw_ = AngleTo(barnabyYaw_, -1.46f, dt * 8.0f);
            if (stageT_ < tRel) {
                barnabyPose_ = LerpPose(HoistPose(), WindupPose(), wind);
                kid.pos = heldPos_ + Vec3(0.0f, 0.07f * wind, 0.02f * wind);
                kid.yaw = -PI * 0.5f;
                kid.tilt = PI * 0.5f;
                kid.pose = PoseFlail(stageT_ * 1.1f + 1.3f);
            } else {
                float rel = stageT_ - tRel;
                float swing = Smooth(rel / 0.26f);
                barnabyPose_ = LerpPose(WindupPose(), FollowPose(), swing);
                barnabyPos_ = Vec3(-0.33f, kFloorY, 0.72f + 0.05f * swing);
                if (!kidFlying_) {
                    kidFlying_ = true;
                    kidFlightT_ = 0.0f;
                    kidFlyPos_ = heldPos_ + Vec3(0.0f, 0.07f, 0.02f);
                    kidFlyVel_ = Vec3(-4.8f, 2.6f, -0.25f);
                    kidTilt_ = PI * 0.5f;
                    kidRoll_ = 0.0f;
                    kidYaw_ = -PI * 0.5f;
                    g.QueueLine("MR. BARNABY", "NO PHONES! NO RIZZ! NO FUTURE!", 2.6f, true);
                }
            }
            if (kidFlying_) {
                kidFlightT_ += dt;
                kidFlyVel_.y -= 8.5f * dt;
                kidFlyPos_ = kidFlyPos_ + kidFlyVel_ * dt;
                kidTilt_ += 5.2f * dt;
                kidRoll_ += 2.6f * dt;
                kidYaw_ -= 2.8f * dt;
                kid.pos = kidFlyPos_;
                kid.yaw = kidYaw_;
                kid.tilt = kidTilt_;
                kid.roll = kidRoll_;
                kid.pose = PoseFlail(kidFlightT_ * 1.6f + 1.0f);
                if (!glassBroken_ && kidFlyPos_.x < -0.64f) BreakGlass(g);
                if (kidFlyPos_.x < -8.5f || kidFlightT_ > 1.25f) {
                    kid.active = false;
                    kid.mode = 6;
                    kidFlying_ = false;
                }
            }
            if (stageT_ >= 0.62f) {
                stage_ = 7;
                stageT_ = 0.0f;
            }
            break;
        }
        case 7: { // straighten up and look at the window
            float k = Smooth(stageT_ / 0.6f);
            barnabyPose_ = LerpPose(FollowPose(), PoseStand(time_, 0.4f), k);
            barnabyYaw_ = AngleTo(barnabyYaw_, -1.35f, dt * 4.0f);
            if (stageT_ >= 0.6f) { // keep the kid's flight animating even though the throw ended
                stage_ = 8;
                stageT_ = 0.0f;
                barnabyPath_ = {Vec3(-0.24f, kFloorY, 0.90f), Vec3(0.0f, kFloorY, 1.40f), Vec3(0.0f, kFloorY, 2.84f),
                                Vec3(0.42f, kFloorY, 3.15f),  Vec3(0.78f, kFloorY, 3.50f)};
                barnabyPathIdx_ = 0;
                barnabyWalkPhase_ = 0.0f;
            }
            break;
        }
        case 8: { // march back to the driver seat
            if (kidFlying_) { // let a still-airborne kid keep falling while Barnaby walks off
                kidFlightT_ += dt;
                kidFlyVel_.y -= 8.5f * dt;
                kidFlyPos_ = kidFlyPos_ + kidFlyVel_ * dt;
                kidTilt_ += 5.2f * dt;
                kidRoll_ += 2.6f * dt;
                kidYaw_ -= 2.8f * dt;
                kid.pos = kidFlyPos_;
                kid.yaw = kidYaw_;
                kid.tilt = kidTilt_;
                kid.roll = kidRoll_;
                kid.pose = PoseFlail(kidFlightT_ * 1.6f + 1.0f);
                if (kidFlyPos_.x < -8.5f || kidFlightT_ > 1.25f) {
                    kid.active = false;
                    kid.mode = 6;
                    kidFlying_ = false;
                }
            }
            if (barnabyPathIdx_ < barnabyPath_.size()) {
                Vec3 target = barnabyPath_[barnabyPathIdx_];
                Vec3 d = target - barnabyPos_;
                float dist = std::sqrt(d.x * d.x + d.z * d.z);
                float step = 1.15f * dt;
                if (dist <= step) {
                    barnabyPos_ = target;
                    barnabyPathIdx_++;
                } else {
                    barnabyPos_.x += d.x / dist * step;
                    barnabyPos_.z += d.z / dist * step;
                    barnabyYaw_ = AngleTo(barnabyYaw_, std::atan2(d.x, d.z), dt * 7.0f);
                }
                barnabyWalkPhase_ += dt * 8.4f;
                barnabyPose_ = PoseWalk(barnabyWalkPhase_, 1.15f);
                barnabyPose_.torsoDown = 0.1f;
            } else {
                stage_ = 9;
                stageT_ = 0.0f;
                g.QueueLine(CharacterName(CHAR_SAM, g.NamesRef()), "Mr. Barnaby just threw Jerbadyuh out the window. Like... out out.", 3.0f,
                            true);
                g.QueueLine("MR. BARNABY", "Eyes front, class! Fresh air builds character! We're almost at the farm!", 3.2f, true);
            }
            break;
        }
        case 9: { // drop into the driver seat
            float k = Smooth(stageT_ / 0.6f);
            barnabyPos_ = Vec3(0.78f, kFloorY, Lerp(3.50f, 3.52f, k));
            barnabyYaw_ = AngleTo(barnabyYaw_, 0.0f, dt * 8.0f);
            Pose drive = PoseSit(kHip, 1.12f, 0.42f);
            barnabyPose_ = LerpPose(PoseStand(time_, 0.4f), drive, k);
            if (stageT_ >= 0.6f) {
                stage_ = 10;
                stageT_ = 0.0f;
            }
            break;
        }
        default:
            break;
    }
    if (kid.active && kid.mode >= 4) {
        if (Model* km = kidModel) ApplyPose(*km, kid.pose);
    }
    (void)kidModel;
}

void BusScene::Update(Game& g, float dt) {
    time_ += dt;
    InputManager& input = g.Input();
    SpatialAudio& audio = g.Audio();
    FirstPersonController& p = g.Player();
    Names& names = g.NamesRef();

    // -------------------------------------------------------------- ride motion
    float target = 0.0f;
    if (rideT_ > 1.0f && rideT_ < kArriveStart) target = kCruise;
    else if (rideT_ >= kArriveStart && rideT_ < kArriveDone) target = kCruise * (1.0f - (rideT_ - kArriveStart) / (kArriveDone - kArriveStart));
    float dv = target - speed_;
    speed_ += Clampf(dv, -dt * 4.8f, dt * 2.3f);
    rideDist_ += speed_ * dt;
    if (rideT_ >= kArriveDone && !arrived_) {
        arrived_ = true;
        speed_ = 0.0f;
        audio.Play2D(SpatialAudio::Tone, 520.0f, 0.2f, 0.35f);
        g.QueueLine("MR. BARNABY", "Single file! Buddy system! Watch your step and don't touch anything that's still warm!", 3.6f, true);
    }
    rideT_ += dt;

    // ------------------------------------------------------------- incident
    if (stage_ == 0 && !arrived_ && rideT_ >= 9.0f && (hasSat_ || rideT_ >= 20.0f)) StartIncident(g);
    if (stage_ >= 1 && stage_ < 10) UpdateIncident(g, dt);
    if (stage_ == 0 || stage_ >= 10) {
        barnabyPos_ = Vec3(0.78f, kFloorY, 3.52f);
        barnabyYaw_ = 0.0f;
        Pose drive = PoseSit(kHip, 1.12f, 0.42f);
        float wob = std::sin(time_ * 3.1f) * 0.05f;
        drive.armLOut = 0.12f;
        drive.armROut = 0.12f;
        drive.foreLForward = 0.45f + wob;
        drive.foreRForward = 0.45f + wob;
        drive.headYaw = 0.16f * std::sin(time_ * 0.6f);
        drive.torsoDown = 0.05f;
        barnabyPose_ = drive;
        if (stage_ == 0 && liftShout_) liftShout_ = false;
    }
    if (barnabyPath_.size() == 0 && (stage_ == 0 || stage_ >= 10)) barnabyYaw_ = 0.0f;

    // ---------------------------------------------------------------- player
    sitLerp_ = std::min(1.0f, sitLerp_ + dt * 2.6f);
    bool allow = g.AllowPlayerInput();
    p.Update(dt, input, colliders_, &audio, allow);

    // camera assist when the player is seated and the lesson starts
    if (camAssist_) {
        if (!p.Seated() || stage_ == 0 || stage_ >= 8 || assistTime_ > 4.5f) {
            camAssist_ = false;
        } else if (std::fabs(input.Yaw() - lastYaw_) > 0.03f) {
            camAssist_ = false; // the player took over the mouse
        } else {
            float ny = AngleTo(input.Yaw(), 2.10f, dt * 2.4f);
            float np = input.Pitch() + (0.02f - input.Pitch()) * std::min(1.0f, dt * 2.4f);
            input.SetOrientation(ny, np);
            lastYaw_ = input.Yaw();
            assistTime_ += dt;
        }
    }

    // --------------------------------------------------------------- actors
    for (int i = 0; i < CHAR_COUNT; ++i) {
        Actor& a = actors_[i];
        Model* m = charModels_[i];
        if (!a.active || !m) continue;
        if (a.mode == 0) {
            a.pos = SeatFeet(a.row, a.sideIdx);
            a.yaw = 0.0f;
            a.tilt = a.roll = 0.0f;
            bool incidentFocus = (stage_ >= 3 && stage_ <= 8);
            float lookSign = a.sideIdx == 1 ? 1.0f : -1.0f; // right-side seats look left toward the aisle, and vice versa
            if (i == CHAR_PHONEKID) {
                ApplyPose(*m, PosePhone(kHip, time_));
            } else {
                Pose sp = PoseSit(kHip, 0.34f, 0.72f);
                float s = std::sin(time_ * 0.6f + a.seed);
                sp.headYaw = 0.16f * s;
                sp.headDown = 0.03f + 0.02f * std::sin(time_ * 1.1f + a.seed);
                sp.torsoDown = 0.05f + 0.012f * s;
                if (incidentFocus) {
                    float k = Clampf((float)stage_ - 3.0f, 0.0f, 1.0f);
                    sp.torsoYaw = lookSign * 0.42f * k;
                    sp.headYaw = lookSign * 0.55f * k;
                }
                ApplyPose(*m, sp);
            }
        } else if (a.mode == 1) {
            a.t += dt;
            float k = Clampf(a.t / 0.65f, 0.0f, 1.0f);
            float e = Smooth(k);
            Vec3 p3 = Lerp(a.from, a.to, e);
            p3.y += std::sin(k * PI) * 0.32f;
            a.pos = p3;
            float wantYaw = std::atan2(a.to.x - a.from.x, a.to.z - a.from.z);
            a.yaw = AngleTo(a.yaw, wantYaw, dt * 9.0f);
            if (!a.yellDone && a.t > 0.06f) {
                a.yellDone = true; // the "HEY!" banner itself is anchored by StartPull in front of the player's new seat
            }
            if (k < 1.0f) {
                a.pose = PoseYank(e);
            } else if (a.path.empty()) {
                a.pose = PoseStand(time_, a.seed);
                a.seated = false;
            } else {
                a.mode = 2;
                a.pathIdx = 0;
                a.walkPhase = 0.0f;
            }
            ApplyPose(*m, a.pose);
        } else if (a.mode == 2) {
            if (a.pathIdx >= a.path.size()) {
                a.mode = 3;
                a.t = 0.0f;
            } else {
                Vec3 tgt = a.path[a.pathIdx];
                Vec3 d = tgt - a.pos;
                float dist = std::sqrt(d.x * d.x + d.z * d.z);
                // keep the arc height from the yank out of the first walk step
                float step = 1.15f * dt;
                if (dist <= step) {
                    a.pos = tgt;
                    a.pathIdx++;
                } else {
                    a.pos.x += d.x / dist * step;
                    a.pos.z += d.z / dist * step;
                    a.pos.y = Lerp(a.pos.y, kFloorY, std::min(1.0f, dt * 10.0f));
                    a.yaw = AngleTo(a.yaw, std::atan2(d.x, d.z), dt * 8.0f);
                }
                a.walkPhase += dt * 9.0f;
                a.pose = PoseWalk(a.walkPhase, 0.95f);
                ApplyPose(*m, a.pose);
            }
        } else if (a.mode == 3) {
            a.t += dt;
            float k = Smooth(a.t / 0.42f);
            a.pos = SeatFeet(a.targetRow, a.targetSide);
            a.yaw = AngleTo(a.yaw, 0.0f, dt * 9.0f);
            a.pose = LerpPose(PoseStand(time_, a.seed), PoseSit(kHip, 0.34f, 0.72f), k);
            ApplyPose(*m, a.pose);
            if (k >= 1.0f) {
                a.mode = 0;
                a.seated = true;
                a.row = a.targetRow;
                a.sideIdx = a.targetSide;
                if (a.row >= 0 && occ_[a.row][a.sideIdx] == -1) occ_[a.row][a.sideIdx] = a.charId;
            }
        }
        // modes 4 and 5 are posed by UpdateIncident
    }

    if (charModels_[CHAR_BARNABY]) ApplyPose(*charModels_[CHAR_BARNABY], barnabyPose_);

    // -------------------------------------------------------------- shards
    for (size_t i = 0; i < shards_.size();) {
        Shard& s = shards_[i];
        s.life -= dt;
        s.vel.y -= 6.8f * dt;
        s.pos = s.pos + s.vel * dt;
        s.rot = s.rot + s.spin * dt;
        if (s.life <= 0.0f || s.pos.y < 0.6f) {
            shards_[i] = shards_.back();
            shards_.pop_back();
        } else {
            ++i;
        }
    }
    if (shakeT_ > 0.0f) shakeT_ = std::max(0.0f, shakeT_ - dt);
    if (stompT_ > 0.0f) stompT_ = std::max(0.0f, stompT_ - dt);

    // -------------------------------------------------------------- wheels
    if (busModel_) {
        float spin = -rideDist_ / 0.52f;
        const char* wheels[4] = {"WheelFL", "WheelFR", "WheelRL", "WheelRR"};
        for (const char* wn : wheels) {
            ModelNode* n = busModel_->Node(wn);
            if (n) n->rotation = QuatFromEuler(spin, 0.0f, 0.0f);
        }
        busModel_->UpdateWorld();
    }

    // -------------------------------------------------------------- chatter
    while (chatterIdx_ < (size_t)kChatterCount && rideT_ >= kChatter[chatterIdx_].t) {
        const ChatDef& c = kChatter[chatterIdx_];
        ++chatterIdx_;
        bool quiet = (stage_ >= 1 && stage_ < 10);
        if (!quiet && !arrived_ && rideT_ - c.t < 3.0f) {
            g.QueueLine(CharacterName(c.who, names), FormatLine(c.text, names), 3.6f);
        }
    }
    if (!arrLine1_ && !arrived_ && rideT_ >= kArriveStart + 1.0f) {
        arrLine1_ = true;
        g.QueueLine("MR. BARNABY", "There she is, class! Addie's Slaughterhouse! Smell that? That's the smell of LEARNING!", 3.8f);
    }

    // ------------------------------------------------------------- interaction
    Vec3 feet = p.Feet();
    bool dlgOpen = g.Dialogue().IsOpen();
    bool seated = p.Seated();

    // talk candidate
    int talkChar = -1;
    Vec3 talkAnchor(0.0f, 0.0f, 0.0f);
    float bestTalk = 1.34f;
    for (int i = 0; i < CHAR_COUNT; ++i) {
        const Actor& a = actors_[i];
        if (!a.active || a.mode != 0) continue;
        Vec3 sf = SeatFeet(a.row, a.sideIdx);
        float dx = feet.x - sf.x, dz = feet.z - sf.z;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d < bestTalk) {
            bestTalk = d;
            talkChar = i;
            talkAnchor = sf;
        }
    }
    if (seated) talkChar = -1; // sit up first, then chat

    // seat candidate
    int nearRow = -1;
    if (!seated && std::fabs(feet.x) < 0.50f && feet.z > -3.70f && feet.z < 2.78f) {
        float bestDz = 0.52f;
        for (int r = 0; r < 6; ++r) {
            float dz = std::fabs(feet.z - kRows[r]);
            if (dz < bestDz) {
                bestDz = dz;
                nearRow = r;
            }
        }
    }
    int nearSide = feet.x >= 0.0f ? 0 : 1;
    bool inDoorZone = !seated && arrived_ && feet.x < -0.28f && feet.z > 2.36f;

    std::string fLabel;
    if (!seated && nearRow >= 0) {
        int occ = occ_[nearRow][nearSide];
        if (occ == -1) fLabel = "SIT DOWN";
        else if (occ == CHAR_PHONEKID) fLabel = "TELL JERBADYUH TO MOVE";
        else if (occ >= 0) fLabel = "PULL " + CharacterName(occ, names) + " OUT & SIT";
    }

    if (!dlgOpen) {
        if (seated) {
            g.SetPrompt(true, "F", "STAND UP");
        } else if (inDoorZone) {
            g.SetPrompt(true, "E", "GET OFF THE BUS");
        } else if (!fLabel.empty() && talkChar >= 0) {
            g.SetPrompt(true, "E", "TALK TO " + CharacterName(talkChar, names), "F", fLabel);
        } else if (!fLabel.empty()) {
            g.SetPrompt(true, "F", fLabel);
        } else if (talkChar >= 0) {
            g.SetPrompt(true, "E", "TALK TO " + CharacterName(talkChar, names));
        } else {
            g.SetPrompt(false, "E", "");
        }
    } else {
        g.SetPrompt(false, "E", "");
    }

    if (allow) {
        // F is never a dialogue key, so seats stay usable while an auto line is on screen.
        if (input.WasKeyPressed("f")) {
            if (seated) {
                StandPlayer(g);
            } else if (nearRow >= 0) {
                int occ = occ_[nearRow][nearSide];
                if (occ == -1) {
                    SitPlayer(g, nearRow, nearSide);
                } else if (occ == CHAR_PHONEKID) {
                    audio.Play2D(SpatialAudio::VoiceBlip, 330.0f, 0.08f, 0.4f);
                    g.QueueLine(CharacterName(CHAR_PHONEKID, names), "Bro, I'm not moving. This seat has a charger.", 2.4f);
                } else if (occ >= 0) {
                    Actor& a = actors_[occ];
                    occ_[nearRow][nearSide] = -1;
                    StartPull(g, a);
                    SitPlayer(g, nearRow, nearSide);
                }
            }
        }
        if (input.WasKeyPressed("e") && !dlgOpen) {
            if (inDoorZone) {
                audio.PlaySynth(SpatialAudio::Creak, 190.0f, 0.3f, true, Vec3(-1.3f, 1.2f, 3.3f), 0.5f);
                g.FadeTo(SceneId::Slaughterhouse, "ADDIE'S SLAUGHTERHOUSE", 0.6f, 0.8f);
            } else if (!seated && talkChar >= 0) {
                if (talkChar == CHAR_ADDIE) g.StartTalk(CHAR_ADDIE, 1, talkAnchor, 2.3f, true);
                else g.StartTalk(talkChar, 1, talkAnchor, 2.3f);
            }
        }
    }

    // ------------------------------------------------------------- objective
    if (arrived_) {
        g.SetObjective("BUS 14", "GET OFF THE BUS - DOOR AT THE FRONT BY THE DRIVER");
    } else if (hasSat_) {
        g.SetObjective("BUS 14", "RIDE TO ADDIE'S - TALK TO CLASSMATES WITH E");
    } else {
        g.SetObjective("BUS 14", "TAKE A SEAT - STAND BY ANY SEAT AND PRESS F");
    }

    // ------------------------------------------------------- audio listener
    Camera cam = p.MakeCamera(input);
    if (p.Seated()) cam.position.y += (1.0f - EaseOut(Clampf(sitLerp_, 0.0f, 1.0f))) * 0.5f;
    Mat4 busM = BusMatrix();
    Camera wcam = cam;
    wcam.position = busM.TransformPoint(cam.position);
    audio.UpdateListener(wcam.position, wcam.Forward(), wcam.Up());
    g.SetViewCamera(wcam);

    // ------------------------------------------------------------- debug state
    if (stage_ != lastDebugStage_) lastDebugStage_ = stage_;
    char extra[220];
    std::snprintf(extra, sizeof(extra),
                  "stage=%d rideT=%.1f speed=%.1f arrived=%d seated=%d hasSat=%d sitRow=%d sitSide=%d glass=%d kidMode=%d "
                  "kidActive=%d barnaby=(%.2f,%.2f) talk=%d nearRow=%d fLabel=%s",
                  stage_, rideT_, speed_, arrived_ ? 1 : 0, seated ? 1 : 0, hasSat_ ? 1 : 0, sitRow_, sitSide_, glassBroken_ ? 1 : 0,
                  actors_[CHAR_PHONEKID].mode, actors_[CHAR_PHONEKID].active ? 1 : 0, barnabyPos_.x, barnabyPos_.z, talkChar, nearRow,
                  fLabel.c_str());
    g.SetDebugExtra(extra);
}

void BusScene::Render(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    InputManager& input = g.Input();
    FirstPersonController& p = g.Player();

    Camera cam = p.MakeCamera(input);
    if (p.Seated()) cam.position.y += (1.0f - EaseOut(Clampf(sitLerp_, 0.0f, 1.0f))) * 0.5f;
    if (shakeT_ > 0.0f) {
        float k = shakeT_ / std::max(shakeDur_, 0.01f);
        cam.yaw += std::sin(time_ * 71.0f) * shakeAmp_ * k;
        cam.pitch += std::cos(time_ * 59.0f) * shakeAmp_ * k * 0.8f;
    }
    Mat4 busM = BusMatrix();
    Camera wcam = cam;
    wcam.position = busM.TransformPoint(cam.position);

    r.Begin(wcam, settings_);
    for (const DrawItem& item : staticWorld_) r.Submit(item);

    // Scrolling roadside: four 32 m copies ahead of and around the bus.
    float scroll = std::fmod(rideDist_, kPeriod);
    for (int k = 0; k < 4; ++k) {
        Mat4 m = Mat4::Translation(0.0f, 0.0f, (float)k * kPeriod - scroll);
        for (const DrawItem& item : loopItems_) {
            DrawItem copy = item;
            copy.model = m * item.model;
            r.Submit(copy);
        }
    }
    for (int k = 0; k < 4; ++k) {
        float shift = (float)k * kPeriod - scroll;
        for (const TreeDef& t : trees_) {
            float z = t.z + shift;
            if (z > 16.0f || z < -92.0f) continue;
            Model* mdl = t.dead ? dead_ : pine_;
            if (!mdl) continue;
            Mat4 m = Mat4::Translation(t.x, 0.0f, z) * Mat4::RotationY(t.yaw) * Mat4::Scale(Vec3(t.scale, t.scale, t.scale));
            SubmitModel(r, *mdl, m, true, true);
        }
    }

    // The bus itself.
    if (busModel_) SubmitModel(r, *busModel_, busM, true, true);

    // Classmates (and their glass shards).
    for (int i = 0; i < CHAR_COUNT; ++i) {
        const Actor& a = actors_[i];
        if (!a.active || i == CHAR_BARNABY) continue;
        Model* m = charModels_[i];
        if (!m) continue;
        Mat4 root = busM * Mat4::Translation(a.pos) * Mat4::RotationY(a.yaw) * Mat4::RotationX(a.tilt) * Mat4::RotationZ(a.roll);
        SubmitModel(r, *m, root, true, true);
    }
    if (shardMesh_ && shardMat_) {
        for (const Shard& s : shards_) {
            Mat4 m = busM * Mat4::Translation(s.pos) * Mat4::RotationY(s.rot.y) * Mat4::RotationX(s.rot.x) * Mat4::RotationZ(s.rot.z) *
                     Mat4::Scale(Vec3(s.scale, s.scale, s.scale));
            r.Submit(*shardMesh_, *shardMat_, m, false, true);
        }
    }
    if (charModels_[CHAR_BARNABY]) {
        Mat4 root = busM * Mat4::Translation(barnabyPos_) * Mat4::RotationY(barnabyYaw_);
        SubmitModel(r, *charModels_[CHAR_BARNABY], root, true, true);
    }

    r.SetLights(lights_);
    r.RenderFrame();
}

} // namespace addies
