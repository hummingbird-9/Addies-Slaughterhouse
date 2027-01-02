#include "Classroom.hpp"
#include "Game.hpp"
#include "Models.hpp"
#include "Textures.hpp"
#include <cmath>

namespace addies {

using namespace hb;

namespace {

const float kCols[3] = {-2.7f, 0.0f, 2.7f};
const float kRows[3] = {-1.70f, 0.35f, 2.40f};
const float kSeatHip = 0.55f;
const float kSeatZOffset = 0.18f; // seat position relative to the desk origin (desk is rotated 180 degrees)
const float kRoomHalfX = 5.0f;
const float kRoomHalfZ = 4.6f;

Mesh* UploadMesh(std::vector<std::unique_ptr<Mesh>>& store, const MeshBuilder& builder) {
    auto mesh = std::make_unique<Mesh>();
    builder.UploadTo(*mesh);
    Mesh* raw = mesh.get();
    store.push_back(std::move(mesh));
    return raw;
}

} // namespace

void ClassroomScene::Build(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    TextureLib& lib = g.Textures();

    deskModel_ = g.Models().Load(r, "desk");
    barnaby_ = g.Models().Load(r, "barnaby");
    const int roster[8] = {CHAR_MAYA, CHAR_DIEGO, CHAR_ROSA, CHAR_SAM, CHAR_OTIS, CHAR_ELI, CHAR_JUNE, CHAR_PHONEKID};
    const int rows[8] = {0, 0, 0, 1, 1, 2, 2, 2};
    const int cols[8] = {0, 1, 2, 0, 2, 0, 1, 2};
    students_.clear();
    studentModels_.clear();
    for (int i = 0; i < 8; ++i) {
        Student s;
        s.charId = roster[i];
        s.x = kCols[cols[i]];
        s.deskZ = kRows[rows[i]];
        s.seed = 1.3f + (float)i * 1.71f;
        students_.push_back(s);
        studentModels_.push_back(g.Models().Load(r, CharDef(roster[i]).model));
    }

    Material* mFloor = lib.Surface("c_floor", "wood_floor", 0.86f, Vec3(0.72f, 0.66f, 0.56f));
    Material* mWall = lib.Surface("c_wall", "wood_pale", 0.9f, Vec3(0.74f, 0.73f, 0.68f));
    Material* mWainscot = lib.Surface("c_wainscot", "wood_grey", 0.86f, Vec3(0.52f, 0.50f, 0.46f));
    Material* mTrim = lib.Surface("c_trim", "wood_dark", 0.88f, Vec3(0.42f, 0.38f, 0.33f));
    Material* mCeil = lib.Surface("c_ceil", "concrete_dirty", 0.95f, Vec3(0.66f, 0.66f, 0.64f));
    Material* mDeskWood = lib.Surface("c_desk_wood", "wood_grey", 0.82f, Vec3(0.62f, 0.56f, 0.48f));
    Material* mDoor = lib.Surface("c_door", "barn_door", 0.86f, Vec3(0.78f, 0.74f, 0.66f));
    Material* mBoard = lib.Flat("c_board", Vec3(0.045f, 0.075f, 0.06f), 0.92f);
    Material* mWindow = lib.Flat("c_window_glow", Vec3(0.52f, 0.58f, 0.60f), 0.5f, Vec3(0.64f, 0.70f, 0.72f), 1.9f);
    Material* mFixture = lib.Flat("c_fixture", Vec3(0.9f, 0.88f, 0.8f), 0.4f, Vec3(1.0f, 0.94f, 0.82f), 4.2f);
    Material* mClockFace = lib.Flat("c_clock_face", Vec3(0.82f, 0.80f, 0.72f), 0.5f);
    Material* mClockHand = lib.Flat("c_clock_hand", Vec3(0.06f, 0.05f, 0.04f), 0.6f);
    Material* mBooks = lib.Flat("c_books", Vec3(1.0f, 1.0f, 1.0f), 0.85f);
    Material* mApple = lib.Flat("c_apple", Vec3(0.42f, 0.05f, 0.04f), 0.35f);
    Material* mChalk = lib.Flat("c_chalk", Vec3(0.86f, 0.85f, 0.78f), 0.9f);

    Texture* chalk1 = lib.Sign("c_chalk1", "TODAY: FIELD TRIP TO ADDIE'S", 900, 120, Vec3(0.05f, 0.08f, 0.065f),
                               Vec3(0.88f, 0.88f, 0.80f), Vec3(0.5f, 0.52f, 0.46f), 0.15f);
    Texture* chalk2 = lib.Sign("c_chalk2", "BUS 14  -  BRING A BUDDY  -  NO PHONES", 900, 96, Vec3(0.05f, 0.08f, 0.065f),
                               Vec3(0.82f, 0.82f, 0.74f), Vec3(0.5f, 0.52f, 0.46f), 0.12f);
    Material* mChalk1 = lib.GlowTex("c_chalk1_m", chalk1, Vec3(0.62f, 0.64f, 0.56f), 0.22f);
    Material* mChalk2 = lib.GlowTex("c_chalk2_m", chalk2, Vec3(0.55f, 0.57f, 0.5f), 0.18f);
    Texture* poster1 = lib.Sign("c_poster1", "SAFETY FIRST\nLISTEN TO MR. BARNABY\nSTAY WITH YOUR BUDDY\nNO PHONES", 384, 448,
                                Vec3(0.60f, 0.56f, 0.44f), Vec3(0.16f, 0.07f, 0.05f), Vec3(0.3f, 0.28f, 0.2f), 0.1f);
    Texture* poster2 = lib.Sign("c_poster2", "ADDIE'S\nSLAUGHTERHOUSE\nFRESH CUTS DAILY", 420, 300, Vec3(0.10f, 0.07f, 0.05f),
                                Vec3(0.88f, 0.78f, 0.58f), Vec3(0.6f, 0.25f, 0.12f), 0.25f);
    Texture* exitSign = lib.Sign("c_exit", "EXIT TO BUS", 384, 96, Vec3(0.05f, 0.08f, 0.05f), Vec3(0.90f, 0.86f, 0.72f),
                                 Vec3(0.4f, 0.45f, 0.3f), 0.2f);
    Material* mPoster1 = lib.GlowTex("c_poster1_m", poster1, Vec3(0.5f, 0.48f, 0.4f), 0.10f);
    Material* mPoster2 = lib.GlowTex("c_poster2_m", poster2, Vec3(0.75f, 0.62f, 0.45f), 0.28f);
    Material* mExit = lib.GlowTex("c_exit_m", exitSign, Vec3(0.6f, 0.7f, 0.5f), 0.45f);

    auto add = [&](std::unique_ptr<MeshBuilder>& b, const Material* mat, bool cast = true, bool recv = true) {
        if (!b || b->Empty()) return;
        DrawItem item;
        item.mesh = UploadMesh(meshes_, *b);
        item.material = mat;
        item.castShadow = cast;
        item.receiveShadow = recv;
        items_.push_back(item);
    };

    // ---------------------------------------------------------------- shell
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, -0.05f, 0.0f), Vec3(10.6f, 0.1f, 9.8f), 0.55f);
        add(b, mFloor, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(-kRoomHalfX - 0.15f, 1.6f, 0.0f), Vec3(0.3f, 3.2f, 9.8f), 0.42f);
        b->AddBoxAt(Vec3(kRoomHalfX + 0.15f, 1.6f, 0.0f), Vec3(0.3f, 3.2f, 9.8f), 0.42f);
        b->AddBoxAt(Vec3(0.0f, 1.6f, -kRoomHalfZ - 0.15f), Vec3(10.6f, 3.2f, 0.3f), 0.42f);
        b->AddBoxAt(Vec3(0.0f, 1.6f, kRoomHalfZ + 0.15f), Vec3(10.6f, 3.2f, 0.3f), 0.42f);
        add(b, mWall);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 3.2f, 0.0f), Vec3(10.6f, 0.1f, 9.8f), 0.4f);
        add(b, mCeil, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 0.56f, -kRoomHalfZ + 0.04f), Vec3(9.94f, 1.12f, 0.06f), 0.7f);
        b->AddBoxAt(Vec3(-kRoomHalfX + 0.04f, 0.56f, 0.0f), Vec3(0.06f, 1.12f, 9.14f), 0.7f);
        b->AddBoxAt(Vec3(kRoomHalfX - 0.04f, 0.56f, 0.0f), Vec3(0.06f, 1.12f, 9.14f), 0.7f);
        b->AddBoxAt(Vec3(0.0f, 0.56f, kRoomHalfZ - 0.04f), Vec3(9.94f, 1.12f, 0.06f), 0.7f);
        add(b, mWainscot, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 1.16f, -kRoomHalfZ + 0.07f), Vec3(9.94f, 0.09f, 0.08f), 0.9f);
        b->AddBoxAt(Vec3(-kRoomHalfX + 0.07f, 1.16f, 0.0f), Vec3(0.08f, 0.09f, 9.14f), 0.9f);
        b->AddBoxAt(Vec3(kRoomHalfX - 0.07f, 1.16f, 0.0f), Vec3(0.08f, 0.09f, 9.14f), 0.9f);
        b->AddBoxAt(Vec3(0.0f, 1.16f, kRoomHalfZ - 0.07f), Vec3(9.94f, 0.09f, 0.08f), 0.9f);
        // corner posts
        for (float sx : {-1.0f, 1.0f})
            for (float sz : {-1.0f, 1.0f})
                b->AddBoxAt(Vec3(sx * (kRoomHalfX - 0.05f), 1.6f, sz * (kRoomHalfZ - 0.05f)), Vec3(0.14f, 3.2f, 0.14f), 0.9f);
        add(b, mTrim);
    }

    // ------------------------------------------------------------ blackboard
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 1.95f, -kRoomHalfZ + 0.08f), Vec3(4.4f, 1.46f, 0.07f), 0.9f);
        b->AddBoxAt(Vec3(0.0f, 1.24f, -kRoomHalfZ + 0.16f), Vec3(4.2f, 0.06f, 0.16f), 0.9f);
        add(b, mTrim);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(0.0f, 1.95f, -kRoomHalfZ + 0.115f), Vec3(4.14f, 1.22f, 0.03f), 0.5f);
        add(b, mBoard, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(0.0f, 2.28f, -kRoomHalfZ + 0.14f), 3.5f, 0.467f, Vec2(0, 0), Vec2(1, 1));
        add(b, mChalk1, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(0.0f, 1.80f, -kRoomHalfZ + 0.14f), 3.3f, 0.352f, Vec2(0, 0), Vec2(1, 1));
        add(b, mChalk2, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(-1.2f, 1.285f, -kRoomHalfZ + 0.18f), Vec3(0.09f, 0.03f, 0.03f), 1.0f);
        b->AddBoxAt(Vec3(-0.95f, 1.285f, -kRoomHalfZ + 0.19f), Vec3(0.07f, 0.03f, 0.03f), 1.0f);
        add(b, mChalk, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(-3.45f, 2.02f, -kRoomHalfZ + 0.07f), 1.5f, 1.75f, Vec2(0, 0), Vec2(1, 1));
        add(b, mPoster1, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(3.45f, 1.52f, -kRoomHalfZ + 0.07f), 1.6f, 1.14f, Vec2(0, 0), Vec2(1, 1));
        add(b, mPoster2, false, false);
    }
    // Clock above the poster.
    {
        auto b = std::make_unique<MeshBuilder>();
        Mat4 toWall = Mat4::Translation(3.45f, 2.72f, -kRoomHalfZ + 0.05f) * Mat4::RotationX(PI * 0.5f);
        b->AddCylinder(toWall, 0.30f, 0.30f, 0.035f, 22, 1.0f);
        add(b, mTrim, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        Mat4 toWall = Mat4::Translation(3.45f, 2.72f, -kRoomHalfZ + 0.075f) * Mat4::RotationX(PI * 0.5f);
        b->AddCylinder(toWall, 0.255f, 0.255f, 0.02f, 22, 1.0f);
        add(b, mClockFace, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        Mat4 base = Mat4::Translation(3.45f, 2.72f, -kRoomHalfZ + 0.105f);
        b->AddBox(base * Mat4::RotationZ(-0.9f) * Mat4::Translation(0.0f, 0.085f, 0.0f), Vec3(0.026f, 0.19f, 0.014f), 1.0f);
        b->AddBox(base * Mat4::RotationZ(2.3f) * Mat4::Translation(0.0f, 0.06f, 0.0f), Vec3(0.034f, 0.14f, 0.016f), 1.0f);
        add(b, mClockHand, false, false);
    }

    // -------------------------------------------------------------- windows
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(kRoomHalfX - 0.035f, 1.9f, -1.35f) * Mat4::RotationY(-PI * 0.5f), 1.5f, 1.42f, Vec2(0, 0),
                     Vec2(1, 1));
        b->AddQuadUV(Mat4::Translation(kRoomHalfX - 0.035f, 1.9f, 1.15f) * Mat4::RotationY(-PI * 0.5f), 1.5f, 1.42f, Vec2(0, 0),
                     Vec2(1, 1));
        b->AddQuadUV(Mat4::Translation(-kRoomHalfX + 0.035f, 1.9f, -1.35f) * Mat4::RotationY(PI * 0.5f), 1.5f, 1.42f, Vec2(0, 0),
                     Vec2(1, 1));
        add(b, mWindow, false, false);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        auto windowFrame = [&](float wx, float wz, float sign) {
            b->AddBoxAt(Vec3(wx, 1.9f - 0.76f, wz), Vec3(0.16f, 0.11f, 1.76f), 0.9f);
            b->AddBoxAt(Vec3(wx, 1.9f + 0.76f, wz), Vec3(0.16f, 0.11f, 1.76f), 0.9f);
            b->AddBoxAt(Vec3(wx, 1.9f, wz - 0.82f), Vec3(0.16f, 1.62f, 0.11f), 0.9f);
            b->AddBoxAt(Vec3(wx, 1.9f, wz + 0.82f), Vec3(0.16f, 1.62f, 0.11f), 0.9f);
            b->AddBoxAt(Vec3(wx - sign * 0.02f, 1.9f, wz), Vec3(0.10f, 1.48f, 0.07f), 0.9f);
            b->AddBoxAt(Vec3(wx - sign * 0.02f, 1.9f, wz), Vec3(0.10f, 0.07f, 1.56f), 0.9f);
            b->AddBoxAt(Vec3(wx - sign * 0.06f, 1.10f, wz), Vec3(0.28f, 0.07f, 1.86f), 0.9f);
        };
        windowFrame(kRoomHalfX - 0.06f, -1.35f, 1.0f);
        windowFrame(kRoomHalfX - 0.06f, 1.15f, 1.0f);
        windowFrame(-kRoomHalfX + 0.06f, -1.35f, -1.0f);
        add(b, mTrim);
    }

    // ------------------------------------------------------------ exit door
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(-kRoomHalfX + 0.06f, 2.32f, 2.9f), Vec3(0.14f, 0.14f, 1.36f), 0.9f);
        b->AddBoxAt(Vec3(-kRoomHalfX + 0.06f, 1.12f, 2.9f - 0.63f), Vec3(0.14f, 2.34f, 0.14f), 0.9f);
        b->AddBoxAt(Vec3(-kRoomHalfX + 0.06f, 1.12f, 2.9f + 0.63f), Vec3(0.14f, 2.34f, 0.14f), 0.9f);
        b->AddBoxAt(Vec3(-kRoomHalfX + 0.10f, 1.02f, 2.9f + 0.40f), Vec3(0.10f, 0.06f, 0.18f), 1.0f);
        add(b, mTrim);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(-kRoomHalfX + 0.10f, 1.12f, 2.9f) * Mat4::RotationY(PI * 0.5f), 1.08f, 2.24f, Vec2(0, 0),
                     Vec2(1, 1));
        add(b, mDoor, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddQuadUV(Mat4::Translation(-kRoomHalfX + 0.09f, 2.62f, 2.9f) * Mat4::RotationY(PI * 0.5f), 1.0f, 0.25f, Vec2(0, 0),
                     Vec2(1, 1));
        add(b, mExit, false, false);
    }

    // ---------------------------------------------------------- teacher desk
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(1.05f, 0.76f, -3.78f), Vec3(1.56f, 0.07f, 0.74f), 0.85f);
        add(b, mDeskWood, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(1.05f, 0.42f, -3.47f), Vec3(1.44f, 0.64f, 0.06f), 0.85f);
        b->AddBoxAt(Vec3(0.30f, 0.40f, -3.78f), Vec3(0.09f, 0.74f, 0.64f), 0.85f);
        b->AddBoxAt(Vec3(1.80f, 0.40f, -3.78f), Vec3(0.09f, 0.74f, 0.64f), 0.85f);
        add(b, mTrim, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        // papers + apple
        b->AddQuadUV(Mat4::Translation(1.25f, 0.80f, -3.75f) * Mat4::RotationX(-PI * 0.5f) * Mat4::RotationY(0.2f), 0.30f, 0.40f,
                     Vec2(0, 0), Vec2(1, 1));
        b->AddQuadUV(Mat4::Translation(1.20f, 0.803f, -3.72f) * Mat4::RotationX(-PI * 0.5f) * Mat4::RotationY(-0.15f), 0.30f, 0.40f,
                     Vec2(0, 0), Vec2(1, 1));
        add(b, mChalk, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddSphere(Mat4::Translation(0.68f, 0.865f, -3.74f), 0.065f, 10, 7, 1.0f);
        add(b, mApple, true, true);
    }

    // ------------------------------------------------------------- bookshelf
    {
        auto b = std::make_unique<MeshBuilder>();
        b->AddBoxAt(Vec3(-3.05f, 1.10f, kRoomHalfZ - 0.21f), Vec3(2.3f, 2.2f, 0.06f), 0.8f);
        b->AddBoxAt(Vec3(-4.20f, 1.10f, kRoomHalfZ - 0.36f), Vec3(0.07f, 2.2f, 0.36f), 0.8f);
        b->AddBoxAt(Vec3(-1.90f, 1.10f, kRoomHalfZ - 0.36f), Vec3(0.07f, 2.2f, 0.36f), 0.8f);
        for (float sy : {0.06f, 0.50f, 0.95f, 1.40f, 1.85f, 2.18f}) {
            b->AddBoxAt(Vec3(-3.05f, sy, kRoomHalfZ - 0.36f), Vec3(2.3f, 0.075f, 0.38f), 0.8f);
        }
        add(b, mTrim, true, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        const Vec3 bookColors[] = {Vec3(0.42f, 0.14f, 0.10f), Vec3(0.16f, 0.26f, 0.38f), Vec3(0.42f, 0.36f, 0.16f),
                                   Vec3(0.20f, 0.32f, 0.20f), Vec3(0.36f, 0.22f, 0.34f), Vec3(0.50f, 0.44f, 0.34f)};
        unsigned seed = 77u;
        auto rnd = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return (float)((seed >> 8) & 0xFFFFu) / 65535.0f;
        };
        for (float shelfY : {0.10f, 0.54f, 0.99f, 1.44f}) {
            float x = -4.10f;
            while (x < -2.05f) {
                float w = 0.045f + rnd() * 0.055f;
                float h = 0.24f + rnd() * 0.12f;
                if (rnd() < 0.86f) {
                    Vec3 c = bookColors[(int)(rnd() * 6.0f) % 6];
                    b->AddBoxAt(Vec3(x + w * 0.5f, shelfY + h * 0.5f, kRoomHalfZ - 0.36f), Vec3(w * 0.9f, h, 0.24f), 1.0f, c);
                }
                x += w + 0.012f;
            }
        }
        add(b, mBooks, false, true);
    }

    // ------------------------------------------------------ ceiling fixtures
    {
        auto b = std::make_unique<MeshBuilder>();
        for (float fz : {-2.3f, 0.4f, 2.7f}) {
            b->AddBoxAt(Vec3(0.0f, 3.13f, fz), Vec3(1.45f, 0.07f, 0.34f), 1.0f);
        }
        add(b, mTrim, false, true);
    }
    {
        auto b = std::make_unique<MeshBuilder>();
        for (float fz : {-2.3f, 0.4f, 2.7f}) {
            b->AddBoxAt(Vec3(0.0f, 3.085f, fz), Vec3(1.32f, 0.035f, 0.24f), 1.0f);
        }
        add(b, mFixture, false, false);
    }

    // --------------------------------------------------------------- colliders
    colliders_.clear();
    colliders_.push_back(AABB{Vec3(-kRoomHalfX - 0.5f, -1.0f, -kRoomHalfZ - 0.5f), Vec3(kRoomHalfX + 0.5f, 0.0f, kRoomHalfZ + 0.5f)});
    colliders_.push_back(AABB{Vec3(-kRoomHalfX - 0.6f, 0.0f, -kRoomHalfZ - 0.6f), Vec3(-kRoomHalfX, 3.4f, kRoomHalfZ + 0.6f)});
    colliders_.push_back(AABB{Vec3(kRoomHalfX, 0.0f, -kRoomHalfZ - 0.6f), Vec3(kRoomHalfX + 0.6f, 3.4f, kRoomHalfZ + 0.6f)});
    colliders_.push_back(AABB{Vec3(-kRoomHalfX, 0.0f, -kRoomHalfZ - 0.6f), Vec3(kRoomHalfX, 3.4f, -kRoomHalfZ)});
    colliders_.push_back(AABB{Vec3(-kRoomHalfX, 0.0f, kRoomHalfZ), Vec3(kRoomHalfX, 3.4f, kRoomHalfZ + 0.6f)});
    for (int ri = 0; ri < 3; ++ri) {
        for (int ci = 0; ci < 3; ++ci) {
            float cx = kCols[ci], cz = kRows[ri];
            colliders_.push_back(AABB{Vec3(cx - 0.36f, 0.0f, cz - 0.56f), Vec3(cx + 0.36f, 0.84f, cz + 0.44f)});
        }
    }
    colliders_.push_back(AABB{Vec3(0.24f, 0.0f, -4.18f), Vec3(1.86f, 0.84f, -3.38f)});                      // teacher desk
    colliders_.push_back(AABB{Vec3(teacherPos_.x - 0.32f, 0.0f, teacherPos_.z - 0.32f),
                              Vec3(teacherPos_.x + 0.32f, 1.80f, teacherPos_.z + 0.32f)});                   // Mr. Barnaby
    colliders_.push_back(AABB{Vec3(-4.30f, 0.0f, kRoomHalfZ - 0.56f), Vec3(-1.80f, 2.25f, kRoomHalfZ)});      // bookshelf

    // ------------------------------------------------------------------ lights
    lights_.clear();
    {
        Light spot;
        spot.type = LightType::Spot;
        spot.color = Vec3(1.0f, 0.90f, 0.76f);
        spot.intensity = 58.0f;
        spot.position = Vec3(0.8f, 3.02f, 1.3f);
        Vec3 target(0.0f, 0.0f, -0.7f);
        spot.direction = (target - spot.position).Normalized();
        spot.range = 12.0f;
        spot.innerConeDeg = 56.0f;
        spot.outerConeDeg = 88.0f;
        spot.castShadow = true;
        spot.shadowBias = 0.0010f;
        spot.flickerAmount = 0.04f;
        spot.flickerSpeed = 0.7f;
        spot.flickerPhase = 0.3f;
        lights_.push_back(spot);
    }
    {
        Light l;
        l.type = LightType::Point;
        l.color = Vec3(1.0f, 0.90f, 0.74f);
        l.intensity = 24.0f;
        l.position = Vec3(0.0f, 2.86f, -2.3f);
        l.range = 10.5f;
        l.flickerAmount = 0.07f;
        l.flickerSpeed = 3.1f;
        l.flickerPhase = 1.1f;
        lights_.push_back(l);
    }
    {
        Light l;
        l.type = LightType::Point;
        l.color = Vec3(1.0f, 0.88f, 0.72f);
        l.intensity = 22.0f;
        l.position = Vec3(0.0f, 2.86f, 2.65f);
        l.range = 10.5f;
        l.flickerAmount = 0.05f;
        l.flickerSpeed = 0.9f;
        l.flickerPhase = 2.6f;
        lights_.push_back(l);
    }
    {
        Light l;
        l.type = LightType::Point;
        l.color = Vec3(0.66f, 0.74f, 0.80f);
        l.intensity = 11.0f;
        l.position = Vec3(4.15f, 1.95f, -0.1f);
        l.range = 9.0f;
        lights_.push_back(l);
    }

    settings_.exposure = 1.20f;
    settings_.bloomThreshold = 0.88f;
    settings_.bloomStrength = 0.22f;
    settings_.vignette = 0.40f;
    settings_.ssaoEnabled = true;
    settings_.aoRadius = 0.5f;
    settings_.aoBias = 0.016f;
    settings_.aoIntensity = 1.3f;
    settings_.aoStrength = 0.85f;
    settings_.fogEnabled = false;
    settings_.ambientSky = Vec3(0.42f, 0.44f, 0.46f);
    settings_.ambientGround = Vec3(0.23f, 0.20f, 0.17f);
    settings_.ambientIntensity = 0.80f;
    settings_.bloomEnabled = true;
    settings_.vignetteEnabled = true;
}

