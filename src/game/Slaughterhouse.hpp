#pragma once
#include "hummingbird.hpp"
#include "Level.hpp"
#include "Rig.hpp"
#include <memory>
#include <vector>

namespace addies {

class Game;

// The slaughterhouse floor: the original demo level plus Addie, Mr. Barnaby
// and Sam as rigged GLB characters, and the dialogue that ends the trip.
class SlaughterhouseScene {
public:
    void Build(Game& g);
    void Enter(Game& g);
    void Exit(Game& g);
    void Update(Game& g, float dt);
    void Render(Game& g);
    void EnterCinematic(Game& g);
    void UpdateCinematic(Game& g, float dt);
    void RenderCinematic(Game& g);

private:
    struct Npc {
        int charId = 0;
        hb::Model* model = nullptr;
        hb::Vec3 pos;
        float yaw = 0.0f;
        float seed = 0.0f;
    };
    void PoseActors(float t);

    Level level_;
    hb::Model* addie_ = nullptr;
    std::vector<Npc> npcs_;
    std::vector<hb::AABB> colliders_;
    float time_ = 0.0f;
    float addieYaw_ = 0.0f;
    float addieBob_ = 0.0f;
    bool metAddie_ = false;
    bool loopStarted_ = false;
    int humHandle_ = 0;
    int roomHandle_ = 0;
    double creakTimer_ = 2.5;
    float cineTime_ = 0.0f;
    bool cineAddieYawSet_ = false;
};

} // namespace addies
