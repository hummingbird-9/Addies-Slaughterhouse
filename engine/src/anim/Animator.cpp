#include "Animator.hpp"
#include <algorithm>
#include <cmath>

namespace hb {

int Animator::FindClip(const char* name) const {
    if (!model_) return -1;
    for (size_t i = 0; i < model_->clips.size(); ++i)
        if (model_->clips[i].name == name) return (int)i;
    return -1;
}

void Animator::Play(int clip, bool loop, float speed, float startTime) {
    if (!model_ || clip < 0 || clip >= (int)model_->clips.size()) {
        clip_ = -1;
        return;
    }
    clip_ = clip;
    loop_ = loop;
    speed_ = speed;
    time_ = startTime;
    ApplyPose();
}

void Animator::Update(float dt) {
    if (!model_ || clip_ < 0) return;
    const AnimClip& clip = model_->clips[(size_t)clip_];
    time_ += dt * speed_;
    if (clip.duration <= 0.0f) return;
    if (time_ >= clip.duration) {
        if (loop_) {
            time_ = std::fmod(time_, clip.duration);
        } else {
            time_ = clip.duration;
            clip_ = -1;
        }
    }
    ApplyPose();
}

void Animator::ApplyPose() {
    if (!model_ || clip_ < 0 || clip_ >= (int)model_->clips.size()) return;
    const AnimClip& clip = model_->clips[(size_t)clip_];
    for (const AnimTrack& track : clip.tracks) {
        if (track.node < 0 || track.node >= (int)model_->nodes.size()) continue;
        ModelNode& node = model_->nodes[(size_t)track.node];
        size_t keys = track.times.size();
        if (keys == 0) continue;
        int width = track.path == 1 ? 4 : 3;
        if (track.values.size() < keys * (size_t)width) continue;
        size_t k1 = 0;
        while (k1 < keys && track.times[k1] < time_) ++k1;
        if (k1 == 0) k1 = 0;
        size_t k0 = k1 > 0 ? k1 - 1 : 0;
        if (k1 >= keys) {
            k1 = keys - 1;
            k0 = k1;
        }
        float t = 1.0f;
        if (k1 != k0 && track.times[k1] > track.times[k0]) {
            t = (time_ - track.times[k0]) / (track.times[k1] - track.times[k0]);
            t = Clampf(t, 0.0f, 1.0f);
        }
        if (track.interpolation == 1) t = 0.0f;
        const float* v0 = &track.values[k0 * (size_t)width];
        const float* v1 = &track.values[k1 * (size_t)width];
        if (track.path == 1) {
            Quat a(v0[0], v0[1], v0[2], v0[3]);
            Quat b(v1[0], v1[1], v1[2], v1[3]);
            node.rotation = QuatSlerp(a, b, t);
        } else if (track.path == 0) {
            node.translation = Lerp(Vec3(v0[0], v0[1], v0[2]), Vec3(v1[0], v1[1], v1[2]), t);
        } else {
            node.scale = Lerp(Vec3(v0[0], v0[1], v0[2]), Vec3(v1[0], v1[1], v1[2]), t);
        }
    }
    model_->UpdateWorld();
}

} // namespace hb