void ClassroomScene::Enter(Game& g) {
    time_ = 0.0f;
    talkedSam_ = false;
    teacherPointT_ = 0.0f;
    for (int i = 0; i < 4; ++i) ann_[i] = false;
    nextChirp_ = 5.0f;

    FirstPersonController& p = g.Player();
    CharacterConfig cfg;
    cfg.radius = 0.30f;
    cfg.standHeight = 1.72f;
    cfg.crouchHeight = 1.02f;
    cfg.standEye = 1.62f;
    cfg.crouchEye = 0.92f;
    cfg.walkSpeed = 3.3f;
    cfg.runSpeed = 4.8f;
    cfg.crouchSpeed = 1.8f;
    cfg.stepVolume = 0.32f;
    cfg.fovDeg = 72.0f;
    p.Configure(cfg);
    p.Spawn(Vec3(1.45f, 0.0f, 3.60f));
    g.Input().SetOrientation(0.12f, -0.02f);
    g.Dialogue().Close();
}

void ClassroomScene::Update(Game& g, float dt) {
    time_ += dt;
    InputManager& input = g.Input();
    SpatialAudio& audio = g.Audio();
    FirstPersonController& p = g.Player();

    p.Update(dt, input, colliders_, &audio, g.AllowPlayerInput());

    // ---- announcements
    if (!ann_[0] && time_ > 0.6f) {
        ann_[0] = true;
        audio.Play2D(SpatialAudio::Tone, 880.0f, 0.16f, 0.28f);
        audio.Play2D(SpatialAudio::Tone, 660.0f, 0.24f, 0.28f);
        g.QueueLine("MR. BARNABY", "Morning, class! Buses leave in five minutes. Today we visit Addie's Slaughterhouse!", 4.4f);
    }
    // ---- teacher behaviour
    if (teacherPointT_ > 0.0f) teacherPointT_ -= dt;
    float targetYaw = 0.12f + 0.16f * std::sin(time_ * 0.5f);
    if (teacherPointT_ > 0.0f) targetYaw = 0.52f; // turned toward Jerbadyuh in the back right
    float dy = targetYaw - teacherYaw_;
    while (dy > PI) dy -= 2.0f * PI;
    while (dy < -PI) dy += 2.0f * PI;
    teacherYaw_ += dy * std::min(1.0f, dt * 6.0f);

    if (barnaby_) {
        Pose tp = PoseStand(time_, 0.4f);
        tp.headYaw = 0.18f * std::sin(time_ * 0.6f);
        if (teacherPointT_ > 0.0f) {
            float k = std::min(1.0f, teacherPointT_ * 3.0f);
            tp.armRForward = 1.45f * k;
            tp.armROut = 0.12f;
            tp.foreRForward = 0.08f;
            tp.torsoYaw = -0.22f * k;
            tp.torsoDown = 0.05f * k;
            tp.headYaw = 0.0f;
            tp.headDown = -0.04f * k;
        }
        ApplyPose(*barnaby_, tp);
    }

    // ---- students
    for (size_t i = 0; i < students_.size(); ++i) {
        Model* m = studentModels_[i];
        if (!m) continue;
        const Student& s = students_[i];
        if (s.charId == CHAR_PHONEKID) {
            if (teacherPointT_ > 0.0f) {
                ApplyPose(*m, PoseDesk(kSeatHip, time_, s.seed)); // phone hidden under the desk
            } else {
                ApplyPose(*m, PosePhone(kSeatHip, time_));
                ModelNode* phone = m->Node("Phone");
                if (phone) {
                    Vec3 local = phone->world.TransformPoint(Vec3(0.0f, 0.0f, 0.0f));
                    Mat4 kidRoot = Mat4::Translation(s.x, 0.0f, s.deskZ + kSeatZOffset) * Mat4::RotationY(PI);
                    phonePos_ = kidRoot.TransformPoint(local);
                }
            }
        } else {
            Pose sp = PoseDesk(kSeatHip, time_, s.seed);
            // Sam turns toward the player when they walk close.
            if (s.charId == CHAR_SAM) {
                Vec3 to = p.Feet() - Vec3(s.x, 0.0f, s.deskZ + kSeatZOffset);
                float d = std::sqrt(to.x * to.x + to.z * to.z);
                if (d < 2.2f) {
                    float k = 1.0f - Clampf((d - 1.0f) / 1.2f, 0.0f, 1.0f);
                    // Sam faces -Z; the player is behind them (+Z), so turn the torso and head around.
                    sp.torsoYaw = 0.55f * k;
                    sp.headYaw = 1.15f * k + 0.1f * std::sin(time_ * 1.7f);
                }
            }
            ApplyPose(*m, sp);
        }
    }

    // ---- phone chirps
    nextChirp_ -= dt;
    if (nextChirp_ <= 0.0f) {
        nextChirp_ = 4.5f + 3.5f * g.Rand01();
        if (teacherPointT_ <= 0.0f) {
            audio.PlaySynth(SpatialAudio::Tone, 1250.0f + 300.0f * g.Rand01(), 0.07f, true, phonePos_, 0.22f, false, 0.9f, 9.0f);
            audio.PlaySynth(SpatialAudio::Tone, 1650.0f, 0.06f, true, phonePos_, 0.16f, false, 0.9f, 9.0f);
        }
    }

    // ---- announcements 2-4
    if (!ann_[1] && time_ > 7.6f) {
        ann_[1] = true;
        teacherPointT_ = 1.9f;
        g.QueueLine("MR. BARNABY", "Jerbadyuh! Phone away! You can text the cows when we get there.", 3.8f);
    }
    if (!ann_[2] && time_ > 13.4f) {
        ann_[2] = true;
        g.QueueLine("JERBADYUH", "Bro, it's for school. I'm literally googling 'how to survive a field trip'.", 4.0f);
    }
    if (!ann_[3] && time_ > 19.8f) {
        ann_[3] = true;
        g.QueueLine("MR. BARNABY", "Permission slips on my desk! Buddy system! Nobody wanders off! Nobody!", 4.0f);
    }

    // ---- interaction
    int candKind = -1; // 0 talk, 1 door
    int candChar = -1;
    Vec3 candAnchor(0.0f, 0.0f, 0.0f);
    Vec3 feet = p.Feet();
    bool inDoorZone = feet.x < -3.55f && feet.z > 1.95f && feet.z < 3.85f;
    if (inDoorZone) {
        candKind = 1;
        candAnchor = Vec3(-kRoomHalfX, 1.2f, 2.9f);
    } else {
        float best = 1.42f;
        for (const Student& s : students_) {
            float dx = feet.x - s.x;
            float dz = feet.z - (s.deskZ + kSeatZOffset);
            float d = std::sqrt(dx * dx + dz * dz);
            if (d < best) {
                best = d;
                candKind = 0;
                candChar = s.charId;
                candAnchor = Vec3(s.x, 0.0f, s.deskZ + kSeatZOffset);
            }
        }
        // Mr. Barnaby at the front.
        float tdx = feet.x - teacherPos_.x, tdz = feet.z - teacherPos_.z;
        float td = std::sqrt(tdx * tdx + tdz * tdz);
        if (td < 1.65f && td < best) {
            candKind = 0;
            candChar = CHAR_BARNABY;
            candAnchor = teacherPos_;
        }
    }

    bool dlgOpen = g.Dialogue().IsOpen();
    if (candKind == 0 && !dlgOpen) {
        std::string who = CharacterName(candChar, g.NamesRef());
        g.SetPrompt(true, "E", "TALK TO " + who);
    } else if (candKind == 1 && !dlgOpen) {
        g.SetPrompt(true, "E", "BOARD THE BUS");
    } else {
        g.SetPrompt(false, "E", "");
    }

    if (g.AllowPlayerInput() && input.WasKeyPressed("e") && !dlgOpen) {
        if (candKind == 0) {
            if (candChar == CHAR_SAM) talkedSam_ = true;
            g.StartTalk(candChar, 0, candAnchor, 2.35f);
        } else if (candKind == 1) {
            audio.PlaySynth(SpatialAudio::Creak, 210.0f, 0.35f, true, Vec3(-kRoomHalfX, 1.2f, 2.9f), 0.5f);
            g.FadeTo(SceneId::Bus, "BUS 14  \xC2\xB7  DEPARTING", 0.6f, 0.7f);
        }
    }

    if (talkedSam_) {
        g.SetObjective("HOMEROOM", "BOARD THE BUS - DOOR ON THE LEFT WALL");
    } else {
        g.SetObjective("HOMEROOM", "TALK TO " + g.NamesRef().friendName + ", THEN BOARD THE BUS");
    }
}

