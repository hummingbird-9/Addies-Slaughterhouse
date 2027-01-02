// HummingbirdSRC - 2D sprite to 3D extruded voxel mesh builder
#include "SpriteTo3DMesh.hpp"
#include "../renderer/WebGL3DRenderer.hpp"
#include "PngDecoder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hb {

bool SpriteTo3DMesh::Load(WebGL3DRenderer& renderer, const char* path, const SpriteMeshOptions& options,
                          SpriteMesh& out, std::string* error) {
    int w = 0, h = 0;
    std::vector<uint8_t> pixels;
    std::string decodeError;
    if (!PngDecoder::LoadRGBA(path, pixels, w, h, &decodeError)) {
        if (error) *error = std::string("cannot load sprite: ") + path + " (" + decodeError + ")";
        printf("[hb][sprite] failed to load %s: %s\n", path, decodeError.c_str());
        return false;
    }
    return BuildFromRGBA(renderer, pixels.data(), w, h, options, out, error);
}

bool SpriteTo3DMesh::BuildFromRGBA(WebGL3DRenderer& renderer, const uint8_t* rgba, int width, int height,
                                   const SpriteMeshOptions& options, SpriteMesh& out, std::string* error) {
    out.mesh.Release();
    out.material = Material();
    out.rgba.clear();
    out.width = 0;
    out.height = 0;
    out.stats = SpriteMeshStats();
    MeshBuilder builder;
    if (!BuildGeometry(rgba, width, height, options, builder, out.stats, error)) return false;

    builder.UploadTo(out.mesh);
    out.rgba.assign(rgba, rgba + (size_t)width * height * 4);
    out.width = width;
    out.height = height;

    // Crisp pixel-art sprite texture, clamped (no wrapping), no mipmaps.
    Texture* spriteTex = renderer.CreateTextureRGBA(width, height, rgba, true, false, true, false, true);
    if (!spriteTex) {
        if (error) *error = "failed to create sprite texture";
        return false;
    }
    out.material = Material();
    out.material.albedo = spriteTex;
    out.material.baseColor = Vec3(1.0f, 1.0f, 1.0f);
    out.material.roughness = 0.72f;
    out.material.metallic = 0.0f;
    out.material.useVertexColors = true;
    out.material.doubleSided = false;
    return true;
}

