// HummingbirdSRC - procedural pixel-art PBR texture factory
#include "ProceduralTextures.hpp"
#include "WebGL3DRenderer.hpp"
#include "PixelFont.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace hb {
namespace {

inline float Hash2(int x, int y, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFFFFu) / (float)0x1000000u;
}

inline float ValueNoise(float x, float y, uint32_t seed) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uy = fy * fy * (3.0f - 2.0f * fy);
    float a = Hash2(xi, yi, seed), b = Hash2(xi + 1, yi, seed);
    float c = Hash2(xi, yi + 1, seed), d = Hash2(xi + 1, yi + 1, seed);
    return Lerp(Lerp(a, b, ux), Lerp(c, d, ux), uy);
}

inline float Fbm(float x, float y, uint32_t seed, int octaves) {
    float amp = 0.5f, freq = 1.0f, sum = 0.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * ValueNoise(x * freq, y * freq, seed + (uint32_t)i * 97u);
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return sum / norm;
}

inline uint8_t Byte(float v) { return (uint8_t)(Clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f); }
inline uint8_t ByteSrgb(float v) { return (uint8_t)(Clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

} // namespace

SurfaceSet ProceduralTextures::Upload(const Buffers& b, float normalStrength) {
    const int w = b.w, h = b.h;
    std::vector<uint8_t> albedoRGBA((size_t)w * h * 4);
    std::vector<uint8_t> normalRGBA((size_t)w * h * 4);
    std::vector<uint8_t> roughRGBA((size_t)w * h * 4);
    auto at = [&](int x, int y) { return (y * w + x); };
    auto wrap = [&](int v, int n) { int r = v % n; return r < 0 ? r + n : r; };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = at(x, y);
            const Vec3& c = b.albedo[i];
            albedoRGBA[i * 4 + 0] = ByteSrgb(c.x);
            albedoRGBA[i * 4 + 1] = ByteSrgb(c.y);
            albedoRGBA[i * 4 + 2] = ByteSrgb(c.z);
            albedoRGBA[i * 4 + 3] = 255;

            float hl = b.height[at(wrap(x - 1, w), y)];
            float hr = b.height[at(wrap(x + 1, w), y)];
            float hd = b.height[at(x, wrap(y - 1, h))];
            float hu = b.height[at(x, wrap(y + 1, h))];
            Vec3 n((hl - hr) * normalStrength, (hd - hu) * normalStrength, 1.0f);
            n = n.Normalized();
            normalRGBA[i * 4 + 0] = Byte(n.x * 0.5f + 0.5f);
            normalRGBA[i * 4 + 1] = Byte(n.y * 0.5f + 0.5f);
            normalRGBA[i * 4 + 2] = Byte(n.z * 0.5f + 0.5f);
            normalRGBA[i * 4 + 3] = 255;

            uint8_t r = Byte(b.rough[i]);
            roughRGBA[i * 4 + 0] = r;
            roughRGBA[i * 4 + 1] = r;
            roughRGBA[i * 4 + 2] = r;
            roughRGBA[i * 4 + 3] = 255;
        }
    }
    SurfaceSet s;
    s.albedo = renderer_.CreateTextureRGBA(w, h, albedoRGBA.data(), true, true, true, true);
    s.normal = renderer_.CreateTextureRGBA(w, h, normalRGBA.data(), false, true, true, true);
    s.roughness = renderer_.CreateTextureRGBA(w, h, roughRGBA.data(), false, true, true, true);
    return s;
}

