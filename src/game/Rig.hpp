#pragma once
#include "hummingbird.hpp"
#include <string>

namespace addies {

enum CharId {
    CHAR_ADDIE = 0,
    CHAR_BARNABY,
    CHAR_SAM,
    CHAR_MAYA,
    CHAR_DIEGO,
    CHAR_ROSA,
    CHAR_ELI,
    CHAR_JUNE,
    CHAR_OTIS,
    CHAR_PHONEKID,
    CHAR_COUNT
};

// personality: 0 curious, 1 scared, 2 clown, 3 oblivious
struct CharacterDef {
    int id;
    const char* model;
    const char* name;
    float scale;
    int personality;
};

const CharacterDef& CharDef(int charId);

// Pose values are relative to the rest pose. Positive "Forward" swings a limb toward +Z,
// positive "Out" lifts an arm away from the body, positive "knee" bends the shin back.
struct Pose {
    float torsoDown = 0.0f, torsoYaw = 0.0f, torsoRoll = 0.0f;
    float headDown = 0.0f, headYaw = 0.0f, headRoll = 0.0f;
    float armLForward = 0.0f, armLOut = 0.06f, armLYaw = 0.0f, foreLForward = 0.10f;
    float armRForward = 0.0f, armROut = 0.06f, armRYaw = 0.0f, foreRForward = 0.10f;
    float legLForward = 0.0f, legLOut = 0.02f, kneeL = 0.0f;
    float legRForward = 0.0f, legROut = 0.02f, kneeR = 0.0f;
    float hipY = -1.0f; // local hip height, < 0 keeps the rest height
};

Pose LerpPose(const Pose& a, const Pose& b, float t);
void ApplyPose(hb::Model& model, const Pose& pose);

Pose PoseStand(float t, float seed);
Pose PoseSit(float hipY, float armForward = 0.28f, float foreForward = 0.62f);
Pose PoseDesk(float hipY, float t, float seed);
Pose PosePhone(float hipY, float t);
Pose PoseWalk(float phase, float amount);
Pose PoseYank(float t);
Pose PoseDangle(float t);
Pose PoseFlail(float t);

} // namespace addies
