// Addie's Slaughterhouse - 3D level builder
#include "Level.hpp"
#include <cmath>
#include <cstdio>

namespace addies {

using namespace hb;

Material* Level::MakeSurfaceMaterial(const SurfaceSet& set, float roughnessMultiplier, float metallic, Vec3 baseColor) {
    auto m = std::make_unique<Material>();
    m->albedo = set.albedo;
    m->normalMap = set.normal;
    m->roughnessMap = set.roughness;
    m->roughness = roughnessMultiplier;
    m->metallic = metallic;
    m->baseColor = baseColor;
    m->useVertexColors = true;
    return Store(materials_, std::move(m));
}

Material* Level::MakeEmissiveMaterial(const Texture* map, Vec3 emissive, float strength, const Texture* albedo) {
    auto m = std::make_unique<Material>();
    m->albedo = albedo ? albedo : map;
    m->emissiveMap = map;
    m->emissiveColor = emissive;
    m->emissiveStrength = strength;
    m->roughness = 0.55f;
    m->metallic = 0.0f;
    m->useVertexColors = false;
    return Store(materials_, std::move(m));
}

Mesh* Level::Upload(std::unique_ptr<MeshBuilder>& builder) {
    auto mesh = std::make_unique<Mesh>();
    builder->UploadTo(*mesh);
    return Store(meshes_, std::move(mesh));
}

void Level::AddStatic(Mesh* mesh, const Material* material, bool castShadow, bool receiveShadow) {
    DrawItem item;
    item.mesh = mesh;
    item.material = material;
    item.model = Mat4::Identity();
    item.castShadow = castShadow;
    item.receiveShadow = receiveShadow;
    items_.push_back(item);
}

void Level::AddDynamic(Mesh* mesh, const Material* material, const Mat4& local, bool castShadow) {
    DrawItem item;
    item.mesh = mesh;
    item.material = material;
    item.model = Mat4::Identity();
    item.castShadow = castShadow;
    item.receiveShadow = true;
    size_t idx = items_.size();
    items_.push_back(item);
    if (hookLocal_.size() < items_.size()) hookLocal_.resize(items_.size(), Mat4::Identity());
    hookLocal_[idx] = local;
}

void Level::AddCollider(const Vec3& min, const Vec3& max) { colliders_.push_back(AABB{min, max}); }

void Level::AddHook(const Vec3& pivot, const Mat4& /*swayBase*/, float chainLength, bool withMeat, float meatScale,
                    float phase, float swayScale, Mesh* trolleyMesh, Mesh* chainMesh, Mesh* hookMesh, Mesh* meatMesh,
                    const Material* steelMat, const Material* darkSteelMat, const Material* meatMat) {
    Hook hook;
    hook.pivot = pivot;
    hook.phase = phase;
    hook.swayScale = swayScale;
    hook.itemBegin = items_.size();

    float chainTop = -0.17f;
    float chainBottom = chainTop - chainLength;
    // Mount / trolley block on the rail.
    AddDynamic(trolleyMesh, darkSteelMat, Mat4::Translation(0.0f, -0.09f, 0.0f), true);
    // Chain stretched to its length.
    AddDynamic(chainMesh, darkSteelMat, Mat4::Translation(0.0f, chainBottom, 0.0f) * Mat4::Scale(Vec3(1.0f, chainLength, 1.0f)),
               true);
    // Hook (origin at its top connection point).
    AddDynamic(hookMesh, steelMat, Mat4::Translation(0.0f, chainBottom, 0.0f), true);
    if (withMeat) {
        Mat4 meatLocal = Mat4::Translation(0.0f, chainBottom - 0.50f, 0.0f) * Mat4::RotationY(0.35f) *
                         Mat4::Scale(Vec3(meatScale, meatScale, meatScale));
        AddDynamic(meatMesh, meatMat, meatLocal, true);
    }
    hook.itemEnd = items_.size();
    hooks_.push_back(hook);
}

void Level::Build(WebGL3DRenderer& renderer, ProceduralTextures& textures) {
    items_.clear();
    meshes_.clear();
    builders_.clear();
    materials_.clear();
    colliders_.clear();
    lights_.clear();
    hooks_.clear();
    hookLocal_.clear();
    pipeSpots_.clear();

    // ------------------------------------------------------------ materials
    SurfaceSet concrete = textures.MakeConcrete(11u, 0.92f, 2.4f);
    SurfaceSet tiles = textures.MakeTiles(21u, 2.2f);
    SurfaceSet brick = textures.MakeBrick(31u, 2.4f);
    SurfaceSet ceiling = textures.MakeCeiling(41u);
    SurfaceSet wood = textures.MakeWood(51u, 2.0f);
    SurfaceSet steel = textures.MakeSteel(61u, Vec3(0.74f, 0.77f, 0.80f), 0.34f);
    SurfaceSet darkSteel = textures.MakeSteel(62u, Vec3(0.30f, 0.32f, 0.35f), 0.58f);
    SurfaceSet meat = textures.MakeMeat(71u, 1.8f);

    Material* matFloor = MakeSurfaceMaterial(concrete, 1.0f, 0.0f, Vec3(1.0f, 0.98f, 0.94f));
    Material* matTiles = MakeSurfaceMaterial(tiles, 1.0f, 0.0f, Vec3(0.95f, 0.96f, 0.92f));
    Material* matBrick = MakeSurfaceMaterial(brick, 1.0f, 0.0f, Vec3(0.95f, 0.90f, 0.86f));
    Material* matCeiling = MakeSurfaceMaterial(ceiling, 1.0f, 0.0f, Vec3(0.74f, 0.76f, 0.80f));
    Material* matWood = MakeSurfaceMaterial(wood, 1.0f, 0.0f, Vec3(0.95f, 0.88f, 0.78f));
    Material* matSteel = MakeSurfaceMaterial(steel, 1.0f, 0.95f, Vec3(1.0f, 1.0f, 1.0f));
    Material* matDarkSteel = MakeSurfaceMaterial(darkSteel, 1.0f, 0.85f, Vec3(0.85f, 0.86f, 0.88f));
    Material* matMeat = MakeSurfaceMaterial(meat, 1.0f, 0.0f, Vec3(1.0f, 0.95f, 0.95f));

    // --------------------------------------------------------------- textures
    Texture* signMainTex = const_cast<Texture*>(textures.MakeSign("ADDIE'S", 512, 128, Vec3(0.035f, 0.025f, 0.02f),
                                                                 Vec3(1.0f, 0.24f, 0.12f), Vec3(1.0f, 0.25f, 0.08f), 0.9f));
    Texture* signSubTex = const_cast<Texture*>(textures.MakeSign("SLAUGHTERHOUSE", 640, 112, Vec3(0.035f, 0.025f, 0.02f),
                                                                Vec3(0.96f, 0.82f, 0.52f), Vec3(0.95f, 0.55f, 0.20f), 0.6f));
    Texture* signWallTex = const_cast<Texture*>(textures.MakeSign("NO REFUNDS", 384, 128, Vec3(0.07f, 0.10f, 0.07f),
                                                                 Vec3(0.88f, 0.86f, 0.76f), Vec3(0.2f, 0.3f, 0.2f), 0.2f));
    Texture* bloodTex = const_cast<Texture*>(textures.MakeBloodDecal(81u, 128));
    Texture* windowTex = const_cast<Texture*>(textures.MakeWindow(128u, 96u, 91u));

    Material* matSignMain = MakeEmissiveMaterial(signMainTex, Vec3(1.0f, 0.80f, 0.72f), 1.75f, signMainTex);
    Material* matSignSub = MakeEmissiveMaterial(signSubTex, Vec3(1.0f, 0.86f, 0.60f), 1.35f, signSubTex);
    Material* matSignWall = MakeEmissiveMaterial(signWallTex, Vec3(0.55f, 0.58f, 0.50f), 0.35f, signWallTex);
    Material* matWindow = MakeEmissiveMaterial(windowTex, Vec3(0.50f, 0.62f, 0.95f), 1.45f, windowTex);
    Material* matBlood = Store(materials_, std::make_unique<Material>());
    matBlood->albedo = bloodTex;
    matBlood->roughness = 0.22f;
    matBlood->metallic = 0.0f;
    matBlood->alpha = 0.92f;
    matBlood->transparent = true;
    matBlood->doubleSided = true;
    matBlood->useVertexColors = false;

    auto warmBulb = std::make_unique<Material>();
    warmBulb->baseColor = Vec3(1.0f, 0.86f, 0.62f);
    warmBulb->emissiveColor = Vec3(1.0f, 0.74f, 0.40f);
    warmBulb->emissiveStrength = 9.0f;
    warmBulb->roughness = 0.4f;
    warmBulb->useVertexColors = false;
    Material* matWarmBulb = Store(materials_, std::move(warmBulb));

    auto coolTube = std::make_unique<Material>();
    coolTube->baseColor = Vec3(0.72f, 0.85f, 1.0f);
    coolTube->emissiveColor = Vec3(0.62f, 0.80f, 1.0f);
    coolTube->emissiveStrength = 5.5f;
    coolTube->roughness = 0.4f;
    coolTube->useVertexColors = false;
    Material* matCoolTube = Store(materials_, std::move(coolTube));

    // ------------------------------------------------------------ mesh batches
    auto newBatch = [&]() { return std::make_unique<MeshBuilder>(); };
    auto floorB = newBatch();
    auto tileB = newBatch();
    auto brickB = newBatch();
    auto ceilB = newBatch();
    auto steelB = newBatch();
    auto darkB = newBatch();
    auto woodB = newBatch();
    auto meatB = newBatch();
    auto warmB = newBatch();
    auto coolB = newBatch();
    auto bloodB = newBatch();

    // ---------------------------------------------------------------- room
    // Floor (top at y = 0).
    floorB->AddBoxAt(Vec3(0.0f, -0.10f, -1.0f), Vec3(16.8f, 0.20f, 18.8f), 0.36f);
    // Ceiling (bottom at y = 4.4).
    ceilB->AddBoxAt(Vec3(0.0f, 4.60f, -1.0f), Vec3(16.8f, 0.40f, 18.8f), 0.32f);
    // Walls: x in [-8, 8], z in [-10, 8], height 4.4. Wall boxes sit outside the room.
    tileB->AddBoxAt(Vec3(-8.2f, 2.2f, -1.0f), Vec3(0.4f, 4.4f, 18.8f), 0.70f);
    tileB->AddBoxAt(Vec3(8.2f, 2.2f, -1.0f), Vec3(0.4f, 4.4f, 18.8f), 0.70f);
    tileB->AddBoxAt(Vec3(0.0f, 2.2f, 8.2f), Vec3(16.8f, 4.4f, 0.4f), 0.70f);
    brickB->AddBoxAt(Vec3(0.0f, 2.2f, -10.2f), Vec3(16.8f, 4.4f, 0.4f), 0.70f);
    // Steel wainscot trim strips along the tiles.
    darkB->AddBoxAt(Vec3(-7.97f, 1.52f, -1.0f), Vec3(0.06f, 0.10f, 18.0f), 1.2f);
    darkB->AddBoxAt(Vec3(7.97f, 1.52f, -1.0f), Vec3(0.06f, 0.10f, 18.0f), 1.2f);
    darkB->AddBoxAt(Vec3(0.0f, 1.52f, 7.97f), Vec3(16.0f, 0.10f, 0.06f), 1.2f);
    // Ceiling beams.
    for (float bx : {-6.0f, -3.0f, 0.0f, 3.0f, 6.0f}) {
        darkB->AddBoxAt(Vec3(bx, 4.22f, -1.0f), Vec3(0.22f, 0.36f, 18.0f), 1.0f);
    }

    // Back wall door + brick frame.
    steelB->AddBoxAt(Vec3(0.0f, 1.30f, -9.90f), Vec3(2.0f, 2.6f, 0.12f), 1.1f);
    darkB->AddBoxAt(Vec3(-1.12f, 1.36f, -9.84f), Vec3(0.20f, 2.72f, 0.22f), 1.1f);
    darkB->AddBoxAt(Vec3(1.12f, 1.36f, -9.84f), Vec3(0.20f, 2.72f, 0.22f), 1.1f);
    darkB->AddBoxAt(Vec3(0.0f, 2.76f, -9.84f), Vec3(2.44f, 0.20f, 0.22f), 1.1f);
    darkB->AddBoxAt(Vec3(-0.16f, 1.15f, -9.78f), Vec3(0.06f, 0.30f, 0.06f), 1.4f);
    darkB->AddBoxAt(Vec3(0.16f, 1.15f, -9.78f), Vec3(0.06f, 0.30f, 0.06f), 1.4f);
    // Rivet bands across the door.
    for (float ry : {0.45f, 2.15f}) {
        darkB->AddBoxAt(Vec3(0.0f, ry, -9.83f), Vec3(1.96f, 0.07f, 0.03f), 1.4f);
    }

    // -------------------------------------------------------------- furniture
    // Left prep table: centre (-4.4, ?, -2.6), 1.15 x 3.6.
    {
        float cx = -4.4f, cz = -2.6f;
        steelB->AddBoxAt(Vec3(cx, 0.97f, cz), Vec3(1.15f, 0.10f, 3.6f), 1.25f);
        steelB->AddBoxAt(Vec3(cx, 0.28f, cz), Vec3(0.95f, 0.04f, 3.2f), 1.25f);
        for (float lx : {-0.5f, 0.5f}) {
            for (float lz : {-1.65f, 1.65f}) {
                steelB->AddCylinder(Mat4::Translation(cx + lx, 0.0f, cz + lz), 0.05f, 0.05f, 0.92f, 10, 1.8f);
            }
        }
        AddCollider(Vec3(cx - 0.62f, 0.0f, cz - 1.85f), Vec3(cx + 0.62f, 1.03f, cz + 1.85f));
        // Meat and a cleaver on top.
        meatB->AddBox(Mat4::Translation(cx + 0.18f, 1.08f, cz + 0.55f) * Mat4::RotationY(0.25f), Vec3(0.52f, 0.14f, 0.82f), 2.2f);
        meatB->AddBoxAt(Vec3(cx - 0.2f, 1.065f, cz - 0.7f), Vec3(0.38f, 0.11f, 0.50f), 2.2f);
        steelB->AddBox(Mat4::Translation(cx - 0.05f, 1.045f, cz - 1.35f) * Mat4::RotationY(-0.4f), Vec3(0.30f, 0.02f, 0.16f), 1.5f);
        darkB->AddBox(Mat4::Translation(cx - 0.20f, 1.05f, cz - 1.44f) * Mat4::RotationY(-0.4f), Vec3(0.16f, 0.045f, 0.05f), 1.8f);
    }
    // Right prep table: centre (4.6, ?, -2.4), 1.2 x 3.8.
    {
        float cx = 4.6f, cz = -2.4f;
        steelB->AddBoxAt(Vec3(cx, 0.97f, cz), Vec3(1.2f, 0.10f, 3.8f), 1.25f);
        steelB->AddBoxAt(Vec3(cx, 0.28f, cz), Vec3(1.0f, 0.04f, 3.4f), 1.25f);
        for (float lx : {-0.52f, 0.52f}) {
            for (float lz : {-1.75f, 1.75f}) {
                steelB->AddCylinder(Mat4::Translation(cx + lx, 0.0f, cz + lz), 0.05f, 0.05f, 0.92f, 10, 1.8f);
            }
        }
        AddCollider(Vec3(cx - 0.65f, 0.0f, cz - 1.95f), Vec3(cx + 0.65f, 1.03f, cz + 1.95f));
        meatB->AddBox(Mat4::Translation(cx - 0.12f, 1.08f, cz - 0.55f) * Mat4::RotationY(-0.2f), Vec3(0.58f, 0.13f, 0.86f), 2.2f);
        meatB->AddBoxAt(Vec3(cx + 0.15f, 1.07f, cz + 0.95f), Vec3(0.42f, 0.12f, 0.54f), 2.2f);
        // Metal tray.
        steelB->AddBox(Mat4::Translation(cx - 0.2f, 1.045f, cz + 0.15f), Vec3(0.5f, 0.03f, 0.7f), 1.4f);
    }
    // Butcher block behind Addie: centre (0, ?, -6.2).
    {
        float cx = 0.0f, cz = -6.2f;
        woodB->AddBoxAt(Vec3(cx, 0.96f, cz), Vec3(2.0f, 0.18f, 0.85f), 1.4f);
        for (float lx : {-0.85f, 0.85f}) {
            for (float lz : {-0.28f, 0.28f}) {
                woodB->AddBoxAt(Vec3(cx + lx, 0.43f, cz + lz), Vec3(0.14f, 0.86f, 0.14f), 1.4f);
            }
        }
        woodB->AddBoxAt(Vec3(cx, 0.26f, cz), Vec3(1.7f, 0.08f, 0.5f), 1.4f);
        AddCollider(Vec3(cx - 1.05f, 0.0f, cz - 0.5f), Vec3(cx + 1.05f, 1.06f, cz + 0.5f));
        // Cleaver and meat on the block.
        steelB->AddBox(Mat4::Translation(cx - 0.35f, 1.06f, cz + 0.05f) * Mat4::RotationY(0.5f), Vec3(0.34f, 0.025f, 0.18f), 1.5f);
        darkB->AddBox(Mat4::Translation(cx - 0.55f, 1.065f, cz - 0.09f) * Mat4::RotationY(0.5f), Vec3(0.18f, 0.05f, 0.055f), 1.8f);
        meatB->AddBoxAt(Vec3(cx + 0.45f, 1.13f, cz), Vec3(0.55f, 0.16f, 0.48f), 2.2f);
    }
    // Crates (front-left stack + back-right stack).
    {
        woodB->AddBox(Mat4::Translation(-6.6f, 0.45f, 4.7f) * Mat4::RotationY(0.12f), Vec3(0.9f, 0.9f, 0.9f), 1.25f);
        woodB->AddBox(Mat4::Translation(-6.6f, 1.34f, 4.68f) * Mat4::RotationY(-0.14f), Vec3(0.78f, 0.78f, 0.78f), 1.25f);
        woodB->AddBox(Mat4::Translation(-5.55f, 0.40f, 5.45f) * Mat4::RotationY(0.3f), Vec3(0.8f, 0.8f, 0.8f), 1.25f);
        AddCollider(Vec3(-7.08f, 0.0f, 4.2f), Vec3(-6.12f, 1.76f, 5.2f));
        AddCollider(Vec3(-5.98f, 0.0f, 5.02f), Vec3(-5.12f, 0.8f, 5.88f));
        woodB->AddBox(Mat4::Translation(6.75f, 0.45f, -8.6f) * Mat4::RotationY(-0.08f), Vec3(0.9f, 0.9f, 0.9f), 1.25f);
        woodB->AddBox(Mat4::Translation(6.55f, 1.28f, -8.72f) * Mat4::RotationY(0.22f), Vec3(0.72f, 0.72f, 0.72f), 1.25f);
        AddCollider(Vec3(6.28f, 0.0f, -9.08f), Vec3(7.2f, 1.66f, -8.12f));
    }
    // Steel barrels.
    struct Barrel { Vec3 base; };
    for (const Barrel& b : {Barrel{Vec3(6.92f, 0.0f, 1.05f)}, Barrel{Vec3(6.48f, 0.0f, 1.82f)}, Barrel{Vec3(-7.0f, 0.0f, -5.6f)}}) {
        darkB->AddCylinder(Mat4::Translation(b.base), 0.32f, 0.32f, 0.95f, 14, 1.4f);
        darkB->AddCylinder(Mat4::Translation(b.base + Vec3(0.0f, 0.28f, 0.0f)), 0.335f, 0.335f, 0.06f, 14, 1.4f);
        darkB->AddCylinder(Mat4::Translation(b.base + Vec3(0.0f, 0.62f, 0.0f)), 0.335f, 0.335f, 0.06f, 14, 1.4f);
        AddCollider(b.base + Vec3(-0.36f, 0.0f, -0.36f), b.base + Vec3(0.36f, 0.96f, 0.36f));
    }

    // ----------------------------------------------------------- wall details
    // Pipes along the left wall.
    steelB->AddCylinder(Mat4::Translation(-7.74f, 3.02f, -10.0f) * Mat4::RotationX(PI * 0.5f), 0.07f, 0.07f, 18.0f, 10, 1.6f);
    steelB->AddCylinder(Mat4::Translation(-7.74f, 3.24f, -10.0f) * Mat4::RotationX(PI * 0.5f), 0.045f, 0.045f, 18.0f, 10, 1.6f);
    steelB->AddCylinder(Mat4::Translation(-7.74f, 0.5f, -10.0f) * Mat4::RotationX(PI * 0.5f), 0.05f, 0.05f, 18.0f, 10, 1.6f);
    // Pipe brackets.
    for (float pz : {-8.0f, -3.5f, 1.0f, 5.5f}) {
        darkB->AddBoxAt(Vec3(-7.80f, 1.9f, pz), Vec3(0.12f, 2.7f, 0.10f), 1.2f);
    }
    // Valve wheel on the wall pipe.
    darkB->AddTorus(Mat4::Translation(-7.62f, 2.2f, -0.2f) * Mat4::RotationZ(PI * 0.5f), 0.16f, 0.022f, 2.0f * PI, 14, 6, 1.5f);
    // Circular saw blade mounted on the right wall.
    darkB->AddBoxAt(Vec3(7.86f, 2.15f, -4.55f), Vec3(0.16f, 0.22f, 0.72f), 1.2f);
    steelB->AddCylinder(Mat4::Translation(7.62f, 2.15f, -4.55f) * Mat4::RotationZ(-PI * 0.5f) * Mat4::Translation(0.0f, -0.02f, 0.0f),
                        0.46f, 0.46f, 0.04f, 28, 1.2f);
    darkB->AddCylinder(Mat4::Translation(7.56f, 2.15f, -4.55f) * Mat4::RotationZ(-PI * 0.5f), 0.08f, 0.08f, 0.08f, 12, 1.4f);
    // High windows on the left wall (emissive night glass).
    // (Added as UV-mapped quads below with their own mesh.)
    // Drain plate.
    darkB->AddBoxAt(Vec3(0.0f, 0.012f, -1.4f), Vec3(0.8f, 0.024f, 0.8f), 1.6f);
    darkB->AddBoxAt(Vec3(0.0f, 0.02f, -1.4f), Vec3(0.7f, 0.03f, 0.06f), 1.6f);

    // ------------------------------------------------------------- lighting fix
    // Hanging lamps (mesh parts): cords, cone shades, bulbs.
    struct LampSpec { Vec3 pos; float dropTop; bool cool; };
    const LampSpec lamps[] = {
        {Vec3(0.90f, 3.60f, -2.30f), 4.4f, false},  // key lamp over Addie
        {Vec3(-4.40f, 3.55f, -2.60f), 4.4f, false},
        {Vec3(4.60f, 3.55f, -2.40f), 4.4f, false},
        {Vec3(0.00f, 3.55f, -6.20f), 4.4f, false},
    };
    for (const LampSpec& l : lamps) {
        float cordLen = l.dropTop - (l.pos.y + 0.28f);
        darkB->AddCylinder(Mat4::Translation(l.pos.x, l.pos.y + 0.28f, l.pos.z), 0.012f, 0.012f, cordLen, 6, 1.0f, false);
        darkB->AddCylinder(Mat4::Translation(l.pos.x, l.pos.y + 0.06f, l.pos.z), 0.05f, 0.30f, 0.22f, 14, 1.2f, false);
        warmB->AddSphere(Mat4::Translation(l.pos.x, l.pos.y, l.pos.z) * Mat4::Scale(Vec3(1.0f, 1.25f, 1.0f)), 0.075f, 10, 7, 1.0f);
    }
    // Fluorescent tube fixture near the entrance.
    {
        Vec3 p(-2.6f, 4.14f, 4.2f);
        darkB->AddBoxAt(p + Vec3(0.0f, 0.08f, 0.0f), Vec3(2.0f, 0.07f, 0.30f), 1.2f);
        coolB->AddBoxAt(p, Vec3(1.7f, 0.055f, 0.10f), 1.0f);
        coolB->AddBoxAt(p + Vec3(0.0f, 0.0f, 0.14f), Vec3(1.7f, 0.055f, 0.06f), 1.0f);
    }

    // ----------------------------------------------------------- blood decals
    struct BloodSpec { Vec3 pos; float size; float rot; };
    const BloodSpec bloods[] = {
        {Vec3(1.5f, 0.006f, -1.6f), 1.9f, 0.2f},   {Vec3(-1.1f, 0.006f, -5.2f), 1.5f, 1.1f},
        {Vec3(3.2f, 0.006f, 2.6f), 1.7f, 2.0f},    {Vec3(-3.1f, 0.006f, 5.4f), 1.3f, 0.6f},
        {Vec3(0.2f, 0.007f, -4.6f), 2.2f, 2.6f},   {Vec3(-4.6f, 0.006f, 1.2f), 1.1f, 1.4f},
    };
    for (const BloodSpec& b : bloods) {
        bloodB->AddQuadUV(Mat4::Translation(b.pos) * Mat4::RotationX(-PI * 0.5f) * Mat4::RotationY(b.rot), b.size, b.size,
                          Vec2(0.0f, 0.0f), Vec2(1.0f, 1.0f));
    }

    // ----------------------------------------------------------- static items
    AddStatic(Upload(floorB), matFloor, false, true);
    AddStatic(Upload(tileB), matTiles, false, true);
    AddStatic(Upload(brickB), matBrick, false, true);
    AddStatic(Upload(ceilB), matCeiling, false, true);
    AddStatic(Upload(steelB), matSteel, true, true);
    AddStatic(Upload(darkB), matDarkSteel, true, true);
    AddStatic(Upload(woodB), matWood, true, true);
    AddStatic(Upload(meatB), matMeat, true, true);
    AddStatic(Upload(warmB), matWarmBulb, false, false);
    AddStatic(Upload(coolB), matCoolTube, false, false);
    AddStatic(Upload(bloodB), matBlood, false, true);

    // UV-mapped signs and windows (each its own small mesh).
    {
        auto signs = std::make_unique<MeshBuilder>();
        // "ADDIE'S" above "SLAUGHTERHOUSE" above the door.
        signs->AddQuadUV(Mat4::Translation(0.0f, 3.82f, -9.94f), 2.9f, 0.72f, Vec2(0, 0), Vec2(1, 1));
        AddStatic(Upload(signs), matSignMain, false, false);
    }
    {
        auto signs = std::make_unique<MeshBuilder>();
        signs->AddQuadUV(Mat4::Translation(0.0f, 3.06f, -9.94f), 3.5f, 0.62f, Vec2(0, 0), Vec2(1, 1));
        AddStatic(Upload(signs), matSignSub, false, false);
    }
    {
        auto signs = std::make_unique<MeshBuilder>();
        signs->AddQuadUV(Mat4::Translation(-7.96f, 2.35f, 2.2f) * Mat4::RotationY(PI * 0.5f), 1.9f, 0.64f, Vec2(0, 0), Vec2(1, 1));
        AddStatic(Upload(signs), matSignWall, false, false);
    }
    {
        auto windows = std::make_unique<MeshBuilder>();
        windows->AddQuadUV(Mat4::Translation(-7.96f, 3.25f, 4.6f) * Mat4::RotationY(PI * 0.5f), 1.35f, 0.95f, Vec2(0, 0), Vec2(1, 1));
        windows->AddQuadUV(Mat4::Translation(-7.96f, 3.25f, -6.4f) * Mat4::RotationY(PI * 0.5f), 1.35f, 0.95f, Vec2(0, 0), Vec2(1, 1));
        AddStatic(Upload(windows), matWindow, false, false);
    }
    // Window frames (dark steel) around the glass.
    {
        auto frames = std::make_unique<MeshBuilder>();
        for (float wz : {4.6f, -6.4f}) {
            frames->AddBoxAt(Vec3(-7.95f, 3.25f, wz), Vec3(0.10f, 1.07f, 0.10f), 1.4f);
            frames->AddBoxAt(Vec3(-7.95f, 3.78f, wz), Vec3(0.10f, 0.10f, 1.47f), 1.4f);
            frames->AddBoxAt(Vec3(-7.95f, 2.72f, wz), Vec3(0.10f, 0.10f, 1.47f), 1.4f);
        }
        AddStatic(Upload(frames), matDarkSteel, false, true);
    }

    // ----------------------------------------------------------- overhead rail
    {
        auto rail = std::make_unique<MeshBuilder>();
        // Rail pipe along X at y = 3.42, z = -4.5, from x = -5.6 to 5.6.
        rail->AddCylinder(Mat4::Translation(-5.6f, 3.42f, -4.5f) * Mat4::RotationZ(-PI * 0.5f), 0.04f, 0.04f, 11.2f, 10, 1.6f);
        for (float rx : {-5.3f, -2.6f, 0.0f, 2.6f, 5.3f}) {
            rail->AddBoxAt(Vec3(rx, 3.82f, -4.5f), Vec3(0.06f, 0.84f, 0.06f), 1.2f);
            rail->AddBoxAt(Vec3(rx, 3.42f, -4.5f), Vec3(0.12f, 0.14f, 0.12f), 1.2f);
        }
        AddStatic(Upload(rail), matDarkSteel, true);
    }

    // ---------------------------------------------------- animated hook meshes
    auto trolleyB = std::make_unique<MeshBuilder>();
    trolleyB->AddBoxAt(Vec3(0.0f, 0.0f, 0.0f), Vec3(0.26f, 0.15f, 0.17f), 1.4f);
    Mesh* trolleyMesh = Upload(trolleyB);

    auto chainB = std::make_unique<MeshBuilder>();
    chainB->AddCylinder(Mat4::Identity(), 0.017f, 0.017f, 1.0f, 6, 2.0f, false);
    chainB->AddCylinder(Mat4::Translation(0.0f, 0.5f, 0.0f), 0.03f, 0.03f, 0.06f, 6, 2.0f, true);
    Mesh* chainMesh = Upload(chainB);

    auto hookB = std::make_unique<MeshBuilder>();
    hookB->AddCylinder(Mat4::Translation(0.0f, -0.36f, 0.0f), 0.026f, 0.026f, 0.34f, 8, 2.0f);
    hookB->AddTorus(Mat4::Translation(0.0f, -0.46f, 0.0f) * Mat4::RotationZ(0.7f) * Mat4::RotationX(PI * 0.5f), 0.13f, 0.024f,
                    5.1f, 18, 8, 2.0f);
    Mesh* hookMesh = Upload(hookB);

    // Hanging meat slab with a bone stub; mesh origin is its top (y = 0).
    auto meatSlabShift = std::make_unique<MeshBuilder>();
    meatSlabShift->AddBox(Mat4::Translation(0.0f, -0.42f, 0.0f), Vec3(0.46f, 0.80f, 0.22f), 2.2f);
    meatSlabShift->AddCylinder(Mat4::Translation(0.0f, -0.86f, 0.0f), 0.048f, 0.035f, 0.24f, 8, 1.0f);
    Mesh* meatMesh = Upload(meatSlabShift);

    // Hooks on the rail (three carry meat).
    AddHook(Vec3(-4.4f, 3.40f, -4.5f), Mat4::Identity(), 0.55f, true, 1.05f, 0.0f, 1.0f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    AddHook(Vec3(-2.2f, 3.40f, -4.5f), Mat4::Identity(), 0.80f, false, 1.0f, 1.3f, 1.15f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    AddHook(Vec3(0.0f, 3.40f, -4.5f), Mat4::Identity(), 0.68f, true, 1.15f, 2.1f, 0.95f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    AddHook(Vec3(2.2f, 3.40f, -4.5f), Mat4::Identity(), 0.88f, true, 0.92f, 3.4f, 1.05f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    AddHook(Vec3(4.4f, 3.40f, -4.5f), Mat4::Identity(), 0.58f, false, 1.0f, 4.6f, 1.2f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    // Decorative chains hanging from the ceiling.
    AddHook(Vec3(-5.3f, 4.20f, 1.4f), Mat4::Identity(), 1.65f, false, 1.0f, 0.7f, 0.8f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    AddHook(Vec3(5.4f, 4.20f, 2.6f), Mat4::Identity(), 1.30f, true, 0.85f, 5.2f, 0.85f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);
    AddHook(Vec3(3.6f, 4.20f, -7.5f), Mat4::Identity(), 1.20f, false, 1.0f, 2.8f, 0.9f, trolleyMesh, chainMesh, hookMesh,
            meatMesh, matSteel, matDarkSteel, matMeat);

    pipeSpots_.push_back(AudioSpot{Vec3(0.0f, 3.0f, -4.5f), 3.5f, 26.0f});
    pipeSpots_.push_back(AudioSpot{Vec3(-5.3f, 3.0f, 1.4f), 2.5f, 20.0f});
    pipeSpots_.push_back(AudioSpot{Vec3(5.4f, 3.0f, 2.6f), 2.5f, 20.0f});

    // -------------------------------------------------------------- colliders
    // Floor slab.
    AddCollider(Vec3(-8.6f, -1.0f, -10.6f), Vec3(8.6f, 0.0f, 8.6f));
    // Room walls.
    AddCollider(Vec3(-9.0f, 0.0f, -11.0f), Vec3(-8.0f, 5.0f, 9.0f));
    AddCollider(Vec3(8.0f, 0.0f, -11.0f), Vec3(9.0f, 5.0f, 9.0f));
    AddCollider(Vec3(-9.0f, 0.0f, -11.0f), Vec3(9.0f, 5.0f, -10.0f));
    AddCollider(Vec3(-9.0f, 0.0f, 8.0f), Vec3(9.0f, 5.0f, 9.0f));
    // Addie.
    AddCollider(addieBounds_.min, addieBounds_.max);

    // ----------------------------------------------------------------- lights
    keyLightPos_ = Vec3(0.90f, 3.58f, -2.30f);
    Vec3 keyTarget(0.0f, 1.05f, -3.90f);
    keyLightDir_ = (keyTarget - keyLightPos_).Normalized();

    lights_.clear();
    {
        Light key;
        key.type = LightType::Spot;
        key.color = Vec3(1.0f, 0.82f, 0.58f);
        key.intensity = 118.0f;
        key.position = keyLightPos_;
        key.direction = keyLightDir_;
        key.range = 18.0f;
        key.innerConeDeg = 24.0f;
        key.outerConeDeg = 40.0f;
        key.castShadow = true;
        key.shadowBias = 0.0009f;
        key.flickerAmount = 0.04f;
        key.flickerSpeed = 0.5f;
        key.flickerPhase = 0.4f;
        lights_.push_back(key);
    }
    auto addPoint = [&](const Vec3& pos, const Vec3& color, float intensity, float range, float flicker, float speed,
                        float phase) {
        Light l;
        l.type = LightType::Point;
        l.color = color;
        l.intensity = intensity;
        l.position = pos;
        l.range = range;
        l.flickerAmount = flicker;
        l.flickerSpeed = speed;
        l.flickerPhase = phase;
        lights_.push_back(l);
    };
    addPoint(Vec3(-4.4f, 3.32f, -2.6f), Vec3(1.0f, 0.72f, 0.42f), 30.0f, 10.0f, 0.14f, 1.3f, 0.3f);
    addPoint(Vec3(4.6f, 3.32f, -2.4f), Vec3(1.0f, 0.72f, 0.42f), 28.0f, 10.0f, 0.12f, 1.1f, 1.7f);
    addPoint(Vec3(-2.6f, 3.82f, 4.2f), Vec3(0.64f, 0.80f, 1.0f), 26.0f, 13.0f, 0.06f, 3.2f, 0.9f);
    addPoint(Vec3(0.0f, 3.10f, -9.25f), Vec3(1.0f, 0.16f, 0.10f), 15.0f, 8.5f, 0.18f, 0.9f, 2.4f);
    addPoint(Vec3(-7.0f, 3.20f, -0.5f), Vec3(0.42f, 0.58f, 1.0f), 11.0f, 11.0f, 0.0f, 1.0f, 0.0f);
    addPoint(Vec3(0.0f, 3.30f, -6.2f), Vec3(1.0f, 0.70f, 0.40f), 20.0f, 9.0f, 0.22f, 1.7f, 4.2f);
    addPoint(Vec3(0.0f, 3.75f, 1.6f), Vec3(0.90f, 0.76f, 0.56f), 16.0f, 13.0f, 0.04f, 0.7f, 5.1f);

    // ---------------------------------------------------------- render tuning
    settings_.exposure = 1.22f;
    settings_.bloomThreshold = 0.92f;
    settings_.bloomStrength = 0.28f;
    settings_.vignette = 0.44f;
    settings_.ssaoEnabled = true;
    settings_.aoRadius = 0.55f;
    settings_.aoBias = 0.018f;
    settings_.aoIntensity = 1.35f;
    settings_.aoStrength = 0.80f;
    settings_.fogEnabled = true;
    settings_.fogSteps = 16;
    settings_.fogDensity = 0.042f;
    settings_.fogHeightFalloff = 0.11f;
    settings_.fogGroundY = 0.0f;
    settings_.fogScatterPower = 7.0f;
    settings_.fogColor = Vec3(0.135f, 0.102f, 0.078f);
    settings_.fogLightColor = Vec3(0.58f, 0.40f, 0.24f);
    settings_.fogLightDir = Vec3(-0.25f, 0.85f, 0.45f).Normalized();
    settings_.ambientSky = Vec3(0.34f, 0.38f, 0.47f);
    settings_.ambientGround = Vec3(0.26f, 0.19f, 0.13f);
    settings_.ambientIntensity = 0.95f;
    settings_.bloomEnabled = true;
    settings_.vignetteEnabled = true;

    printf("[addies] level built: %d draw items, %d colliders, %d lights, %d hooks, renderer=%dx%d\n",
           (int)items_.size(), (int)colliders_.size(), (int)lights_.size(), (int)hooks_.size(), renderer.Width(),
           renderer.Height());
}

void Level::Update(float time) {
    for (const Hook& h : hooks_) {
        float ax = std::sin(time * 1.05f + h.phase * 1.7f) * 0.036f * h.swayScale + std::sin(time * 0.37f + h.phase) * 0.018f;
        float az = std::sin(time * 0.83f + h.phase) * 0.044f * h.swayScale;
        Mat4 sway = Mat4::RotationZ(az) * Mat4::RotationX(ax);
        Mat4 base = Mat4::Translation(h.pivot) * sway;
        for (size_t i = h.itemBegin; i < h.itemEnd && i < items_.size(); ++i) {
            items_[i].model = base * hookLocal_[i];
        }
    }
}

} // namespace addies
