// HummingbirdSRC - 2D sprite to 3D extruded voxel mesh builder
#pragma once
#include "../renderer/MeshBuilder.hpp"
#include "../renderer/Types.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace hb {

class WebGL3DRenderer;

struct SpriteMeshOptions {
    float height = 1.72f;        // world height of the extruded character in metres
    float depth = 0.20f;         // flat slab thickness, centred on z = 0
    float bulge = 0.16f;         // extra sculpted relief depth on the front (+Z) face
    int alphaThreshold = 128;    // pixels with alpha above this become solid voxels
    float edgeFalloffPx = 8.0f;  // pixels over which the relief rises to full bulge
};

struct SpriteMeshStats {
    int width = 0;
    int height = 0;
    int opaquePixels = 0;
    int vertices = 0;
    int triangles = 0;
    float worldWidth = 0.0f;
    float worldHeight = 0.0f;
};

// A sprite converted into a real 3D mesh plus its pixel-art PBR material.
struct SpriteMesh {
    Mesh mesh;
    Material material;
    std::vector<uint8_t> rgba;
    int width = 0;
    int height = 0;
    SpriteMeshStats stats;
};

// Reads a 2D sprite, scans every pixel (alpha > threshold) and extrudes a
// watertight voxel-relief BufferGeometry from it: front/back faces carry the
// sprite UVs, silhouette and relief-step walls close the volume. Normals are
// computed per face, and the result is uploaded as an indexed VAO mesh with a
// PBR material (albedo = sprite texture, vertex colours darken the sides).
class SpriteTo3DMesh {
public:
    static bool Load(WebGL3DRenderer& renderer, const char* path, const SpriteMeshOptions& options,
                     SpriteMesh& out, std::string* error = nullptr);
    static bool BuildFromRGBA(WebGL3DRenderer& renderer, const uint8_t* rgba, int width, int height,
                              const SpriteMeshOptions& options, SpriteMesh& out, std::string* error = nullptr);
    static bool BuildGeometry(const uint8_t* rgba, int width, int height, const SpriteMeshOptions& options,
                              MeshBuilder& builder, SpriteMeshStats& stats, std::string* error = nullptr);
};

} // namespace hb