SurfaceSet ProceduralTextures::MakeConcrete(uint32_t seed, float brightness, float normalStrength) {
    const int s = 128;
    Buffers b{s, s, std::vector<Vec3>(s * s), std::vector<float>(s * s), std::vector<float>(s * s)};
    for (int y = 0; y < s; ++y) {
        for (int x = 0; x < s; ++x) {
            int i = y * s + x;
            float u = (float)x / s, v = (float)y / s;
            float n = Fbm(u * 6.0f, v * 6.0f, seed, 4);
            float fine = Hash2(x, y, seed + 7u);
            float stain = SmoothStep(0.50f, 0.82f, Fbm(u * 2.4f + 3.7f, v * 2.4f + 1.3f, seed + 21u, 3));
            float cr = std::fabs(Fbm(u * 5.0f + 9.1f, v * 5.0f + 4.2f, seed + 33u, 3) - 0.5f);
            float crack = 1.0f - SmoothStep(0.0f, 0.015f, cr);
            // Faint expansion-joint lines every 64 px.
            float joint = ((x % 64) == 0 || (y % 64) == 0) ? 1.0f : 0.0f;

            float base = (0.38f + 0.26f * n + 0.05f * fine) * brightness;
            Vec3 c(base * 1.02f, base * 1.0f, base * 0.95f);
            c = Lerp(c, Vec3(0.11f, 0.09f, 0.07f) * brightness, stain * 0.32f);
            c = c * (1.0f - crack * 0.36f);
            c = c * (1.0f - joint * 0.22f);
            b.albedo[i] = c;
            // height: bumpy surface, cracks and joints recessed
            b.height[i] = n * 0.55f + fine * 0.20f - crack * 0.7f - joint * 0.5f - stain * 0.12f;
            b.rough[i] = 0.82f + 0.12f * fine - stain * 0.12f + crack * 0.08f;
        }
    }
    return Upload(b, normalStrength);
}

SurfaceSet ProceduralTextures::MakeTiles(uint32_t seed, float normalStrength) {
    const int s = 128;
    const int tile = 32, grout = 2;
    Buffers b{s, s, std::vector<Vec3>(s * s), std::vector<float>(s * s), std::vector<float>(s * s)};
    for (int y = 0; y < s; ++y) {
        for (int x = 0; x < s; ++x) {
            int i = y * s + x;
            float u = (float)x / s, v = (float)y / s;
            int tx = x / tile, ty = y / tile;
            int lx = x % tile, ly = y % tile;
            bool isGrout = lx < grout || ly < grout;
            float tileRnd = Hash2(tx, ty, seed);
            float grime = Fbm(u * 5.0f + 1.3f, v * 5.0f + 7.7f, seed + 3u, 4);
            float grain = Hash2(x, y, seed + 9u);
            // Rust streaks bleeding down from the top edge of the texture.
            float streakSeed = ValueNoise(u * 26.0f, 0.0f, seed + 55u);
            float streak = SmoothStep(0.70f, 0.92f, streakSeed) * SmoothStep(0.95f, 0.35f, v + grime * 0.25f);

            Vec3 c;
            float hgt, rgh;
            bool broken = (tx == 2 && ty == 1) || (tx == 0 && ty == 3);
            if (isGrout || broken) {
                float g = 0.11f + 0.06f * grime;
                c = Vec3(g, g * 0.92f, g * 0.78f);
                hgt = 0.08f + grain * 0.08f;
                rgh = 0.94f;
            } else {
                Vec3 tileCol(0.60f, 0.65f, 0.57f);
                tileCol = tileCol * (0.80f + 0.28f * tileRnd);
                tileCol = Lerp(tileCol, Vec3(0.30f, 0.27f, 0.14f), grime * 0.42f);
                tileCol = Lerp(tileCol, Vec3(0.35f, 0.17f, 0.08f), streak * 0.55f);
                c = tileCol * (0.94f + 0.10f * grain);
                hgt = 0.82f + grain * 0.12f - streak * 0.10f;
                rgh = 0.30f + grime * 0.35f + streak * 0.30f;
            }
            // Bevel darkening around tile edges.
            if (!isGrout && (lx == grout || ly == grout)) c = c * 0.78f;
            b.albedo[i] = c;
            b.height[i] = hgt;
            b.rough[i] = rgh;
        }
    }
    return Upload(b, normalStrength);
}

