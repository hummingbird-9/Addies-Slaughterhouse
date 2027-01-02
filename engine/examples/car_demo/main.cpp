// HummingbirdSRC example: a drivable arcade car showing how a non-horror game
// plugs into the engine (renderer + VehicleBody + InputManager + chase camera).
#include "hummingbird.hpp"
#include <cmath>
#include <cstdio>
#include <memory>

using namespace hb;

namespace {

HummingbirdEngine g_engine;
Mesh g_ground, g_roadPaint, g_props, g_carBody, g_carGlass, g_wheel;
Material g_mGround, g_mPaint, g_mProps, g_mCar, g_mGlass, g_mWheel;
std::vector<Light> g_lights;
RenderSettings g_settings;
VehicleBody g_car;
float g_time = 0.0f;

void Upload(Mesh& mesh, MeshBuilder& b) { b.UploadTo(mesh); }

void BuildScene() {
    MeshBuilder b;
    b.AddPlane(Mat4::Translation(0.0f, 0.0f, 0.0f), 400.0f, 400.0f, 0.25f, Vec3(0.17f, 0.17f, 0.18f));
    Upload(g_ground, b);

    b.Clear();
    for (float z = -96.0f; z <= 96.0f; z += 9.0f) {
        b.AddBoxAt(Vec3(0.0f, 0.012f, z), Vec3(0.16f, 0.02f, 2.8f), 1.0f, Vec3(0.78f, 0.68f, 0.30f));
    }
    for (float x : {-4.8f, 4.8f}) {
        for (float z = -96.0f; z <= 96.0f; z += 9.0f) {
            b.AddBoxAt(Vec3(x, 0.012f, z + 4.5f), Vec3(0.10f, 0.02f, 1.6f), 1.0f, Vec3(0.72f, 0.72f, 0.70f));
        }
    }
    Upload(g_roadPaint, b);

    b.Clear();
    for (float side : {-8.5f, 8.5f}) {
        for (float z = -90.0f; z <= 90.0f; z += 15.0f) {
            b.AddCylinder(Mat4::Translation(side, 0.0f, z), 0.05f, 0.24f, 0.75f, 10, 1.0f, true, Vec3(0.85f, 0.32f, 0.08f));
            b.AddCylinder(Mat4::Translation(side, 0.52f, z), 0.10f, 0.14f, 0.07f, 10, 1.0f, true, Vec3(0.86f, 0.86f, 0.82f));
        }
    }
    Upload(g_props, b);

    b.Clear();
    b.AddBoxAt(Vec3(0.0f, 0.72f, 0.0f), Vec3(1.82f, 0.52f, 4.30f), 1.0f, Vec3(0.62f, 0.10f, 0.08f));
    b.AddBoxAt(Vec3(0.0f, 0.44f, 0.0f), Vec3(1.86f, 0.16f, 4.34f), 1.0f, Vec3(0.12f, 0.12f, 0.13f));
    b.AddBoxAt(Vec3(0.0f, 0.78f, 2.18f), Vec3(1.70f, 0.16f, 0.10f), 1.0f, Vec3(0.14f, 0.14f, 0.15f));
    Upload(g_carBody, b);

    b.Clear();
    b.AddBoxAt(Vec3(0.0f, 1.24f, -0.30f), Vec3(1.60f, 0.50f, 2.05f), 1.0f, Vec3(0.07f, 0.10f, 0.12f));
    Upload(g_carGlass, b);

    // Wheel centred on the origin with its axle along X so one mesh fits every corner.
    b.Clear();
    b.AddCylinder(Mat4::Translation(0.0f, 0.0f, 0.0f) * Mat4::RotationZ(PI * 0.5f) * Mat4::Translation(0.0f, -0.12f, 0.0f),
                  0.34f, 0.34f, 0.24f, 18, 1.0f, true, Vec3(0.06f, 0.06f, 0.07f));
    b.AddBoxAt(Vec3(0.0f, 0.0f, 0.0f), Vec3(0.26f, 0.11f, 0.62f), 1.0f, Vec3(0.62f, 0.62f, 0.58f));
    Upload(g_wheel, b);

    g_mGround.roughness = 0.95f;
    g_mPaint.roughness = 0.9f;
    g_mProps.roughness = 0.8f;
    g_mCar.baseColor = Vec3(0.80f, 0.12f, 0.09f);
    g_mCar.roughness = 0.38f;
    g_mCar.metallic = 0.25f;
    g_mCar.useVertexColors = false;
    g_mGlass.roughness = 0.12f;
    g_mGlass.metallic = 0.55f;
    g_mWheel.roughness = 0.85f;

    Light sun;
    sun.type = LightType::Directional;
    sun.color = Vec3(1.0f, 0.94f, 0.84f);
    sun.intensity = 2.5f;
    sun.position = Vec3(-12.0f, 24.0f, 10.0f);
    sun.direction = Vec3(0.35f, -1.0f, -0.45f).Normalized();
    sun.castShadow = true;
    g_lights = {sun};

    g_settings.fogEnabled = true;
    g_settings.fogDensity = 0.012f;
    g_settings.fogColor = Vec3(0.46f, 0.48f, 0.52f);
    g_settings.fogLightColor = Vec3(0.30f, 0.26f, 0.20f);
    g_settings.ambientSky = Vec3(0.48f, 0.52f, 0.58f);
    g_settings.ambientGround = Vec3(0.22f, 0.20f, 0.18f);
    g_settings.ambientIntensity = 0.85f;
    g_settings.fogSteps = 16;

    VehicleConfig cfg;
    cfg.wheelBase = 2.7f;
    cfg.maxSpeed = 34.0f;
    cfg.accel = 13.0f;
    g_car.Configure(cfg);
    g_car.Reset(Vec3(0.0f, 0.0f, -12.0f), 0.0f);
}

void Update(float dt) {
    g_time += dt;
    InputManager& in = g_engine.Input();
    Vec2 axis = in.MoveAxis();
    float handbrake = in.IsKeyDown(" ") ? 1.0f : 0.0f;
    // Positive steer turns left, which matches +heading on VehicleBody.
    g_car.Update(dt, axis.y, -axis.x, handbrake);
    if (in.WasKeyPressed("r")) g_car.Reset(Vec3(0.0f, 0.0f, -12.0f), 0.0f);
}

void Render() {
    WebGL3DRenderer& r = g_engine.Renderer();
    Vec3 fwd = g_car.Forward();
    Camera cam;
    cam.position = g_car.position - fwd * 8.5f + Vec3(0.0f, 3.4f, 0.0f);
    Vec3 toCar = (g_car.position + Vec3(0.0f, 1.1f, 0.0f)) - cam.position;
    float len = std::sqrt(toCar.x * toCar.x + toCar.y * toCar.y + toCar.z * toCar.z);
    Vec3 dir = toCar / (len > 0.001f ? len : 1.0f);
    cam.pitch = std::asin(Clampf(dir.y, -1.0f, 1.0f));
    cam.yaw = std::atan2(-dir.x, -dir.z);
    cam.fovDeg = 62.0f;
    cam.farZ = 260.0f;

    r.Begin(cam, g_settings);
    r.Submit(g_ground, g_mGround, Mat4::Identity(), false, true);
    r.Submit(g_roadPaint, g_mPaint, Mat4::Identity(), false, true);
    r.Submit(g_props, g_mProps, Mat4::Identity(), true, true);
    Mat4 body = g_car.BodyMatrix();
    r.Submit(g_carBody, g_mCar, body, true, true);
    r.Submit(g_carGlass, g_mGlass, body, true, true);

    const float wx[4] = {-0.94f, 0.94f, -0.94f, 0.94f};
    const float wz[4] = {1.45f, 1.45f, -1.45f, -1.45f};
    for (int i = 0; i < 4; ++i) {
        float spin = (i < 2 ? -1.0f : 1.0f) * g_car.wheelSpin; // cylinder axle points along +/-X per side
        Mat4 m = body * Mat4::Translation(wx[i], 0.34f, wz[i]) * Mat4::RotationX(spin);
        r.Submit(g_wheel, g_mWheel, m, true, true);
    }
    r.SetLights(g_lights);
    r.RenderFrame();
}

} // namespace

int main() {
    EngineConfig cfg;
    cfg.canvasSelector = "#canvas";
    cfg.enableAudio = false;
    if (!g_engine.Init(cfg)) {
        printf("[car_demo] engine init failed\n");
        return 1;
    }
    BuildScene();
    g_engine.Run(Update, Render);
    return 0;
}
