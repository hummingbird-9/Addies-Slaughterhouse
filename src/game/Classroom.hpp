#pragma once
#include "hummingbird.hpp"
#include "Rig.hpp"
#include <memory>
#include <vector>

namespace addies {

class Game;

// Homeroom before the trip: eight seated classmates, Mr. Barnaby at the
// blackboard, Jerbadyuh glued to his phone. The door on the left wall leads to the bus.
class ClassroomScene {
public:
    void Build(Game& g);
    void Enter(Game& g);
    void Update(Game& g, float dt);
    void Render(Game& g);

private:
    struct Student {
        int charId = 0;
        float x = 0.0f;
        float deskZ = 0.0f;
        float seed = 0.0f;
    };

    std::vector<std::unique_ptr<hb::Mesh>> meshes_;
    std::vector<hb::DrawItem> items_;
    std::vector<hb::AABB> colliders_;
    std::vector<hb::Light> lights_;
    hb::RenderSettings settings_;
    hb::Model* deskModel_ = nullptr;
    hb::Model* barnaby_ = nullptr;
    std::vector<hb::Model*> studentModels_;
    std::vector<Student> students_;
    hb::Vec3 teacherPos_{-0.65f, 0.0f, -3.55f};
    float teacherYaw_ = 0.15f;
    float teacherPointT_ = 0.0f;
    hb::Vec3 phonePos_{0.0f, 0.8f, 0.0f};
    float time_ = 0.0f;
    bool talkedSam_ = false;
    bool ann_[4] = {false, false, false, false};
    float nextChirp_ = 5.0f;
};

} // namespace addies
