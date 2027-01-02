// HummingbirdSRC - GPU mesh and procedural mesh builder
#include "MeshBuilder.hpp"
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>

namespace hb {

// ---------------------------------------------------------------- Mesh ----

Mesh::~Mesh() { Release(); }

Mesh::Mesh(Mesh&& other) noexcept {
    vao_ = other.vao_;
    vbo_ = other.vbo_;
    ebo_ = other.ebo_;
    indexCount_ = other.indexCount_;
    vertexCount_ = other.vertexCount_;
    other.vao_ = other.vbo_ = other.ebo_ = 0;
    other.indexCount_ = other.vertexCount_ = 0;
}

Mesh& Mesh::operator=(Mesh&& other) noexcept {
    if (this != &other) {
        Release();
        vao_ = other.vao_;
        vbo_ = other.vbo_;
        ebo_ = other.ebo_;
        indexCount_ = other.indexCount_;
        vertexCount_ = other.vertexCount_;
        other.vao_ = other.vbo_ = other.ebo_ = 0;
        other.indexCount_ = other.vertexCount_ = 0;
    }
    return *this;
}

void Mesh::Release() {
    if (ebo_) glDeleteBuffers(1, &ebo_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    vao_ = vbo_ = ebo_ = 0;
    indexCount_ = vertexCount_ = 0;
}

void Mesh::Upload(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices) {
    Release();
    if (vertices.empty() || indices.empty()) return;

    vertexCount_ = static_cast<int>(vertices.size());
    indexCount_ = static_cast<int>(indices.size());

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);
    glBindVertexArray(vao_);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = static_cast<GLsizei>(sizeof(Vertex));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, uv)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, color)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void Mesh::Draw() const {
    if (!vao_ || !indexCount_) return;
    glBindVertexArray(vao_);
    glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
}

// --------------------------------------------------------- MeshBuilder ----

void MeshBuilder::AddTriangle(const Vec3& a, const Vec3& b, const Vec3& c,
                              const Vec2& ua, const Vec2& ub, const Vec2& uc,
                              const Vec3& color) {
    Vec3 n = (b - a).Cross(c - a).Normalized();
    AddTriangleN(a, b, c, n, n, n, ua, ub, uc, color);
}

void MeshBuilder::AddTriangleN(const Vec3& a, const Vec3& b, const Vec3& c,
                               const Vec3& na, const Vec3& nb, const Vec3& nc,
                               const Vec2& ua, const Vec2& ub, const Vec2& uc,
                               const Vec3& color) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    vertices.push_back({a, na.Normalized(), ua, color});
    vertices.push_back({b, nb.Normalized(), ub, color});
    vertices.push_back({c, nc.Normalized(), uc, color});
    indices.push_back(base);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
}

void MeshBuilder::AddQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                          const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec2& ud,
                          const Vec3& color) {
    Vec3 n = (b - a).Cross(c - a).Normalized();
    AddQuadN(a, b, c, d, n, ua, ub, uc, ud, color);
}

void MeshBuilder::AddQuadN(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                           const Vec3& normal,
                           const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec2& ud,
                           const Vec3& color) {
    AddTriangleN(a, b, c, normal, normal, normal, ua, ub, uc, color);
    AddTriangleN(a, c, d, normal, normal, normal, ua, uc, ud, color);
}

void MeshBuilder::AddQuadEx(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
                            const Vec3& na, const Vec3& nb, const Vec3& nc, const Vec3& nd,
                            const Vec2& ua, const Vec2& ub, const Vec2& uc, const Vec2& ud,
                            const Vec3& color) {
    AddTriangleN(a, b, c, na, nb, nc, ua, ub, uc, color);
    AddTriangleN(a, c, d, na, nc, nd, ua, uc, ud, color);
}

