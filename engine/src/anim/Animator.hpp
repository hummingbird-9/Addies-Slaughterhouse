#pragma once
#include "../loaders/GlbLoader.hpp"

namespace hb {

// Plays rigid GLB animation clips (node translation / rotation / scale tracks).
class Animator {
public:
    void Bind(Model* model) { model_ = model; }
    int FindClip(const char* name) const;
    void Play(int clip, bool loop = true, float speed = 1.0f, float startTime = 0.0f);
    void Stop() { clip_ = -1; }
    bool Playing() const { return clip_ >= 0; }
    float Time() const { return time_; }
    void Update(float dt);
    void ApplyPose();

private:
    Model* model_ = nullptr;
    int clip_ = -1;
    bool loop_ = true;
    float speed_ = 1.0f;
    float time_ = 0.0f;
};

} // namespace hb
