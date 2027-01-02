// HummingbirdSRC - renderer data types
#pragma once
#include "../core/Math.hpp"
#include <GLES3/gl3.h>
#include <cstdint>
#include <string>
#include <vector>

namespace hb {

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 uv;
    Vec3 color{1.0f, 1.0f, 1.0f};
};

struct Texture {
    GLuint id = 0;
    int width = 0;
    int height = 0;
    bool srgb = false;
};

// Physically based material. All texture pointers are optional; the renderer
// substitutes neutral 1x1 textures when a map is null.
struct Material {
    Vec3 baseColor{1.0f, 1.0f, 1.0f};
    const Texture* albedo = nullptr;
    const Texture* normalMap = nullptr;
    const Texture* roughnessMap = nullptr;
    const Texture* emissiveMap = nullptr;
    float roughness = 0.75f;
    float metallic = 0.0f;
    Vec3 emissiveColor{0.0f, 0.0f, 0.0f};
    float emissiveStrength = 1.0f;
    Vec2 uvScale{1.0f, 1.0f};
    float alpha = 1.0f;
    bool doubleSided = false;
    bool useVertexColors = true;
    bool transparent = false;
};

// GPU mesh (VAO + interleaved VBO + index buffer).
class Mesh {
public:
    Mesh() = default;
    ~Mesh();
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    void Upload(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices);
    void Draw() const;
    void Release();

    bool Valid() const { return vao_ != 0; }
    int IndexCount() const { return indexCount_; }
    int VertexCount() const { return vertexCount_; }

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
    int indexCount_ = 0;
    int vertexCount_ = 0;
};

struct DrawItem {
    const Mesh* mesh = nullptr;
    const Material* material = nullptr;
    Mat4 model = Mat4::Identity();
    bool castShadow = true;
    bool receiveShadow = true;
};

enum class LightType : int {
    Directional = 0,
    Point = 1,
    Spot = 2
};

struct Light {
    LightType type = LightType::Point;
    Vec3 color{1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;
    Vec3 position{0.0f, 3.0f, 0.0f};
    float range = 10.0f;
    Vec3 direction{0.0f, -1.0f, 0.0f}; // direction the light points
    float innerConeDeg = 24.0f;
    float outerConeDeg = 38.0f;
    bool castShadow = false;
    float shadowBias = 0.0012f;
    // Dynamic light flicker (0 = steady).
    float flickerAmount = 0.0f;
    float flickerSpeed = 1.0f;
    float flickerPhase = 0.0f;
};

struct RenderSettings {
    float exposure = 1.05f;
    float bloomThreshold = 0.9f;
    float bloomStrength = 0.32f;
    float vignette = 0.42f;

    bool ssaoEnabled = true;
    float aoRadius = 0.55f;
    float aoBias = 0.018f;
    float aoIntensity = 1.35f;
    float aoStrength = 0.85f;

    bool fogEnabled = true;
    int fogSteps = 16;
    float fogDensity = 0.035f;
    float fogHeightFalloff = 0.16f;
    float fogGroundY = 0.0f;
    float fogScatterPower = 7.0f;
    Vec3 fogColor{0.11f, 0.085f, 0.06f};
    Vec3 fogLightColor{0.55f, 0.38f, 0.22f};
    Vec3 fogLightDir{0.2f, 0.9f, 0.35f}; // direction toward the key light

    Vec3 ambientSky{0.34f, 0.38f, 0.46f};
    Vec3 ambientGround{0.20f, 0.155f, 0.115f};
    float ambientIntensity = 0.62f;

    bool bloomEnabled = true;
    bool vignetteEnabled = true;
};

struct RenderStats {
    int drawCalls = 0;
    int triangles = 0;
};

} // namespace hb