SurfaceSet ProceduralTextures::MakeBrick(uint32_t seed, float normalStrength) {
    const int s = 128;
    const int bw = 32, bh = 16, mortar = 2;
    Buffers b{s, s, std::vector<Vec3>(s * s), std::vector<float>(s * s), std::vector<float>(s * s)};
    for (int y = 0; y < s; ++y) {
        for (int x = 0; x < s; ++x) {
            int i = y * s + x;
            float u = (float)x / s, v = (float)y / s;
            int row = y / bh;
            int ox = (row % 2) ? bw / 2 : 0;
            int bx = (x + ox) % bw;
            int by = y % bh;
            bool isMortar = bx < mortar || by < mortar;
            float brickRnd = Hash2((x + ox) / bw, row, seed);
            float n = Fbm(u * 7.0f, v * 7.0f, seed + 1u, 3);
            float grain = Hash2(x, y, seed + 5u);
            Vec3 c;
            float hgt, rgh;
            if (isMortar) {
                float g = 0.22f + 0.16f * n;
                c = Vec3(g, g * 0.95f, g * 0.86f);
                hgt = 0.08f + grain * 0.06f;
                rgh = 0.95f;
            } else {
                c = Lerp(Vec3(0.36f, 0.13f, 0.09f), Vec3(0.55f, 0.25f, 0.15f), brickRnd);
                c = c * (0.72f + 0.5f * n) * (0.93f + 0.12f * grain);
                float soot = SmoothStep(0.55f, 0.85f, Fbm(u * 3.0f + 5.0f, v * 3.0f + 2.0f, seed + 44u, 2));
                c = Lerp(c, Vec3(0.08f, 0.07f, 0.06f), soot * 0.35f);
                hgt = 0.78f + n * 0.16f + grain * 0.08f;
                rgh = 0.74f + n * 0.16f;
            }
            b.albedo[i] = c;
            b.height[i] = hgt;
            b.rough[i] = rgh;
        }
    }
    return Upload(b, normalStrength);
}

SurfaceSet ProceduralTextures::MakeWood(uint32_t seed, float normalStrength) {
    const int s = 128;
    const int plank = 32;
    Buffers b{s, s, std::vector<Vec3>(s * s), std::vector<float>(s * s), std::vector<float>(s * s)};
    for (int y = 0; y < s; ++y) {
        for (int x = 0; x < s; ++x) {
            int i = y * s + x;
            float u = (float)x / s, v = (float)y / s;
            int px = x / plank;
            bool seam = (x % plank) < 2;
            float rnd = Hash2(px, 0, seed);
            float vessel = Fbm(u * 42.0f, v * 3.0f + rnd * 9.0f, seed + 2u, 3);
            float rings = std::sin((x * 0.36f + vessel * 13.0f + rnd * 21.0f)) * 0.5f + 0.5f;
            float grain = Hash2(x, y, seed + 8u);
            Vec3 c;
            float hgt, rgh;
            if (seam) {
                c = Vec3(0.07f, 0.045f, 0.028f);
                hgt = 0.04f;
                rgh = 0.92f;
            } else {
                c = Lerp(Vec3(0.28f, 0.17f, 0.09f), Vec3(0.50f, 0.33f, 0.18f),
                         Clampf(rings * 0.55f + rnd * 0.35f + vessel * 0.25f, 0.0f, 1.0f));
                c = c * (0.92f + grain * 0.14f);
                hgt = 0.72f + vessel * 0.20f + rings * 0.06f;
                rgh = 0.68f + vessel * 0.20f;
            }
            b.albedo[i] = c;
            b.height[i] = hgt;
            b.rough[i] = rgh;
        }
    }
    return Upload(b, normalStrength);
}

SurfaceSet ProceduralTextures::MakeSteel(uint32_t seed, Vec3 tint, float baseRoughness) {
    const int s = 64;
    Buffers b{s, s, std::vector<Vec3>(s * s), std::vector<float>(s * s), std::vector<float>(s * s)};
    uint32_t tseed = seed + (uint32_t)(tint.x * 97.0f + tint.y * 131.0f + tint.z * 173.0f);
    for (int y = 0; y < s; ++y) {
        for (int x = 0; x < s; ++x) {
            int i = y * s + x;
            float u = (float)x / s, v = (float)y / s;
            float streak = Fbm(u * 4.0f + 2.0f, v * 38.0f, tseed, 2);
            float n = Hash2(x, y, tseed + 3u);
            Vec3 c = tint * (0.72f + 0.36f * streak + 0.06f * n);
            float scratch = SmoothStep(0.78f, 0.95f, ValueNoise(u * 3.0f, v * 44.0f + 5.0f, tseed + 11u));
            c = Lerp(c, Vec3(0.20f, 0.11f, 0.07f), scratch * 0.35f);
            float grime = SmoothStep(0.60f, 0.88f, Fbm(u * 3.0f + 4.0f, v * 3.0f + 1.0f, tseed + 19u, 3));
            c = Lerp(c, Vec3(0.16f, 0.13f, 0.10f), grime * 0.45f);
            b.albedo[i] = c;
            b.height[i] = streak * 0.5f + n * 0.12f - scratch * 0.35f;
            b.rough[i] = Clampf(baseRoughness + (streak - 0.5f) * 0.20f + grime * 0.35f + scratch * 0.2f, 0.08f, 1.0f);
        }
    }
    return Upload(b, 1.4f);
}