void MeshBuilder::Append(const MeshBuilder& other, const Mat4& transform) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    Mat4 inv = Mat4::Inverse(transform);
    vertices.reserve(vertices.size() + other.vertices.size());
    indices.reserve(indices.size() + other.indices.size());
    for (const Vertex& v : other.vertices) {
        Vertex t;
        t.position = transform.TransformPoint(v.position);
        // Normal matrix = transpose(inverse(model)).
        Vec3 n{
            inv.m[0] * v.normal.x + inv.m[1] * v.normal.y + inv.m[2] * v.normal.z,
            inv.m[4] * v.normal.x + inv.m[5] * v.normal.y + inv.m[6] * v.normal.z,
            inv.m[8] * v.normal.x + inv.m[9] * v.normal.y + inv.m[10] * v.normal.z
        };
        t.normal = n.Normalized();
        t.uv = v.uv;
        t.color = v.color;
        vertices.push_back(t);
    }
    for (uint32_t i : other.indices) indices.push_back(base + i);
}

void MeshBuilder::AddBox(const Mat4& transform, const Vec3& size, float uvPerMeter, const Vec3& color) {
    const float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
    const float ux = size.x * uvPerMeter, uy = size.y * uvPerMeter, uz = size.z * uvPerMeter;
    MeshBuilder box;

    // +Z face
    box.AddQuad({-hx, -hy, hz}, {hx, -hy, hz}, {hx, hy, hz}, {-hx, hy, hz},
                {0, 0}, {ux, 0}, {ux, uy}, {0, uy}, color);
    // -Z face
    box.AddQuad({hx, -hy, -hz}, {-hx, -hy, -hz}, {-hx, hy, -hz}, {hx, hy, -hz},
                {0, 0}, {ux, 0}, {ux, uy}, {0, uy}, color);
    // +X face
    box.AddQuad({hx, -hy, hz}, {hx, -hy, -hz}, {hx, hy, -hz}, {hx, hy, hz},
                {0, 0}, {uz, 0}, {uz, uy}, {0, uy}, color);
    // -X face
    box.AddQuad({-hx, -hy, -hz}, {-hx, -hy, hz}, {-hx, hy, hz}, {-hx, hy, -hz},
                {0, 0}, {uz, 0}, {uz, uy}, {0, uy}, color);
    // +Y face
    box.AddQuad({-hx, hy, hz}, {hx, hy, hz}, {hx, hy, -hz}, {-hx, hy, -hz},
                {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, color);
    // -Y face
    box.AddQuad({-hx, -hy, -hz}, {hx, -hy, -hz}, {hx, -hy, hz}, {-hx, -hy, hz},
                {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, color);

    Append(box, transform);
}

void MeshBuilder::AddBoxAt(const Vec3& center, const Vec3& size, float uvPerMeter, const Vec3& color) {
    AddBox(Mat4::Translation(center), size, uvPerMeter, color);
}

void MeshBuilder::AddPlane(const Mat4& transform, float sizeX, float sizeZ, float uvPerMeter, const Vec3& color) {
    const float hx = sizeX * 0.5f, hz = sizeZ * 0.5f;
    const float ux = sizeX * uvPerMeter, uz = sizeZ * uvPerMeter;
    MeshBuilder plane;
    plane.AddQuad({-hx, 0, hz}, {hx, 0, hz}, {hx, 0, -hz}, {-hx, 0, -hz},
                  {0, 0}, {ux, 0}, {ux, uz}, {0, uz}, color);
    Append(plane, transform);
}

void MeshBuilder::AddQuadUV(const Mat4& transform, float width, float height,
                            const Vec2& uv0, const Vec2& uv1, const Vec3& color, bool doubleSided) {
    const float hw = width * 0.5f, hh = height * 0.5f;
    MeshBuilder quad;
    // XY plane facing +Z, CCW from the front.
    quad.AddQuad({-hw, -hh, 0}, {hw, -hh, 0}, {hw, hh, 0}, {-hw, hh, 0},
                 {uv0.x, uv1.y}, {uv1.x, uv1.y}, {uv1.x, uv0.y}, {uv0.x, uv0.y}, color);
    if (doubleSided) {
        quad.AddQuad({hw, -hh, 0}, {-hw, -hh, 0}, {-hw, hh, 0}, {hw, hh, 0},
                     {uv1.x, uv1.y}, {uv0.x, uv1.y}, {uv0.x, uv0.y}, {uv1.x, uv0.y}, color);
    }
    Append(quad, transform);
}

void MeshBuilder::AddCylinder(const Mat4& transform, float radiusTop, float radiusBottom, float height,
                              int segments, float uvPerMeter, bool caps, const Vec3& color) {
    if (segments < 3) segments = 3;
    MeshBuilder cyl;
    const float h = height;
    const float slope = (radiusBottom - radiusTop) / std::max(h, 1e-5f);
    for (int i = 0; i < segments; ++i) {
        float a0 = (2.0f * PI * float(i)) / float(segments);
        float a1 = (2.0f * PI * float(i + 1)) / float(segments);
        float c0 = std::cos(a0), s0 = std::sin(a0);
        float c1 = std::cos(a1), s1 = std::sin(a1);
        float am = (a0 + a1) * 0.5f;
        float nLen = std::sqrt(1.0f + slope * slope);
        Vec3 n0(c0 / nLen, slope / nLen, s0 / nLen);
        Vec3 n1(c1 / nLen, slope / nLen, s1 / nLen);
        Vec3 nm(std::cos(am) / nLen, slope / nLen, std::sin(am) / nLen);
        Vec3 b0(c0 * radiusBottom, 0, s0 * radiusBottom);
        Vec3 b1(c1 * radiusBottom, 0, s1 * radiusBottom);
        Vec3 t0(c0 * radiusTop, h, s0 * radiusTop);
        Vec3 t1(c1 * radiusTop, h, s1 * radiusTop);
        float u0 = a0 * std::max(radiusTop, radiusBottom) * uvPerMeter;
        float u1 = a1 * std::max(radiusTop, radiusBottom) * uvPerMeter;
        float uv = h * uvPerMeter;
        // Outward winding: bottom_i -> top_i -> top_{i+1} -> bottom_{i+1}
        cyl.AddQuadEx(b0, t0, t1, b1, n0, n0, n1, n1,
                      {u0, 0}, {u0, uv}, {u1, uv}, {u1, 0}, color);
    }
    if (caps) {
        for (int i = 0; i < segments; ++i) {
            float a0 = (2.0f * PI * float(i)) / float(segments);
            float a1 = (2.0f * PI * float(i + 1)) / float(segments);
            float c0 = std::cos(a0), s0 = std::sin(a0);
            float c1 = std::cos(a1), s1 = std::sin(a1);
            Vec2 uv0(c0 * radiusTop * uvPerMeter * 0.5f + 0.5f, s0 * radiusTop * uvPerMeter * 0.5f + 0.5f);
            Vec2 uv1(c1 * radiusTop * uvPerMeter * 0.5f + 0.5f, s1 * radiusTop * uvPerMeter * 0.5f + 0.5f);
            if (radiusTop > 1e-5f) {
                cyl.AddTriangle({0, h, 0}, {c1 * radiusTop, h, s1 * radiusTop}, {c0 * radiusTop, h, s0 * radiusTop},
                                {0.5f, 0.5f}, uv1, uv0, color);
            }
            Vec2 bv0(c0 * radiusBottom * uvPerMeter * 0.5f + 0.5f, s0 * radiusBottom * uvPerMeter * 0.5f + 0.5f);
            Vec2 bv1(c1 * radiusBottom * uvPerMeter * 0.5f + 0.5f, s1 * radiusBottom * uvPerMeter * 0.5f + 0.5f);
            if (radiusBottom > 1e-5f) {
                cyl.AddTriangle({0, 0, 0}, {c0 * radiusBottom, 0, s0 * radiusBottom}, {c1 * radiusBottom, 0, s1 * radiusBottom},
                                {0.5f, 0.5f}, bv0, bv1, color);
            }
        }
    }
    Append(cyl, transform);
}

void MeshBuilder::AddTorus(const Mat4& transform, float majorRadius, float minorRadius, float arcRadians,
                           int majorSegments, int minorSegments, float uvPerMeter, const Vec3& color) {
    if (majorSegments < 3) majorSegments = 3;
    if (minorSegments < 3) minorSegments = 3;
    MeshBuilder torus;
    auto pointAt = [&](int i, int j, Vec3& p, Vec3& n, Vec2& uv) {
        float theta = arcRadians * float(i) / float(majorSegments);
        float phi = (2.0f * PI * float(j)) / float(minorSegments);
        float ct = std::cos(theta), st = std::sin(theta);
        float cp = std::cos(phi), sp = std::sin(phi);
        float rr = majorRadius + minorRadius * cp;
        p = {rr * ct, minorRadius * sp, rr * st};
        n = {cp * ct, sp, cp * st};
        uv = {theta * majorRadius * uvPerMeter, phi * minorRadius * uvPerMeter};
    };
    for (int i = 0; i < majorSegments; ++i) {
        for (int j = 0; j < minorSegments; ++j) {
            Vec3 p00, p01, p11, p10, n00, n01, n11, n10;
            Vec2 u00, u01, u11, u10;
            pointAt(i, j, p00, n00, u00);
            pointAt(i, j + 1, p01, n01, u01);
            pointAt(i + 1, j + 1, p11, n11, u11);
            pointAt(i + 1, j, p10, n10, u10);
            torus.AddQuadEx(p00, p01, p11, p10, n00, n01, n11, n10, u00, u01, u11, u10, color);
        }
    }
    Append(torus, transform);
}

void MeshBuilder::AddSphere(const Mat4& transform, float radius, int segments, int rings,
                            float uvPerMeter, const Vec3& color) {
    if (segments < 3) segments = 3;
    if (rings < 2) rings = 2;
    MeshBuilder sphere;
    auto pointAt = [&](int i, int j, Vec3& p, Vec3& n, Vec2& uv) {
        float theta = 2.0f * PI * float(i) / float(segments);
        float phi = PI * float(j) / float(rings) - PI * 0.5f;
        float cp = std::cos(phi);
        n = {cp * std::cos(theta), std::sin(phi), cp * std::sin(theta)};
        p = n * radius;
        uv = {theta * radius * uvPerMeter, (phi + PI * 0.5f) * radius * uvPerMeter};
    };
    for (int j = 0; j < rings; ++j) {
        for (int i = 0; i < segments; ++i) {
            Vec3 p00, p10, p11, p01, n00, n10, n11, n01;
            Vec2 u00, u10, u11, u01;
            pointAt(i, j, p00, n00, u00);
            pointAt(i + 1, j, p10, n10, u10);
            pointAt(i + 1, j + 1, p11, n11, u11);
            pointAt(i, j + 1, p01, n01, u01);
            // Winding checked for outward normals.
            sphere.AddQuadEx(p00, p01, p11, p10, n00, n01, n11, n10, u00, u01, u11, u10, color);
        }
    }
    Append(sphere, transform);
}

void MeshBuilder::ComputeVertexNormals() {
    // Accumulate area-weighted face normals per unique (position, uv) vertex.
    std::map<std::pair<uint64_t, uint64_t>, Vec3> accum;
    auto keyOf = [](const Vec3& p, const Vec2& uv) {
        auto q = [](float v) { return static_cast<uint64_t>(static_cast<int64_t>(std::llround(v * 4096.0f)) + 1048576); };
        uint64_t a = (q(p.x) * 73856093ull) ^ (q(p.y) * 19349663ull) ^ (q(p.z) * 83492791ull);
        uint64_t b = (q(uv.x) * 2654435761ull) ^ (q(uv.y) * 40503ull);
        return std::make_pair(a, b);
    };
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        Vertex& a = vertices[indices[i]];
        Vertex& b = vertices[indices[i + 1]];
        Vertex& c = vertices[indices[i + 2]];
        Vec3 n = (b.position - a.position).Cross(c.position - a.position); // length = 2 * area
        accum[keyOf(a.position, a.uv)] += n;
        accum[keyOf(b.position, b.uv)] += n;
        accum[keyOf(c.position, c.uv)] += n;
    }
    for (Vertex& v : vertices) {
        Vec3 n = accum[keyOf(v.position, v.uv)];
        if (n.LengthSq() > 1e-12f) v.normal = n.Normalized();
    }
}

void MeshBuilder::Clear() {
    vertices.clear();
    indices.clear();
}

void MeshBuilder::UploadTo(Mesh& mesh) const {
    mesh.Upload(vertices, indices);
}

} // namespace hb
