#pragma once
#include "../core/Math.hpp"
#include "../renderer/Types.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace hb {

class WebGL3DRenderer;

// A GLB model: a node hierarchy with rigid meshes. Nodes can be re-posed at runtime
// (see Animator and the game's rig helpers) because every node keeps its rest TRS.
struct ModelPrimitive {
    Mesh mesh;
    Material material;
};

struct ModelNode {
    std::string name;
    int parent = -1;
    Vec3 translation{0.0f, 0.0f, 0.0f};
    Quat rotation;
    Vec3 scale{1.0f, 1.0f, 1.0f};
    Vec3 restTranslation{0.0f, 0.0f, 0.0f};
    Quat restRotation;
    Vec3 restScale{1.0f, 1.0f, 1.0f};
    Mat4 local = Mat4::Identity();
    Mat4 world = Mat4::Identity();
    std::vector<int> primitives;
    bool visible = true;
};

struct AnimTrack {
    int node = -1;
    int path = 0;          // 0 translation, 1 rotation, 2 scale
    int interpolation = 0; // 0 linear, 1 step
    std::vector<float> times;
    std::vector<float> values; // 3 floats per key (4 for rotation)
};

struct AnimClip {
    std::string name;
    float duration = 0.0f;
    std::vector<AnimTrack> tracks;
};

struct Model {
    std::vector<ModelNode> nodes;
    std::vector<ModelPrimitive> primitives;
    std::vector<AnimClip> clips;

    int FindNode(const char* name) const;
    ModelNode* Node(const char* name);
    const ModelNode* Node(const char* name) const;
    void UpdateWorld();
    void ResetToRest();
};

Quat QuatFromEuler(float x, float y, float z);
Quat QuatMul(const Quat& a, const Quat& b);
Vec3 QuatRotate(const Quat& q, const Vec3& v);
Quat QuatNormalize(const Quat& q);
Quat QuatSlerp(const Quat& a, const Quat& b, float t);
Mat4 ComposeTRS(const Vec3& t, const Quat& q, const Vec3& s);

class GlbLoader {
public:
    static bool LoadFile(WebGL3DRenderer& renderer, const char* path, Model& out, std::string* error = nullptr);
    static bool LoadMemory(WebGL3DRenderer& renderer, const uint8_t* data, size_t size, Model& out, std::string* error = nullptr);
};

// Draws every visible node of `model` placed at `root`.
void SubmitModel(WebGL3DRenderer& renderer, const Model& model, const Mat4& root, bool castShadow = true,
                 bool receiveShadow = true);

} // namespace hb
