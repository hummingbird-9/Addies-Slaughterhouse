#pragma once
#include "hummingbird.hpp"
#include "Rig.hpp"
#include <memory>
#include <vector>

namespace addies {

class Game;

// The ride to Addie's on Bus 14: sit in any seat (F), pull classmates out of
// theirs, and watch Mr. Barnaby deal with Jerbadyuh and his phone.
class BusScene {
public:
    void Build(Game& g);
    void Enter(Game& g);
    void Update(Game& g, float dt);
    void Render(Game& g);

private:
    struct Actor {
        int charId = -1;
        bool active = false;
        bool seated = false;
        int row = -1;
        int sideIdx = 0; // 0 = left (+x), 1 = right (-x)
        int mode = 0;    // 0 seated, 1 yanked, 2 walking to a new seat, 3 sitting down, 4 held, 5 flying, 6 gone
        float t = 0.0f;
        hb::Vec3 pos{0.0f, 0.0f, 0.0f};
        hb::Vec3 from{0.0f, 0.0f, 0.0f};
        hb::Vec3 to{0.0f, 0.0f, 0.0f};
        float yaw = 0.0f;
        float tilt = 0.0f;
        float roll = 0.0f;
        float walkPhase = 0.0f;
        int targetRow = -1;
        int targetSide = 0;
        std::vector<hb::Vec3> path;
        size_t pathIdx = 0;
        bool yellDone = false;
        Pose pose;
        float seed = 0.0f;
    };

    struct Shard {
        hb::Vec3 pos;
        hb::Vec3 vel;
        hb::Vec3 rot;
        hb::Vec3 spin;
        float life = 1.0f;
        float scale = 1.0f;
    };

    struct TreeDef {
        bool dead = false;
        float x = 0.0f;
        float z = 0.0f;
        float scale = 1.0f;
        float yaw = 0.0f;
    };

    void ResetActors(Game& g);
    void SitPlayer(Game& g, int row, int sideIdx);
    void StandPlayer(Game& g);
    void StartPull(Game& g, Actor& actor);
    void StartIncident(Game& g);
    void UpdateIncident(Game& g, float dt);
    void SpawnShards(Game& g);
    void BreakGlass(Game& g);
    std::vector<hb::AABB> BuildColliders() const;
    hb::Mat4 BusMatrix() const;
    static hb::Vec3 SeatFeet(int row, int sideIdx);

    std::vector<std::unique_ptr<hb::Mesh>> meshes_;
    std::vector<hb::DrawItem> staticWorld_; // ground and road
    std::vector<hb::DrawItem> loopItems_;   // one 32 m period of roadside scenery
    std::vector<hb::Light> lights_;
    std::vector<hb::AABB> colliders_;
    hb::RenderSettings settings_;
    hb::Model* busModel_ = nullptr;
    hb::Model* pine_ = nullptr;
    hb::Model* dead_ = nullptr;
    hb::Model* charModels_[CHAR_COUNT] = {};
    std::vector<TreeDef> trees_;
    hb::Mesh* shardMesh_ = nullptr;
    const hb::Material* shardMat_ = nullptr;

    int occ_[6][2]; // [row][left/right] -> charId, -1 empty, -2 player
    Actor actors_[CHAR_COUNT];
    int sitRow_ = 0;
    int sitSide_ = 0;
    bool hasSat_ = false;
    float sitLerp_ = 1.0f;

    // Mr. Barnaby (driver) is scripted separately from the seat grid.
    hb::Vec3 barnabyPos_{0.78f, 0.55f, 3.52f};
    float barnabyYaw_ = 0.0f;
    Pose barnabyPose_;
    std::vector<hb::Vec3> barnabyPath_;
    size_t barnabyPathIdx_ = 0;
    float barnabyWalkPhase_ = 0.0f;
    float barnabyYawStart_ = 0.0f;

    // ride
    float time_ = 0.0f;
    float rideT_ = 0.0f;
    float rideDist_ = 0.0f;
    float speed_ = 0.0f;
    bool arrived_ = false;
    bool arrLine1_ = false;
    bool arrLine2_ = false;
    bool arrLine3_ = false;
    size_t chatterIdx_ = 0;

    // incident
    int stage_ = 0;
    float stageT_ = 0.0f;
    hb::Vec3 standPos_{-0.28f, 0.55f, 0.60f};
    hb::Vec3 grabPos_{-0.36f, 0.55f, 0.80f};
    hb::Vec3 heldPos_{-0.30f, 1.62f, 1.02f};
    hb::Vec3 kidStart_{-0.80f, 0.55f, 1.05f};
    bool glassBroken_ = false;
    bool liftShout_ = false;
    float kidFlightT_ = -1.0f;
    bool kidFlying_ = false;
    hb::Vec3 kidFlyPos_;
    hb::Vec3 kidFlyVel_;
    float kidTilt_ = 0.0f;
    float kidRoll_ = 0.0f;
    float kidYaw_ = 0.0f;
    std::vector<Shard> shards_;
    uint32_t rng_ = 0xC0FFEE11u;

    // feedback
    float shakeT_ = 0.0f;
    float shakeDur_ = 0.5f;
    float shakeAmp_ = 0.0f;
    float stompT_ = 0.0f;
    bool camAssist_ = false;
    float assistTime_ = 0.0f;
    float lastYaw_ = 0.0f;
    int lastDebugStage_ = -1;
};

} // namespace addies