SurfaceSet ProceduralTextures::MakeMeat(uint32_t seed, float normalStrength) {
    const int s = 64;
    Buffers b{s, s, std::vector<Vec3>(s * s), std::vector<float>(s * s), std::vector<float>(s * s)};
    for (int y = 0; y < s; ++y) {
        for (int x = 0; x < s; ++x) {
            int i = y * s + x;
            float u = (float)x / s, v = (float)y / s;
            float n = Fbm(u * 5.0f, v * 5.0f, seed, 4);
            float vein = 1.0f - SmoothStep(0.015f, 0.11f, std::fabs(n - 0.5f));
            float grain = Hash2(x, y, seed + 4u);
            Vec3 lean = Vec3(0.46f, 0.10f, 0.10f) * (0.68f + 0.58f * n);
            Vec3 fat(0.86f, 0.72f, 0.64f);
            Vec3 c = Lerp(lean, fat, vein * 0.8f);
            c = c * (0.93f + grain * 0.12f);
            b.albedo[i] = c;
            b.height[i] = n * 0.8f + vein * 0.15f + grain * 0.08f;
            b.rough[i] = 0.24f + vein * 0.32f + grain * 0.08f;
        }
    }
    return Upload(b, normalStrength);
}

SurfaceSet ProceduralTextures::MakeCeiling(uint32_t seed) {
    SurfaceSet s = MakeConcrete(seed, 0.62f, 1.8f);
    return s;
}

const Texture* ProceduralTextures::MakeSign(const std::string& text, int width, int height, Vec3 bgColor, Vec3 fgColor,
                                            Vec3 glowColor, float glowStrength) {
    std::vector<uint8_t> rgba((size_t)width * height * 4, 255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int i = (y * width + x) * 4;
            float grime = Fbm((float)x / width * 5.0f, (float)y / height * 5.0f, 91u, 3);
            float scan = (y % 4 == 0) ? 0.86f : 1.0f;
            float vig = 1.0f - SmoothStep(0.35f, 0.85f, std::fabs((float)x / width - 0.5f) * 2.0f) * 0.35f;
            float k = (0.75f + 0.4f * grime) * scan * vig;
            rgba[i + 0] = Byte(bgColor.x * k);
            rgba[i + 1] = Byte(bgColor.y * k);
            rgba[i + 2] = Byte(bgColor.z * k);
            rgba[i + 3] = 255;
        }
    }
    // Signs can span several lines with '\n'; every line is centred on its own.
    std::vector<std::string> lines;
    size_t lineStart = 0;
    while (true) {
        size_t nl = text.find('\n', lineStart);
        if (nl == std::string::npos) {
            lines.push_back(text.substr(lineStart));
            break;
        }
        lines.push_back(text.substr(lineStart, nl - lineStart));
        lineStart = nl + 1;
    }
    int longest = 0;
    for (const auto& l : lines) longest = std::max(longest, (int)l.size());
    const int lineCount = (int)lines.size();
    const int linePitch = 10; // 7 font rows + 3 rows of leading
    int scale = 1;
    if (longest > 0) {
        int maxW = width - 24;
        int maxH = height - 20;
        int sx = maxW / (longest * 6 - 1);
        int sy = maxH / (lineCount * 7 + (lineCount - 1) * 3);
        scale = std::max(1, std::min(sx, sy));
    }
    int blockH = (lineCount * 7 + (lineCount - 1) * 3) * scale;
    int top = (height - blockH) / 2;
    auto drawBlock = [&](int ox, int oy, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        for (int li = 0; li < lineCount; ++li) {
            int lw = PixelFont::MeasureWidth(lines[(size_t)li], scale);
            PixelFont::DrawText(rgba, width, height, (width - lw) / 2 + ox, top + li * linePitch * scale + oy, scale,
                                lines[(size_t)li], r, g, b, a);
        }
    };
    // Soft glow halo.
    int glowA = (int)(255.0f * Clampf(glowStrength, 0.0f, 1.0f));
    uint8_t gr = Byte(glowColor.x), gg = Byte(glowColor.y), gb = Byte(glowColor.z);
    for (int oy = -2; oy <= 2; oy += 2) {
        for (int ox = -2; ox <= 2; ox += 2) {
            if (ox == 0 && oy == 0) continue;
            drawBlock(ox, oy, gr, gg, gb, (uint8_t)(glowA / 2));
        }
    }
    drawBlock(0, 0, Byte(fgColor.x), Byte(fgColor.y), Byte(fgColor.z), 255);
    return renderer_.CreateTextureRGBA(width, height, rgba.data(), true, false, true, false, true);
}