void ClassroomScene::Render(Game& g) {
    WebGL3DRenderer& r = g.Renderer();
    Camera cam = g.Player().MakeCamera(g.Input());

    r.Begin(cam, settings_);
    for (const DrawItem& item : items_) r.Submit(item);

    for (int ri = 0; ri < 3; ++ri) {
        for (int ci = 0; ci < 3; ++ci) {
            if (!deskModel_) break;
            Mat4 m = Mat4::Translation(kCols[ci], 0.0f, kRows[ri]) * Mat4::RotationY(PI);
            SubmitModel(r, *deskModel_, m, true, true);
        }
    }
    for (size_t i = 0; i < students_.size(); ++i) {
        Model* m = studentModels_[i];
        if (!m) continue;
        const Student& s = students_[i];
        Mat4 root = Mat4::Translation(s.x, 0.0f, s.deskZ + kSeatZOffset) * Mat4::RotationY(PI);
        SubmitModel(r, *m, root, true, true);
    }
    if (barnaby_) {
        SubmitModel(r, *barnaby_, Mat4::Translation(teacherPos_) * Mat4::RotationY(teacherYaw_), true, true);
    }

    std::vector<Light> frameLights = lights_;
    {
        Light phone;
        phone.type = LightType::Point;
        phone.color = Vec3(0.50f, 0.72f, 1.0f);
        phone.intensity = 2.2f + 0.5f * std::sin(time_ * 5.0f);
        phone.position = phonePos_ + Vec3(0.0f, 0.12f, 0.0f);
        phone.range = 2.6f;
        frameLights.push_back(phone);
    }
    r.SetLights(frameLights);
    r.RenderFrame();
}

} // namespace addies
