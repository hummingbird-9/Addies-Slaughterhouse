// HummingbirdSRC - CPU-side procedural mesh builder
#pragma once
#include "Types.hpp"
#include <cstdint>
#include <vector>

namespace hb {

// Accumulates triangles, then uploads them to a GPU Mesh. All primitives are
// generated locally and transformed with a Mat4 so they can be merged into
// one large static mesh per material (few draw calls).
class MeshBuilder {
public:
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void AddTriangle(const Vec3& a, const Vec3& b, const Vec3& c,
                     const Vec2& ua, const Vec2& ub, const Vec2& uc,
                     const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    void AddTriangleN(const Vec3& a, const Vec3& b, const Vec3& c,
                      const Vec3& na, const Vec3& nb, const Vec3& nc,
                      const Vec2& ua, const Vec2& ub, const Vec2& uc,
                      const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    // Quad corners a,b,c,d counter-clockwise seen from the front.
    void AddQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                 const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec2& ud,
                 const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    void AddQuadN(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                  const Vec3& normal,
                  const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec2& ud,
                  const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    void AddQuadEx(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                   const Vec3& na, const Vec3& nb, const Vec3& nc, const Vec3& nd,
                   const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec2& ud,
                   const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));

    // Append another builder's geometry transformed by `transform`.
    void Append(const MeshBuilder& other, const Mat4& transform = Mat4::Identity());

    // Box centred on the local origin, then transformed. UVs are in metres * uvPerMeter.
    void AddBox(const Mat4& transform, const Vec3& size, float uvPerMeter = 1.0f,
                const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    void AddBoxAt(const Vec3& center, const Vec3& size, float uvPerMeter = 1.0f,
                  const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    // Horizontal plane in the local XZ plane (normal +Y), centred on the local origin.
    void AddPlane(const Mat4& transform, float sizeX, float sizeZ, float uvPerMeter = 1.0f,
                  const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    // Single UV-mapped quad in the XY plane facing +Z (signs, decals, windows).
    void AddQuadUV(const Mat4& transform, float width, float height,
                   const Vec2& uv0, const Vec2& uv1,
                   const Vec3& color = Vec3(1.0f, 1.0f, 1.0f), bool doubleSided = false);
    // Cylinder/cone along +Y with its base at local y = 0.
    void AddCylinder(const Mat4& transform, float radiusTop, float radiusBottom, float height,
                     int segments = 16, float uvPerMeter = 1.0f, bool caps = true,
                     const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    // Torus around the local Y axis; `arcRadians` < 2*PI makes an open ring (hooks).
    void AddTorus(const Mat4& transform, float majorRadius, float minorRadius, float arcRadians,
                  int majorSegments, int minorSegments, float uvPerMeter = 1.0f,
                  const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));
    void AddSphere(const Mat4& transform, float radius, int segments, int rings,
                   float uvPerMeter = 1.0f, const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));

    // Area-weighted vertex normals, grouped per unique (position, uv) vertex.
    void ComputeVertexNormals();

    void Clear();
    bool Empty() const { return indices.empty(); }
    void UploadTo(Mesh& mesh) const;
};

} // namespace hb