const Texture* ProceduralTextures::MakeBloodDecal(uint32_t seed, int size) {
    std::vector<uint8_t> rgba((size_t)size * size * 4, 0);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            int i = (y * size + x) * 4;
            float cx = ((float)x + 0.5f) / size * 2.0f - 1.0f;
            float cy = ((float)y + 0.5f) / size * 2.0f - 1.0f;
            float d = std::sqrt(cx * cx + cy * cy);
            float n = Fbm((float)x / size * 5.0f, (float)y / size * 5.0f, seed, 4);
            float main = SmoothStep(0.68f, 0.42f, d + (n - 0.5f) * 0.60f);
            float drops = SmoothStep(0.87f, 0.94f, Hash2(x / 5, y / 5, seed + 9u)) * SmoothStep(0.98f, 0.35f, d + (n - 0.5f) * 0.45f);
            float a = Clampf(std::max(main, drops * 0.9f), 0.0f, 1.0f);
            Vec3 c = Lerp(Vec3(0.16f, 0.015f, 0.015f), Vec3(0.42f, 0.05f, 0.04f), n);
            rgba[i + 0] = Byte(c.x);
            rgba[i + 1] = Byte(c.y);
            rgba[i + 2] = Byte(c.z);
            rgba[i + 3] = Byte(a * 0.93f);
        }
    }
    return renderer_.CreateTextureRGBA(size, size, rgba.data(), true, false, true, true, true);
}

const Texture* ProceduralTextures::MakeWindow(uint32_t width, uint32_t height, uint32_t seed) {
    std::vector<uint8_t> rgba((size_t)width * height * 4, 255);
    const int w = (int)width, h = (int)height;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = (y * w + x) * 4;
            float u = (float)x / (float)w, v = (float)y / (float)h;
            Vec3 c = Lerp(Vec3(0.12f, 0.20f, 0.38f), Vec3(0.03f, 0.05f, 0.12f), v);
            float streak = SmoothStep(0.26f, 0.0f, std::fabs(u - 0.24f - (1.0f - v) * 0.30f));
            c += Vec3(0.24f, 0.30f, 0.42f) * streak * 0.7f;
            float n = Fbm(u * 4.0f, v * 4.0f, seed, 3);
            c *= 0.78f + 0.40f * n;
            bool mullion = (std::abs(x - w / 2) < 3) || (std::abs(y - h / 2) < 3);
            bool frame = x < 4 || y < 4 || x >= w - 4 || y >= h - 4;
            if (mullion) c = Vec3(0.02f, 0.022f, 0.028f);
            if (frame) c = c * 0.30f;
            rgba[i + 0] = Byte(c.x);
            rgba[i + 1] = Byte(c.y);
            rgba[i + 2] = Byte(c.z);
            rgba[i + 3] = 255;
        }
    }
    return renderer_.CreateTextureRGBA(w, h, rgba.data(), true, false, true, false, true);
}

} // namespace hb