bool SpriteTo3DMesh::BuildGeometry(const uint8_t* rgba, int width, int height, const SpriteMeshOptions& options,
                                   MeshBuilder& builder, SpriteMeshStats& stats, std::string* error) {
    builder.Clear();
    stats = SpriteMeshStats();
    if (!rgba || width <= 0 || height <= 0) {
        if (error) *error = "invalid sprite pixel buffer";
        return false;
    }
    stats.width = width;
    stats.height = height;

    const int n = width * height;
    std::vector<uint8_t> mask((size_t)n, 0);
    int opaque = 0;
    for (int i = 0; i < n; ++i) {
        if (rgba[i * 4 + 3] > options.alphaThreshold) {
            mask[i] = 1;
            opaque++;
        }
    }
    stats.opaquePixels = opaque;
    if (opaque == 0) {
        if (error) *error = "sprite has no opaque pixels";
        return false;
    }

    // Distance (in pixels) from each opaque pixel to the nearest transparent
    // pixel or sprite border: drives the sculpted front relief.
    const float kInf = 1e9f;
    std::vector<float> dist((size_t)n);
    for (int i = 0; i < n; ++i) dist[i] = mask[i] ? kInf : 0.0f;
    auto idx = [width](int x, int y) { return y * width + x; };
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int i = idx(x, y);
            if (!mask[i]) continue;
            float d = dist[i];
            if (x > 0) d = std::min(d, dist[idx(x - 1, y)] + 1.0f);
            if (y > 0) {
                d = std::min(d, dist[idx(x, y - 1)] + 1.0f);
                if (x > 0) d = std::min(d, dist[idx(x - 1, y - 1)] + 1.4142f);
                if (x < width - 1) d = std::min(d, dist[idx(x + 1, y - 1)] + 1.4142f);
            }
            dist[i] = d;
        }
    }
    for (int y = height - 1; y >= 0; --y) {
        for (int x = width - 1; x >= 0; --x) {
            int i = idx(x, y);
            if (!mask[i]) continue;
            float d = dist[i];
            if (x < width - 1) d = std::min(d, dist[idx(x + 1, y)] + 1.0f);
            if (y < height - 1) {
                d = std::min(d, dist[idx(x, y + 1)] + 1.0f);
                if (x < width - 1) d = std::min(d, dist[idx(x + 1, y + 1)] + 1.4142f);
                if (x > 0) d = std::min(d, dist[idx(x - 1, y + 1)] + 1.4142f);
            }
            dist[i] = d;
        }
    }

    const float halfDepth = options.depth * 0.5f;
    const float falloff = std::max(options.edgeFalloffPx, 0.5f);
    std::vector<float> zFront((size_t)n, 0.0f);
    for (int i = 0; i < n; ++i) {
        if (!mask[i]) continue;
        float t = Clampf(dist[i] / falloff, 0.0f, 1.0f);
        // Quarter-circle relief profile: rounded edges, flat raised centre.
        float profile = std::sqrt(std::max(0.0f, 1.0f - (1.0f - t) * (1.0f - t)));
        zFront[i] = halfDepth + options.bulge * profile;
    }
    const float zBack = -halfDepth;
    const float s = options.height / (float)height;
    stats.worldHeight = options.height;
    stats.worldWidth = (float)width * s;

    const Vec3 colFront(1.0f, 1.0f, 1.0f);
    const Vec3 colBack(0.78f, 0.78f, 0.80f);
    const Vec3 colPosX(0.66f, 0.66f, 0.68f);
    const Vec3 colNegX(0.55f, 0.55f, 0.57f);
    const Vec3 colUp(0.82f, 0.82f, 0.84f);
    const Vec3 colDown(0.45f, 0.45f, 0.47f);
    const Vec3 nPosZ(0, 0, 1), nNegZ(0, 0, -1), nPosX(1, 0, 0), nNegX(-1, 0, 0), nUp(0, 1, 0), nDown(0, -1, 0);

    for (int py = 0; py < height; ++py) {
        for (int px = 0; px < width; ++px) {
            int i = idx(px, py);
            if (!mask[i]) continue;
            float xL = ((float)px - width * 0.5f) * s;
            float xR = xL + s;
            float yT = (float)(height - py) * s;
            float yB = yT - s;
            float zf = zFront[i];
            float u0 = (float)px / width, u1 = (float)(px + 1) / width;
            float vTop = (float)py / height, vBot = (float)(py + 1) / height;

            // Front face (+Z): sprite UVs, un-mirrored.
            builder.AddQuadN({xL, yB, zf}, {xR, yB, zf}, {xR, yT, zf}, {xL, yT, zf}, nPosZ,
                             {u0, vBot}, {u1, vBot}, {u1, vTop}, {u0, vTop}, colFront);
            // Back face (-Z): same texture mirrored onto the reverse side.
            builder.AddQuad({xR, yB, zBack}, {xL, yB, zBack}, {xL, yT, zBack}, {xR, yT, zBack},
                            {u1, vBot}, {u0, vBot}, {u0, vTop}, {u1, vTop}, colBack);

            // Silhouette / relief-step walls. Each wall runs from the neighbour
            // height (or zBack at the silhouette) up to this pixel's front face.
            auto neighbourOpaque = [&](int nx, int ny) {
                return nx >= 0 && ny >= 0 && nx < width && ny < height && mask[idx(nx, ny)];
            };
            // +X edge
            {
                float base = neighbourOpaque(px + 1, py) ? zFront[idx(px + 1, py)] : zBack;
                if (zf > base + 1e-4f) {
                    builder.AddQuadN({xR, yB, zf}, {xR, yB, base}, {xR, yT, base}, {xR, yT, zf}, nPosX,
                                     {u0, vBot}, {u0, vTop}, {u1, vTop}, {u1, vBot}, colPosX);
                }
            }
            // -X edge
            {
                float base = neighbourOpaque(px - 1, py) ? zFront[idx(px - 1, py)] : zBack;
                if (zf > base + 1e-4f) {
                    builder.AddQuadN({xL, yB, base}, {xL, yB, zf}, {xL, yT, zf}, {xL, yT, base}, nNegX,
                                     {u1, vTop}, {u1, vBot}, {u0, vBot}, {u0, vTop}, colNegX);
                }
            }
            // +Y edge (top of the pixel, neighbour row py-1)
            {
                float base = neighbourOpaque(px, py - 1) ? zFront[idx(px, py - 1)] : zBack;
                if (zf > base + 1e-4f) {
                    builder.AddQuadN({xL, yT, zf}, {xR, yT, zf}, {xR, yT, base}, {xL, yT, base}, nUp,
                                     {u0, vBot}, {u1, vBot}, {u1, vTop}, {u0, vTop}, colUp);
                }
            }
            // -Y edge (bottom of the pixel, neighbour row py+1)
            {
                float base = neighbourOpaque(px, py + 1) ? zFront[idx(px, py + 1)] : zBack;
                if (zf > base + 1e-4f) {
                    builder.AddQuadN({xL, yB, base}, {xR, yB, base}, {xR, yB, zf}, {xL, yB, zf}, nDown,
                                     {u0, vTop}, {u1, vTop}, {u1, vBot}, {u0, vBot}, colDown);
                }
            }
        }
    }

    builder.ComputeVertexNormals();
    stats.vertices = (int)builder.vertices.size();
    stats.triangles = (int)builder.indices.size() / 3;
    return true;
}

} // namespace hb
