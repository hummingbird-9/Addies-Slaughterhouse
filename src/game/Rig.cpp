#include "Rig.hpp"
#include <cmath>

namespace addies {

using namespace hb;

namespace {
const CharacterDef kDefs[CHAR_COUNT] = {
    {CHAR_ADDIE, "addie", "ADDIE", 0.93f, 3},
    {CHAR_BARNABY, "barnaby", "MR. BARNABY", 1.0f, 0},
    {CHAR_SAM, "sam", "SAM", 0.92f, 2},
    {CHAR_MAYA, "maya", "MAYA", 0.90f, 1},
    {CHAR_DIEGO, "diego", "DIEGO", 0.92f, 0},
    {CHAR_ROSA, "rosa", "ROSA", 0.90f, 3},
    {CHAR_ELI, "eli", "ELI", 0.93f, 1},
    {CHAR_JUNE, "june", "JUNE", 0.91f, 0},
    {CHAR_OTIS, "otis", "OTIS", 0.94f, 2},
    {CHAR_PHONEKID, "jerbadyuh", "JERBADYUH", 0.91f, 3},
};

void SetRot(Model& m, const char* name, float x, float y, float z) {
    ModelNode* n = m.Node(name);
    if (n) n->rotation = QuatFromEuler(x, y, z);
}

Pose P() { return Pose(); }
} // namespace

const CharacterDef& CharDef(int charId) {
    if (charId < 0 || charId >= CHAR_COUNT) return kDefs[0];
    return kDefs[charId];
}

Pose LerpPose(const Pose& a, const Pose& b, float t) {
    Pose r;
    r.torsoDown = Lerp(a.torsoDown, b.torsoDown, t);
    r.torsoYaw = Lerp(a.torsoYaw, b.torsoYaw, t);
    r.torsoRoll = Lerp(a.torsoRoll, b.torsoRoll, t);
    r.headDown = Lerp(a.headDown, b.headDown, t);
    r.headYaw = Lerp(a.headYaw, b.headYaw, t);
    r.headRoll = Lerp(a.headRoll, b.headRoll, t);
    r.armLForward = Lerp(a.armLForward, b.armLForward, t);
    r.armLOut = Lerp(a.armLOut, b.armLOut, t);
    r.armLYaw = Lerp(a.armLYaw, b.armLYaw, t);
    r.foreLForward = Lerp(a.foreLForward, b.foreLForward, t);
    r.armRForward = Lerp(a.armRForward, b.armRForward, t);
    r.armROut = Lerp(a.armROut, b.armROut, t);
    r.armRYaw = Lerp(a.armRYaw, b.armRYaw, t);
    r.foreRForward = Lerp(a.foreRForward, b.foreRForward, t);
    r.legLForward = Lerp(a.legLForward, b.legLForward, t);
    r.legLOut = Lerp(a.legLOut, b.legLOut, t);
    r.kneeL = Lerp(a.kneeL, b.kneeL, t);
    r.legRForward = Lerp(a.legRForward, b.legRForward, t);
    r.legROut = Lerp(a.legROut, b.legROut, t);
    r.kneeR = Lerp(a.kneeR, b.kneeR, t);
    if (a.hipY < 0.0f && b.hipY < 0.0f) r.hipY = -1.0f;
    else {
        float ha = a.hipY < 0.0f ? 0.90f : a.hipY;
        float hb = b.hipY < 0.0f ? 0.90f : b.hipY;
        r.hipY = Lerp(ha, hb, t);
    }
    return r;
}

void ApplyPose(Model& model, const Pose& p) {
    if (p.hipY >= 0.0f) {
        ModelNode* hips = model.Node("Hips");
        if (hips) hips->translation = Vec3(hips->restTranslation.x, p.hipY, hips->restTranslation.z);
    }
    SetRot(model, "Torso", p.torsoDown, p.torsoYaw, p.torsoRoll);
    SetRot(model, "Head", p.headDown, p.headYaw, p.headRoll);
    SetRot(model, "ArmL", -p.armLForward, p.armLYaw, p.armLOut);
    SetRot(model, "ForeL", -p.foreLForward, 0.0f, 0.0f);
    SetRot(model, "ArmR", -p.armRForward, p.armRYaw, -p.armROut);
    SetRot(model, "ForeR", -p.foreRForward, 0.0f, 0.0f);
    SetRot(model, "LegL", -p.legLForward, 0.0f, p.legLOut);
    SetRot(model, "ShinL", p.kneeL, 0.0f, 0.0f);
    SetRot(model, "LegR", -p.legRForward, 0.0f, -p.legROut);
    SetRot(model, "ShinR", p.kneeR, 0.0f, 0.0f);
    model.UpdateWorld();
}

Pose PoseStand(float t, float seed) {
    Pose p;
    float s = std::sin(t * 1.3f + seed);
    float s2 = std::sin(t * 0.7f + seed * 2.1f);
    p.torsoDown = 0.02f + 0.012f * s;
    p.torsoRoll = 0.02f * s2;
    p.headYaw = 0.22f * std::sin(t * 0.45f + seed * 1.7f);
    p.headDown = 0.03f + 0.02f * s;
    p.armLForward = 0.06f + 0.03f * s;
    p.armRForward = 0.06f - 0.03f * s;
    p.armLOut = 0.09f;
    p.armROut = 0.09f;
    p.foreLForward = 0.18f;
    p.foreRForward = 0.18f;
    return p;
}

Pose PoseSit(float hipY, float armForward, float foreForward) {
    Pose p;
    p.hipY = hipY;
    p.legLForward = p.legRForward = 1.45f;
    p.kneeL = p.kneeR = 1.42f;
    p.legLOut = 0.06f;
    p.legROut = 0.06f;
    p.torsoDown = 0.05f;
    p.armLForward = p.armRForward = armForward;
    p.armLOut = 0.10f;
    p.armROut = 0.10f;
    p.foreLForward = p.foreRForward = foreForward;
    return p;
}

Pose PoseDesk(float hipY, float t, float seed) {
    Pose p = PoseSit(hipY, 0.42f, 1.02f);
    float s = std::sin(t * 1.1f + seed);
    float s2 = std::sin(t * 0.53f + seed * 2.3f);
    p.torsoDown = 0.14f + 0.02f * s;
    p.torsoRoll = 0.025f * s2;
    p.headDown = 0.10f + 0.035f * s;
    p.headYaw = 0.28f * std::sin(t * 0.37f + seed * 1.9f);
    p.armLOut = 0.16f + 0.02f * s;
    p.armROut = 0.16f - 0.02f * s;
    p.foreLForward = 1.05f;
    p.foreRForward = 1.05f;
    return p;
}

Pose PosePhone(float hipY, float t) {
    Pose p = PoseSit(hipY, 0.0f, 0.0f);
    float jitter = std::sin(t * 11.0f) * 0.025f;
    p.torsoDown = 0.2f;
    p.headDown = 0.42f + 0.02f * std::sin(t * 2.0f);
    p.armRForward = 1.05f;
    p.armROut = 0.22f;
    p.armRYaw = -0.25f;
    p.foreRForward = 1.35f + jitter;
    p.armLForward = 0.92f;
    p.armLOut = 0.05f;
    p.armLYaw = 0.35f;
    p.foreLForward = 1.45f - jitter;
    // the phone is parented to ForeR: pull it up in front of the face
    return p;
}

Pose PoseWalk(float phase, float amount) {
    Pose p;
    float swing = std::sin(phase) * 0.55f * amount;
    p.legLForward = swing;
    p.legRForward = -swing;
    p.kneeL = std::max(0.0f, std::sin(phase + 0.9f) * 0.7f) * amount;
    p.kneeR = std::max(0.0f, std::sin(phase + PI + 0.9f) * 0.7f) * amount;
    p.armLForward = -swing * 0.75f;
    p.armRForward = swing * 0.75f;
    p.armLOut = 0.10f;
    p.armROut = 0.10f;
    p.foreLForward = 0.3f + 0.15f * amount;
    p.foreRForward = 0.3f + 0.15f * amount;
    p.torsoDown = 0.07f * amount;
    p.torsoYaw = swing * 0.12f;
    p.headDown = 0.04f;
    return p;
}

Pose PoseYank(float t) {
    // 0..1: yanked up by the collar, limbs trailing
    Pose p = PoseSit(0.48f + 0.22f * t, 0.9f * t + 0.2f, 0.4f);
    p.legLForward = 1.45f - 0.5f * t;
    p.legRForward = 1.45f - 0.9f * t;
    p.kneeL = 1.42f - 0.5f * t;
    p.kneeR = 0.9f;
    p.armLForward = 0.2f + 1.2f * t;
    p.armRForward = 0.2f + 1.1f * t;
    p.armLOut = 0.55f * t + 0.1f;
    p.armROut = 0.5f * t + 0.1f;
    p.foreLForward = 0.5f;
    p.foreRForward = 0.6f;
    p.headDown = 0.1f;
    p.headYaw = -0.4f * t;
    p.torsoDown = -0.12f * t;
    p.torsoRoll = 0.14f * t;
    return p;
}

Pose PoseDangle(float t) {
    Pose p;
    float w = std::sin(t * 9.0f);
    p.torsoDown = 0.15f + 0.1f * std::sin(t * 6.0f);
    p.headDown = 0.25f;
    p.armLForward = 2.2f + 0.3f * w;
    p.armRForward = 2.3f - 0.3f * w;
    p.armLOut = 0.9f;
    p.armROut = 0.85f;
    p.foreLForward = 0.5f + 0.3f * w;
    p.foreRForward = 0.55f - 0.3f * w;
    p.legLForward = 0.75f + 0.35f * w;
    p.legRForward = 0.55f - 0.35f * w;
    p.kneeL = 1.25f;
    p.kneeR = 1.05f;
    p.legLOut = 0.25f;
    p.legROut = 0.25f;
    return p;
}

Pose PoseFlail(float t) {
    Pose p;
    float w = std::sin(t * 17.0f);
    float w2 = std::cos(t * 13.0f);
    p.torsoDown = 0.2f * w;
    p.torsoRoll = 0.3f * w2;
    p.headDown = -0.2f;
    p.armLForward = 1.2f + 1.2f * w;
    p.armRForward = 1.2f - 1.2f * w;
    p.armLOut = 1.3f;
    p.armROut = 1.3f;
    p.foreLForward = 0.7f + 0.4f * w2;
    p.foreRForward = 0.7f - 0.4f * w2;
    p.legLForward = 0.8f + 0.7f * w2;
    p.legRForward = 0.8f - 0.7f * w2;
    p.kneeL = 0.9f + 0.4f * w;
    p.kneeR = 0.9f - 0.4f * w;
    p.legLOut = 0.3f;
    p.legROut = 0.3f;
    return p;
}

} // namespace addies
