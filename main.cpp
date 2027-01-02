#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// ============================================================================
//  ADDIE'S SLAUGHTERHOUSE - Sonoma County, California
//  Single-file raylib (C++17) horror game. Build target: Emscripten / WASM.
// ============================================================================

static const int BASE_W = 1280;
static const int BASE_H = 720;
static const float PI_F = 3.14159265358979f;

static float gW = BASE_W, gH = BASE_H;
static float gUiS = 1.0f, gUiX = 0.0f, gUiY = 0.0f;

// ============================================================================
//  EMBEDDED SHADER - no external .fs or .vs files exist
// ============================================================================

static const char *WORLD_VS = R"GLSL(
#version 100
precision highp float;
attribute vec3 vertexPosition;
attribute vec2 vertexTexCoord;
attribute vec3 vertexNormal;
attribute vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
varying vec3 vWorldPos;
varying vec3 vNormal;
varying vec2 vTexCoord;
varying vec4 vColor;
void main()
{
    vec4 world = matModel * vec4(vertexPosition, 1.0);
    vWorldPos = world.xyz;
    vNormal = normalize((matModel * vec4(vertexNormal, 0.0)).xyz);
    vTexCoord = vertexTexCoord;
    vColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

// red_weather.fs (embedded raw string literal)
// One shader, two passes: uMode == 0 world lighting/fog, uMode == 1 screen post.
// World: directional sun/moon light, wet-surface specular, GL_EXP2 crimson fog,
//        flickering emergency beacon point lights, baked emissive geometry.
// Post:  crimson vignette, film grain, scanline shimmer, slanted rain streaks.
static const char *RED_WEATHER_FS = R"GLSL(
#version 100
precision highp float;
uniform int uMode;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float uTime;
uniform float uEmissive;
uniform float uAlpha;
uniform float uRedAlert;
uniform float uRain;
uniform float uDeath;
uniform float uDamage;
uniform float uFlash;
uniform float uWetness;
uniform float uShine;
uniform float uFogDensity;
uniform float uBeaconPower;
uniform float uUvScale;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uAmbient;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform vec3 uBeacons[4];
uniform vec3 uBeaconColor;
uniform vec2 uResolution;
varying vec3 vWorldPos;
varying vec3 vNormal;
varying vec2 vTexCoord;
varying vec4 vColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    if (uMode == 1)
    {
        vec2 uv = vTexCoord;
        vec2 px = uv * uResolution;
        vec3 col = texture2D(texture0, uv).rgb;

        // film grain
        float grain = hash21(px * 0.67 + vec2(fract(uTime * 13.0) * 91.7, fract(uTime * 7.0) * 37.3)) - 0.5;
        col += grain * (0.050 + 0.055 * uRedAlert);

        // VHS-ish scanline shimmer
        col *= 0.972 + 0.028 * sin(px.y * 2.35 + uTime * 1.7);

        // slanted screen-space rain streaks
        float streak = 0.0;
        for (int i = 0; i < 3; i++)
        {
            float fi = float(i);
            vec2 p = uv;
            p.x += fi * 0.317;
            p *= vec2(58.0 + fi * 23.0, 3.0 + fi * 0.7);
            p.y += uTime * (7.0 + fi * 3.7);
            p.x += p.y * 0.16;
            vec2 id = floor(p);
            vec2 f = fract(p);
            float rnd = hash21(id + fi * 17.0);
            float drop = smoothstep(0.965 - uRain * 0.075, 1.0, rnd);
            float line = smoothstep(0.47, 0.0, abs(f.x - 0.5)) * smoothstep(0.0, 0.22, f.y) * smoothstep(1.0, 0.55, f.y);
            streak += drop * line;
        }
        vec3 rainCol = mix(vec3(0.74, 0.68, 0.64), vec3(0.98, 0.12, 0.09), uRedAlert);
        col += rainCol * streak * (0.08 + 0.34 * uRain);

        // red push + slow emergency-light pulse
        float redPulse = 0.90 + 0.10 * sin(uTime * 2.6);
        col = mix(col, col * vec3(1.12, 0.64, 0.59) * redPulse + vec3(0.036, 0.004, 0.003), uRedAlert * 0.44);
        // wet lens bloom in the corners
        col += vec3(0.10, 0.016, 0.010) * uRedAlert * smoothstep(0.26, 0.72, length((uv - 0.5) * vec2(1.45, 1.0))) * 0.42;

        // crimson vignette
        vec2 q = uv - 0.5;
        q.x *= uResolution.x / max(uResolution.y, 1.0);
        float r = length(q);
        float vig = smoothstep(0.31, 0.80, r);
        col = mix(col, vec3(0.17, 0.004, 0.004) + col * vec3(0.26, 0.06, 0.05), vig * (0.24 + 0.50 * uRedAlert + 0.26 * uDeath));
        float edge = smoothstep(0.57, 0.84, r);
        col = mix(col, vec3(0.38, 0.010, 0.006), edge * uDeath * 0.64);

        // damage / flash
        col += vec3(0.55, 0.025, 0.012) * uDamage * (0.22 + vig);
        col += vec3(0.90, 0.25, 0.12) * uFlash * 0.50;
        col = mix(col, col * vec3(1.18, 0.42, 0.38) + vec3(0.09, 0.0, 0.0), uDeath * 0.42);

        gl_FragColor = vec4(col, 1.0);
        return;
    }

    // WORLD PASS
    vec2 wuv = vTexCoord * max(uUvScale, 0.01);
    vec3 tex = texture2D(texture0, wuv).rgb;
    vec3 base = tex * colDiffuse.rgb * vColor.rgb;
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 H = normalize(L + V);
    float ndl = max(dot(N, L), 0.0);

    // PS2 / GTA III style hard-banded diffuse: each polygon face snaps to a flat light step
    float litRaw = 0.86 * ndl + max(dot(N, normalize(vec3(-L.x, 0.35, -L.z))), 0.0) * 0.22;
    float litBand = floor(litRaw * 5.0 + 0.5) / 5.0;
    float litMix = mix(litRaw, litBand, 0.55);

    // texture luminance drives gloss so wet concrete, metal and bugs pop
    float lum = dot(tex, vec3(0.299, 0.587, 0.114));
    float wet = clamp(uWetness, 0.0, 1.0);
    float gloss = clamp(0.32 + lum * 0.68, 0.0, 1.0);
    float shine = clamp(uShine, 0.0, 1.0);
    float shin = mix(14.0, 195.0, clamp(wet * (0.35 + 0.65 * gloss) + shine * 0.72, 0.0, 1.0));
    float spec = pow(max(dot(N, H), 0.0), shin) * (0.11 + wet * 1.30 + shine * 3.20) * ndl * (0.42 + 0.58 * gloss);
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * (0.050 + 0.13 * uRedAlert + shine * 0.55);

    // hemisphere ambient, warm key light and a weak cool bounce fill
    float hemi = 0.5 + 0.5 * N.y;
    vec3 amb = uAmbient * (0.66 + 0.44 * hemi);
    vec3 col = base * (amb + uSunColor * litMix);
    col += uSunColor * spec * vec3(1.0, 0.90, 0.84);
    // sharp metal reflection and grazing sheen on the bus, saws and machinery
    vec3 R = reflect(-V, N);
    float envSpec = pow(max(dot(R, normalize(vec3(0.28, 0.92, -0.26))), 0.0), 16.0) * shine;
    col += vec3(0.78, 0.88, 1.0) * envSpec * 0.55;
    col += uSunColor * shine * pow(1.0 - max(dot(N, V), 0.0), 2.2) * 0.24;
    col += rim * uBeaconColor * (0.25 + uBeaconPower * 0.8);
    // wet surfaces darken and gain a faint red sheen
    col *= mix(1.0, 0.86, wet * 0.55);
    col += vec3(0.09, 0.012, 0.010) * wet * (0.4 + 0.6 * gloss) * uRedAlert;

    // four flickering point beacons (emergency lamps)
    vec3 bsum = vec3(0.0);
    for (int i = 0; i < 4; i++)
    {
        vec3 d = uBeacons[i] - vWorldPos;
        float dist = length(d);
        float att = 1.0 / (1.0 + 0.24 * dist + 0.075 * dist * dist);
        float pulse = 0.52 + 0.48 * sin(uTime * (5.2 + float(i) * 1.37) + float(i) * 2.4);
        float bl = max(dot(N, normalize(d)), 0.0);
        bsum += uBeaconColor * att * pulse * (0.22 + 0.92 * bl);
    }
    col += base * bsum * uBeaconPower * 5.2;

    // baked emissive geometry stays hot and cuts through the fog
    col = mix(col, base * 1.62 + base * vec3(0.36, 0.10, 0.08) * uRedAlert, uEmissive);

    // exponential crimson distance fog (GL_EXP2)
    float distCam = length(vWorldPos - uCamPos);
    float fog = 1.0 - exp(-uFogDensity * uFogDensity * distCam * distCam);
    fog *= mix(1.0, 0.60, uEmissive);
    col = mix(col, uFogColor, clamp(fog, 0.0, 1.0));

    gl_FragColor = vec4(col, uAlpha * colDiffuse.a * vColor.a);
}
)GLSL";

// ============================================================================
//  SMALL MATH / COLOR / RANDOM HELPERS
// ============================================================================

static inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static inline float ClampF(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float LerpF(float a, float b, float t) { return a + (b - a) * t; }
static inline float SmoothStep(float e0, float e1, float x)
{
    float t = Clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
static inline Vector2 V2(float x, float y) { return Vector2{x, y}; }
static inline Vector3 V3(float x, float y, float z) { return Vector3{x, y, z}; }
static inline Vector3 VAdd(Vector3 a, Vector3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vector3 VSub(Vector3 a, Vector3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vector3 VMul(Vector3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
static inline float VDot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vector3 VCross(Vector3 a, Vector3 b)
{
    return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float VLen(Vector3 a) { return sqrtf(VDot(a, a)); }
static inline Vector3 VNorm(Vector3 a)
{
    float l = VLen(a);
    return l > 1e-6f ? VMul(a, 1.0f / l) : V3(0, 1, 0);
}
static inline Vector3 VLerp(Vector3 a, Vector3 b, float t)
{
    return V3(LerpF(a.x, b.x, t), LerpF(a.y, b.y, t), LerpF(a.z, b.z, t));
}
static inline float DistXZ(Vector3 a, Vector3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
static inline Color Col(int r, int g, int b, int a = 255)
{
    return Color{(unsigned char)ClampF((float)r, 0, 255), (unsigned char)ClampF((float)g, 0, 255),
                 (unsigned char)ClampF((float)b, 0, 255), (unsigned char)ClampF((float)a, 0, 255)};
}
static inline Color ColF(float r, float g, float b, float a = 1.0f)
{
    return Col((int)(Clamp01(r) * 255.0f + 0.5f), (int)(Clamp01(g) * 255.0f + 0.5f), (int)(Clamp01(b) * 255.0f + 0.5f), (int)(Clamp01(a) * 255.0f + 0.5f));
}
static inline Color ColMix(Color a, Color b, float t)
{
    t = Clamp01(t);
    return Col((int)LerpF((float)a.r, (float)b.r, t), (int)LerpF((float)a.g, (float)b.g, t),
               (int)LerpF((float)a.b, (float)b.b, t), (int)LerpF((float)a.a, (float)b.a, t));
}
static inline Color ColScale(Color c, float s) { return Col((int)(c.r * s), (int)(c.g * s), (int)(c.b * s), c.a); }

static uint32_t gRngState = 0x51A0BEEFu;
static inline uint32_t RngNext()
{
    gRngState ^= gRngState << 13;
    gRngState ^= gRngState >> 17;
    gRngState ^= gRngState << 5;
    return gRngState;
}
static inline float Rand01() { return (float)(RngNext() & 0xFFFFFFu) / 16777216.0f; }
static inline float RandRange(float a, float b) { return a + (b - a) * Rand01(); }
static inline int RandInt(int a, int b) { return a + (int)(RngNext() % (uint32_t)(b - a + 1)); }

// ============================================================================
//  UI SCALE HELPERS (virtual 1280x720 canvas, hard pixel rectangles only)
// ============================================================================

static inline float U(float v) { return v * gUiS; }
static inline Rectangle UR(float x, float y, float w, float h)
{
    return Rectangle{gUiX + x * gUiS, gUiY + y * gUiS, w * gUiS, h * gUiS};
}
static inline Vector2 UPos(float x, float y) { return Vector2{gUiX + x * gUiS, gUiY + y * gUiS}; }
static inline bool InRect(Rectangle r, Vector2 p)
{
    return p.x >= r.x && p.y >= r.y && p.x <= r.x + r.width && p.y <= r.y + r.height;
}
static inline Rectangle RectPx(float x, float y, float w, float h) { return Rectangle{x, y, w, h}; }

// ============================================================================
//  CHUNKY 5x7 BLOCK FONT (procedural stencil/block lettering, zero assets)
// ============================================================================

struct Glyph { char ch; unsigned char rows[7]; };
static const Glyph GLYPHS[] = {
    {'A',{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}}, {'B',{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C',{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}}, {'D',{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
    {'E',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}}, {'F',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G',{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}}, {'H',{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I',{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'J',{0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K',{0x11,0x12,0x14,0x18,0x14,0x12,0x11}}, {'L',{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M',{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}}, {'N',{0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
    {'O',{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'P',{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q',{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}}, {'R',{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S',{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T',{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U',{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'V',{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W',{0x11,0x11,0x11,0x15,0x15,0x1B,0x11}}, {'X',{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y',{0x11,0x11,0x0A,0x04,0x04,0x04,0x04}}, {'Z',{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {'0',{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}}, {'1',{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2',{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}}, {'3',{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4',{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}}, {'5',{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6',{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}}, {'7',{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8',{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}}, {'9',{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'\'',{0x04,0x04,0x08,0x00,0x00,0x00,0x00}}, {'.',{0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {':',{0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}}, {'!',{0x04,0x04,0x04,0x04,0x04,0x00,0x04}},
    {'?',{0x0E,0x11,0x01,0x02,0x04,0x00,0x04}}, {'-',{0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
    {'/',{0x01,0x02,0x02,0x04,0x08,0x08,0x10}}, {'[',{0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}},
    {']',{0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}}, {',',{0x00,0x00,0x00,0x00,0x04,0x04,0x08}},
    {'+',{0x00,0x04,0x04,0x1F,0x04,0x04,0x00}}, {'>',{0x08,0x04,0x02,0x01,0x02,0x04,0x08}},
    {'<',{0x02,0x04,0x08,0x10,0x08,0x04,0x02}}, {'%',{0x18,0x19,0x02,0x04,0x08,0x13,0x03}},
    {'&',{0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}}, {'*',{0x00,0x04,0x15,0x0E,0x15,0x04,0x00}},
    {'=',{0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}}, {'_',{0x00,0x00,0x00,0x00,0x00,0x00,0x1F}},
    {'(',{0x02,0x04,0x08,0x08,0x08,0x04,0x02}}, {')',{0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
    {'#',{0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A}},
};

static const unsigned char *GlyphRows(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (int i = 0; i < (int)(sizeof(GLYPHS) / sizeof(GLYPHS[0])); i++)
        if (GLYPHS[i].ch == c) return GLYPHS[i].rows;
    return nullptr;
}

static std::string UpperStr(const std::string &s)
{
    std::string o = s;
    for (size_t i = 0; i < o.size(); i++)
        if (o[i] >= 'a' && o[i] <= 'z') o[i] = (char)(o[i] - 'a' + 'A');
    return o;
}

static float BlockWidth(const std::string &text, float px, float gapPx = -1.0f)
{
    if (text.empty()) return 0.0f;
    if (gapPx < 0.0f) gapPx = px;
    return (float)text.size() * (5.0f * px + gapPx) - gapPx;
}

// Draws block text at actual screen pixels. px = size of one font pixel block.
static void DrawBlockRaw(const std::string &text, float x, float y, float px, Color fill, Color outline, float outlinePx = 0.0f,
                         Color shadow = Color{0, 0, 0, 0}, float shadowOff = 0.0f, float gapPx = -1.0f)
{
    if (gapPx < 0.0f) gapPx = px;
    float adv = 5.0f * px + gapPx;
    if (shadow.a > 0 && shadowOff > 0.0f)
    {
        for (size_t i = 0; i < text.size(); i++)
        {
            const unsigned char *rows = GlyphRows(text[i]);
            if (!rows) continue;
            float gx = x + (float)i * adv + shadowOff;
            float gy = y + shadowOff;
            for (int r = 0; r < 7; r++)
                for (int c = 0; c < 5; c++)
                    if (rows[r] & (1 << (4 - c))) DrawRectangleRec(Rectangle{gx + c * px, gy + r * px, px + 0.6f, px + 0.6f}, shadow);
        }
    }
    if (outline.a > 0 && outlinePx > 0.0f)
    {
        static const float ox[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
        static const float oy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
        for (size_t i = 0; i < text.size(); i++)
        {
            const unsigned char *rows = GlyphRows(text[i]);
            if (!rows) continue;
            float bx = x + (float)i * adv;
            for (int r = 0; r < 7; r++)
                for (int c = 0; c < 5; c++)
                {
                    if (!(rows[r] & (1 << (4 - c)))) continue;
                    float bx0 = bx + c * px;
                    float by0 = y + r * px;
                    for (int k = 0; k < 8; k++)
                        DrawRectangleRec(Rectangle{bx0 + ox[k] * outlinePx, by0 + oy[k] * outlinePx, px + 0.7f, px + 0.7f}, outline);
                }
        }
    }
    for (size_t i = 0; i < text.size(); i++)
    {
        const unsigned char *rows = GlyphRows(text[i]);
        if (!rows) continue;
        float bx = x + (float)i * adv;
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 5; c++)
                if (rows[r] & (1 << (4 - c)))
                    DrawRectangleRec(Rectangle{bx + c * px, y + r * px, px + 0.6f, px + 0.6f}, fill);
    }
}

static void DrawBlockShadowed(const std::string &text, float x, float y, float px, Color fill, Color outline, float outlinePx,
                              Color shadow, float shadowOff, float gapPx = -1.0f)
{
    DrawBlockRaw(text, x, y, px, fill, outline, outlinePx, shadow, shadowOff, gapPx);
}

static void DrawBlockCentered(const std::string &text, Rectangle area, float px, Color fill, Color outline, float outlinePx,
                              Color shadow = Color{0, 0, 0, 0}, float shadowOff = 0.0f, float gapPx = -1.0f)
{
    float w = BlockWidth(text, px, gapPx);
    float h = 7.0f * px;
    float x = area.x + (area.width - w) * 0.5f;
    float y = area.y + (area.height - h) * 0.5f;
    DrawBlockRaw(text, x, y, px, fill, outline, outlinePx, shadow, shadowOff, gapPx);
}

// Fit block text into a rectangle by limiting the per-letter block size.
static float DrawBlockFit(const std::string &text, Rectangle area, float maxPx, Color fill, Color outline, float outlinePx,
                          float padX, Color shadow = Color{0, 0, 0, 0}, float shadowOff = 0.0f, float gapRatio = 1.0f)
{
    float avail = area.width - padX * 2.0f;
    float denom = (float)text.size() * (5.0f + gapRatio) - gapRatio;
    float px = denom > 0.0f ? avail / denom : maxPx;
    if (px > maxPx) px = maxPx;
    float h = 7.0f * px;
    if (h > area.height - outlinePx * 2.0f && area.height > 0.0f) px = (area.height - outlinePx * 2.0f) / 7.0f;
    float w = BlockWidth(text, px, px * gapRatio);
    float x = area.x + (area.width - w) * 0.5f;
    float y = area.y + (area.height - h) * 0.5f;
    DrawBlockRaw(text, x, y, px, fill, outline, outlinePx, shadow, shadowOff, px * gapRatio);
    return px;
}

// ============================================================================
//  BODY TEXT HELPERS (built-in font, outlined + wrapped + centered)
// ============================================================================

static float BodyWidth(const std::string &text, float size, float spacing = 1.0f)
{
    return MeasureTextEx(GetFontDefault(), text.c_str(), size, spacing).x;
}

static void DrawBodyOutlined(const std::string &text, float x, float y, float size, Color fill, Color outline, float thick, float spacing = 1.0f)
{
    if (outline.a > 0 && thick > 0.0f)
    {
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if (dx || dy) DrawTextEx(GetFontDefault(), text.c_str(), Vector2{x + dx * thick, y + dy * thick}, size, spacing, outline);
    }
    DrawTextEx(GetFontDefault(), text.c_str(), Vector2{x, y}, size, spacing, fill);
}

static std::vector<std::string> WrapBody(const std::string &text, float size, float maxWidth, float spacing = 1.0f)
{
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    while (i < text.size())
    {
        if (text[i] == '\n')
        {
            lines.push_back(cur);
            cur.clear();
            i++;
            continue;
        }
        size_t j = i;
        while (j < text.size() && text[j] != '\n' && text[j] != ' ') j++;
        std::string word = text.substr(i, j - i);
        std::string test = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && BodyWidth(test, size, spacing) > maxWidth)
        {
            lines.push_back(cur);
            cur = word;
        }
        else cur = test;
        i = j;
        while (i < text.size() && text[i] == ' ') i++;
        if (i < text.size() && text[i] == '\n') { lines.push_back(cur); cur.clear(); i++; }
    }
    if (!cur.empty() || lines.empty()) lines.push_back(cur);
    return lines;
}

static float DrawWrappedCentered(const std::string &text, float cx, float topY, float size, float maxWidth, float lineH, Color fill,
                                 Color outline, float thick = 2.0f, float spacing = 1.0f)
{
    std::vector<std::string> lines = WrapBody(text, size, maxWidth, spacing);
    float y = topY;
    for (size_t i = 0; i < lines.size(); i++)
    {
        float w = BodyWidth(lines[i], size, spacing);
        DrawBodyOutlined(lines[i], cx - w * 0.5f, y, size, fill, outline, thick, spacing);
        y += lineH;
    }
    return y - topY;
}

static float DrawWrappedLeft(const std::string &text, float x, float topY, float size, float maxWidth, float lineH, Color fill,
                             float spacing = 1.0f)
{
    std::vector<std::string> lines = WrapBody(text, size, maxWidth, spacing);
    float y = topY;
    for (size_t i = 0; i < lines.size(); i++)
    {
        DrawTextEx(GetFontDefault(), lines[i].c_str(), Vector2{x, y}, size, spacing, fill);
        y += lineH;
    }
    return y - topY;
}

static float MeasureWrappedHeight(const std::string &text, float size, float maxWidth, float lineH, float spacing = 1.0f)
{
    return (float)WrapBody(text, size, maxWidth, spacing).size() * lineH;
}

// ============================================================================
//  WEATHERED WOOD PLANKS / RUSTED SHEET-METAL / NAILS (all hard corners)
// ============================================================================

static const Color COL_WOOD_DARK = {46, 29, 18, 255};
static const Color COL_WOOD_MID = {74, 48, 28, 255};
static const Color COL_WOOD_LIGHT = {104, 68, 39, 255};
static const Color COL_RUST = {122, 66, 32, 255};
static const Color COL_BONE = {226, 214, 188, 255};
static const Color ColBone = {226, 214, 188, 255};
static const Color COL_BLOOD = {142, 22, 16, 255};
static const Color COL_STEEL = {88, 88, 82, 255};

static void DrawNail(Vector2 p, float s, Color rust = COL_RUST)
{
    DrawCircleV(Vector2{p.x + 1.5f * s, p.y + 2.0f * s}, 5.8f * s, Color{0, 0, 0, 130});
    DrawCircleV(p, 4.6f * s, rust);
    DrawCircleV(Vector2{p.x - 1.0f * s, p.y - 1.2f * s}, 2.0f * s, Color{195, 138, 82, 230});
    DrawRectangle((int)(p.x - 0.8f * s), (int)(p.y), (int)(1.6f * s) + 1, (int)(3.0f * s), Color{42, 26, 20, 255});
}

// Plain wooden board: a soft brown slab with low-contrast horizontal grain lines.
// No outlines, no nails, no drop shadow.
static void DrawWoodPlank(Rectangle r, unsigned seed, float s, bool hover, bool pressed, float tint = 1.0f, float grainLight = 0.0f)
{
    float dx = pressed ? 1.5f * s : 0.0f;
    float dy = pressed ? 2.0f * s : 0.0f;
    Rectangle b = Rectangle{r.x + dx, r.y + dy, r.width, r.height};
    float hoverMul = hover ? 1.10f : 1.0f;
    Color base = ColScale(Color{84, 57, 37, 255}, tint * hoverMul);
    Color darkLine = ColScale(base, 0.70f);
    Color lightLine = ColScale(base, 1.16f);
    float gl = Clamp01(grainLight);
    Color paleLine = ColMix(base, Color{208, 166, 120, 255}, 0.62f * gl);
    uint32_t st = seed * 7919u + 17u;
    auto rr = [&]() -> float { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (float)(st & 0xFFFF) / 65535.0f; };

    DrawRectangleRec(b, base);
    // soft top and bottom edge grain, same family as the board
    DrawRectangleRec(Rectangle{b.x, b.y, b.width, 2.0f * s}, ColMix(base, lightLine, 0.35f));
    DrawRectangleRec(Rectangle{b.x, b.y + b.height - 2.0f * s, b.width, 2.0f * s}, ColMix(base, darkLine, 0.32f));

    // horizontal grain lines across the whole board
    int lines = 5 + (int)(b.height / (24.0f * s));
    if (lines < 5) lines = 5;
    if (lines > 11) lines = 11;
    for (int i = 0; i < lines; i++)
    {
        float ly = b.y + (float)(i + 1) * b.height / (float)(lines + 1) + (rr() - 0.5f) * 2.2f * s;
        float lx = b.x + 5.0f * s + rr() * fmaxf(1.0f, b.width - 12.0f * s) * 0.18f;
        float lw = fminf(b.width - (lx - b.x) - 5.0f * s, b.width * (0.35f + rr() * 0.52f));
        if (lw < 8.0f * s) lw = fmaxf(4.0f * s, b.width - 10.0f * s);
        bool dark = rr() < 0.58f;
        Color gc;
        if (gl > 0.0f)
        {
            Color lifted = ColMix(dark ? darkLine : lightLine, paleLine, 0.88f);
            gc = Color{lifted.r, lifted.g, lifted.b, (unsigned char)(dark ? 150 : 128)};
        }
        else
        {
            gc = dark ? Color{darkLine.r, darkLine.g, darkLine.b, 105} : Color{lightLine.r, lightLine.g, lightLine.b, 58};
        }
        DrawRectangleRec(Rectangle{lx, ly, lw, (1.0f + rr() * 1.1f) * s}, gc);
        if (rr() < 0.55f)
        {
            float sx = b.x + 6.0f * s + rr() * fmaxf(1.0f, b.width - 14.0f * s) * 0.5f;
            float sw = b.width * (0.12f + rr() * 0.22f);
            if (sx + sw > b.x + b.width - 5.0f * s) sw = b.x + b.width - 5.0f * s - sx;
            Color sc;
            if (gl > 0.0f)
            {
                Color lifted = ColMix(lightLine, paleLine, 0.72f);
                sc = Color{lifted.r, lifted.g, lifted.b, (unsigned char)(dark ? 96 : 112)};
            }
            else
            {
                sc = dark ? Color{lightLine.r, lightLine.g, lightLine.b, 44} : Color{darkLine.r, darkLine.g, darkLine.b, 66};
            }
            DrawRectangleRec(Rectangle{sx, ly + 2.0f * s, sw, 1.0f * s}, sc);
        }
    }
    // one or two low-contrast board seams
    int seams = b.width > 520.0f * s ? 2 : 1;
    Color seamCol = (gl > 0.0f) ? Color{paleLine.r, paleLine.g, paleLine.b, 64} : Color{darkLine.r, darkLine.g, darkLine.b, 46};
    for (int i = 1; i <= seams; i++)
    {
        float sx = b.x + b.width * (float)i / (float)(seams + 1) + (rr() - 0.5f) * 18.0f * s;
        DrawRectangleRec(Rectangle{sx, b.y + 3.0f * s, 1.2f * s, b.height - 6.0f * s}, seamCol);
    }
}

// Plain wooden sign/panel. Kept as a separate helper so the UI uses one wood look.
static void DrawMetalSign(Rectangle r, unsigned seed, float s, float tint = 1.0f)
{
    DrawWoodPlank(r, seed, s, false, false, tint);
}

// Plain wooden plank button with soft low-contrast lettering. Returns true when clicked.
static bool DrawPlankButton(Rectangle r, const std::string &label, unsigned seed, bool enabled = true, float tint = 1.0f, bool metal = false)
{
    Vector2 m = GetMousePosition();
    bool hover = enabled && InRect(r, m);
    bool held = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (metal) DrawMetalSign(r, seed, gUiS, enabled ? tint : 0.62f);
    else DrawWoodPlank(r, seed, gUiS, hover, held, enabled ? tint : 0.62f, 1.0f);
    Color fill = !enabled ? Col(166, 150, 128, 235) : (hover ? Col(248, 232, 206, 255) : Col(226, 208, 180, 255));
    DrawBlockFit(UpperStr(label), r, 4.1f * gUiS, fill, Color{0, 0, 0, 0}, 0.0f, 26.0f * gUiS, Color{0, 0, 0, 0}, 0.0f, 0.92f);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void DrawSignHeader(Rectangle r, const std::string &text, unsigned seed, float px, Color textCol = COL_BONE)
{
    DrawMetalSign(r, seed, gUiS, 0.86f);
    Color fill = Col(234, 218, 190, 255);
    (void)textCol;
    DrawBlockFit(UpperStr(text), r, px, fill, Color{0, 0, 0, 0}, 0.0f, 28.0f * gUiS, Color{0, 0, 0, 0}, 0.0f, 0.95f);
}

// ============================================================================
//  MICRO:BIT-STYLE PROCEDURAL PCM SYNTH (zero audio files)
// ============================================================================

enum WaveType { WAVE_SINE = 0, WAVE_SQUARE, WAVE_SAW, WAVE_TRI, WAVE_NOISE };

struct SynthVoice
{
    bool active;
    int wave;
    float f0, f1;
    float dur, age;
    float gain;
    float phase;
    float attack, release;
    int noiseMode;
};

struct Synth
{
    static const int MAX_VOICES = 28;
    SynthVoice voices[MAX_VOICES];
    uint32_t noiseState;
    AudioStream stream;
    bool audioReady;
    bool streamReady;
    float time;
    float outSample;
    float engineLevel, engineTarget, enginePitch;
    float sirenLevel, sirenTarget;
    float sawLevel, sawTarget;
    float windLevel, windTarget;
    float busPhase, busPhase2, sirenPhase, sawPhase, sawPhase2, windPhase;

    Synth()
    {
        memset(voices, 0, sizeof(voices));
        noiseState = 0xC0FFEE11u;
        audioReady = false;
        streamReady = false;
        time = 0.0f;
        outSample = 0.0f;
        engineLevel = engineTarget = 0.0f;
        enginePitch = 1.0f;
        sirenLevel = sirenTarget = 0.0f;
        sawLevel = sawTarget = 0.0f;
        windLevel = windTarget = 0.0f;
        busPhase = busPhase2 = sirenPhase = sawPhase = sawPhase2 = windPhase = 0.0f;
    }

    static float Wave(int type, float phase, float &noiseOut, uint32_t &ns)
    {
        phase -= floorf(phase);
        switch (type)
        {
            case WAVE_SINE: return sinf(phase * 2.0f * PI_F);
            case WAVE_SQUARE: return phase < 0.5f ? 1.0f : -1.0f;
            case WAVE_SAW: return phase * 2.0f - 1.0f;
            case WAVE_TRI: return 1.0f - 4.0f * fabsf(phase - 0.5f);
            case WAVE_NOISE:
            default:
                ns ^= ns << 13; ns ^= ns >> 17; ns ^= ns << 5;
                return ((float)(ns & 0xFFFF) / 32768.0f) - 1.0f;
        }
    }

    void Init()
    {
        InitAudioDevice();
        audioReady = IsAudioDeviceReady();
        if (!audioReady) return;
        SetAudioStreamBufferSizeDefault(1024);
        stream = LoadAudioStream(44100, 16, 1);
        streamReady = IsAudioStreamValid(stream);
        if (streamReady)
        {
            SetAudioStreamVolume(stream, 0.85f);
            PlayAudioStream(stream);
        }
    }

    void Kick()
    {
        if (streamReady)
        {
            ResumeAudioStream(stream);
            if (!IsAudioStreamPlaying(stream)) PlayAudioStream(stream);
        }
    }

    void Close()
    {
        if (!audioReady) return;
        if (streamReady) UnloadAudioStream(stream);
        CloseAudioDevice();
        audioReady = false;
        streamReady = false;
    }

    void Add(int wave, float f0, float f1, float dur, float gain, float attack = 0.005f, float release = 0.05f)
    {
        for (int i = 0; i < MAX_VOICES; i++)
        {
            if (!voices[i].active)
            {
                SynthVoice &v = voices[i];
                v.active = true;
                v.wave = wave;
                v.f0 = f0; v.f1 = f1;
                v.dur = fmaxf(dur, 0.01f);
                v.age = 0.0f;
                v.gain = gain;
                v.phase = 0.0f;
                v.attack = attack;
                v.release = release;
                return;
            }
        }
    }

    // --- micro:bit style SFX vocabulary ---
    void SfxBlip(int seed)
    {
        float f = 620.0f + (float)(seed % 5) * 46.0f;
        Add(WAVE_SQUARE, f, f * 1.04f, 0.032f, 0.055f, 0.002f, 0.018f);
        Add(WAVE_SINE, f * 2.0f, f * 2.0f, 0.024f, 0.025f, 0.001f, 0.014f);
    }
    void SfxUiClick()
    {
        Add(WAVE_SQUARE, 190.0f, 110.0f, 0.07f, 0.16f, 0.002f, 0.03f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.035f, 0.08f, 0.001f, 0.02f);
    }
    void SfxUiHover() { Add(WAVE_TRI, 430.0f, 470.0f, 0.035f, 0.04f, 0.002f, 0.02f); }
    void SfxTalkBlip(int n) { float f = 330.0f + (float)(n % 4) * 70.0f; Add(WAVE_TRI, f, f * 1.12f, 0.07f, 0.10f, 0.003f, 0.03f); }
    void SfxBusHorn()
    {
        Add(WAVE_SQUARE, 233.0f, 233.0f, 0.55f, 0.14f, 0.01f, 0.12f);
        Add(WAVE_SAW, 311.0f, 311.0f, 0.55f, 0.10f, 0.01f, 0.12f);
    }
    void SfxDoorSlam()
    {
        Add(WAVE_SINE, 150.0f, 34.0f, 0.55f, 0.75f, 0.002f, 0.25f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.28f, 0.42f, 0.001f, 0.20f);
        Add(WAVE_SAW, 300.0f, 95.0f, 0.36f, 0.28f, 0.002f, 0.16f);
        Add(WAVE_SQUARE, 82.0f, 41.0f, 0.30f, 0.22f, 0.002f, 0.14f);
    }
    void SfxPaStatic()
    {
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.18f, 0.18f, 0.002f, 0.08f);
        Add(WAVE_SQUARE, 880.0f, 440.0f, 0.10f, 0.10f, 0.002f, 0.04f);
    }
    void SfxHookRelease()
    {
        Add(WAVE_SAW, 520.0f, 70.0f, 0.28f, 0.26f, 0.002f, 0.12f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.12f, 0.20f, 0.001f, 0.08f);
        Add(WAVE_SINE, 74.0f, 36.0f, 0.45f, 0.25f, 0.004f, 0.2f);
    }
    void SfxSawScream()
    {
        Add(WAVE_SAW, 380.0f, 960.0f, 0.38f, 0.28f, 0.01f, 0.10f);
        Add(WAVE_SQUARE, 190.0f, 480.0f, 0.38f, 0.16f, 0.01f, 0.10f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.24f, 0.14f, 0.002f, 0.10f);
    }
    void SfxPipeWhoosh()
    {
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.20f, 0.20f, 0.02f, 0.14f);
        Add(WAVE_SAW, 140.0f, 62.0f, 0.18f, 0.11f, 0.01f, 0.10f);
    }
    void SfxPipeClang(float pitchMul = 1.0f)
    {
        Add(WAVE_SINE, 440.0f * pitchMul, 418.0f * pitchMul, 0.38f, 0.32f, 0.001f, 0.25f);
        Add(WAVE_SINE, 690.0f * pitchMul, 662.0f * pitchMul, 0.30f, 0.20f, 0.001f, 0.2f);
        Add(WAVE_TRI, 1120.0f * pitchMul, 1050.0f * pitchMul, 0.22f, 0.15f, 0.001f, 0.16f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.06f, 0.25f, 0.001f, 0.04f);
    }
    void SfxGeneratorBreak()
    {
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.55f, 0.50f, 0.001f, 0.38f);
        Add(WAVE_SAW, 210.0f, 38.0f, 0.50f, 0.36f, 0.002f, 0.30f);
        Add(WAVE_SINE, 90.0f, 30.0f, 0.65f, 0.45f, 0.004f, 0.35f);
        Add(WAVE_SQUARE, 880.0f, 180.0f, 0.30f, 0.16f, 0.002f, 0.22f);
    }
    void SfxShieldDown()
    {
        Add(WAVE_SAW, 900.0f, 110.0f, 0.85f, 0.25f, 0.01f, 0.4f);
        Add(WAVE_SQUARE, 450.0f, 55.0f, 0.85f, 0.18f, 0.01f, 0.4f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.55f, 0.20f, 0.02f, 0.35f);
    }
    void SfxChargeTele()
    {
        Add(WAVE_SAW, 90.0f, 420.0f, 0.72f, 0.24f, 0.04f, 0.08f);
        Add(WAVE_SQUARE, 45.0f, 210.0f, 0.72f, 0.13f, 0.04f, 0.08f);
    }
    void SfxChargeLaunch()
    {
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.38f, 0.34f, 0.005f, 0.25f);
        Add(WAVE_SAW, 220.0f, 70.0f, 0.42f, 0.24f, 0.004f, 0.20f);
    }
    void SfxDeath()
    {
        Add(WAVE_SAW, 392.0f, 55.0f, 1.2f, 0.36f, 0.005f, 0.55f);
        Add(WAVE_SQUARE, 196.0f, 28.0f, 1.35f, 0.24f, 0.005f, 0.55f);
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.5f, 0.35f, 0.002f, 0.35f);
        Add(WAVE_SINE, 55.0f, 22.0f, 1.5f, 0.40f, 0.01f, 0.7f);
    }
    void SfxVictory()
    {
        float notes[5] = {261.6f, 329.6f, 392.0f, 523.3f, 783.9f};
        for (int i = 0; i < 5; i++)
            Add(WAVE_SQUARE, notes[i], notes[i], 0.20f, 0.18f, 0.006f, 0.10f);
        Add(WAVE_SINE, 523.3f, 523.3f, 1.3f, 0.20f, 0.02f, 0.7f);
        Add(WAVE_TRI, 783.9f, 783.9f, 1.3f, 0.16f, 0.02f, 0.7f);
    }
    void SfxRespawn()
    {
        Add(WAVE_SINE, 110.0f, 440.0f, 0.35f, 0.22f, 0.01f, 0.12f);
        Add(WAVE_SQUARE, 220.0f, 880.0f, 0.22f, 0.08f, 0.005f, 0.1f);
    }
    void SfxGlassCrash()
    {
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.38f, 0.36f, 0.001f, 0.22f);
        Add(WAVE_SQUARE, 1400.0f, 420.0f, 0.18f, 0.10f, 0.001f, 0.12f);
        Add(WAVE_SAW, 620.0f, 110.0f, 0.22f, 0.14f, 0.001f, 0.12f);
    }
    void SfxSlice()
    {
        Add(WAVE_NOISE, 1.0f, 1.0f, 0.22f, 0.30f, 0.002f, 0.14f);
        Add(WAVE_SAW, 520.0f, 70.0f, 0.28f, 0.22f, 0.002f, 0.15f);
        Add(WAVE_SINE, 92.0f, 30.0f, 0.34f, 0.22f, 0.004f, 0.18f);
    }

    float NextSample()
    {
        float mix = 0.0f;
        // one-shots
        for (int i = 0; i < MAX_VOICES; i++)
        {
            SynthVoice &v = voices[i];
            if (!v.active) continue;
            float t = v.dur > 0.0f ? Clamp01(v.age / v.dur) : 1.0f;
            float freq = v.f0 * powf(fmaxf(v.f1 / fmaxf(v.f0, 1.0f), 0.0001f), t);
            v.phase += freq / 44100.0f;
            float s = Wave(v.wave, v.phase, v.phase, noiseState);
            float env = 1.0f;
            if (v.age < v.attack) env = v.age / fmaxf(v.attack, 0.0001f);
            float rem = v.dur - v.age;
            if (rem < v.release) env *= Clamp01(rem / fmaxf(v.release, 0.0001f));
            mix += s * v.gain * env;
            v.age += 1.0f / 44100.0f;
            if (v.age >= v.dur) v.active = false;
        }
        // continuous layers with smoothed gains
        float k = 1.0f - expf(-1.0f / (44100.0f * 0.12f));
        engineLevel += (engineTarget - engineLevel) * k;
        sirenLevel += (sirenTarget - sirenLevel) * k;
        sawLevel += (sawTarget - sawLevel) * k;
        windLevel += (windTarget - windLevel) * k;

        if (engineLevel > 0.0008f)
        {
            float p = enginePitch;
            busPhase += 43.0f * p / 44100.0f;
            busPhase2 += 21.5f * p / 44100.0f;
            float lfo = 0.72f + 0.28f * sinf(time * 27.0f);
            float e = sinf(busPhase * 2.0f * PI_F) * 0.5f + (busPhase - floorf(busPhase) < 0.5f ? 0.22f : -0.22f) + sinf(busPhase2 * 2.0f * PI_F) * 0.5f;
            noiseState ^= noiseState << 13; noiseState ^= noiseState >> 17; noiseState ^= noiseState << 5;
            float rattle = ((float)(noiseState & 0xFFFF) / 32768.0f - 1.0f) * (0.35f + 0.35f * sinf(time * 51.0f));
            mix += (e * lfo + rattle * 0.45f) * engineLevel * 0.55f;
        }
        if (sirenLevel > 0.0008f)
        {
            float sweep = 0.5f + 0.5f * sinf(time * 2.1f);
            sirenPhase += (430.0f + 390.0f * sweep) / 44100.0f;
            float ph = sirenPhase - floorf(sirenPhase);
            float s = (ph < 0.5f ? 1.0f : -1.0f) * 0.45f + sinf(ph * 2.0f * PI_F) * 0.55f;
            float env = 0.72f + 0.28f * sinf(time * 6.283f * 0.55f);
            mix += s * env * sirenLevel * 0.62f;
        }
        if (sawLevel > 0.0008f)
        {
            float wob = 1.0f + 0.035f * sinf(time * 13.0f);
            sawPhase += 92.0f * wob / 44100.0f;
            sawPhase2 += 184.0f * wob / 44100.0f;
            float a = (sawPhase - floorf(sawPhase)) * 2.0f - 1.0f;
            float b = (sawPhase2 - floorf(sawPhase2) < 0.5f) ? 1.0f : -1.0f;
            float trem = 0.65f + 0.35f * sinf(time * 37.0f);
            mix += (a * 0.55f + b * 0.25f) * trem * sawLevel * 0.58f;
        }
        if (windLevel > 0.0008f)
        {
            noiseState ^= noiseState << 13; noiseState ^= noiseState >> 17; noiseState ^= noiseState << 5;
            float n = ((float)(noiseState & 0xFFFF) / 32768.0f - 1.0f);
            windPhase += (0.4f + 0.25f * sinf(time * 0.31f)) / 44100.0f;
            // crude low-pass: average running sample with noise
            outSample += (n * 0.12f - outSample) * 0.004f;
            mix += (outSample * 4.0f + sinf(windPhase * 2.0f * PI_F) * 0.035f) * windLevel;
        }
        // soft clip
        float clipped = tanhf(mix * 1.25f);
        time += 1.0f / 44100.0f;
        return clipped;
    }

    void Update()
    {
        if (!audioReady || !streamReady) return;
        short buffer[1024];
        for (int pass = 0; pass < 3; pass++)
        {
            if (!IsAudioStreamProcessed(stream)) break;
            for (int i = 0; i < 1024; i++)
            {
                float s = NextSample();
                buffer[i] = (short)(ClampF(s, -1.0f, 1.0f) * 30000.0f);
            }
            UpdateAudioStream(stream, buffer, 1024);
        }
    }
};

static Synth gSynth;

// ============================================================================
//  MESH BUILDER - merges detailed multi-part geometry into a few draw calls
// ============================================================================

struct MeshBuilder
{
    std::vector<float> verts, norms, uvs;
    std::vector<unsigned char> cols;
    std::vector<unsigned short> inds;

    void Reset() { verts.clear(); norms.clear(); uvs.clear(); cols.clear(); inds.clear(); }

    int Vert(Vector3 p, Vector3 n, Color c, float u = 0.0f, float v = 0.0f)
    {
        int i = (int)(verts.size() / 3);
        verts.push_back(p.x); verts.push_back(p.y); verts.push_back(p.z);
        norms.push_back(n.x); norms.push_back(n.y); norms.push_back(n.z);
        uvs.push_back(u); uvs.push_back(v);
        cols.push_back(c.r); cols.push_back(c.g); cols.push_back(c.b); cols.push_back(c.a);
        return i;
    }
    void Tri(int a, int b, int c) { inds.push_back((unsigned short)a); inds.push_back((unsigned short)b); inds.push_back((unsigned short)c); }
    void QuadIdx(int a, int b, int c, int d) { Tri(a, b, c); Tri(a, c, d); }

    void TriFlat(Vector3 a, Vector3 b, Vector3 c, Color col)
    {
        Vector3 n = VNorm(VCross(VSub(b, a), VSub(c, a)));
        int i0 = Vert(a, n, col, 0, 0), i1 = Vert(b, n, col, 1, 0), i2 = Vert(c, n, col, 0.5f, 1);
        Tri(i0, i1, i2);
    }

    void Box(Vector3 cen, Vector3 size, Color col, Vector3 axis = Vector3{0, 1, 0}, float deg = 0.0f)
    {
        Matrix rot = MatrixRotate(axis, deg * DEG2RAD);
        float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
        struct Face { Vector3 n, u, v; float hu, hv; };
        Face faces[6] = {
            {V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), hy, hz},
            {V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, -1), hy, hz},
            {V3(0, 1, 0), V3(0, 0, 1), V3(1, 0, 0), hz, hx},
            {V3(0, -1, 0), V3(0, 0, 1), V3(-1, 0, 0), hz, hx},
            {V3(0, 0, 1), V3(1, 0, 0), V3(0, 1, 0), hx, hy},
            {V3(0, 0, -1), V3(1, 0, 0), V3(0, -1, 0), hx, hy},
        };
        float hn[6] = {hx, hx, hy, hy, hz, hz};
        for (int f = 0; f < 6; f++)
        {
            Vector3 n = VNorm(Vector3Transform(faces[f].n, rot));
            Vector3 u = Vector3Transform(faces[f].u, rot);
            Vector3 v = Vector3Transform(faces[f].v, rot);
            Vector3 nc = VAdd(cen, Vector3Transform(VMul(faces[f].n, hn[f]), rot));
            float hu = faces[f].hu, hv = faces[f].hv;
            Vector3 p0 = VAdd(nc, VAdd(VMul(u, -hu), VMul(v, -hv)));
            Vector3 p1 = VAdd(nc, VAdd(VMul(u, hu), VMul(v, -hv)));
            Vector3 p2 = VAdd(nc, VAdd(VMul(u, hu), VMul(v, hv)));
            Vector3 p3 = VAdd(nc, VAdd(VMul(u, -hu), VMul(v, hv)));
            int i0 = Vert(p0, n, col, 0, 1), i1 = Vert(p1, n, col, 1, 1), i2 = Vert(p2, n, col, 1, 0), i3 = Vert(p3, n, col, 0, 0);
            QuadIdx(i0, i1, i2, i3);
        }
    }

    // Rectangular timber from A to B.
    // Chamfered box: cheaper than a full mesh bevel but catches real specular highlights.
    void BevBox(Vector3 cen, Vector3 size, Color col, float bevel = 0.04f, Vector3 axis = Vector3{0, 1, 0}, float deg = 0.0f)
    {
        float hx = size.x * 0.5f, hy = size.y * 0.5f, hz = size.z * 0.5f;
        float b = fminf(bevel, fminf(hx, fminf(hy, hz)) * 0.42f);
        if (b < 0.004f) { Box(cen, size, col, axis, deg); return; }
        Matrix rot = MatrixRotate(axis, deg * DEG2RAD);
        float ys[4] = {-hy, -hy + b, hy - b, hy};
        float ins[4] = {b, 0.0f, 0.0f, b};
        Vector3 ring[4][4];
        for (int k = 0; k < 4; k++)
        {
            float x = hx - ins[k], z = hz - ins[k];
            ring[k][0] = V3(-x, ys[k], -z);
            ring[k][1] = V3(x, ys[k], -z);
            ring[k][2] = V3(x, ys[k], z);
            ring[k][3] = V3(-x, ys[k], z);
        }
        auto q = [&](Vector3 a, Vector3 c, Vector3 d, Vector3 e, Color cc)
        {
            a = VAdd(cen, Vector3Transform(a, rot));
            c = VAdd(cen, Vector3Transform(c, rot));
            d = VAdd(cen, Vector3Transform(d, rot));
            e = VAdd(cen, Vector3Transform(e, rot));
            Vector3 n = VNorm(VCross(VSub(c, a), VSub(d, a)));
            int i0 = Vert(a, n, cc, 0, 1), i1 = Vert(c, n, cc, 1, 1), i2 = Vert(d, n, cc, 1, 0), i3 = Vert(e, n, cc, 0, 0);
            QuadIdx(i0, i1, i2, i3);
        };
        // top and bottom caps
        q(ring[3][0], ring[3][3], ring[3][2], ring[3][1], col);
        q(ring[0][0], ring[0][1], ring[0][2], ring[0][3], ColScale(col, 0.86f));
        // full sides + bevel strips
        for (int k = 0; k < 3; k++)
        {
            float shade = (k == 0) ? 0.82f : (k == 1 ? 1.0f : 1.08f);
            Color sc = ColScale(col, shade);
            q(ring[k][3], ring[k][2], ring[k + 1][2], ring[k + 1][3], sc); // +Z
            q(ring[k][1], ring[k][0], ring[k + 1][0], ring[k + 1][1], sc); // -Z
            q(ring[k][2], ring[k][1], ring[k + 1][1], ring[k + 1][2], sc); // +X
            q(ring[k][0], ring[k][3], ring[k + 1][3], ring[k + 1][0], sc); // -X
        }
    }

    void Beam(Vector3 a, Vector3 b, float thick, Color col, float depth = -1.0f)
    {
        Vector3 d = VSub(b, a);
        float len = VLen(d);
        if (len < 0.001f) return;
        Vector3 dir = VMul(d, 1.0f / len);
        Vector3 axis = VCross(V3(0, 1, 0), dir);
        float al = VLen(axis);
        float ang = 0.0f;
        if (al < 0.0001f)
        {
            axis = V3(1, 0, 0);
            ang = dir.y > 0.0f ? 0.0f : 180.0f;
        }
        else
        {
            axis = VMul(axis, 1.0f / al);
            ang = acosf(ClampF(dir.y, -1.0f, 1.0f)) * RAD2DEG;
        }
        Box(VMul(VAdd(a, b), 0.5f), V3(thick, len, depth < 0.0f ? thick : depth), col, axis, ang);
    }

    // Tapered cylinder / rod from A (radius r1) to B (radius r2), arbitrary axis.
    void Cyl(Vector3 a, Vector3 b, float r1, float r2, int sides, Color col, bool caps = true)
    {
        Vector3 d = VSub(b, a);
        float L = VLen(d);
        if (L < 0.0005f) return;
        Vector3 dir = VMul(d, 1.0f / L);
        Vector3 ref = fabsf(dir.y) > 0.92f ? V3(1, 0, 0) : V3(0, 1, 0);
        Vector3 u = VNorm(VCross(dir, ref));
        Vector3 v = VCross(dir, u);
        std::vector<int> bot(sides + 1), top(sides + 1);
        for (int i = 0; i <= sides; i++)
        {
            float ang = 2.0f * PI_F * (float)i / (float)sides;
            Vector3 radial = VAdd(VMul(u, cosf(ang)), VMul(v, sinf(ang)));
            Vector3 nr = VNorm(VAdd(VMul(radial, L), VMul(dir, r1 - r2)));
            bot[i] = Vert(VAdd(a, VMul(radial, r1)), nr, col, (float)i / sides, 1.0f);
            top[i] = Vert(VAdd(b, VMul(radial, r2)), nr, col, (float)i / sides, 0.0f);
        }
        for (int i = 0; i < sides; i++) QuadIdx(bot[i], bot[i + 1], top[i + 1], top[i]);
        if (caps)
        {
            int ca = Vert(a, VMul(dir, -1.0f), col), cb = Vert(b, dir, col);
            for (int i = 0; i < sides; i++)
            {
                float a0 = 2.0f * PI_F * (float)i / (float)sides;
                float a1 = 2.0f * PI_F * (float)(i + 1) / (float)sides;
                Vector3 ra0 = VAdd(VMul(u, cosf(a0)), VMul(v, sinf(a0)));
                Vector3 ra1 = VAdd(VMul(u, cosf(a1)), VMul(v, sinf(a1)));
                int b0 = Vert(VAdd(a, VMul(ra0, r1)), VMul(dir, -1.0f), col);
                int b1 = Vert(VAdd(a, VMul(ra1, r1)), VMul(dir, -1.0f), col);
                Tri(ca, b0, b1);
                int t0 = Vert(VAdd(b, VMul(ra0, r2)), dir, col);
                int t1 = Vert(VAdd(b, VMul(ra1, r2)), dir, col);
                Tri(cb, t1, t0);
            }
        }
    }

    void Sphere(Vector3 cen, Vector3 rad, int segs, int rings, Color col)
    {
        int base = (int)(verts.size() / 3);
        for (int i = 0; i <= rings; i++)
        {
            float ph = -PI_F * 0.5f + PI_F * (float)i / (float)rings;
            float cp = cosf(ph), sp = sinf(ph);
            for (int j = 0; j <= segs; j++)
            {
                float la = 2.0f * PI_F * (float)j / (float)segs;
                Vector3 p = V3(cen.x + rad.x * cp * cosf(la), cen.y + rad.y * sp, cen.z + rad.z * cp * sinf(la));
                Vector3 n = VNorm(V3(cp * cosf(la) / fmaxf(rad.x, 0.001f), sp / fmaxf(rad.y, 0.001f), cp * sinf(la) / fmaxf(rad.z, 0.001f)));
                Vert(p, n, col, (float)j / segs, (float)i / rings);
            }
        }
        for (int i = 0; i < rings; i++)
            for (int j = 0; j < segs; j++)
            {
                int a = base + i * (segs + 1) + j;
                int b = a + (segs + 1);
                int c = b + 1;
                int d = a + 1;
                Tri(a, b, d);
                Tri(b, c, d);
            }
    }

    Model Build(Shader shader, Texture2D whiteTex)
    {
        Model m = {0};
        if (inds.empty()) return m;
        Mesh mesh = {0};
        mesh.vertexCount = (int)(verts.size() / 3);
        mesh.triangleCount = (int)(inds.size() / 3);
        mesh.vertices = verts.data();
        mesh.texcoords = uvs.data();
        mesh.normals = norms.data();
        mesh.colors = cols.data();
        mesh.indices = inds.data();
        UploadMesh(&mesh, false);
        m = LoadModelFromMesh(mesh);
        for (int i = 0; i < m.materialCount; i++)
        {
            m.materials[i].shader = shader;
            m.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = whiteTex;
            m.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
        }
        return m;
    }
};

// ============================================================================
//  STATIC FARM / SLAUGHTERHOUSE GEOMETRY (merged into 2 models)
// ============================================================================

static Shader gWorldShader;
static Texture2D gWhiteTex, gGrassTex, gDirtTex, gWoodTex, gConcreteTex, gMetalTex, gClothTex;
static RenderTexture2D gSceneRT;
static Model gFarmModel, gFarmEmModel, gTerrainModel, gRoadModel, gVegModel, gSlaughterModel, gRouteModel, gBusModel, gBusGlassModel, gBusEmModel, gBusWheelModel, gDoorModel, gSawModel;
static Model gDynCube, gDynCyl, gDynSphere;
static Model gChrCube, gChrCyl, gChrSphere; // shared low-poly character primitives (cloth pixel texture)
static MeshBuilder gFarmMB, gFarmEmMB, gTerrainMB, gRoadMB, gVegMB, gSlaughterMB, gRouteMB, gBusMB, gBusGlassMB, gBusEmMB, gBusWheelMB, gDoorMB, gSawMB;

static const float FLOOR_Y = 0.30f;
static const float BARN_X0 = 9.0f, BARN_X1 = 35.0f, BARN_Z0 = -22.0f, BARN_Z1 = -2.0f;
static const float DOOR_L = 19.0f, DOOR_R = 25.0f, DOOR_TOP = 4.75f;
static const Vector3 BUS_PARKED = {20.0f, 0.02f, 27.0f};
static const float TOWN_GATE_X = 2770.0f; // town gate at the east end of the long county road

// Crash obstacles the escape bus can hit (filled while the world is built).
struct BusCircleCol { float x, z, r; };
struct BusRectCol { float x0, x1, z0, z1, margin; };
static std::vector<BusCircleCol> gBusCircles;
static std::vector<BusRectCol> gBusRects;

static float TerrainH(float x, float z)
{
    float base = sinf(x * 0.07f) * cosf(z * 0.065f) * 1.7f + sinf(x * 0.19f + z * 0.13f) * 0.55f + sinf(z * 0.31f - x * 0.08f) * 0.25f;
    base += 1.2f * sinf(x * 0.035f + 1.3f) * sinf(z * 0.04f + 0.4f);
    float h1x = x + 50.0f, h1z = z + 28.0f, h2x = x - 52.0f, h2z = z + 34.0f, h3x = x + 44.0f, h3z = z - 42.0f;
    float hills = 4.2f * expf(-(h1x * h1x + h1z * h1z) / 900.0f) + 3.4f * expf(-(h2x * h2x + h2z * h2z) / 800.0f) + 3.0f * expf(-(h3x * h3x + h3z * h3z) / 1000.0f);
    float h = base + hills;
    float road = 1.0f - SmoothStep(4.2f, 10.5f, fabsf(z - 27.0f));
    float dx = fmaxf(fmaxf(-8.0f - x, 0.0f), x - 38.0f);
    float dz = fmaxf(fmaxf(-28.0f - z, 0.0f), z - 22.0f);
    float yard = 1.0f - SmoothStep(0.0f, 11.0f, sqrtf(dx * dx + dz * dz));
    h *= (1.0f - 0.96f * road) * (1.0f - 0.92f * yard);
    return h;
}

static void AddTerrain(MeshBuilder &mb)
{
    // 2 m cells around the farm, then wider 16 m cells along the long county road east.
    const int NXD = 160, NXC = 167, NX = NXD + NXC, NZ = 84;
    const float X0 = -88.0f, XD = 232.0f, X1 = 2904.0f, Z0 = -76.0f, Z1 = 76.0f;
    float xs[NX + 1];
    for (int i = 0; i <= NXD; i++) xs[i] = LerpF(X0, XD, (float)i / (float)NXD);
    for (int i = NXD + 1; i <= NX; i++) xs[i] = LerpF(XD, X1, (float)(i - NXD) / (float)NXC);
    int base = (int)(mb.verts.size() / 3);
    for (int j = 0; j <= NZ; j++)
    {
        for (int i = 0; i <= NX; i++)
        {
            float x = xs[i];
            float z = LerpF(Z0, Z1, (float)j / NZ);
            float h = TerrainH(x, z);
            float e = 0.55f;
            Vector3 n = VNorm(V3(TerrainH(x - e, z) - TerrainH(x + e, z), 2.0f * e, TerrainH(x, z - e) - TerrainH(x, z + e)));
            float noise = 0.5f + 0.5f * sinf(x * 1.31f + z * 0.7f) * sinf(z * 1.13f - x * 0.41f);
            float noise2 = 0.5f + 0.5f * sinf(x * 0.33f + 2.0f) * cosf(z * 0.29f - 1.0f);
            // vertex tint modulates the tiled grass texture; dry olive patches break up the lawn
            Color grass = ColMix(Col(214, 224, 190), Col(248, 236, 196), noise * 0.62f + noise2 * 0.38f);
            if (noise2 > 0.68f) grass = ColMix(grass, Col(252, 222, 172), 0.38f);
            Color dirt = ColMix(Col(214, 184, 150), Col(244, 212, 176), noise);
            float roadMask = 1.0f - SmoothStep(2.2f, 5.8f, fabsf(z - 27.0f));
            float driveDist = fabsf(x - (22.0f + (z + 1.65f) * 0.092f));
            float driveMask = (z > -2.6f && z < 29.0f) ? (1.0f - SmoothStep(1.5f, 4.2f, driveDist)) : 0.0f;
            roadMask = fmaxf(roadMask, driveMask * 0.88f);
            Color c = ColMix(grass, dirt, roadMask * 0.90f);
            mb.Vert(V3(x, h, z), n, c, (x + 88.0f) * 0.14f, (z + 76.0f) * 0.14f);
        }
    }
    for (int j = 0; j < NZ; j++)
        for (int i = 0; i < NX; i++)
        {
            int a = base + j * (NX + 1) + i;
            int b = a + (NX + 1);
            int c = a + 1;
            int d = b + 1;
            mb.Tri(a, b, c);
            mb.Tri(b, d, c);
        }
}

static void AddRibbon(MeshBuilder &mb, const std::vector<Vector2> &pts, float halfW, Color col, float yOff)
{
    if (pts.size() < 2) return;
    int n = (int)pts.size();
    int base = (int)(mb.verts.size() / 3);
    for (int i = 0; i < n; i++)
    {
        Vector2 p0 = pts[i > 0 ? i - 1 : i];
        Vector2 p1 = pts[i < n - 1 ? i + 1 : i];
        float tx = p1.x - p0.x, tz = p1.y - p0.y;
        float tl = sqrtf(tx * tx + tz * tz);
        if (tl < 0.0001f) { tx = 1.0f; tz = 0.0f; tl = 1.0f; }
        tx /= tl; tz /= tl;
        float sx = -tz, sz = tx; // up x tangent
        float ax = pts[i].x + sx * halfW, az = pts[i].y + sz * halfW;
        float bx = pts[i].x - sx * halfW, bz = pts[i].y - sz * halfW;
        mb.Vert(V3(ax, TerrainH(ax, az) + yOff, az), V3(0, 1, 0), col, 0.0f, (float)i * 0.5f);
        mb.Vert(V3(bx, TerrainH(bx, bz) + yOff, bz), V3(0, 1, 0), col, halfW * 0.62f, (float)i * 0.5f);
    }
    for (int i = 0; i < n - 1; i++)
    {
        int A = base + i * 2;
        int B = A + 1;
        int A2 = A + 2;
        int B2 = A + 3;
        mb.Tri(A, B, A2);
        mb.Tri(B, B2, A2);
    }
}

static void AddFenceLine(MeshBuilder &mb, Vector2 a, Vector2 b, int posts, float height, uint32_t seed, bool missingRails = false)
{
    uint32_t st = seed * 2654435761u + 19u;
    auto rr = [&]() -> float { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (float)(st & 0xFFFF) / 65535.0f; };
    std::vector<Vector3> tops, mids;
    for (int i = 0; i < posts; i++)
    {
        float t = posts > 1 ? (float)i / (float)(posts - 1) : 0.0f;
        float x = LerpF(a.x, b.x, t) + (rr() - 0.5f) * 0.25f;
        float z = LerpF(a.y, b.y, t) + (rr() - 0.5f) * 0.25f;
        float y = TerrainH(x, z);
        float ph = height + (rr() - 0.5f) * 0.35f;
        float tilt = (rr() - 0.5f) * 14.0f;
        Vector3 ax = (i % 2 == 0) ? V3(0, 0, 1) : V3(1, 0, 0);
        Color pc = ColMix(Col(78, 60, 44), Col(104, 82, 58), rr());
        mb.BevBox(V3(x, y + ph * 0.5f, z), V3(0.17f, ph, 0.17f), pc, 0.030f, ax, tilt);
        mb.BevBox(V3(x, y + ph + 0.015f, z), V3(0.22f, 0.055f, 0.22f), ColScale(pc, 1.12f), 0.014f, ax, tilt);
        Vector3 top = V3(x, y + ph - 0.08f, z);
        Vector3 mid = V3(x, y + ph * 0.58f, z);
        tops.push_back(top);
        mids.push_back(mid);
    }
    if (missingRails) return;
    for (int i = 0; i < posts - 1; i++)
    {
        if (rr() < 0.09f) continue;
        Color rc = ColMix(Col(88, 68, 48), Col(112, 88, 60), rr());
        Vector3 tm = VMul(VAdd(tops[i], tops[i + 1]), 0.5f); tm.y -= 0.16f + rr() * 0.16f;
        mb.Beam(tops[i], tm, 0.085f, rc, 0.10f);
        mb.Beam(tm, tops[i + 1], 0.085f, rc, 0.10f);
        Vector3 mm = VMul(VAdd(mids[i], mids[i + 1]), 0.5f); mm.y -= 0.13f + rr() * 0.12f;
        mb.Beam(mids[i], mm, 0.075f, ColScale(rc, 0.88f), 0.09f);
        mb.Beam(mm, mids[i + 1], 0.075f, ColScale(rc, 0.88f), 0.09f);
    }
}

static void AddTree(MeshBuilder &mb, Vector2 p, float scale, uint32_t seed, bool dead)
{
    uint32_t st = seed * 747796405u + 2891336453u;
    auto rr = [&]() -> float { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (float)(st & 0xFFFF) / 65535.0f; };
    float by = TerrainH(p.x, p.y);
    Color bark = Col(54, 43, 35), bark2 = Col(70, 56, 44);
    float leanX = (rr() - 0.5f) * 0.9f * scale, leanZ = (rr() - 0.5f) * 0.7f * scale;
    Vector3 p0 = V3(p.x, by - 0.15f, p.y);
    Vector3 p1 = V3(p.x + leanX * 0.35f, by + 1.5f * scale, p.y + leanZ * 0.35f);
    Vector3 p2 = V3(p.x + leanX * 0.8f, by + 2.8f * scale, p.y + leanZ * 0.8f);
    Vector3 p3 = V3(p.x + leanX * 1.15f, by + 3.9f * scale, p.y + leanZ * 1.1f);
    mb.Cyl(p0, p1, 0.38f * scale, 0.28f * scale, 9, bark);
    mb.Cyl(p1, p2, 0.28f * scale, 0.19f * scale, 8, bark2);
    mb.Cyl(p2, p3, 0.19f * scale, 0.09f * scale, 7, bark);
    for (int b = 0; b < 5; b++)
    {
        float t = 0.42f + 0.14f * (float)b;
        Vector3 start = VLerp(p1, p3, t);
        float ang = (float)b * 1.31f + rr() * 1.1f + seed;
        float bl = (1.3f + rr() * 1.7f) * scale;
        Vector3 end = V3(start.x + cosf(ang) * bl, start.y + (0.5f + rr() * 0.8f) * scale, start.z + sinf(ang) * bl);
        Vector3 mid = VLerp(start, end, 0.52f); mid.y += 0.15f * scale;
        mb.Cyl(start, mid, 0.11f * scale, 0.065f * scale, 6, bark2, false);
        mb.Cyl(mid, end, 0.065f * scale, 0.02f * scale, 5, bark, false);
        if (!dead || rr() < 0.35f)
        {
            Color fc = ColMix(Col(74, 72, 40), Col(116, 88, 46), rr());
            mb.Sphere(V3(end.x, end.y + 0.25f * scale, end.z), V3((0.95f + rr() * 0.5f) * scale, (0.55f + rr() * 0.3f) * scale, (0.9f + rr() * 0.5f) * scale), 7, 5, fc);
            if (rr() < 0.6f)
                mb.Sphere(V3(mid.x + (rr() - 0.5f) * 1.1f * scale, end.y + 0.5f * scale, mid.z + (rr() - 0.5f) * 1.1f * scale), V3(0.8f * scale, 0.5f * scale, 0.85f * scale), 6, 4, ColScale(fc, 0.82f));
        }
    }
}

static void AddWineGrapesVineyard(MeshBuilder &mb)
{
    uint32_t st = 0x51A0F00Du;
    auto rr = [&]() -> float { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (float)(st & 0xFFFF) / 65535.0f; };
    const float postX[4] = {-52.0f, -43.0f, -34.0f, -25.0f};
    for (int row = 0; row < 5; row++)
    {
        float z = 5.0f + (float)row * 3.15f;
        for (int pi = 0; pi < 4; pi++)
        {
            float px = postX[pi] + (rr() - 0.5f) * 0.4f;
            float pz = z + (rr() - 0.5f) * 0.3f;
            float by = TerrainH(px, pz);
            float ph = 1.95f + (rr() - 0.5f) * 0.25f;
            float tilt = (rr() - 0.5f) * 12.0f;
            Color postCol = ColMix(Col(70, 55, 42), Col(98, 78, 56), rr());
            mb.BevBox(V3(px, by + ph * 0.5f, pz), V3(0.16f, ph, 0.16f), postCol, 0.032f, pi % 2 == 0 ? V3(0, 0, 1) : V3(1, 0, 0), tilt);
            mb.BevBox(V3(px, by + ph + 0.02f, pz), V3(0.21f, 0.06f, 0.21f), ColScale(postCol, 1.14f), 0.015f, pi % 2 == 0 ? V3(0, 0, 1) : V3(1, 0, 0), tilt);
            if (pi == 0 || pi == 3)
            {
                float bx = px + (pi == 0 ? 0.72f : -0.72f);
                mb.Beam(V3(px, by + 0.12f, pz), V3(bx, by + ph * 0.72f, pz), 0.060f, ColScale(postCol, 0.84f));
            }
            if (pi > 0)
            {
                float ppx = postX[pi - 1] + (rr() - 0.5f) * 0.3f;
                float ppz = z + (rr() - 0.5f) * 0.3f;
                float pby = TerrainH(ppx, ppz);
                for (int w = 0; w < 2; w++)
                {
                    float wy = 1.78f - (float)w * 0.33f;
                    Vector3 a = V3(ppx, pby + wy, ppz), b = V3(px, by + wy, pz);
                    Vector3 mid = VMul(VAdd(a, b), 0.5f); mid.y -= 0.08f + rr() * 0.06f;
                    mb.Cyl(a, mid, 0.028f, 0.026f, 5, Col(58, 50, 44), false);
                    mb.Cyl(mid, b, 0.026f, 0.028f, 5, Col(58, 50, 44), false);
                }
            }
        }
        for (int vi = 0; vi < 9; vi++)
        {
            float vx = -50.3f + (float)vi * 3.05f + (rr() - 0.5f) * 0.7f;
            float vz = z + (rr() - 0.5f) * 0.35f;
            float by = TerrainH(vx, vz);
            Vector3 b0 = V3(vx, by - 0.05f, vz);
            Vector3 b1 = V3(vx + (rr() - 0.5f) * 0.5f, by + 0.62f, vz + (rr() - 0.5f) * 0.35f);
            Vector3 b2 = V3(vx + (rr() - 0.5f) * 0.95f, by + 1.25f, vz + (rr() - 0.5f) * 0.45f);
            Vector3 b3 = V3(vx + (rr() - 0.5f) * 1.35f, by + 1.72f + (rr() - 0.5f) * 0.15f, vz + (rr() - 0.5f) * 0.4f);
            Color trunk = ColMix(Col(64, 48, 36), Col(88, 66, 46), rr());
            mb.Cyl(b0, b1, 0.13f, 0.09f, 6, trunk);
            mb.Cyl(b1, b2, 0.09f, 0.06f, 6, ColScale(trunk, 0.92f), false);
            mb.Cyl(b2, b3, 0.06f, 0.03f, 5, trunk, false);
            Vector3 sideA = V3(b2.x + (rr() < 0.5f ? -0.85f : 0.85f), by + 1.68f, b2.z + (rr() - 0.5f) * 0.6f);
            mb.Cyl(b2, sideA, 0.055f, 0.022f, 5, trunk, false);
            Color leafA = ColMix(Col(76, 80, 42), Col(122, 92, 48), rr());
            mb.Sphere(V3(b3.x, b3.y + 0.13f, b3.z), V3(0.62f + rr() * 0.25f, 0.32f + rr() * 0.16f, 0.55f + rr() * 0.25f), 7, 5, leafA);
            mb.Sphere(V3(sideA.x, sideA.y + 0.10f, sideA.z), V3(0.5f + rr() * 0.22f, 0.26f + rr() * 0.12f, 0.48f + rr() * 0.2f), 6, 4, ColScale(leafA, 0.84f));
            if (rr() < 0.6f)
                mb.Sphere(V3(b2.x + (rr() - 0.5f) * 0.8f, by + 1.55f, b2.z + (rr() - 0.5f) * 0.55f), V3(0.42f, 0.26f, 0.42f), 6, 4, ColMix(leafA, Col(112, 78, 38), 0.45f));
        }
    }
}

static void AddFarmhouse(MeshBuilder &mb, MeshBuilder &em)
{
    const float x0 = -18.5f, x1 = -9.5f, z0 = 4.5f, z1 = 11.5f, cx = -14.0f, cz = 8.0f;
    // foundation and piers
    mb.Box(V3(cx, 0.36f, cz), V3(9.4f, 0.62f, 7.4f), Col(88, 84, 76));
    for (int i = 0; i < 7; i++)
    {
        float sx = x0 + 0.45f + (float)i * 1.35f;
        Color sc = ColMix(Col(96, 92, 84), Col(74, 70, 64), (float)((i * 37) % 10) / 10.0f);
        mb.Box(V3(sx, 0.24f + 0.08f * (i % 2), z1 + 0.23f), V3(0.72f, 0.34f, 0.12f), sc);
    }
    // horizontal board-and-batten siding
    for (int side = 0; side < 2; side++)
    {
        float zz = side == 0 ? z1 : z0;
        for (int b = 0; b < 9; b++)
        {
            float y = 0.72f + (float)b * 0.265f;
            Color bc = ColMix(Col(104, 80, 56), Col(78, 59, 42), (float)((b * 3 + side) % 5) / 5.0f);
            mb.Box(V3(cx, y, zz + (side == 0 ? 0.03f : -0.03f)), V3(9.08f, 0.245f, 0.13f), bc);
        }
        for (int b = 0; b < 9; b++)
        {
            float y = 0.72f + (float)b * 0.265f;
            Color bc = ColMix(Col(98, 75, 52), Col(72, 55, 40), (float)((b * 2 + side + 1) % 5) / 5.0f);
            mb.Box(V3(x0 - 0.03f, y, cz), V3(0.13f, 0.245f, 7.06f), ColScale(bc, 0.9f));
            mb.Box(V3(x1 + 0.03f, y, cz), V3(0.13f, 0.245f, 7.06f), bc);
        }
    }
    // corner trim
    for (int k = 0; k < 4; k++)
    {
        float px = (k % 2 == 0) ? x0 - 0.09f : x1 + 0.09f;
        float pz = (k < 2) ? z0 - 0.09f : z1 + 0.09f;
        mb.Box(V3(px, 1.82f, pz), V3(0.22f, 2.46f, 0.22f), Col(60, 45, 34));
    }
    // gables
    Color gcol = Col(82, 63, 44);
    mb.TriFlat(V3(x0 - 0.1f, 3.02f, z1 + 0.07f), V3(x1 + 0.1f, 3.02f, z1 + 0.07f), V3(cx, 4.68f, z1 + 0.07f), gcol);
    mb.TriFlat(V3(x1 + 0.1f, 3.02f, z0 - 0.07f), V3(x0 - 0.1f, 3.02f, z0 - 0.07f), V3(cx, 4.68f, z0 - 0.07f), ColScale(gcol, 0.85f));
    for (int b = 0; b < 4; b++)
    {
        float y = 3.12f + (float)b * 0.33f;
        float halfSpan = 4.4f * (1.0f - (y - 3.02f) / 1.66f);
        if (halfSpan > 0.35f) mb.Box(V3(cx, y, z1 + 0.105f), V3(halfSpan * 2.0f, 0.22f, 0.07f), ColScale(gcol, 0.92f + 0.03f * (b % 2)));
    }
    // pitched corrugated roof (ridge along Z)
    float roofAng = atan2f(1.72f, 5.15f) * RAD2DEG;
    float slope = sqrtf(5.15f * 5.15f + 1.72f * 1.72f);
    for (int s = 0; s < 2; s++)
    {
        float sgn = s == 0 ? 1.0f : -1.0f;
        Vector3 rc = V3(cx + sgn * 2.55f, 3.87f, cz);
        mb.Box(rc, V3(slope + 0.25f, 0.15f, 8.7f), s == 0 ? Col(96, 78, 66) : Col(88, 75, 65), V3(0, 0, 1), sgn * roofAng);
        for (int r = -4; r <= 4; r++)
        {
            float lx = (float)r * 0.55f;
            Vector3 off = Vector3RotateByAxisAngle(V3(lx, 0.09f, 0.0f), V3(0, 0, 1), sgn * roofAng * DEG2RAD);
            mb.Box(VAdd(rc, off), V3(0.09f, 0.08f, 8.62f), (r % 2 == 0) ? Col(124, 96, 76) : Col(72, 62, 54), V3(0, 0, 1), sgn * roofAng);
        }
        // rusted roof sheets
        mb.Box(V3(cx + sgn * 3.1f, 3.36f, cz - 2.2f), V3(1.2f, 0.04f, 1.5f), Col(116, 65, 38), V3(0, 0, 1), sgn * roofAng);
        mb.Box(V3(cx + sgn * 1.7f, 4.05f, cz + 2.5f), V3(0.9f, 0.04f, 1.2f), Col(80, 78, 52), V3(0, 0, 1), sgn * roofAng);
    }
    mb.Box(V3(cx, 4.82f, cz), V3(0.32f, 0.18f, 8.82f), Col(66, 50, 42));
    // chimney
    mb.Box(V3(cx - 2.35f, 4.95f, cz + 1.1f), V3(0.78f, 2.65f, 0.78f), Col(86, 82, 76));
    mb.Box(V3(cx - 2.35f, 6.32f, cz + 1.1f), V3(0.95f, 0.15f, 0.95f), Col(58, 56, 54));
    mb.Box(V3(cx - 2.35f, 6.45f, cz + 1.1f), V3(0.52f, 0.16f, 0.52f), Col(22, 20, 20));
    // door and windows
    auto window = [&](float wx, float wy, float ww, float wh, bool boarded)
    {
        mb.Box(V3(wx, wy, z1 + 0.10f), V3(ww, wh, 0.08f), Col(38, 32, 27));
        mb.Box(V3(wx, wy, z1 + 0.14f), V3(ww - 0.18f, wh - 0.18f, 0.05f), Col(16, 24, 28));
        mb.Box(V3(wx, wy, z1 + 0.17f), V3(0.07f, wh - 0.12f, 0.05f), Col(72, 55, 40));
        mb.Box(V3(wx, wy, z1 + 0.17f), V3(ww - 0.12f, 0.07f, 0.05f), Col(72, 55, 40));
        mb.Box(V3(wx, wy - wh * 0.5f - 0.07f, z1 + 0.16f), V3(ww + 0.28f, 0.11f, 0.22f), Col(64, 50, 38));
        if (boarded)
        {
            mb.Box(V3(wx + 0.05f, wy + 0.08f, z1 + 0.22f), V3(ww + 0.3f, 0.16f, 0.06f), Col(112, 86, 58), V3(0, 0, 1), 11.0f);
            mb.Box(V3(wx - 0.04f, wy - 0.22f, z1 + 0.24f), V3(ww + 0.24f, 0.14f, 0.06f), Col(92, 70, 48), V3(0, 0, 1), -7.0f);
        }
    };
    window(cx - 2.65f, 2.08f, 0.95f, 1.15f, false);
    window(cx + 2.65f, 2.08f, 0.95f, 1.15f, true);
    // door
    mb.Box(V3(cx, 1.78f, z1 + 0.11f), V3(1.12f, 2.15f, 0.10f), Col(46, 31, 23));
    mb.Box(V3(cx, 1.78f, z1 + 0.18f), V3(0.88f, 1.92f, 0.07f), Col(63, 43, 29));
    mb.Box(V3(cx - 0.30f, 1.78f, z1 + 0.22f), V3(0.04f, 1.9f, 0.04f), Col(34, 24, 18));
    mb.Box(V3(cx + 0.30f, 1.78f, z1 + 0.22f), V3(0.04f, 1.9f, 0.04f), Col(34, 24, 18));
    mb.Box(V3(cx + 0.30f, 1.72f, z1 + 0.25f), V3(0.12f, 0.12f, 0.08f), Col(152, 124, 68));
    mb.Box(V3(cx, 2.95f, z1 + 0.17f), V3(1.5f, 0.16f, 0.24f), Col(62, 48, 36));
    mb.Box(V3(cx, 0.68f, z1 + 0.17f), V3(1.5f, 0.16f, 0.28f), Col(66, 52, 40));
    // oil lantern by the door (dim warm emissive)
    mb.Box(V3(cx + 0.86f, 2.45f, z1 + 0.20f), V3(0.06f, 0.06f, 0.18f), Col(34, 30, 28));
    em.Box(V3(cx + 0.86f, 2.30f, z1 + 0.27f), V3(0.16f, 0.24f, 0.16f), Col(190, 122, 54));
    mb.Box(V3(cx + 0.86f, 2.44f, z1 + 0.27f), V3(0.22f, 0.05f, 0.22f), Col(34, 30, 28));
    mb.Box(V3(cx + 0.86f, 2.16f, z1 + 0.27f), V3(0.22f, 0.05f, 0.22f), Col(34, 30, 28));
    // porch
    mb.Box(V3(cx, 0.30f, 12.5f), V3(9.0f, 0.20f, 2.45f), Col(78, 60, 44));
    for (int i = 0; i < 9; i++) mb.Box(V3(x0 + 0.5f + (float)i * 1.0f, 0.405f, 12.5f), V3(0.035f, 0.02f, 2.4f), Col(50, 38, 29));
    mb.Box(V3(cx, 0.18f, 13.94f), V3(3.2f, 0.28f, 0.5f), Col(86, 66, 47));
    mb.Box(V3(cx, 0.07f, 14.34f), V3(3.2f, 0.16f, 0.4f), Col(74, 57, 42));
    float postXs[3] = {x0 + 0.18f, cx, x1 - 0.18f};
    for (int i = 0; i < 3; i++)
    {
        mb.BevBox(V3(postXs[i], 1.62f, 13.55f), V3(0.19f, 2.62f, 0.19f), Col(74, 56, 40), 0.035f, i == 1 ? V3(0, 0, 1) : V3(1, 0, 0), (i == 1 ? 3.0f : (i == 0 ? -2.5f : 2.0f)));
        mb.BevBox(V3(postXs[i], 2.97f, 13.55f), V3(0.26f, 0.08f, 0.26f), Col(92, 70, 48), 0.02f);
        mb.Beam(V3(postXs[i], 2.42f, 13.55f), V3(postXs[i] + (i < 1 ? 0.55f : (i > 1 ? -0.55f : 0.45f)), 2.82f, 13.55f), 0.09f, Col(64, 48, 35));
    }
    // porch railing, gap in the middle for steps
    for (int s = 0; s < 2; s++)
    {
        float ax = s == 0 ? x0 + 0.22f : cx + 1.55f;
        float bx = s == 0 ? cx - 1.55f : x1 - 0.22f;
        mb.Beam(V3(ax, 1.38f, 13.55f), V3(bx, 1.38f, 13.55f), 0.10f, Col(82, 62, 44), 0.12f);
        mb.Beam(V3(ax, 0.82f, 13.55f), V3(bx, 0.82f, 13.55f), 0.08f, Col(72, 54, 40), 0.10f);
        int n = 5;
        for (int k = 1; k < n; k++)
        {
            float px = LerpF(ax, bx, (float)k / (float)n);
            mb.Box(V3(px, 1.02f, 13.55f), V3(0.065f, 0.72f, 0.065f), Col(76, 58, 42), V3(0, 0, 1), ((k + s) % 2 == 0 ? 2.0f : -2.5f));
        }
    }
    // porch roof (corrugated, sloping down toward +Z)
    float pAng = atan2f(0.54f, 2.32f) * RAD2DEG;
    float pLen = sqrtf(2.32f * 2.32f + 0.54f * 0.54f);
    mb.Box(V3(cx, 3.02f, 12.72f), V3(9.45f, 0.13f, pLen + 0.12f), Col(92, 76, 66), V3(1, 0, 0), pAng);
    for (int r = -4; r <= 4; r++)
    {
        float lx = (float)r * 1.05f;
        mb.Box(V3(cx + lx, 3.12f, 12.72f), V3(0.085f, 0.07f, pLen + 0.08f), (r % 2 == 0) ? Col(122, 96, 78) : Col(74, 64, 56), V3(1, 0, 0), pAng);
    }
    mb.Box(V3(cx, 2.88f, 13.86f), V3(9.5f, 0.14f, 0.12f), Col(58, 45, 36));
    // gutter and rust drip
    mb.Cyl(V3(x0 - 0.25f, 2.86f, 13.9f), V3(x1 + 0.25f, 2.86f, 13.9f), 0.075f, 0.075f, 7, Col(78, 62, 50));
    mb.Cyl(V3(x1 + 0.25f, 2.84f, 13.9f), V3(x1 + 0.25f, 0.12f, 13.9f), 0.065f, 0.065f, 7, Col(72, 56, 46));
    // porch barrel and crates
    mb.Cyl(V3(cx - 3.1f, 0.42f, 12.25f), V3(cx - 3.1f, 1.22f, 12.25f), 0.34f, 0.32f, 12, Col(78, 58, 40));
    mb.Cyl(V3(cx - 3.1f, 0.52f, 12.25f), V3(cx - 3.1f, 0.60f, 12.25f), 0.355f, 0.355f, 12, Col(44, 40, 38));
    mb.Cyl(V3(cx - 3.1f, 1.06f, 12.25f), V3(cx - 3.1f, 1.14f, 12.25f), 0.35f, 0.35f, 12, Col(44, 40, 38));
    mb.Box(V3(cx + 3.15f, 0.62f, 12.35f), V3(0.68f, 0.62f, 0.68f), Col(86, 66, 46));
    mb.Box(V3(cx + 3.15f, 0.95f, 12.35f), V3(0.74f, 0.08f, 0.74f), Col(102, 78, 54));
    // side lean-to water tank
    mb.Cyl(V3(x1 + 0.95f, 0.45f, 6.0f), V3(x1 + 0.95f, 2.6f, 6.0f), 0.62f, 0.62f, 14, Col(84, 78, 70));
    mb.Cyl(V3(x1 + 0.95f, 0.60f, 6.0f), V3(x1 + 0.95f, 2.44f, 6.0f), 0.64f, 0.64f, 14, Col(74, 52, 38));
    // beveled porch steps, rail caps and stone edging
    for (int k = 0; k < 2; k++)
    {
        mb.BevBox(V3(cx + (k == 0 ? 0.0f : 0.35f), 0.14f - (float)k * 0.06f, 14.5f - (float)k * 0.28f), V3(3.05f, 0.20f, 0.46f), ColMix(Col(112, 108, 100), Col(84, 80, 74), (float)k * 0.4f), 0.045f);
    }
    mb.BevBox(V3(x0 - 0.02f, 0.72f, 13.55f), V3(0.30f, 0.74f, 0.30f), Col(82, 82, 78), 0.06f);
    mb.BevBox(V3(x1 + 0.02f, 0.72f, 13.55f), V3(0.30f, 0.74f, 0.30f), Col(82, 82, 78), 0.06f);
    mb.BevBox(V3(cx, 4.94f, cz), V3(1.25f, 0.16f, 2.9f), Col(72, 58, 46), 0.05f);
}

static void AddSilo(MeshBuilder &mb, Vector2 p, float r, float h, uint32_t seed)
{
    uint32_t st = seed * 2246822519u + 7u;
    auto rr = [&]() -> float { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (float)(st & 0xFFFF) / 65535.0f; };
    float by = TerrainH(p.x, p.y) - 0.05f;
    Color body = ColMix(Col(112, 96, 86), Col(96, 90, 86), rr());
    mb.Cyl(V3(p.x, by, p.y), V3(p.x, by + h, p.y), r, r * 0.97f, 20, body);
    // corrugation ribs
    for (int i = 0; i < 18; i++)
    {
        float a = 2.0f * PI_F * (float)i / 18.0f;
        float px = p.x + cosf(a) * (r + 0.025f), pz = p.y + sinf(a) * (r + 0.025f);
        mb.Box(V3(px, by + h * 0.5f, pz), V3(0.10f, h - 0.1f, 0.10f), (i % 2 == 0) ? Col(128, 108, 94) : Col(86, 76, 70), V3(0, 1, 0), -(a * RAD2DEG));
    }
    // rust bands
    for (int b = 0; b < 5; b++)
    {
        float y = by + 0.55f + (float)b * (h - 1.0f) / 4.0f;
        mb.Cyl(V3(p.x, y, p.y), V3(p.x, y + 0.16f, p.y), r + 0.09f, r + 0.09f, 20, (b % 2 == 0) ? Col(72, 56, 46) : Col(88, 64, 48));
    }
    // dome cap
    mb.Sphere(V3(p.x, by + h, p.y), V3(r * 1.02f, r * 0.55f, r * 1.02f), 16, 7, Col(92, 76, 66));
    mb.Cyl(V3(p.x, by + h + r * 0.48f, p.y), V3(p.x, by + h + r * 0.66f, p.y), 0.20f, 0.12f, 10, Col(64, 52, 44));
    mb.Sphere(V3(p.x, by + h + r * 0.70f, p.y), V3(0.22f, 0.22f, 0.22f), 8, 5, Col(56, 46, 40));
    // ladder on the yard-facing side
    float lz = p.y + r + 0.16f;
    float lx0 = p.x - 0.30f, lx1 = p.x + 0.30f;
    mb.Box(V3(lx0, by + h * 0.5f, lz), V3(0.065f, h, 0.065f), Col(54, 48, 44));
    mb.Box(V3(lx1, by + h * 0.5f, lz), V3(0.065f, h, 0.065f), Col(54, 48, 44));
    int rungs = (int)(h / 0.42f);
    for (int i = 0; i < rungs; i++)
        mb.Box(V3(p.x, by + 0.34f + (float)i * 0.42f, lz), V3(0.64f, 0.055f, 0.055f), Col(68, 60, 52));
    // rust streaks on the barrel
    for (int k = 0; k < 5; k++)
    {
        float a = -PI_F * 0.5f + (rr() - 0.5f) * 2.5f;
        float px = p.x + cosf(a) * (r + 0.06f), pz = p.y + sinf(a) * (r + 0.06f) + r * 0.5f;
        mb.Box(V3(px, by + rr() * h * 0.8f + 0.6f, pz), V3(0.22f + rr() * 0.3f, 1.0f + rr() * 1.7f, 0.05f), Col(112, 62, 38), V3(0, 1, 0), -(a * RAD2DEG));
    }
}

static void AddStaticChainHook(MeshBuilder &mb, Vector3 top, float len, Vector2 swayDir)
{
    Color chainCol = Col(70, 66, 62), hookCol = Col(104, 94, 82);
    Vector3 dir = VNorm(V3(swayDir.x, 0, swayDir.y));
    Vector3 bot = V3(top.x + swayDir.x * 0.05f, top.y - len, top.z + swayDir.y * 0.05f);
    int links = 7;
    for (int i = 0; i < links; i++)
    {
        Vector3 a = VLerp(top, bot, (float)i / (float)links);
        Vector3 b = VLerp(top, bot, (float)(i + 1) / (float)links);
        float r = (i % 2 == 0) ? 0.065f : 0.048f;
        mb.Cyl(a, b, r, r, 5, i % 2 == 0 ? chainCol : Col(92, 86, 78), false);
    }
    Vector3 p1 = VAdd(bot, V3(0, -0.32f, 0));
    Vector3 p2 = VAdd(p1, VMul(dir, 0.26f));
    Vector3 p3 = VAdd(p2, V3(0, 0.30f, 0));
    Vector3 p4 = VAdd(p3, VMul(dir, -0.16f));
    mb.Cyl(bot, p1, 0.07f, 0.07f, 6, hookCol);
    mb.Cyl(p1, p2, 0.075f, 0.068f, 6, hookCol, false);
    mb.Cyl(p2, p3, 0.068f, 0.045f, 6, hookCol, false);
    mb.Cyl(p3, p4, 0.045f, 0.008f, 6, hookCol, false);
}

static void AddDrain(MeshBuilder &mb, float cx, float cz, float length, float width, float rotDeg, int bars)
{
    Vector3 axis = V3(0, 1, 0);
    float rad = rotDeg * DEG2RAD;
    Vector3 along = V3(cosf(rad), 0, sinf(rad));
    mb.Box(V3(cx, FLOOR_Y + 0.008f, cz), V3(length, 0.025f, width), Col(10, 10, 11), axis, rotDeg);
    mb.Box(V3(cx, FLOOR_Y + 0.012f, cz), V3(length + 0.14f, 0.035f, width + 0.14f), Col(62, 62, 60), axis, rotDeg);
    mb.Box(V3(cx, FLOOR_Y + 0.022f, cz), V3(length, 0.03f, width), Col(12, 12, 13), axis, rotDeg);
    for (int i = 0; i < bars; i++)
    {
        float t = ((float)i + 0.5f) / (float)bars - 0.5f;
        Vector3 p = VAdd(V3(cx, FLOOR_Y + 0.035f, cz), VMul(along, t * length));
        mb.Box(p, V3(0.055f, 0.04f, width * 0.92f), Col(76, 78, 78), axis, rotDeg);
    }
}

static void AddSlaughterhouse(MeshBuilder &mb, MeshBuilder &em)
{
    const float cx = 22.0f, cz = -12.0f, wallH = 6.0f, bandY = 1.70f;
    Color concA = Col(94, 94, 88), concB = Col(80, 82, 78), steelA = Col(90, 90, 88), steelB = Col(77, 82, 84), steelC = Col(102, 94, 84);
    // concrete slab and seams
    mb.Box(V3(cx, 0.15f, cz), V3(26.5f, 0.30f, 20.5f), Col(98, 96, 90));
    mb.Box(V3(cx, FLOOR_Y + 0.002f, -8.0f), V3(25.6f, 0.008f, 0.045f), Col(62, 62, 60));
    mb.Box(V3(cx, FLOOR_Y + 0.002f, -16.0f), V3(25.6f, 0.008f, 0.045f), Col(62, 62, 60));
    mb.Box(V3(17.0f, FLOOR_Y + 0.002f, cz), V3(0.045f, 0.008f, 19.6f), Col(62, 62, 60));
    mb.Box(V3(27.0f, FLOOR_Y + 0.002f, cz), V3(0.045f, 0.008f, 19.6f), Col(62, 62, 60));
    // dark stained concrete / old blood patches
    mb.Box(V3(21.4f, FLOOR_Y + 0.003f, -14.0f), V3(4.4f, 0.012f, 2.6f), Col(76, 26, 22));
    mb.Box(V3(21.0f, FLOOR_Y + 0.004f, -13.2f), V3(2.2f, 0.012f, 1.4f), Col(58, 16, 14));
    mb.Box(V3(24.0f, FLOOR_Y + 0.003f, -9.5f), V3(1.3f, 0.012f, 2.4f), Col(70, 22, 18));
    mb.Box(V3(15.0f, FLOOR_Y + 0.003f, -18.0f), V3(2.0f, 0.012f, 1.0f), Col(66, 22, 18));

    // ---- WALLS: lower concrete + upper corrugated rusted steel ----
    auto addWallZ = [&](float xA, float xB, float z, float tone)
    {
        float w = xB - xA, mx = (xA + xB) * 0.5f;
        mb.Box(V3(mx, 0.30f + 0.70f, z), V3(w, 1.40f, 0.36f), ColMix(concA, concB, tone));
        mb.Box(V3(mx, bandY, z), V3(w + 0.06f, 0.16f, 0.44f), Col(62, 62, 59));
        mb.Box(V3(mx, (bandY + wallH) * 0.5f + 0.05f, z), V3(w, wallH - bandY, 0.30f), ColMix(steelA, steelB, tone));
        // raised corrugated ribs on both faces
        for (float x = xA + 0.42f; x < xB - 0.15f; x += 0.74f)
        {
            Color rc = (((int)(x * 10.0f)) % 3 == 0) ? Col(70, 74, 76) : Col(108, 102, 92);
            mb.Box(V3(x, (bandY + wallH) * 0.5f + 0.05f, z + 0.19f), V3(0.09f, wallH - bandY - 0.16f, 0.07f), rc);
            mb.Box(V3(x, (bandY + wallH) * 0.5f + 0.05f, z - 0.19f), V3(0.09f, wallH - bandY - 0.16f, 0.07f), ColScale(rc, 0.9f));
        }
    };
    auto addWallX = [&](float zA, float zB, float x, float tone)
    {
        float d = zB - zA, mz = (zA + zB) * 0.5f;
        mb.Box(V3(x, 0.30f + 0.70f, mz), V3(0.36f, 1.40f, d), ColMix(concA, concB, tone));
        mb.Box(V3(x, bandY, mz), V3(0.44f, 0.16f, d + 0.06f), Col(62, 62, 59));
        mb.Box(V3(x, (bandY + wallH) * 0.5f + 0.05f, mz), V3(0.30f, wallH - bandY, d), ColMix(steelA, steelC, tone));
        for (float z = zA + 0.42f; z < zB - 0.15f; z += 0.74f)
        {
            Color rc = (((int)(z * 10.0f)) % 3 == 0) ? Col(70, 74, 76) : Col(108, 102, 92);
            mb.Box(V3(x + 0.19f, (bandY + wallH) * 0.5f + 0.05f, z), V3(0.07f, wallH - bandY - 0.16f, 0.09f), rc);
            mb.Box(V3(x - 0.19f, (bandY + wallH) * 0.5f + 0.05f, z), V3(0.07f, wallH - bandY - 0.16f, 0.09f), ColScale(rc, 0.88f));
        }
    };
    addWallZ(BARN_X0, DOOR_L - 0.15f, BARN_Z1, 0.15f);
    addWallZ(DOOR_R + 0.15f, BARN_X1, BARN_Z1, 0.55f);
    // lintel over the blast-door opening
    mb.Box(V3(cx, (DOOR_TOP + wallH) * 0.5f, BARN_Z1), V3(DOOR_R - DOOR_L + 0.5f, wallH - DOOR_TOP, 0.32f), Col(84, 86, 86));
    for (float x = DOOR_L + 0.3f; x < DOOR_R - 0.1f; x += 0.66f)
    {
        mb.Box(V3(x, (DOOR_TOP + wallH) * 0.5f, BARN_Z1 + 0.19f), V3(0.09f, wallH - DOOR_TOP - 0.12f, 0.07f), Col(112, 104, 94));
        mb.Box(V3(x, (DOOR_TOP + wallH) * 0.5f, BARN_Z1 - 0.19f), V3(0.09f, wallH - DOOR_TOP - 0.12f, 0.07f), Col(72, 76, 78));
    }
    addWallZ(BARN_X0, BARN_X1, BARN_Z0, 0.35f);
    addWallX(BARN_Z0, BARN_Z1, BARN_X0, 0.25f);
    addWallX(BARN_Z0, BARN_Z1, BARN_X1, 0.65f);

    // rust runs on the outside walls
    for (int i = 0; i < 18; i++)
    {
        float t = (float)i / 17.0f;
        float rx = LerpF(BARN_X0 + 1.0f, BARN_X1 - 1.0f, t);
        if (fabsf(rx - cx) < 3.6f) rx += 4.0f;
        float ry = 4.2f + 0.7f * sinf((float)i * 2.1f);
        mb.Box(V3(rx, ry, BARN_Z1 + 0.215f), V3(0.24f + 0.28f * (0.5f + 0.5f * sinf((float)i * 1.7f)), 1.1f + 1.1f * (0.5f + 0.5f * cosf((float)i * 1.3f)), 0.025f), Col(112, 62, 38));
    }
    for (int i = 0; i < 7; i++)
    {
        float rz = BARN_Z0 + 1.5f + (float)i * 2.6f;
        mb.Box(V3(BARN_X0 - 0.215f, 3.6f + 0.5f * sinf((float)i * 2.0f), rz), V3(0.025f, 1.4f, 0.34f), Col(108, 62, 40));
        mb.Box(V3(BARN_X1 + 0.215f, 4.0f + 0.5f * cosf((float)i * 1.4f), rz + 0.6f), V3(0.025f, 1.6f, 0.40f), Col(104, 60, 38));
    }

    // concrete grade beam / corner pilasters
    float pyl[4][2] = {{BARN_X0 - 0.08f, BARN_Z0 - 0.08f}, {BARN_X1 + 0.08f, BARN_Z0 - 0.08f}, {BARN_X0 - 0.08f, BARN_Z1 + 0.08f}, {BARN_X1 + 0.08f, BARN_Z1 + 0.08f}};
    for (int i = 0; i < 4; i++) mb.Box(V3(pyl[i][0], 3.08f, pyl[i][1]), V3(0.46f, 5.95f, 0.46f), Col(72, 68, 62));

    // ---- ROOF: pitched corrugated steel, ridge along X ----
    const float ridgeY = 8.15f, over = 0.7f;
    float halfW = (BARN_Z1 - BARN_Z0) * 0.5f + over;
    float rise = ridgeY - wallH;
    float rAng = atan2f(rise, halfW) * RAD2DEG;
    float rLen = sqrtf(halfW * halfW + rise * rise);
    for (int s = 0; s < 2; s++)
    {
        float sgn = s == 0 ? 1.0f : -1.0f; // s=0 south slope (+Z, down toward yard)
        float zc = cz + sgn * halfW * 0.5f;
        float yc = (ridgeY + wallH) * 0.5f + 0.10f;
        mb.Box(V3(cx, yc, zc), V3(27.4f, 0.17f, rLen + 0.18f), s == 0 ? Col(96, 78, 70) : Col(86, 74, 68), V3(1, 0, 0), sgn * rAng);
        for (float x = BARN_X0 - 0.55f; x <= BARN_X1 + 0.55f; x += 0.86f)
        {
            Color rc = (((int)(x * 10.0f)) % 4 == 0) ? Col(62, 58, 56) : Col(122, 98, 84);
            mb.Box(V3(x, yc + 0.105f, zc), V3(0.09f, 0.075f, rLen + 0.1f), rc, V3(1, 0, 0), sgn * rAng);
        }
        // rusted roof panel patches
        mb.Box(V3(cx - 7.5f, yc + 0.135f, zc - sgn * 1.7f), V3(3.2f, 0.05f, 1.6f), Col(118, 64, 38), V3(1, 0, 0), sgn * rAng);
        mb.Box(V3(cx + 6.8f, yc + 0.135f, zc + sgn * 1.4f), V3(2.4f, 0.05f, 1.9f), Col(98, 66, 44), V3(1, 0, 0), sgn * rAng);
    }
    mb.Box(V3(cx, ridgeY + 0.11f, cz), V3(27.6f, 0.20f, 0.42f), Col(66, 52, 46));
    // gable end triangles
    mb.TriFlat(V3(BARN_X0, wallH, BARN_Z1 + 0.10f), V3(BARN_X1, wallH, BARN_Z1 + 0.10f), V3(cx, ridgeY - 0.05f, BARN_Z1 + 0.10f), Col(86, 82, 78));
    mb.TriFlat(V3(BARN_X1, wallH, BARN_Z0 - 0.10f), V3(BARN_X0, wallH, BARN_Z0 - 0.10f), V3(cx, ridgeY - 0.05f, BARN_Z0 - 0.10f), Col(78, 76, 74));
    // gable vent slats
    for (int i = 0; i < 4; i++)
    {
        mb.Box(V3(cx, wallH + 0.28f + (float)i * 0.32f, BARN_Z1 + 0.14f), V3(2.7f - (float)i * 0.42f, 0.12f, 0.06f), Col(34, 32, 32));
    }

    // ---- FRONT SIGN BOARD & FRAME ----
    mb.Box(V3(cx, 5.42f, BARN_Z1 + 0.23f), V3(11.0f, 1.02f, 0.12f), Col(48, 46, 44));
    mb.Box(V3(cx, 5.42f, BARN_Z1 + 0.30f), V3(10.6f, 0.74f, 0.04f), Col(60, 54, 48));
    for (int i = 0; i < 6; i++)
    {
        mb.Box(V3(cx - 5.1f + (float)i * 2.04f, 5.42f, BARN_Z1 + 0.34f), V3(0.10f, 0.10f, 0.05f), Col(126, 106, 84));
        mb.Box(V3(cx - 5.1f + (float)i * 2.04f, 5.86f, BARN_Z1 + 0.34f), V3(0.08f, 0.08f, 0.05f), Col(96, 82, 66));
    }
    // blast door frame
    Color frameCol = Col(52, 50, 48);
    mb.Box(V3(DOOR_L - 0.22f, 2.52f, BARN_Z1 + 0.10f), V3(0.34f, 4.55f, 0.62f), frameCol);
    mb.Box(V3(DOOR_R + 0.22f, 2.52f, BARN_Z1 + 0.10f), V3(0.34f, 4.55f, 0.62f), frameCol);
    mb.Box(V3(cx, DOOR_TOP + 0.13f, BARN_Z1 + 0.10f), V3(6.9f, 0.34f, 0.66f), Col(44, 43, 42));
    mb.Box(V3(cx, DOOR_TOP + 0.34f, BARN_Z1 + 0.38f), V3(9.4f, 0.14f, 0.26f), Col(70, 68, 64));
    mb.Box(V3(cx, DOOR_TOP + 0.48f, BARN_Z1 + 0.38f), V3(9.8f, 0.08f, 0.14f), Col(34, 32, 32));
    // hazard stripes on the door jambs
    for (int s = 0; s < 2; s++)
    {
        float fx = s == 0 ? DOOR_L - 0.22f : DOOR_R + 0.22f;
        for (int k = 0; k < 5; k++)
            mb.Box(V3(fx, 0.62f + (float)k * 0.28f, BARN_Z1 + 0.42f), V3(0.32f, 0.14f, 0.03f), (k % 2 == 0) ? Col(190, 152, 38) : Col(24, 22, 20));
    }
    mb.Box(V3(cx, FLOOR_Y + 0.035f, BARN_Z1 + 0.05f), V3(DOOR_R - DOOR_L, 0.035f, 0.42f), Col(64, 66, 66));
    // door warning lamps (emissive cages)
    for (int s = 0; s < 2; s++)
    {
        float lx = s == 0 ? DOOR_L - 0.22f : DOOR_R + 0.22f;
        em.Box(V3(lx, DOOR_TOP - 0.15f, BARN_Z1 + 0.46f), V3(0.20f, 0.16f, 0.08f), Col(230, 92, 36));
    }

    // ---- INTERIOR: concrete pillars, I-beams, pipes, hooks, drains ----
    float pillarPos[4][2] = {{11.6f, -5.6f}, {32.4f, -5.6f}, {11.6f, -18.4f}, {32.4f, -18.4f}};
    for (int i = 0; i < 4; i++)
    {
        mb.Box(V3(pillarPos[i][0], FLOOR_Y + 2.7f, pillarPos[i][1]), V3(0.48f, 5.4f, 0.48f), Col(78, 74, 70));
        mb.Box(V3(pillarPos[i][0], FLOOR_Y + 0.18f, pillarPos[i][1]), V3(0.64f, 0.36f, 0.64f), Col(60, 58, 56));
        for (int k = 0; k < 3; k++)
            mb.Box(V3(pillarPos[i][0], 1.4f + (float)k * 1.4f, pillarPos[i][1] - 0.25f), V3(0.52f, 0.13f, 0.03f), (k % 2 == 0) ? Col(180, 144, 40) : Col(24, 22, 20));
    }
    // overhead I-beams along X
    float beamZ[3] = {-6.7f, -12.0f, -17.3f};
    for (int i = 0; i < 3; i++)
    {
        float z = beamZ[i];
        mb.Box(V3(cx, 5.37f, z), V3(25.5f, 0.10f, 0.30f), Col(48, 46, 46));
        mb.Box(V3(cx, 5.59f, z), V3(25.5f, 0.36f, 0.10f), Col(58, 54, 52));
        mb.Box(V3(cx, 5.80f, z), V3(25.5f, 0.10f, 0.30f), Col(48, 46, 46));
    }
    // cross I-beams along Z
    float beamX[5] = {12.2f, 16.9f, 22.0f, 27.1f, 31.8f};
    for (int i = 0; i < 5; i++)
    {
        float x = beamX[i];
        mb.Box(V3(x, 5.86f, cz), V3(0.24f, 0.08f, 19.4f), Col(44, 43, 43));
        mb.Box(V3(x, 6.02f, cz), V3(0.08f, 0.26f, 19.4f), Col(54, 51, 50));
        mb.Box(V3(x, 6.18f, cz), V3(0.24f, 0.08f, 19.4f), Col(44, 43, 43));
    }
    // static hanging meat hooks and chains
    AddStaticChainHook(mb, V3(11.0f, 5.36f, -8.4f), 1.75f, V2(0.4f, 0.2f));
    AddStaticChainHook(mb, V3(33.0f, 5.36f, -15.6f), 2.15f, V2(-0.4f, 0.1f));
    AddStaticChainHook(mb, V3(12.4f, 5.36f, -16.2f), 1.35f, V2(0.1f, 0.5f));
    AddStaticChainHook(mb, V3(31.5f, 5.36f, -19.0f), 1.9f, V2(-0.25f, -0.4f));
    AddStaticChainHook(mb, V3(22.0f, 5.36f, -20.4f), 2.3f, V2(0.25f, 0.15f));
    AddStaticChainHook(mb, V3(17.2f, 5.36f, -19.0f), 1.45f, V2(0.45f, -0.1f));
    AddStaticChainHook(mb, V3(27.0f, 5.36f, -19.2f), 1.65f, V2(-0.35f, -0.2f));
    // conduits and pipes
    mb.Cyl(V3(9.7f, 4.92f, -21.3f), V3(34.3f, 4.92f, -21.3f), 0.085f, 0.085f, 8, Col(72, 64, 58));
    mb.Cyl(V3(9.7f, 2.55f, -21.45f), V3(34.3f, 2.55f, -21.45f), 0.075f, 0.075f, 8, Col(88, 70, 56));
    mb.Cyl(V3(9.7f, 2.82f, -21.45f), V3(26.0f, 2.82f, -21.45f), 0.045f, 0.045f, 6, Col(62, 66, 68));
    mb.Cyl(V3(9.72f, 4.92f, -21.3f), V3(9.72f, 0.5f, -21.3f), 0.085f, 0.085f, 8, Col(72, 64, 58));
    mb.Cyl(V3(34.3f, 4.92f, -21.3f), V3(34.3f, 0.5f, -21.3f), 0.085f, 0.085f, 8, Col(72, 64, 58));
    // breaker boxes + electric panel
    mb.Box(V3(31.2f, 3.1f, -21.62f), V3(1.35f, 1.55f, 0.18f), Col(56, 58, 56));
    mb.Box(V3(31.2f, 3.1f, -21.52f), V3(1.1f, 1.25f, 0.06f), Col(38, 40, 40));
    mb.Box(V3(30.8f, 3.38f, -21.46f), V3(0.22f, 0.28f, 0.05f), Col(180, 150, 40));
    em.Box(V3(31.64f, 3.38f, -21.46f), V3(0.10f, 0.10f, 0.05f), Col(220, 62, 32));
    mb.Box(V3(12.6f, 3.45f, -21.62f), V3(1.0f, 1.1f, 0.16f), Col(62, 60, 56));
    // wall window slits (dark, barred) - west wall
    for (int i = 0; i < 2; i++)
    {
        float wz = -7.2f - (float)i * 8.5f;
        mb.Box(V3(BARN_X0 + 0.18f, 4.45f, wz), V3(0.05f, 0.95f, 2.2f), Col(22, 31, 35));
        for (int k = 0; k < 4; k++) mb.Box(V3(BARN_X0 + 0.22f, 4.45f, wz - 0.82f + (float)k * 0.55f), V3(0.06f, 1.05f, 0.07f), Col(42, 42, 42));
        mb.Box(V3(BARN_X0 + 0.22f, 4.45f, wz), V3(0.06f, 0.07f, 2.3f), Col(42, 42, 42));
    }
    // saw track grooves
    mb.Box(V3(22.0f, FLOOR_Y + 0.012f, -11.2f), V3(18.2f, 0.02f, 0.20f), Col(26, 24, 24));
    mb.Box(V3(17.0f, FLOOR_Y + 0.012f, -12.0f), V3(0.20f, 0.02f, 13.0f), Col(26, 24, 24));
    // floor drains
    AddDrain(mb, 21.9f, -6.2f, 2.6f, 0.52f, 0.0f, 10);
    AddDrain(mb, 21.9f, -15.6f, 2.8f, 0.52f, 0.0f, 11);
    AddDrain(mb, 12.8f, -12.2f, 2.6f, 0.46f, 90.0f, 9);
    AddDrain(mb, 31.2f, -12.2f, 2.6f, 0.46f, 90.0f, 9);
    // oil drums and pallets outside, left of the doors
    for (int i = 0; i < 2; i++)
    {
        float dx = 12.2f + (float)i * 1.05f, dz = 0.6f - (float)i * 0.55f, by = TerrainH(dx, dz);
        Color dc = i == 0 ? Col(84, 52, 42) : Col(62, 72, 74);
        mb.Cyl(V3(dx, by, dz), V3(dx, by + 0.92f, dz), 0.43f, 0.43f, 12, dc);
        mb.Cyl(V3(dx, by + 0.14f, dz), V3(dx, by + 0.21f, dz), 0.445f, 0.445f, 12, Col(38, 34, 32));
        mb.Cyl(V3(dx, by + 0.68f, dz), V3(dx, by + 0.75f, dz), 0.445f, 0.445f, 12, Col(38, 34, 32));
    }
    // pallet and crates near the barn corner
    mb.Box(V3(32.8f, TerrainH(32.8f, 1.2f) + 0.10f, 1.2f), V3(1.9f, 0.16f, 1.4f), Col(86, 66, 46), V3(0, 1, 0), 12.0f);
    mb.Box(V3(32.4f, TerrainH(32.4f, 1.2f) + 0.56f, 1.3f), V3(0.9f, 0.78f, 0.9f), Col(94, 72, 50), V3(0, 1, 0), 8.0f);
    mb.Box(V3(33.45f, TerrainH(33.45f, 1.1f) + 0.46f, 1.1f), V3(0.72f, 0.58f, 0.72f), Col(78, 60, 44), V3(0, 1, 0), -6.0f);
    // static lamp fixtures (dark bases) at beacon points
    Vector3 lamps[4] = {V3(12.3f, 4.95f, -13.5f), V3(31.7f, 4.95f, -8.5f), V3(22.0f, 5.05f, -16.0f), V3(22.0f, 4.82f, -4.5f)};
    for (int i = 0; i < 4; i++)
    {
        mb.Cyl(V3(lamps[i].x, lamps[i].y + 0.16f, lamps[i].z), V3(lamps[i].x, lamps[i].y + 0.62f, lamps[i].z), 0.035f, 0.035f, 6, Col(30, 28, 28));
        mb.Cyl(V3(lamps[i].x, lamps[i].y + 0.16f, lamps[i].z), V3(lamps[i].x, lamps[i].y + 0.24f, lamps[i].z), 0.30f, 0.24f, 10, Col(34, 32, 32));
        for (int k = 0; k < 4; k++)
        {
            float a = PI_F * 0.25f + (float)k * PI_F * 0.5f;
            mb.Cyl(V3(lamps[i].x + cosf(a) * 0.25f, lamps[i].y - 0.14f, lamps[i].z + sinf(a) * 0.25f), V3(lamps[i].x + cosf(a) * 0.25f, lamps[i].y + 0.16f, lamps[i].z + sinf(a) * 0.25f), 0.022f, 0.022f, 5, Col(34, 32, 32), false);
        }
    }
    // heavy beveled processing machinery and conveyor rollers
    mb.BevBox(V3(15.0f, FLOOR_Y + 0.75f, -10.4f), V3(2.4f, 1.50f, 1.50f), Col(84, 86, 86), 0.10f);
    mb.BevBox(V3(15.0f, FLOOR_Y + 1.58f, -10.4f), V3(2.0f, 0.22f, 1.2f), Col(104, 104, 98), 0.06f);
    mb.BevBox(V3(29.2f, FLOOR_Y + 0.80f, -17.2f), V3(2.8f, 1.60f, 1.70f), Col(78, 82, 84), 0.10f);
    mb.BevBox(V3(29.2f, FLOOR_Y + 1.68f, -17.2f), V3(2.3f, 0.22f, 1.3f), Col(100, 98, 92), 0.06f);
    mb.BevBox(V3(19.0f, FLOOR_Y + 0.55f, -17.5f), V3(1.8f, 1.10f, 1.30f), Col(88, 84, 78), 0.09f);
    for (int k = 0; k < 4; k++)
        mb.Cyl(V3(13.95f + (float)k * 0.72f, FLOOR_Y + 1.72f, -10.4f), V3(13.95f + (float)k * 0.72f, FLOOR_Y + 1.92f, -10.4f), 0.15f, 0.15f, 10, Col(116, 102, 84));
    for (int i = 0; i < 4; i++)
        mb.BevBox(V3(pyl[i][0], 0.48f, pyl[i][1]), V3(0.70f, 0.96f, 0.70f), Col(86, 82, 76), 0.08f);
}

struct WorldLocs
{
    int mode, time, emissive, alpha, redAlert, rain, death, damage, flash, wetness, shine, fogDensity, beaconPower, uvScale;
    int sunDir, sunColor, ambient, camPos, fogColor, beacons, beaconColor, resolution;
};
static WorldLocs gLocs;

static void AssignWorldMaterial(Model &m, Texture2D tex)
{
    for (int i = 0; i < m.materialCount; i++)
    {
        m.materials[i].shader = gWorldShader;
        m.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
        m.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    }
}

static inline uint32_t PixelHash(int x, int y, uint32_t seed)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static inline float PixelRand(int x, int y, uint32_t seed)
{
    return (float)(PixelHash(x, y, seed) & 0xFFFFu) / 65535.0f;
}

// Crisp hand-painted pixel surfaces (GTA III / PS2 style): 128x128 (cloth 64x64), nearest filtering.
// kind 0 grass, 1 dirt/asphalt grit, 2 wood planks, 3 brick + mortar, 4 riveted metal, 5 woven cloth
static Texture2D MakeProceduralSurface(int kind)
{
    const int S = (kind == 5) ? 64 : 128;
    Image img = GenImageColor(S, S, BLACK);
    Color *px = (Color *)img.data;
    for (int y = 0; y < S; y++)
    {
        for (int x = 0; x < S; x++)
        {
            float r1 = PixelRand(x, y, 17u + (uint32_t)kind * 31u);
            float r2 = PixelRand(x, y, 91u + (uint32_t)kind * 57u);
            Color out;
            if (kind == 0)
            {
                // grass: chunky 4px clumps, dry yellow patches, dark blade pixels
                float clump = PixelRand(x / 4, y / 4, 5u);
                float patch = PixelRand(x / 16, y / 16, 9u);
                float micro = PixelRand(x / 2, y / 2, 13u);
                out = ColMix(Col(62, 86, 40), Col(108, 128, 58), clump * 0.6f + micro * 0.4f);
                if (patch > 0.60f) out = ColMix(out, Col(152, 136, 70), (patch - 0.60f) * 1.6f);
                if (r1 < 0.10f) out = ColScale(out, 0.70f);
                else if (r1 > 0.93f) out = ColMix(out, Col(140, 154, 80), 0.6f);
            }
            else if (kind == 1)
            {
                // packed dirt and grit with pebbles, cracks and dark grains
                float grit = PixelRand(x / 2, y / 2, 23u);
                out = ColMix(Col(104, 82, 60), Col(150, 120, 88), r1 * 0.55f + grit * 0.45f);
                if (r2 < 0.07f) out = ColMix(out, Col(192, 174, 148), 0.55f);
                else if (r2 > 0.94f) out = ColScale(out, 0.62f);
                if (((x + y * 3) % 41) < 1 && r1 < 0.45f) out = ColScale(out, 0.66f);
            }
            else if (kind == 2)
            {
                // weathered wood planks: four 32px boards with grain, gaps and nail heads
                int board = y / 32;
                int by = y % 32;
                float grain = PixelRand(x / 3, y + board * 13, 41u + (uint32_t)board * 7u);
                float streak = 0.5f + 0.5f * sinf((float)x * 0.22f + (float)board * 2.1f + grain * 3.0f);
                out = ColMix(Col(58, 40, 26), Col(116, 84, 54), Clamp01(streak * 0.55f + grain * 0.45f));
                if (grain > 0.82f) out = ColMix(out, Col(154, 118, 78), 0.45f);
                if (by == 0 || by == 31) out = ColScale(out, 0.26f);
                if (by == 1) out = ColMix(out, Col(150, 116, 78), 0.35f);
                if ((x == 4 || x == 5 || x == S - 5 || x == S - 6) && (by == 8 || by == 24)) out = Col(178, 166, 140);
                if (((x + board * 53) % 61) < 2) out = ColScale(out, 0.72f);
            }
            else if (kind == 3)
            {
                // worn red-brown brick in running bond with grey mortar and soot
                int course = y / 16;
                int bx = (x + (course % 2) * 16) % 32;
                int byy = y % 16;
                if (byy < 2 || bx < 2)
                {
                    out = ColMix(Col(126, 120, 108), Col(156, 150, 136), r1);
                }
                else
                {
                    float bshade = PixelRand((x + (course % 2) * 16) / 32, course, 63u);
                    out = ColMix(Col(112, 58, 42), Col(146, 82, 58), bshade);
                    out = ColScale(out, 0.86f + r1 * 0.22f);
                    if (byy == 2) out = ColScale(out, 0.80f);
                    if (byy == 15) out = ColMix(out, Col(60, 44, 36), 0.55f);
                    if (r2 > 0.90f) out = ColMix(out, Col(74, 64, 54), 0.5f);
                }
            }
            else if (kind == 4)
            {
                // riveted painted steel: panel seams, rivets, rust blooms and scratches
                float grime = PixelRand(x / 2, y / 2, 37u);
                out = ColMix(Col(134, 130, 120), Col(196, 190, 172), grime * 0.5f + r1 * 0.5f);
                if (x % 32 == 0 || x % 32 == 31 || y % 32 == 0 || y % 32 == 31) out = ColMix(out, Col(58, 54, 48), 0.70f);
                int rx = x % 32, ry = y % 32;
                if ((rx == 3 || rx == 28) && (ry == 3 || ry == 28)) out = Col(102, 98, 90);
                float rust = PixelRand(x / 8, y / 8, 77u);
                if (rust > 0.70f) out = ColMix(out, Col(128, 68, 38), (rust - 0.70f) * 1.5f * (0.5f + r1 * 0.5f));
                if (r2 > 0.965f) out = ColMix(out, Col(214, 208, 190), 0.55f);
            }
            else
            {
                // woven cloth: 2px weave, stitched seam and grime (tinted per character part)
                float weave = (((x / 2) + (y / 2)) % 2 == 0) ? 0.0f : 1.0f;
                float thread = PixelRand(x / 2, y, 51u);
                out = ColMix(Col(176, 176, 176), Col(250, 250, 250), weave * 0.45f + thread * 0.35f + r1 * 0.2f);
                if (x == 31 || x == 32) out = ColScale(out, (y % 6 < 3) ? 0.62f : 0.86f);
                if (y == 0 || y == S - 1) out = ColScale(out, 0.55f);
                if (r2 > 0.93f) out = ColMix(out, Col(84, 78, 70), 0.5f);
            }
            px[y * S + x] = out;
        }
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    SetTextureFilter(t, TEXTURE_FILTER_POINT); // razor-sharp pixels, no bilinear blur
    return t;
}

static void BuildFarm()
{
    gFarmMB.Reset();
    gFarmEmMB.Reset();
    gTerrainMB.Reset();
    gRoadMB.Reset();
    gVegMB.Reset();
    gSlaughterMB.Reset();
    gRouteMB.Reset();
    gBusCircles.clear();
    gBusRects.clear();
    AddTerrain(gTerrainMB);

    // dirt road and tire ruts: runs all the way east to the far town
    std::vector<Vector2> road, rutA, rutB;
    for (float x = -86.0f; x <= 2820.01f; x += 12.0f)
    {
        road.push_back(Vector2{x, 27.0f});
        rutA.push_back(Vector2{x, 26.05f});
        rutB.push_back(Vector2{x, 27.95f});
    }
    AddRibbon(gRoadMB, road, 3.0f, Col(255, 246, 232), 0.045f);
    AddRibbon(gRoadMB, rutA, 0.34f, Col(186, 166, 148), 0.060f);
    AddRibbon(gRoadMB, rutB, 0.34f, Col(186, 166, 148), 0.060f);
    std::vector<Vector2> drive = {{24.6f, 26.6f}, {24.1f, 22.0f}, {23.1f, 17.0f}, {22.3f, 11.0f}, {22.0f, 5.0f}, {22.0f, -1.65f}};
    AddRibbon(gRoadMB, drive, 2.55f, Col(250, 240, 226), 0.050f);
    std::vector<Vector2> driveRutA = {{23.1f, 26.4f}, {22.8f, 20.0f}, {22.1f, 12.0f}, {21.2f, 4.0f}, {21.2f, -1.5f}};
    std::vector<Vector2> driveRutB = {{25.4f, 26.4f}, {25.0f, 20.0f}, {24.1f, 12.0f}, {22.8f, 4.0f}, {22.8f, -1.5f}};
    AddRibbon(gRoadMB, driveRutA, 0.30f, Col(176, 156, 138), 0.064f);
    AddRibbon(gRoadMB, driveRutB, 0.30f, Col(176, 156, 138), 0.064f);

    AddWineGrapesVineyard(gFarmMB);
    AddFarmhouse(gFarmMB, gFarmEmMB);
    AddSilo(gFarmMB, V2(1.2f, -3.2f), 2.0f, 5.3f, 11u);
    AddSilo(gFarmMB, V2(5.6f, -7.2f), 1.55f, 6.1f, 29u);
    AddSlaughterhouse(gSlaughterMB, gFarmEmMB);
    gBusCircles.push_back(BusCircleCol{1.2f, -3.2f, 2.1f});
    gBusCircles.push_back(BusCircleCol{5.6f, -7.2f, 1.7f});
    gBusRects.push_back(BusRectCol{8.55f, 35.45f, -22.45f, -1.65f, 2.5f});   // slaughterhouse
    gBusRects.push_back(BusRectCol{-18.95f, -9.05f, 4.2f, 13.85f, 2.5f});   // farmhouse

    // sagging fences
    AddFenceLine(gFarmMB, V2(-63.0f, 31.6f), V2(-4.0f, 31.6f), 16, 1.15f, 101u);
    AddFenceLine(gFarmMB, V2(33.0f, 31.6f), V2(65.0f, 31.4f), 9, 1.10f, 102u);
    AddFenceLine(gFarmMB, V2(-65.0f, 22.6f), V2(-21.0f, 22.6f), 13, 1.18f, 103u);
    AddFenceLine(gFarmMB, V2(39.0f, 22.6f), V2(65.0f, 22.8f), 8, 1.08f, 104u);
    AddFenceLine(gFarmMB, V2(-54.2f, 20.8f), V2(-23.0f, 20.8f), 10, 1.10f, 105u);
    AddFenceLine(gFarmMB, V2(-55.0f, 3.2f), V2(-54.0f, 20.0f), 6, 1.02f, 106u);
    AddFenceLine(gFarmMB, V2(-56.0f, 34.4f), V2(-28.0f, 35.2f), 8, 1.05f, 107u, true);

    // gnarled valley oaks around the edges (foliage model gets the grass/foliage tile)
    auto farmOak = [&](float tx, float tz, float sc, uint32_t seed, bool dead)
    {
        AddTree(gVegMB, V2(tx, tz), sc, seed, dead);
        gBusCircles.push_back(BusCircleCol{tx, tz, 0.42f * sc});
    };
    farmOak(-62.0f, 8.0f, 1.35f, 201u, false);
    farmOak(-46.0f, -11.0f, 1.20f, 202u, true);
    farmOak(-66.0f, -26.0f, 1.45f, 203u, false);
    farmOak(-36.0f, 37.0f, 1.25f, 204u, true);
    farmOak(48.0f, 35.0f, 1.30f, 205u, false);
    farmOak(45.0f, -31.0f, 1.25f, 206u, true);
    farmOak(62.0f, -7.0f, 1.35f, 207u, false);
    farmOak(30.0f, -35.0f, 1.15f, 208u, true);
    farmOak(-22.0f, -28.0f, 1.10f, 209u, false);

    // scrub, rocks and dry bushes outside the yard
    uint32_t st = 0x0A11CE55u;
    auto rr = [&]() -> float { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return (float)(st & 0xFFFF) / 65535.0f; };
    for (int i = 0; i < 34; i++)
    {
        float x = -72.0f + rr() * 144.0f, z = -44.0f + rr() * 86.0f;
        if (fabsf(z - 27.0f) < 7.5f) continue;
        if (x > -24.0f && x < 40.0f && z > -27.0f && z < 22.0f) continue;
        float y = TerrainH(x, z);
        float s = 0.35f + rr() * 0.65f;
        if (i % 3 == 0)
            gVegMB.Sphere(V3(x, y + s * 0.22f, z), V3(s * 1.2f, s * 0.55f, s), 6, 4, ColMix(Col(140, 140, 132), Col(100, 98, 92), rr()));
        else
            gVegMB.Sphere(V3(x, y + s * 0.28f, z), V3(s * 1.25f, s * 0.62f, s * 1.05f), 7, 4, ColMix(Col(150, 166, 96), Col(206, 184, 118), rr()));
    }

    // ---- LONG ROAD EAST: the town is far away, with landmarks along the way ----
    {
        // telephone poles and wires along the south verge for the whole route
        for (float px = 48.0f; px <= TOWN_GATE_X - 26.0f; px += 42.0f)
        {
            float pz = 21.3f;
            float gy = TerrainH(px, pz);
            gRouteMB.Cyl(V3(px, gy - 0.2f, pz), V3(px, gy + 7.4f, pz), 0.17f, 0.12f, 7, Col(62, 48, 36));
            gRouteMB.Box(V3(px, gy + 6.8f, pz), V3(0.15f, 0.15f, 2.1f), Col(70, 54, 40));
            for (int k = -1; k <= 1; k++)
                gRouteMB.Cyl(V3(px, gy + 6.85f, pz + (float)k * 0.85f), V3(px, gy + 7.08f, pz + (float)k * 0.85f), 0.06f, 0.045f, 6, Col(190, 182, 162));
            if (px > 49.0f)
            {
                float qx = px - 42.0f;
                float qy = TerrainH(qx, pz) + 7.04f;
                for (int k = -1; k <= 1; k++)
                    gRouteMB.Beam(V3(qx, qy, pz + (float)k * 0.85f), V3(px, gy + 7.04f, pz + (float)k * 0.85f), 0.028f, Col(40, 38, 36));
            }
            gBusCircles.push_back(BusCircleCol{px, pz, 0.30f});
        }
        // fence runs on both sides of the long road
        AddFenceLine(gRouteMB, V2(67.0f, 31.6f), V2(118.0f, 31.6f), 13, 1.12f, 121u);
        AddFenceLine(gRouteMB, V2(132.0f, 31.6f), V2(180.0f, 31.6f), 12, 1.10f, 122u);
        AddFenceLine(gRouteMB, V2(67.0f, 22.6f), V2(100.0f, 22.6f), 9, 1.10f, 123u);
        AddFenceLine(gRouteMB, V2(118.0f, 22.7f), V2(150.0f, 22.7f), 8, 1.08f, 124u);
        AddFenceLine(gRouteMB, V2(160.0f, 22.8f), V2(178.0f, 22.9f), 5, 1.08f, 125u);
        // oak trees on the way
        auto routeOak = [&](float tx, float tz, float sc, uint32_t seed, bool dead)
        {
            AddTree(gVegMB, V2(tx, tz), sc, seed, dead);
            gBusCircles.push_back(BusCircleCol{tx, tz, 0.42f * sc});
        };
        routeOak(54.0f, 44.0f, 1.2f, 301u, false);
        routeOak(66.0f, 12.5f, 1.15f, 302u, true);
        routeOak(92.0f, 12.5f, 1.2f, 303u, false);
        routeOak(100.0f, 44.0f, 1.25f, 304u, false);
        routeOak(124.0f, 12.5f, 1.2f, 305u, false);
        routeOak(138.0f, 42.0f, 1.3f, 306u, false);
        routeOak(150.0f, 14.0f, 1.15f, 307u, true);
        routeOak(172.0f, 42.0f, 1.25f, 308u, false);
        routeOak(118.0f, 36.5f, 1.2f, 309u, false);
        routeOak(146.0f, 46.0f, 1.25f, 310u, true);
        routeOak(128.0f, 44.0f, 1.15f, 311u, false);
        routeOak(182.0f, 13.0f, 1.2f, 312u, false);
        // fences lining the long road east in runs with gaps
        uint32_t fseed = 400u;
        for (float fx = 196.0f; fx < TOWN_GATE_X - 40.0f; fx += 86.0f)
        {
            AddFenceLine(gRouteMB, V2(fx, 31.6f), V2(fx + 62.0f, 31.6f), 7, 1.10f, fseed++);
            if (!(fx + 84.0f > 898.0f && fx < 948.0f))
                AddFenceLine(gRouteMB, V2(fx + 18.0f, 22.6f), V2(fx + 80.0f, 22.6f), 7, 1.08f, fseed++);
        }
        // oak trees scattered along the whole route (with collision)
        uint32_t ots = 0x7EE5A11u;
        auto orand = [&]() -> float { ots ^= ots << 13; ots ^= ots >> 17; ots ^= ots << 5; return (float)(ots & 0xFFFF) / 65535.0f; };
        for (int i = 0; i < 46; i++)
        {
            float tx = 208.0f + orand() * (TOWN_GATE_X - 260.0f);
            float tz = 27.0f + ((i % 2 == 0) ? 1.0f : -1.0f) * (10.5f + orand() * 31.0f);
            float sc = 1.05f + orand() * 0.35f;
            bool dead = orand() < 0.3f;
            if (tx > 372.0f && tx < 420.0f && tz > 33.0f) continue;          // red barn and silo
            if (tx > 900.0f && tx < 946.0f && tz > 6.0f && tz < 30.0f) continue; // gas station lot
            if (tx > 1404.0f && tx < 1438.0f && tz > 33.0f) continue;        // water tower
            if (tx > 1906.0f && tx < 1940.0f && tz < 0.0f) continue;         // north barn and silo
            if (tz > 22.0f && tz < 32.0f) continue;
            routeOak(tx, tz, sc, 500u + (uint32_t)i, dead);
        }
        // red barn and silo
        float by = TerrainH(390.0f, 43.0f);
        gRouteMB.Box(V3(390.0f, by + 2.3f, 43.0f), V3(8.0f, 4.6f, 6.0f), Col(126, 38, 30));
        gRouteMB.Box(V3(390.0f, by + 4.78f, 43.0f), V3(8.7f, 0.5f, 6.7f), Col(66, 50, 42));
        gRouteMB.Box(V3(390.0f, by + 5.18f, 43.0f), V3(6.4f, 0.42f, 4.2f), Col(78, 60, 50));
        gRouteMB.Box(V3(390.0f, by + 1.4f, 39.93f), V3(2.6f, 2.7f, 0.12f), Col(74, 30, 24));
        gRouteMB.Box(V3(390.0f, by + 2.85f, 39.92f), V3(2.95f, 0.12f, 0.08f), Col(228, 220, 200));
        for (int k = -1; k <= 1; k += 2)
            gRouteMB.Box(V3(390.0f + (float)k * 2.55f, by + 2.7f, 39.94f), V3(0.95f, 0.95f, 0.10f), Col(46, 42, 38));
        float sy = TerrainH(396.5f, 44.5f);
        gRouteMB.Cyl(V3(396.5f, sy - 0.2f, 44.5f), V3(396.5f, sy + 8.2f, 44.5f), 1.55f, 1.55f, 14, Col(156, 152, 142));
        gRouteMB.Sphere(V3(396.5f, sy + 8.2f, 44.5f), V3(1.55f, 0.75f, 1.55f), 12, 6, Col(120, 118, 112));
        gBusRects.push_back(BusRectCol{386.0f, 394.0f, 40.0f, 46.0f, 2.2f});
        gBusCircles.push_back(BusCircleCol{396.5f, 44.5f, 1.75f});
        // roadside gas station and store
        const float GX = 920.0f;
        float gy0 = TerrainH(GX, 14.5f);
        gRouteMB.Box(V3(GX, gy0 + 1.8f, 14.5f), V3(6.0f, 3.6f, 4.0f), Col(196, 188, 168));
        gRouteMB.Box(V3(GX, gy0 + 3.78f, 14.5f), V3(6.5f, 0.4f, 4.5f), Col(122, 44, 34));
        gFarmEmMB.Box(V3(GX, gy0 + 2.0f, 16.56f), V3(4.6f, 1.5f, 0.08f), Col(250, 214, 130));
        gRouteMB.Box(V3(GX, gy0 + 1.2f, 16.60f), V3(1.1f, 2.4f, 0.10f), Col(44, 38, 32));
        float cy0 = TerrainH(GX, 19.0f);
        gRouteMB.Box(V3(GX, cy0 + 4.35f, 19.0f), V3(8.6f, 0.5f, 5.4f), Col(200, 196, 184));
        gRouteMB.Box(V3(GX, cy0 + 4.05f, 19.0f), V3(8.8f, 0.22f, 5.6f), Col(136, 44, 34));
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
            {
                gRouteMB.Cyl(V3(GX + (float)sx * 3.7f, cy0 - 0.1f, 19.0f + (float)sz * 2.1f), V3(GX + (float)sx * 3.7f, cy0 + 4.15f, 19.0f + (float)sz * 2.1f), 0.15f, 0.15f, 8, Col(88, 86, 80));
                gBusCircles.push_back(BusCircleCol{GX + (float)sx * 3.7f, 19.0f + (float)sz * 2.1f, 0.32f});
            }
        for (int k = -1; k <= 1; k += 2)
        {
            float px = GX + (float)k * 2.4f;
            gRouteMB.Box(V3(px, cy0 + 0.9f, 19.0f), V3(0.75f, 1.7f, 0.55f), Col(196, 48, 36));
            gFarmEmMB.Box(V3(px, cy0 + 1.4f, 19.30f), V3(0.5f, 0.32f, 0.05f), Col(250, 226, 150));
            gBusCircles.push_back(BusCircleCol{px, 19.0f, 0.75f});
        }
        gRouteMB.Cyl(V3(GX + 3.6f, cy0 - 0.1f, 22.0f), V3(GX + 3.6f, cy0 + 3.4f, 22.0f), 0.10f, 0.09f, 6, Col(80, 80, 78));
        gRouteMB.Box(V3(GX + 3.6f, cy0 + 3.9f, 22.0f), V3(0.16f, 1.3f, 1.8f), Col(196, 48, 36));
        gBusRects.push_back(BusRectCol{GX - 6.0f, GX + 6.0f, 12.5f, 16.5f, 2.2f});
        gBusCircles.push_back(BusCircleCol{GX + 3.6f, 22.0f, 0.18f});
        // water tower on the way into town
        const float WX = 1420.0f;
        float wy = TerrainH(WX, 42.0f);
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
            {
                gRouteMB.Beam(V3(WX + (float)sx * 2.2f, wy, 42.0f + (float)sz * 2.2f), V3(WX + (float)sx * 1.3f, wy + 8.0f, 42.0f + (float)sz * 1.3f), 0.28f, Col(96, 92, 86));
                gBusCircles.push_back(BusCircleCol{WX + (float)sx * 2.1f, 42.0f + (float)sz * 2.1f, 0.42f});
            }
        gRouteMB.Cyl(V3(WX, wy + 7.6f, 42.0f), V3(WX, wy + 11.4f, 42.0f), 3.1f, 3.1f, 16, Col(146, 142, 130));
        gRouteMB.Sphere(V3(WX, wy + 11.4f, 42.0f), V3(3.1f, 1.4f, 3.1f), 16, 6, Col(112, 108, 100));
        gRouteMB.Box(V3(WX, wy + 9.6f, 42.0f + 3.12f), V3(2.2f, 0.9f, 0.08f), Col(208, 196, 160));
        // hay bales in the fields
        const float hb[][2] = {{64.0f, 13.5f}, {69.0f, 15.5f}, {96.0f, 40.0f}, {131.0f, 39.0f}, {142.0f, 41.0f}, {120.0f, 45.0f}, {170.0f, 14.0f}};
        for (int i = 0; i < 7; i++)
        {
            float bx = hb[i][0], bz = hb[i][1];
            float gy = TerrainH(bx, bz);
            if (i % 2 == 0) gRouteMB.Cyl(V3(bx, gy - 0.05f, bz), V3(bx, gy + 1.45f, bz), 0.78f, 0.78f, 12, Col(188, 156, 92));
            else gRouteMB.Cyl(V3(bx - 0.85f, gy + 0.72f, bz), V3(bx + 0.85f, gy + 0.72f, bz), 0.74f, 0.74f, 12, Col(176, 146, 86));
            gBusCircles.push_back(BusCircleCol{bx, bz, 0.86f});
        }
        // more hay bales scattered along the long road
        uint32_t hbs = 0xBA1E5u;
        auto hrand = [&]() -> float { hbs ^= hbs << 13; hbs ^= hbs >> 17; hbs ^= hbs << 5; return (float)(hbs & 0xFFFF) / 65535.0f; };
        for (int i = 0; i < 24; i++)
        {
            float bx = 250.0f + (float)i * 104.0f + hrand() * 46.0f;
            if (bx > TOWN_GATE_X - 90.0f) break;
            float bz = 27.0f + ((i % 2 == 0) ? 1.0f : -1.0f) * (11.5f + hrand() * 26.0f);
            if (bx > 378.0f && bx < 404.0f && bz > 33.0f) continue;
            if (bx > 898.0f && bx < 948.0f && bz > 6.0f && bz < 30.0f) continue;
            if (bx > 1404.0f && bx < 1438.0f && bz > 33.0f) continue;
            if (bx > 1904.0f && bx < 1940.0f && bz < 0.0f) continue;
            float gy = TerrainH(bx, bz);
            if (i % 2 == 0) gRouteMB.Cyl(V3(bx, gy - 0.05f, bz), V3(bx, gy + 1.45f, bz), 0.78f, 0.78f, 12, Col(188, 156, 92));
            else gRouteMB.Cyl(V3(bx - 0.85f, gy + 0.72f, bz), V3(bx + 0.85f, gy + 0.72f, bz), 0.74f, 0.74f, 12, Col(176, 146, 86));
            gBusCircles.push_back(BusCircleCol{bx, bz, 0.86f});
        }
        // second barn and silo on the north side of the road
        {
            const float BX = 1920.0f, BZ = -14.0f;
            float b2y = TerrainH(BX, BZ);
            gRouteMB.Box(V3(BX, b2y + 2.3f, BZ), V3(8.0f, 4.6f, 6.0f), Col(104, 52, 42));
            gRouteMB.Box(V3(BX, b2y + 4.78f, BZ), V3(8.7f, 0.5f, 6.7f), Col(56, 46, 40));
            gRouteMB.Box(V3(BX, b2y + 5.18f, BZ), V3(6.4f, 0.42f, 4.2f), Col(66, 54, 46));
            gRouteMB.Box(V3(BX, b2y + 1.4f, BZ + 3.07f), V3(2.6f, 2.7f, 0.12f), Col(62, 28, 22));
            gRouteMB.Box(V3(BX, b2y + 2.85f, BZ + 3.08f), V3(2.95f, 0.12f, 0.08f), Col(222, 214, 196));
            float b2s = TerrainH(BX + 8.5f, BZ - 1.5f);
            gRouteMB.Cyl(V3(BX + 8.5f, b2s - 0.2f, BZ - 1.5f), V3(BX + 8.5f, b2s + 8.2f, BZ - 1.5f), 1.55f, 1.55f, 14, Col(146, 142, 132));
            gRouteMB.Sphere(V3(BX + 8.5f, b2s + 8.2f, BZ - 1.5f), V3(1.55f, 0.75f, 1.55f), 12, 6, Col(110, 108, 102));
            gBusRects.push_back(BusRectCol{BX - 4.0f, BX + 4.0f, BZ - 3.0f, BZ + 3.0f, 2.2f});
            gBusCircles.push_back(BusCircleCol{BX + 8.5f, BZ - 1.5f, 1.75f});
        }
        // town limit sign just before the gate
        const float SGX = TOWN_GATE_X - 8.0f;
        float sgY = TerrainH(SGX, 22.15f);
        gRouteMB.Cyl(V3(SGX, sgY - 0.1f, 22.15f), V3(SGX, sgY + 3.3f, 22.15f), 0.09f, 0.08f, 6, Col(84, 82, 78));
        gRouteMB.Box(V3(SGX, sgY + 3.55f, 22.15f), V3(0.14f, 1.5f, 2.0f), Col(228, 224, 210));
        gRouteMB.Box(V3(SGX, sgY + 3.72f, 22.23f), V3(0.10f, 0.42f, 1.45f), Col(40, 40, 44));
        gRouteMB.Box(V3(SGX, sgY + 3.24f, 22.23f), V3(0.10f, 0.30f, 1.0f), Col(40, 40, 44));
        gBusCircles.push_back(BusCircleCol{SGX, 22.15f, 0.18f});
        // scrub along the route
        uint32_t st2 = 0x0BADF00Du;
        auto rr2 = [&]() -> float { st2 ^= st2 << 13; st2 ^= st2 >> 17; st2 ^= st2 << 5; return (float)(st2 & 0xFFFF) / 65535.0f; };
        for (int i = 0; i < 120; i++)
        {
            float x = 44.0f + rr2() * (TOWN_GATE_X - 100.0f);
            float z = (i % 2 == 0) ? (-42.0f + rr2() * 28.0f) : (34.0f + rr2() * 26.0f);
            if (x > 374.0f && x < 408.0f && z > 32.0f) continue;
            if (x > 900.0f && x < 946.0f && z > 6.0f && z < 30.0f) continue;
            if (x > 1404.0f && x < 1438.0f && z > 32.0f) continue;
            if (x > 1902.0f && x < 1944.0f && z < 0.0f) continue;
            float y = TerrainH(x, z);
            float s = 0.35f + rr2() * 0.65f;
            if (i % 3 == 0)
                gVegMB.Sphere(V3(x, y + s * 0.22f, z), V3(s * 1.2f, s * 0.55f, s), 6, 4, ColMix(Col(140, 140, 132), Col(100, 98, 92), rr2()));
            else
                gVegMB.Sphere(V3(x, y + s * 0.28f, z), V3(s * 1.25f, s * 0.62f, s * 1.05f), 7, 4, ColMix(Col(150, 166, 96), Col(206, 184, 118), rr2()));
        }
    }

    // ---- TOWN AT THE EAST END OF THE ROAD: the school bus destination ----
    {
        const float TX = TOWN_GATE_X;
        auto tbox = [&](float cx, float cz, float w, float d, float h, Color c) -> float
        {
            float base = TerrainH(cx, cz);
            gRouteMB.Box(V3(cx, base + h * 0.5f, cz), V3(w, h, d), c);
            return base;
        };
        auto trow = [&](float cx, float cz, int count, float step, float w, float h, float y, Color c, float faceZ)
        {
            float base = TerrainH(cx, cz);
            for (int i = 0; i < count; i++)
                gFarmEmMB.Box(V3(cx + ((float)i - (float)(count - 1) * 0.5f) * step, base + y, faceZ), V3(w, h, 0.10f), c);
        };
        // timber town gate across the road
        for (int s = -1; s <= 1; s += 2)
        {
            float pz = 27.0f + (float)s * 4.9f;
            float pb = TerrainH(TX, pz);
            gRouteMB.Box(V3(TX, pb + 3.15f, pz), V3(0.52f, 6.3f, 0.52f), Col(86, 62, 42));
            gRouteMB.Box(V3(TX, pb + 0.35f, pz), V3(0.78f, 0.70f, 0.78f), Col(104, 98, 90));
            gFarmEmMB.Box(V3(TX - 0.32f, pb + 4.55f, pz), V3(0.10f, 0.34f, 0.34f), Col(246, 194, 88));
            gBusCircles.push_back(BusCircleCol{TX, pz, 0.48f});
        }
        float gb = TerrainH(TX, 27.0f);
        gRouteMB.Box(V3(TX, gb + 6.20f, 27.0f), V3(0.60f, 0.72f, 11.2f), Col(78, 54, 36));
        gRouteMB.Box(V3(TX - 0.34f, gb + 5.15f, 27.0f), V3(0.14f, 1.28f, 6.6f), Col(96, 30, 24));
        gRouteMB.Box(V3(TX - 0.42f, gb + 5.15f, 27.0f), V3(0.06f, 0.18f, 5.6f), Col(236, 220, 188));
        for (int i = 0; i < 5; i++)
            gRouteMB.Box(V3(TX, gb + 5.86f, 22.4f + (float)i * 2.3f), V3(0.64f, 0.22f, 0.80f), (i % 2 == 0) ? Col(228, 186, 44) : Col(34, 30, 26));
        // warm lit shop fronts on both sides of the road
        float baseA = tbox(TX + 6.0f, 18.0f, 8.0f, 5.0f, 5.4f, Col(132, 104, 80));
        tbox(TX + 6.0f, 18.0f, 8.6f, 5.6f, 0.42f, Col(62, 48, 40));
        gRouteMB.Box(V3(TX + 6.0f, baseA + 1.05f, 20.56f), V3(1.25f, 2.1f, 0.12f), Col(42, 32, 26));
        trow(TX + 6.0f, 18.0f, 3, 2.35f, 1.15f, 1.20f, 2.45f, Col(246, 198, 106), 20.60f);
        float baseB = tbox(TX + 16.0f, 18.5f, 8.0f, 5.0f, 4.5f, Col(112, 118, 114));
        tbox(TX + 16.0f, 18.5f, 8.6f, 5.6f, 0.38f, Col(58, 56, 54));
        gRouteMB.Box(V3(TX + 16.0f, baseB + 1.0f, 21.06f), V3(1.2f, 2.0f, 0.12f), Col(34, 36, 38));
        trow(TX + 16.0f, 18.5f, 3, 2.35f, 1.1f, 1.05f, 2.45f, Col(236, 190, 108), 21.10f);
        float baseC = tbox(TX + 7.0f, 36.0f, 9.0f, 5.0f, 5.0f, Col(120, 96, 76));
        tbox(TX + 7.0f, 36.0f, 9.6f, 5.6f, 0.40f, Col(60, 46, 38));
        gRouteMB.Box(V3(TX + 7.0f, baseC + 1.05f, 33.44f), V3(1.25f, 2.1f, 0.12f), Col(44, 32, 24));
        trow(TX + 7.0f, 36.0f, 4, 2.15f, 1.05f, 1.15f, 2.45f, Col(246, 198, 106), 33.40f);
        float baseD = tbox(TX + 18.0f, 35.0f, 7.0f, 5.0f, 4.7f, Col(124, 112, 98));
        tbox(TX + 18.0f, 35.0f, 7.6f, 5.6f, 0.38f, Col(62, 52, 44));
        gRouteMB.Box(V3(TX + 18.0f, baseD + 1.0f, 32.44f), V3(1.15f, 2.0f, 0.12f), Col(40, 34, 28));
        trow(TX + 18.0f, 35.0f, 3, 2.0f, 1.0f, 1.05f, 2.45f, Col(236, 190, 108), 32.40f);
        gBusRects.push_back(BusRectCol{TX + 2.0f, TX + 10.0f, 15.5f, 20.5f, 2.2f});
        gBusRects.push_back(BusRectCol{TX + 12.0f, TX + 20.0f, 16.0f, 21.0f, 2.2f});
        gBusRects.push_back(BusRectCol{TX + 2.5f, TX + 11.5f, 33.5f, 38.5f, 2.2f});
        gBusRects.push_back(BusRectCol{TX + 14.5f, TX + 21.5f, 32.5f, 37.5f, 2.2f});
    }

    // hazy late-afternoon sun baked into the emissive pass
    gFarmEmMB.Sphere(V3(-46.0f, 17.0f, -62.0f), V3(3.3f, 3.3f, 3.3f), 14, 8, Col(246, 154, 118));

    gFarmModel = gFarmMB.Build(gWorldShader, gWoodTex);
    gRouteModel = gRouteMB.Build(gWorldShader, gWoodTex);
    gTerrainModel = gTerrainMB.Build(gWorldShader, gGrassTex);
    gRoadModel = gRoadMB.Build(gWorldShader, gDirtTex);
    gVegModel = gVegMB.Build(gWorldShader, gGrassTex);
    gSlaughterModel = gSlaughterMB.Build(gWorldShader, gConcreteTex);
    gFarmEmModel = gFarmEmMB.Build(gWorldShader, gWhiteTex);
}

static void BuildDoorModel()
{
    gDoorMB.Reset();
    const float W = 3.05f, H = 4.45f;
    Color base = Col(82, 86, 88), edge = Col(50, 52, 54), rust = Col(112, 64, 40);
    gDoorMB.Box(V3(0, 0, 0), V3(W, H, 0.26f), base);
    gDoorMB.Box(V3(0, H * 0.5f - 0.10f, 0), V3(W, 0.20f, 0.34f), edge);
    gDoorMB.Box(V3(0, -H * 0.5f + 0.10f, 0), V3(W, 0.20f, 0.34f), edge);
    gDoorMB.Box(V3(-W * 0.5f + 0.10f, 0, 0), V3(0.20f, H, 0.34f), edge);
    gDoorMB.Box(V3(W * 0.5f - 0.10f, 0, 0), V3(0.20f, H, 0.34f), edge);
    // raised steel panels + cross braces on both faces
    gDoorMB.Box(V3(0, 0.45f, 0.13f), V3(W - 0.45f, 2.65f, 0.05f), Col(90, 94, 96));
    gDoorMB.Box(V3(0, 0.45f, -0.13f), V3(W - 0.45f, 2.65f, 0.05f), Col(78, 82, 84));
    for (int s = -1; s <= 1; s += 2)
    {
        float zf = s * 0.17f;
        gDoorMB.Box(V3(0, 0.45f, zf), V3(3.35f, 0.17f, 0.08f), edge, V3(0, 0, 1), 36.0f);
        gDoorMB.Box(V3(0, 0.45f, zf), V3(3.35f, 0.17f, 0.08f), edge, V3(0, 0, 1), -36.0f);
        gDoorMB.Box(V3(0, -0.15f, zf), V3(W - 0.4f, 0.12f, 0.08f), Col(64, 66, 68));
        gDoorMB.Box(V3(0, 1.82f, zf), V3(W - 0.4f, 0.12f, 0.08f), Col(64, 66, 68));
        for (int i = 0; i < 5; i++)
            for (int k = 0; k < 2; k++)
                gDoorMB.Box(V3((k == 0 ? -1.0f : 1.0f) * (W * 0.5f - 0.14f), -H * 0.5f + 0.28f + (float)i * (H - 0.56f) / 4.0f, s * 0.19f), V3(0.10f, 0.10f, 0.05f), Col(124, 116, 102));
        // narrow armored view slit
        gDoorMB.Box(V3(0, 1.48f, s * 0.165f), V3(1.45f, 0.32f, 0.05f), Col(18, 20, 22));
        for (int k = -1; k <= 1; k++) gDoorMB.Box(V3((float)k * 0.42f, 1.48f, s * 0.19f), V3(0.08f, 0.38f, 0.04f), Col(72, 72, 70));
        // hazard stripes along the bottom
        for (int k = 0; k < 10; k++)
            gDoorMB.Box(V3(-W * 0.5f + 0.17f + (float)k * 0.30f, -H * 0.5f + 0.46f, s * 0.18f), V3(0.29f, 0.30f, 0.06f), (k % 2 == 0) ? Col(190, 152, 40) : Col(24, 22, 20));
        // rust blooms
        gDoorMB.Box(V3(-0.95f, -0.85f, s * 0.165f), V3(0.62f, 0.85f, 0.04f), rust);
        gDoorMB.Box(V3(0.88f, 0.92f, s * 0.165f), V3(0.48f, 0.46f, 0.04f), Col(98, 58, 38));
    }
    // heavy recessed handle
    gDoorMB.Box(V3(W * 0.5f - 0.42f, -0.55f, 0.22f), V3(0.12f, 0.62f, 0.09f), Col(34, 34, 34));
    gDoorMB.Box(V3(W * 0.5f - 0.42f, -0.55f, -0.22f), V3(0.12f, 0.62f, 0.09f), Col(34, 34, 34));
    gDoorModel = gDoorMB.Build(gWorldShader, gMetalTex);
}

static void BuildSawModel()
{
    gSawMB.Reset();
    Color plate = Col(150, 152, 148), tooth = Col(194, 194, 182), hub = Col(62, 58, 56);
    gSawMB.Cyl(V3(0, -0.045f, 0), V3(0, 0.045f, 0), 0.86f, 0.86f, 24, plate);
    gSawMB.Cyl(V3(0, -0.06f, 0), V3(0, 0.06f, 0), 0.68f, 0.68f, 24, Col(128, 130, 128));
    for (int i = 0; i < 18; i++)
    {
        float a = 2.0f * PI_F * (float)i / 18.0f;
        gSawMB.Box(V3(cosf(a) * 0.96f, 0, sinf(a) * 0.96f), V3(0.28f, 0.06f, 0.20f), tooth, V3(0, 1, 0), -(a * RAD2DEG) + 14.0f);
    }
    gSawMB.Cyl(V3(0, -0.10f, 0), V3(0, 0.10f, 0), 0.26f, 0.26f, 16, hub);
    gSawMB.Cyl(V3(0, -0.145f, 0), V3(0, 0.145f, 0), 0.09f, 0.09f, 10, Col(122, 110, 88));
    for (int i = 0; i < 4; i++)
    {
        float a = PI_F * 0.25f + (float)i * PI_F * 0.5f;
        gSawMB.Cyl(V3(cosf(a) * 0.45f, -0.07f, sinf(a) * 0.45f), V3(cosf(a) * 0.45f, 0.07f, sinf(a) * 0.45f), 0.085f, 0.085f, 8, Col(34, 32, 32));
    }
    gSawModel = gSawMB.Build(gWorldShader, gMetalTex);
}

static void BuildBus();

static void InitWorldAssets()
{
    gWorldShader = LoadShaderFromMemory(WORLD_VS, RED_WEATHER_FS);
    gLocs.mode = GetShaderLocation(gWorldShader, "uMode");
    gLocs.time = GetShaderLocation(gWorldShader, "uTime");
    gLocs.emissive = GetShaderLocation(gWorldShader, "uEmissive");
    gLocs.alpha = GetShaderLocation(gWorldShader, "uAlpha");
    gLocs.redAlert = GetShaderLocation(gWorldShader, "uRedAlert");
    gLocs.rain = GetShaderLocation(gWorldShader, "uRain");
    gLocs.death = GetShaderLocation(gWorldShader, "uDeath");
    gLocs.damage = GetShaderLocation(gWorldShader, "uDamage");
    gLocs.flash = GetShaderLocation(gWorldShader, "uFlash");
    gLocs.wetness = GetShaderLocation(gWorldShader, "uWetness");
    gLocs.shine = GetShaderLocation(gWorldShader, "uShine");
    gLocs.fogDensity = GetShaderLocation(gWorldShader, "uFogDensity");
    gLocs.beaconPower = GetShaderLocation(gWorldShader, "uBeaconPower");
    gLocs.uvScale = GetShaderLocation(gWorldShader, "uUvScale");
    gLocs.sunDir = GetShaderLocation(gWorldShader, "uSunDir");
    gLocs.sunColor = GetShaderLocation(gWorldShader, "uSunColor");
    gLocs.ambient = GetShaderLocation(gWorldShader, "uAmbient");
    gLocs.camPos = GetShaderLocation(gWorldShader, "uCamPos");
    gLocs.fogColor = GetShaderLocation(gWorldShader, "uFogColor");
    gLocs.beacons = GetShaderLocation(gWorldShader, "uBeacons[0]");
    if (gLocs.beacons < 0) gLocs.beacons = GetShaderLocation(gWorldShader, "uBeacons");
    gLocs.beaconColor = GetShaderLocation(gWorldShader, "uBeaconColor");
    gLocs.resolution = GetShaderLocation(gWorldShader, "uResolution");
    TraceLog(LOG_INFO, "Uniformes uMode=%d uBeacons=%d uEmissive=%d", gLocs.mode, gLocs.beacons, gLocs.emissive);

    Image wi = GenImageColor(1, 1, WHITE);
    gWhiteTex = LoadTextureFromImage(wi);
    UnloadImage(wi);
    SetTextureFilter(gWhiteTex, TEXTURE_FILTER_POINT);
    // Tiled procedural pixel surfaces (128x128, cloth 64x64), generated at startup (no external image files).
    gGrassTex = MakeProceduralSurface(0);
    gDirtTex = MakeProceduralSurface(1);
    gWoodTex = MakeProceduralSurface(2);
    gConcreteTex = MakeProceduralSurface(3);
    gMetalTex = MakeProceduralSurface(4);
    gClothTex = MakeProceduralSurface(5);

    BuildFarm();
    BuildDoorModel();
    BuildSawModel();
    BuildBus();
    TraceLog(LOG_INFO, "Farm mesh vertices: %d", (int)(gFarmMB.verts.size() / 3));

    Mesh mc = GenMeshCube(1.0f, 1.0f, 1.0f);
    gDynCube = LoadModelFromMesh(mc);
    AssignWorldMaterial(gDynCube, gMetalTex);
    Mesh mcyl = GenMeshCylinder(0.5f, 1.0f, 14);
    gDynCyl = LoadModelFromMesh(mcyl);
    AssignWorldMaterial(gDynCyl, gMetalTex);
    Mesh msph = GenMeshSphere(0.5f, 8, 10);
    gDynSphere = LoadModelFromMesh(msph);
    AssignWorldMaterial(gDynSphere, gMetalTex);
    // Shared character primitives (one cube, one 10-sided cylinder, one low-poly sphere) with the cloth pixel texture.
    gChrCube = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    AssignWorldMaterial(gChrCube, gClothTex);
    gChrCyl = LoadModelFromMesh(GenMeshCylinder(0.5f, 1.0f, 10));
    AssignWorldMaterial(gChrCyl, gClothTex);
    gChrSphere = LoadModelFromMesh(GenMeshSphere(0.5f, 8, 8));
    AssignWorldMaterial(gChrSphere, gClothTex);
}

static const float BUS_ROWS[9] = {-3.80f, -2.90f, -2.00f, -1.10f, -0.20f, 0.70f, 1.60f, 2.50f, 3.35f};

static void BuildBus()
{
    gBusMB.Reset();
    gBusGlassMB.Reset();
    gBusEmMB.Reset();
    Color yel = Col(188, 138, 30), yelD = Col(148, 107, 25), yelL = Col(206, 159, 46);
    Color roofCream = Col(168, 160, 140), roofDirty = Col(138, 130, 112), darkTrim = Col(34, 32, 30);
    Color steel = Col(132, 130, 120), steelD = Col(82, 82, 78), rubber = Col(25, 24, 23), seatA = Col(56, 65, 55), seatB = Col(68, 58, 46);
    Color glass = Col(64, 92, 98), chrome = Col(162, 160, 148);
    const float XR = -4.56f, XF = 4.38f, ZS = 1.33f, WY0 = 2.02f, WY1 = 2.72f;

    // rubber floor pan and underside
    gBusMB.Box(V3(-0.15f, 1.00f, 0), V3(8.75f, 0.10f, 2.38f), Col(44, 42, 40));
    gBusMB.Box(V3(-0.10f, 0.62f, 0), V3(8.1f, 0.22f, 1.75f), Col(28, 27, 26));
    // lower body panels, three weathered sections per side
    for (int s = -1; s <= 1; s += 2)
    {
        float z = (float)s * ZS;
        gBusMB.Box(V3(-3.35f, 1.39f, z), V3(2.32f, 0.80f, 0.15f), ColScale(yel, 0.94f));
        gBusMB.Box(V3(-0.75f, 1.39f, z), V3(2.85f, 0.80f, 0.15f), yel);
        gBusMB.Box(V3(2.35f, 1.39f, z), V3(3.05f, 0.80f, 0.15f), ColScale(yel, 0.97f));
        // rusted lower skirt streaks and rub rails
        for (int k = 0; k < 5; k++)
        {
            float rx = -4.1f + (float)k * 1.75f + 0.22f * sinf((float)(k * (s + 2)));
            gBusMB.Box(V3(rx, 1.06f + 0.08f * (k % 2), (float)s * (ZS + 0.085f)), V3(0.42f + 0.16f * (k % 3), 0.15f, 0.03f), Col(112, 66, 38));
        }
        gBusMB.Box(V3(-0.15f, 1.71f, (float)s * (ZS + 0.09f)), V3(8.65f, 0.075f, 0.035f), darkTrim);
        gBusMB.Box(V3(-0.15f, 1.12f, (float)s * (ZS + 0.09f)), V3(8.65f, 0.065f, 0.035f), darkTrim);
        // window sill belt
        gBusMB.Box(V3(-0.10f, 1.92f, (float)s * ZS), V3(8.82f, 0.17f, 0.18f), yelD);
        gBusMB.Box(V3(-0.10f, 2.01f, (float)s * (ZS + 0.02f)), V3(8.7f, 0.055f, 0.06f), Col(22, 22, 22));
        // front and rear side corner pillars
        gBusMB.Box(V3(XF - 0.06f, 2.42f, (float)s * (ZS - 0.08f)), V3(0.28f, 1.08f, 0.22f), yelD);
        gBusMB.Box(V3(XR + 0.12f, 2.42f, (float)s * (ZS - 0.08f)), V3(0.26f, 1.08f, 0.22f), yelD);
    }

    // side window bays: recessed frames + tinted glass
    const float bayX0 = -4.28f, bayW = 0.9425f, bayGap = 0.045f;
    for (int s = -1; s <= 1; s += 2)
    {
        float zOut = (float)s * (ZS + 0.04f), zGlass = (float)s * (ZS - 0.015f);
        for (int b = 0; b < 8; b++)
        {
            float a = bayX0 + (float)b * bayW + bayGap * 0.5f, c = bayX0 + (float)(b + 1) * bayW - bayGap * 0.5f;
            float mid = (a + c) * 0.5f, w = c - a;
            gBusGlassMB.Box(V3(mid, (WY0 + WY1) * 0.5f, zGlass), V3(w, WY1 - WY0, 0.045f), glass);
            // recessed frame strips proud of the glass
            gBusMB.Box(V3(mid, WY0 - 0.03f, zOut), V3(w + 0.10f, 0.09f, 0.14f), darkTrim);
            gBusMB.Box(V3(mid, WY1 + 0.03f, zOut), V3(w + 0.10f, 0.09f, 0.14f), darkTrim);
            gBusMB.Box(V3(a - 0.005f, (WY0 + WY1) * 0.5f, zOut - (float)s * 0.02f), V3(0.10f, WY1 - WY0 + 0.16f, 0.19f), yelD);
            gBusMB.Box(V3(c + 0.005f, (WY0 + WY1) * 0.5f, zOut - (float)s * 0.02f), V3(0.10f, WY1 - WY0 + 0.16f, 0.19f), yelD);
        }
        // driver / door window bay at the front
        float mid = 3.77f, w = 0.66f;
        gBusGlassMB.Box(V3(mid, (WY0 + WY1) * 0.5f, zGlass), V3(w, WY1 - WY0, 0.045f), glass);
        gBusMB.Box(V3(mid, WY0 - 0.03f, zOut), V3(w + 0.12f, 0.09f, 0.14f), darkTrim);
        gBusMB.Box(V3(mid, WY1 + 0.03f, zOut), V3(w + 0.12f, 0.09f, 0.14f), darkTrim);
        gBusMB.Box(V3(3.42f, (WY0 + WY1) * 0.5f, zOut - (float)s * 0.02f), V3(0.14f, WY1 - WY0 + 0.16f, 0.19f), yelD);
        gBusMB.Box(V3(4.12f, (WY0 + WY1) * 0.5f, zOut - (float)s * 0.02f), V3(0.14f, WY1 - WY0 + 0.16f, 0.19f), yelD);
    }

    // upper roof shoulder, rounded roof rails, dirty white roof cap
    for (int s = -1; s <= 1; s += 2)
    {
        gBusMB.Box(V3(-0.10f, 2.88f, (float)s * 1.24f), V3(8.88f, 0.20f, 0.30f), yelD);
        gBusMB.Cyl(V3(XR + 0.02f, 2.98f, (float)s * 1.16f), V3(XF - 0.02f, 2.98f, (float)s * 1.16f), 0.19f, 0.19f, 12, yel);
        gBusMB.Cyl(V3(XR + 0.03f, 2.87f, (float)s * 1.32f), V3(XF - 0.03f, 2.87f, (float)s * 1.32f), 0.115f, 0.115f, 10, yelD);
    }
    gBusMB.Box(V3(-0.10f, 3.07f, 0), V3(8.82f, 0.20f, 2.34f), roofCream);
    gBusMB.Box(V3(-0.10f, 3.18f, 0), V3(8.62f, 0.08f, 2.05f), Col(176, 168, 148));
    // dirt streaks and rusted roof patches
    for (int k = 0; k < 7; k++)
    {
        float rx = -4.1f + (float)k * 1.28f;
        gBusMB.Box(V3(rx, 3.225f, 0.82f * sinf((float)k * 1.9f)), V3(0.55f + 0.2f * (k % 2), 0.025f, 0.42f + 0.16f * (k % 3)), (k % 3 == 0) ? Col(112, 66, 38) : roofDirty);
    }
    gBusMB.Box(V3(-0.10f, 3.30f, 0), V3(8.7f, 0.035f, 0.07f), roofDirty);
    // two roof hatches
    for (int k = 0; k < 2; k++)
    {
        float hx = k == 0 ? -2.15f : 1.65f;
        gBusMB.Box(V3(hx, 3.28f, 0), V3(0.80f, 0.10f, 0.72f), Col(72, 68, 62));
        gBusMB.Box(V3(hx, 3.34f, 0), V3(0.64f, 0.05f, 0.58f), Col(88, 82, 74));
        gBusMB.Box(V3(hx + 0.38f, 3.34f, 0), V3(0.06f, 0.08f, 0.40f), steelD);
    }
    // side dirt / rust drips on roof
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 4; k++)
            gBusMB.Box(V3(-3.7f + (float)k * 2.15f, 3.11f + 0.05f * (k % 2), (float)s * 1.20f), V3(0.75f, 0.03f, 0.22f), Col(118, 72, 42));

    // ---- FRONT: hood, grille, bumper, headlights, windshield ----
    gBusMB.Box(V3(4.22f, 1.42f, 0), V3(0.86f, 0.86f, 2.48f), yel);
    gBusMB.Box(V3(4.24f, 1.84f, 0), V3(0.74f, 0.08f, 2.20f), yelL);
    gBusMB.Box(V3(4.56f, 1.72f, 0), V3(0.24f, 0.16f, 2.36f), yelD, V3(0, 0, 1), -19.0f);
    gBusMB.Box(V3(3.83f, 1.84f, 0), V3(0.16f, 0.16f, 2.46f), Col(44, 40, 36));
    // front grille recess, horizontal chrome bars and dividers
    gBusMB.Box(V3(4.66f, 1.48f, 0), V3(0.07f, 0.58f, 1.30f), Col(18, 18, 18));
    for (int i = 0; i < 7; i++) gBusMB.Box(V3(4.705f, 1.24f + (float)i * 0.08f, 0), V3(0.035f, 0.038f, 1.16f), chrome);
    for (int i = -2; i <= 2; i++) gBusMB.Box(V3(4.72f, 1.48f, (float)i * 0.24f), V3(0.035f, 0.52f, 0.035f), steelD);
    // front fenders / wheel arch lips
    gBusMB.Box(V3(3.0f, 1.09f, 0), V3(1.55f, 0.16f, 2.72f), yelD);
    // bumper, brackets, license plate
    gBusMB.Box(V3(4.86f, 0.92f, 0), V3(0.26f, 0.28f, 2.94f), steel);
    gBusMB.Box(V3(4.91f, 0.80f, 0), V3(0.18f, 0.10f, 2.60f), steelD);
    for (int s = -1; s <= 1; s += 2) gBusMB.Box(V3(4.68f, 0.88f, (float)s * 0.88f), V3(0.22f, 0.12f, 0.10f), Col(56, 56, 54));
    gBusMB.Box(V3(4.90f, 1.10f, 0), V3(0.035f, 0.18f, 0.48f), Col(198, 190, 166));
    gBusMB.Box(V3(4.925f, 1.10f, 0), V3(0.012f, 0.04f, 0.36f), Col(42, 42, 46));
    // headlight buckets + chrome bezels + emissive lenses
    for (int s = -1; s <= 1; s += 2)
    {
        float hz = (float)s * 0.96f;
        gBusMB.Box(V3(4.66f, 1.56f, hz), V3(0.08f, 0.40f, 0.44f), yelD);
        gBusMB.Cyl(V3(4.66f, 1.56f, hz), V3(4.78f, 1.56f, hz), 0.205f, 0.205f, 16, chrome);
        gBusEmMB.Cyl(V3(4.755f, 1.56f, hz), V3(4.83f, 1.56f, hz), 0.165f, 0.165f, 16, Col(255, 238, 176));
        gBusEmMB.Box(V3(4.72f, 1.32f, (float)s * 1.15f), V3(0.05f, 0.13f, 0.14f), Col(240, 142, 42));
    }
    // front header above windshield and upper dash
    gBusMB.Box(V3(4.22f, 2.96f, 0), V3(0.36f, 0.36f, 2.64f), yelD);
    gBusMB.Box(V3(4.12f, 1.94f, 0), V3(0.46f, 0.22f, 2.44f), Col(42, 40, 38));
    gBusMB.Box(V3(3.98f, 1.84f, 0), V3(0.42f, 0.20f, 2.30f), Col(36, 34, 33));
    // windshield frame + glass
    for (int s = -1; s <= 1; s += 2)
    {
        float zc = (float)s * 0.62f;
        gBusGlassMB.Box(V3(4.31f, 2.38f, zc), V3(0.055f, 0.98f, 1.08f), glass);
        gBusMB.Box(V3(4.28f, 2.38f, (float)s * 1.245f), V3(0.24f, 1.12f, 0.22f), yelD);
        gBusMB.Box(V3(4.35f, 1.945f, zc), V3(0.15f, 0.08f, 1.18f), darkTrim);
        gBusMB.Box(V3(4.35f, 2.805f, zc), V3(0.15f, 0.08f, 1.18f), darkTrim);
    }
    gBusMB.Box(V3(4.33f, 2.38f, 0), V3(0.13f, 0.96f, 0.11f), yelD);
    // roof marker lamps
    for (int k = -1; k <= 1; k++) gBusEmMB.Box(V3(4.13f, 3.19f, (float)k * 0.56f), V3(0.12f, 0.10f, 0.16f), Col(255, 180, 56));

    // ---- REAR: panel, rear window, emergency door seam, bumper, tail lamps ----
    gBusMB.Box(V3(XR, 0.02f, 0), V3(0.16f, 2.20f, 2.60f), ColScale(yelD, 0.92f));
    gBusGlassMB.Box(V3(XR - 0.095f, 2.36f, 0), V3(0.05f, 0.56f, 1.32f), glass);
    gBusMB.Box(V3(XR - 0.09f, 2.04f, 0), V3(0.14f, 0.08f, 1.50f), darkTrim);
    gBusMB.Box(V3(XR - 0.09f, 2.68f, 0), V3(0.14f, 0.08f, 1.50f), darkTrim);
    gBusMB.Box(V3(XR - 0.09f, 1.08f, 0), V3(0.14f, 0.10f, 1.50f), darkTrim);
    for (int k = -1; k <= 1; k += 2) gBusMB.Box(V3(XR - 0.10f, 1.88f, (float)k * 0.72f), V3(0.06f, 1.62f, 0.07f), Col(42, 36, 30));
    gBusMB.Box(V3(XR - 0.10f, 1.88f, 0), V3(0.06f, 1.62f, 0.055f), Col(42, 36, 30));
    gBusMB.Box(V3(XR - 0.14f, 1.56f, 0.50f), V3(0.07f, 0.07f, 0.18f), Col(160, 132, 76));
    gBusMB.Box(V3(XR - 0.20f, 0.90f, 0), V3(0.24f, 0.26f, 2.92f), steel);
    for (int s = -1; s <= 1; s += 2)
    {
        gBusEmMB.Box(V3(XR - 0.105f, 1.34f, (float)s * 1.06f), V3(0.055f, 0.25f, 0.22f), Col(222, 38, 28));
        gBusEmMB.Box(V3(XR - 0.105f, 1.62f, (float)s * 1.06f), V3(0.055f, 0.11f, 0.22f), Col(240, 150, 40));
    }
    gBusMB.Box(V3(XR - 0.13f, 1.36f, 0.05f), V3(0.03f, 0.26f, 0.14f), Col(20, 20, 20));
    gBusMB.Box(V3(XR - 0.13f, 1.36f, 0.39f), V3(0.03f, 0.26f, 0.14f), Col(20, 20, 20));

    // ---- SIDE MIRRORS ----
    for (int s = -1; s <= 1; s += 2)
    {
        gBusMB.Beam(V3(4.14f, 2.42f, (float)s * 1.38f), V3(4.40f, 2.42f, (float)s * 1.98f), 0.065f, steelD);
        gBusMB.Beam(V3(4.14f, 2.02f, (float)s * 1.38f), V3(4.40f, 2.16f, (float)s * 1.98f), 0.055f, steelD);
        gBusMB.Box(V3(4.42f, 2.30f, (float)s * 2.02f), V3(0.11f, 0.58f, 0.27f), Col(32, 32, 34));
        gBusMB.Box(V3(4.485f, 2.30f, (float)s * 2.02f), V3(0.015f, 0.45f, 0.19f), Col(84, 106, 118));
    }

    // ---- WHEEL WELLS AND FENDER FLARES (wheels are separate models for independent suspension) ----
    float wheelX[2] = {3.0f, -3.0f};
    for (int wi = 0; wi < 2; wi++)
    {
        float wx = wheelX[wi];
        for (int s = -1; s <= 1; s += 2)
        {
            // dark wheel-well recess and curved fender flares
            gBusMB.Box(V3(wx, 1.02f, (float)s * (ZS + 0.055f)), V3(1.48f, 0.22f, 0.06f), Col(20, 19, 18));
            for (int k = 0; k < 7; k++)
            {
                float a = PI_F * (float)k / 6.0f;
                float fr = 0.67f;
                gBusMB.Box(V3(wx + cosf(a) * fr, 0.59f + sinf(a) * fr, (float)s * (ZS + 0.13f)), V3(0.34f, 0.10f, 0.14f), yelD, V3(0, 0, 1), a * RAD2DEG + 90.0f);
            }
        }
    }

    // ---- INTERIOR: seats, backs, metal frames, ceiling, handrails ----
    for (int r = 0; r < 9; r++)
    {
        float sx = BUS_ROWS[r];
        for (int s = -1; s <= 1; s += 2)
        {
            float zc = (float)s * 0.84f;
            Color sc = ((r + (s > 0 ? 1 : 0)) % 2 == 0) ? seatA : seatB;
            gBusMB.Box(V3(sx, 1.45f, zc), V3(0.74f, 0.15f, 0.66f), sc);
            gBusMB.Box(V3(sx, 1.39f, zc), V3(0.68f, 0.05f, 0.60f), ColScale(sc, 0.72f));
            gBusMB.Box(V3(sx - 0.36f, 1.86f, zc), V3(0.13f, 0.86f, 0.66f), ColScale(sc, 0.92f));
            gBusMB.Box(V3(sx - 0.36f, 2.29f, zc), V3(0.08f, 0.06f, 0.52f), steelD);
            gBusMB.Box(V3(sx - 0.15f, 1.16f, zc - 0.23f), V3(0.065f, 0.42f, 0.065f), steelD);
            gBusMB.Box(V3(sx - 0.15f, 1.16f, zc + 0.23f), V3(0.065f, 0.42f, 0.065f), steelD);
            gBusMB.Box(V3(sx + 0.28f, 1.23f, zc), V3(0.055f, 0.34f, 0.56f), Col(48, 48, 46));
        }
    }
    // seats in the rear row and two odd jump seats
    gBusMB.Box(V3(-4.02f, 1.55f, 0), V3(0.62f, 0.16f, 2.25f), Col(52, 58, 50));
    gBusMB.Box(V3(-4.30f, 1.98f, 0), V3(0.12f, 0.90f, 2.25f), Col(48, 54, 46));
    // ceiling liner and roof bows
    gBusMB.Box(V3(-0.12f, 3.005f, 0), V3(8.55f, 0.045f, 2.34f), Col(154, 148, 132));
    for (int k = 0; k < 10; k++)
    {
        float bx = -4.25f + (float)k * 0.93f;
        gBusMB.Box(V3(bx, 2.955f, 0), V3(0.075f, 0.065f, 2.32f), (k % 2 == 0) ? yelD : Col(112, 86, 34));
        gBusMB.Cyl(V3(bx + 0.40f, 2.90f, -0.48f), V3(bx + 0.40f, 2.90f, 0.48f), 0.060f, 0.060f, 8, Col(72, 70, 66));
    }
    // stainless handrails along the aisle ceiling
    for (int s = -1; s <= 1; s += 2)
    {
        gBusMB.Cyl(V3(-3.2f, 2.86f, (float)s * 1.08f), V3(3.45f, 2.86f, (float)s * 1.08f), 0.030f, 0.030f, 8, steel);
        for (int k = 0; k < 5; k++)
        {
            float hx = -3.0f + (float)k * 1.55f;
            gBusMB.Cyl(V3(hx, 2.74f, (float)s * 1.08f), V3(hx, 2.88f, (float)s * 1.08f), 0.025f, 0.025f, 6, steel, false);
        }
    }
    // dashboard, steering wheel, step-well / door panel inside
    gBusMB.Box(V3(3.96f, 2.02f, 0.2f), V3(0.34f, 0.26f, 1.25f), Col(38, 36, 34));
    gBusMB.Cyl(V3(3.72f, 2.00f, 0.52f), V3(3.80f, 2.20f, 0.52f), 0.055f, 0.055f, 8, Col(32, 30, 30));
    gBusMB.Cyl(V3(3.71f, 2.21f, 0.52f), V3(3.85f, 2.14f, 0.52f), 0.250f, 0.235f, 14, Col(30, 28, 28));
    gBusMB.Box(V3(3.82f, 1.83f, 1.245f), V3(0.88f, 1.62f, 0.045f), Col(40, 39, 36));
    gBusGlassMB.Box(V3(3.82f, 2.38f, 1.235f), V3(0.56f, 0.62f, 0.03f), glass);
    gBusMB.Box(V3(3.82f, 1.34f, 1.225f), V3(0.88f, 0.10f, 0.06f), steelD);
    gBusMB.Box(V3(3.32f, 1.68f, 1.225f), V3(0.055f, 0.75f, 0.06f), Col(120, 116, 104));
    // exterior door outline (south side, +Z)
    for (int k = 0; k < 2; k++)
    {
        float dx = k == 0 ? 3.38f : 4.26f;
        gBusMB.Box(V3(dx, 1.92f, ZS + 0.095f), V3(0.065f, 1.95f, 0.035f), Col(44, 40, 34));
    }
    gBusMB.Box(V3(3.82f, 2.88f, ZS + 0.095f), V3(0.95f, 0.065f, 0.035f), Col(44, 40, 34));
    gBusMB.Box(V3(3.82f, 2.18f, ZS + 0.095f), V3(0.08f, 0.62f, 0.035f), Col(44, 40, 34));

    // beveled bumpers, mirrors, wipers, roof hatches and side rub rails
    gBusMB.BevBox(V3(4.40f, 1.16f, 0.0f), V3(0.20f, 0.30f, 2.55f), Col(168, 166, 156), 0.05f);
    gBusMB.BevBox(V3(-4.60f, 1.16f, 0.0f), V3(0.18f, 0.28f, 2.50f), Col(132, 130, 124), 0.05f);
    for (int s = -1; s <= 1; s += 2)
    {
        gBusMB.Cyl(V3(4.10f, 2.15f, (float)s * 1.42f), V3(4.10f, 2.15f, (float)s * 1.72f), 0.022f, 0.022f, 6, Col(30, 30, 30), false);
        gBusMB.BevBox(V3(4.12f, 2.22f, (float)s * 1.78f), V3(0.12f, 0.34f, 0.20f), Col(46, 46, 42), 0.025f);
        gBusMB.Cyl(V3(4.32f, 2.05f, (float)s * 0.72f), V3(4.12f, 2.72f, (float)s * 0.72f), 0.016f, 0.012f, 5, Col(26, 26, 26), false);
        gBusMB.BevBox(V3(0.0f, 1.58f, (float)s * (ZS + 0.06f)), V3(8.45f, 0.11f, 0.09f), Col(110, 88, 32), 0.022f);
        for (int k = 0; k < 5; k++)
            gBusMB.BevBox(V3(-3.6f + (float)k * 1.8f, 1.10f, (float)s * (ZS + 0.05f)), V3(1.45f, 0.09f, 0.06f), Col(146, 108, 32), 0.02f);
    }
    for (int k = 0; k < 2; k++)
    {
        float hx = -1.8f + (float)k * 2.4f;
        gBusMB.BevBox(V3(hx, 2.98f, 0.0f), V3(1.15f, 0.10f, 0.95f), Col(164, 154, 132), 0.03f);
        gBusMB.Box(V3(hx, 3.045f, 0.0f), V3(0.95f, 0.03f, 0.75f), Col(58, 66, 68));
    }
    // ---- SEPARATE WHEEL MODEL (one wheel, centered on its axle; mounted at 4 corners) ----
    gBusWheelMB.Reset();
    {
        Color rubber = Col(25, 24, 23), steel = Col(132, 130, 120), steelD = Col(82, 82, 78);
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, -0.17f), V3(0.0f, 0.0f, 0.17f), 0.57f, 0.57f, 18, rubber);
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, -0.215f), V3(0.0f, 0.0f, -0.175f), 0.50f, 0.48f, 18, Col(34, 33, 32));
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, 0.175f), V3(0.0f, 0.0f, 0.215f), 0.48f, 0.50f, 18, Col(34, 33, 32));
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, 0.18f), V3(0.0f, 0.0f, 0.24f), 0.275f, 0.25f, 14, steel);
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, -0.24f), V3(0.0f, 0.0f, -0.18f), 0.25f, 0.275f, 14, steel);
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, 0.22f), V3(0.0f, 0.0f, 0.27f), 0.105f, 0.09f, 10, steelD);
        gBusWheelMB.Cyl(V3(0.0f, 0.0f, -0.27f), V3(0.0f, 0.0f, -0.22f), 0.09f, 0.105f, 10, steelD);
        for (int k = 0; k < 12; k++)
        {
            float a = 2.0f * PI_F * (float)k / 12.0f;
            gBusWheelMB.Box(V3(cosf(a) * 0.565f, sinf(a) * 0.565f, (k % 2 == 0 ? 0.02f : -0.02f)), V3(0.12f, 0.12f, 0.36f), (k % 2 == 0 ? Col(38, 36, 35) : Col(18, 18, 18)), V3(0, 0, 1), a * RAD2DEG);
        }
    }
    // ---- BUS BODY WHEEL ARCH BOXES & FINAL BUILD ----
    gBusModel = gBusMB.Build(gWorldShader, gMetalTex);
    gBusWheelModel = gBusWheelMB.Build(gWorldShader, gMetalTex);
    gBusGlassModel = gBusGlassMB.Build(gWorldShader, gWhiteTex);
    gBusEmModel = gBusEmMB.Build(gWorldShader, gWhiteTex);
    TraceLog(LOG_INFO, "Bus mesh vertices: %d (glass %d, lamps %d)", (int)(gBusMB.verts.size() / 3), (int)(gBusGlassMB.verts.size() / 3), (int)(gBusEmMB.verts.size() / 3));
    TraceLog(LOG_INFO, "Farm mesh vertices: %d (emissive %d)", (int)(gFarmMB.verts.size() / 3), (int)(gFarmEmMB.verts.size() / 3));
}

// ============================================================================
//  CHARACTERS, MISSING-SPRITE FRAMES, PLAYER PROFILE, ROSTER
// ============================================================================

enum Personality { P_CURIOUS = 0, P_SCARED, P_CLOWN, P_OBLIVIOUS };

struct Character
{
    std::string name;
    std::string assetPath;
    Texture2D raw;
    RenderTexture2D fallback;
    Texture2D display;
    bool hasRaw;
    bool hasFallback;
    int personality;
    bool alive;
    float friendship;
    int talks;
    Color accent;
};

static Character gChars[10]; // 0 Addie, 1 Mr. Barnaby, 2..9 classmates 1..8
static std::string gFields[5] = {"", "", "", "", ""}; // name, best friend, optional friends 2..4
static int gGender = -1; // -1 unselected, 0 male, 1 female, 2 other
static const char *GENDER_LABELS[3] = {"MALE", "FEMALE", "OTHER"};

struct PlayerProfile
{
    std::string name;
    std::string friendName;
    const char *subj;
    const char *obj;
    const char *poss;
};
static PlayerProfile gProfile = {"", "", "they", "them", "their"};
static int gBond = 0;

static std::string TrimStr(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && s[a] == ' ') a++;
    while (b > a && s[b - 1] == ' ') b--;
    return s.substr(a, b - a);
}

static std::string ReplaceAll(std::string s, const std::string &from, const std::string &to)
{
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos)
    {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

// Dynamic token expansion: {name} {friend} {subj} {obj} {poss} {teach}
static std::string FormatText(const std::string &in)
{
    std::string s = in;
    s = ReplaceAll(s, "{name}", gProfile.name);
    s = ReplaceAll(s, "{friend}", gProfile.friendName);
    s = ReplaceAll(s, "{subj}", gProfile.subj);
    s = ReplaceAll(s, "{obj}", gProfile.obj);
    s = ReplaceAll(s, "{poss}", gProfile.poss);
    s = ReplaceAll(s, "{teach}", "Mr. Barnaby");
    for (int i = 3; i <= 9; i++)
    {
        char tok[6];
        snprintf(tok, sizeof(tok), "{n%d}", i);
        s = ReplaceAll(s, tok, gChars[i].name);
    }
    return s;
}

static RenderTexture2D MakeFallbackBadge(const Character &c)
{
    // Strict missing-sprite rule: only a plain white-bordered transparent frame
    // with minimal white text showing the exact missing filename. No placeholder art.
    RenderTexture2D rt = LoadRenderTexture(448, 640);
    BeginTextureMode(rt);
    ClearBackground(BLANK);
    DrawRectangleLinesEx(Rectangle{8, 8, 432, 624}, 8, WHITE);
    DrawRectangleLinesEx(Rectangle{24, 24, 400, 592}, 2, Color{255, 255, 255, 150});
    const char *l1 = "MISSING:";
    const std::string l2 = c.assetPath;
    float w1 = MeasureTextEx(GetFontDefault(), l1, 50.0f, 1.0f).x;
    float w2 = MeasureTextEx(GetFontDefault(), l2.c_str(), 27.0f, 1.0f).x;
    if (w2 > 392.0f) w2 = 392.0f;
    DrawTextEx(GetFontDefault(), l1, Vector2{224.0f - w1 * 0.5f, 262.0f}, 50.0f, 1.0f, WHITE);
    DrawTextEx(GetFontDefault(), l2.c_str(), Vector2{224.0f - w2 * 0.5f, 344.0f}, 27.0f, 1.0f, WHITE);
    EndTextureMode();
    SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    return rt;
}

static void RefreshCharacterFallback(int idx)
{
    Character &c = gChars[idx];
    if (c.hasRaw) return;
    if (c.hasFallback)
    {
        UnloadRenderTexture(c.fallback);
        c.fallback = RenderTexture2D{0};
        c.hasFallback = false;
    }
    if (c.display.id != 0) { UnloadTexture(c.display); c.display = Texture2D{0}; }
    c.fallback = MakeFallbackBadge(c);
    c.hasFallback = true;
    // Convert the RenderTexture badge into an upright display texture for 3D billboards.
    Image img = LoadImageFromTexture(c.fallback.texture);
    ImageFlipVertical(&img);
    c.display = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(c.display, TEXTURE_FILTER_BILINEAR);
}

static void InitCharacters()
{
    struct Def { const char *file; const char *nm; int pers; Color accent; };
    Def defs[10] = {
        {"assets/addie.png", "ADDIE", P_OBLIVIOUS, Col(156, 24, 20, 255)},
        {"assets/teacher.png", "MR. BARNABY", P_OBLIVIOUS, Col(126, 132, 138, 255)},
        {"assets/classmate1.png", "SAM", P_CLOWN, Col(212, 138, 46, 255)},
        {"assets/classmate2.png", "MAYA", P_SCARED, Col(176, 86, 116, 255)},
        {"assets/classmate3.png", "DIEGO", P_CURIOUS, Col(72, 132, 174, 255)},
        {"assets/classmate4.png", "ROSA", P_OBLIVIOUS, Col(170, 116, 62, 255)},
        {"assets/classmate5.png", "ELI", P_SCARED, Col(98, 146, 112, 255)},
        {"assets/classmate6.png", "JUNE", P_CURIOUS, Col(132, 112, 184, 255)},
        {"assets/classmate7.png", "OTIS", P_CLOWN, Col(188, 120, 72, 255)},
        {"assets/phone_kid.png", "Jerbadyuh", P_OBLIVIOUS, Col(86, 154, 156, 255)},
    };
    for (int i = 0; i < 10; i++)
    {
        Character &c = gChars[i];
        memset(&c.raw, 0, sizeof(c.raw));
        memset(&c.fallback, 0, sizeof(c.fallback));
        memset(&c.display, 0, sizeof(c.display));
        c.hasRaw = false;
        c.hasFallback = false;
        c.assetPath = defs[i].file;
        c.name = defs[i].nm;
        c.personality = defs[i].pers;
        c.alive = true;
        c.friendship = (i == 2) ? 45.0f : (i == 1 ? 15.0f : 20.0f);
        c.talks = 0;
        c.accent = defs[i].accent;
        // Strict missing-sprite rule: always attempt LoadTexture on the real asset path.
        c.raw = LoadTexture(c.assetPath.c_str());
        c.hasRaw = (c.raw.id != 0);
        if (!c.hasRaw) RefreshCharacterFallback(i);
        TraceLog(LOG_INFO, "%s -> %s", c.assetPath.c_str(), c.hasRaw ? "loaded" : "missing sprite frame");
    }
}

static void RefreshAllFallbacks()
{
    for (int i = 0; i < 10; i++) RefreshCharacterFallback(i);
}

static Texture2D CharTexture(int idx)
{
    if (gChars[idx].hasRaw) return gChars[idx].raw;
    if (gChars[idx].display.id != 0) return gChars[idx].display;
    return gChars[idx].fallback.texture;
}

static float CharAspect(int idx)
{
    Texture2D t = CharTexture(idx);
    if (t.height <= 0) return 0.8f;
    return ClampF((float)t.width / (float)t.height, 0.56f, 1.35f);
}

static const char *AUTO_NAMES[] = {"Maya", "Diego", "Rosa", "Eli", "June", "Otis", "Nina", "Hank", "Cora", "Wes", "Tess", "Hugo", "Lena", "Rafe", "Ivy", "Milo", "Opal", "Dean", "Faye", "Caleb"};
static const int AUTO_NAME_COUNT = 20;

static bool NameUsed(const std::string &n, int upto)
{
    for (int i = 2; i < upto; i++)
        if (UpperStr(gChars[i].name) == UpperStr(n)) return true;
    return false;
}

// Finalize the roster from the wooden-board inputs. Empty optional seats are
// filled with randomized (unique) names; the best friend seat is never auto-randomized.
static void ApplyRoster()
{
    std::string nm = TrimStr(gFields[0]);
    if (nm.empty()) nm = "Jesse";
    std::string bf = TrimStr(gFields[1]);
    if (bf.empty()) bf = "Sam";
    gFields[0] = nm;
    gFields[1] = bf;
    gProfile.name = nm;
    gProfile.friendName = bf;
    if (gGender == 0) { gProfile.subj = "he"; gProfile.obj = "him"; gProfile.poss = "his"; }
    else if (gGender == 1) { gProfile.subj = "she"; gProfile.obj = "her"; gProfile.poss = "her"; }
    else { gProfile.subj = "they"; gProfile.obj = "them"; gProfile.poss = "their"; }

    gChars[2].name = bf;
    for (int i = 0; i < 3; i++)
    {
        std::string f = TrimStr(gFields[2 + i]);
        gChars[3 + i].name = f;
    }
    // unique randomized fill for remaining classmates 5..8
    uint32_t seed = (uint32_t)(GetTime() * 1000.0) ^ ((uint32_t)nm.size() * 2654435761u) ^ ((uint32_t)bf.size() * 40503u) ^ (uint32_t)gGender * 7919u;
    uint32_t oldState = gRngState;
    gRngState = seed | 1u;
    int start = RandInt(0, AUTO_NAME_COUNT - 1);
    for (int idx = 3; idx <= 9; idx++)
    {
        if (!TrimStr(gChars[idx].name).empty()) continue;
        for (int tries = 0; tries < AUTO_NAME_COUNT * 2; tries++)
        {
            int pick = (start + idx * 3 + tries) % AUTO_NAME_COUNT;
            std::string cand = AUTO_NAMES[pick];
            if (!NameUsed(cand, idx) && UpperStr(cand) != UpperStr(nm) && UpperStr(cand) != UpperStr(bf))
            {
                gChars[idx].name = cand;
                break;
            }
        }
        if (TrimStr(gChars[idx].name).empty()) gChars[idx].name = "Classmate " + std::to_string(idx - 1);
    }
    gRngState = oldState;

    for (int i = 0; i < 10; i++)
    {
        gChars[i].alive = true;
        gChars[i].talks = 0;
        gChars[i].friendship = (i == 2) ? 45.0f : (i == 1 ? 15.0f : 20.0f);
    }
    gBond = 0;
    for (int i = 1; i < 10; i++) gBond += (int)gChars[i].friendship;
    RefreshAllFallbacks();
}

static int FriendsAliveCount()
{
    int n = 0;
    for (int i = 2; i <= 9; i++) if (gChars[i].alive) n++;
    return n;
}

static const char *TALK_CHOICES[3] = {"DROP A DAD JOKE", "WHISPER CURSED LORE", "SCREAM LET'S GO!!!"};

static const char *OPEN_ADDIE[3] = {
    "...Hey {name}. I can smell your fear. It smells like fruit snacks. Don't sit near the windows. The glass is... hungry.",
    "If Mr. Barnaby asks, we never spoke. Also, your shoelaces are untied. That's not a threat. ...Yet.",
    "You hear that? The bus engine is whispering my name. It's saying 'skibidi.' Keep listening when we get inside.",
};
static const char *OPEN_GENERIC[4][2] = {
    {"Okay, real question: why is a field trip to a slaughterhouse allowed? I asked the school board and they sent me a coupon for beef jerky.", "You see that fence? I counted forty-one red spots and one ghost. The ghost gave me a thumbs up."},
    {"Dude, I don't like how quiet it is. My fight-or-flight response chose 'lie down and cry.'", "Something just moved by the silo. It waved at me. {name}, why did it know my name?!"},
    {"If Mr. Barnaby starts a tour, I'm asking where the gift shop is. I want a keychain of his mustache.", "Bro, I think Addie's staring at us. She's doing that thing where she doesn't blink. Like a snake. Or a teacher."},
    {"Do you think they have Wi-Fi out here? I need to post about this dirt. This dirt is SO postable.", "Wait, are we allowed to touch the cows? Where are the cows? Is this a farm or a really big shed?"},
};
static const char *OPEN_BEST[3] = {
    "Bro, if this field trip takes more than an hour, I'm calling your mom, your dad, your goldfish, and a priest.",
    "You good? You keep looking at the back of the bus. Is there a spider? If there's a spider, I'm gonna hold your hand, bro. No homo. Wait.",
    "Lowkey, this farm gives me villain-origin-story vibes. Don't leave me with the weird kids. Or the normal kids. Or the cows.",
};
static const char *OPEN_TEACHER[2] = {
    "Yes, {name}? Make it quick, we're behind schedule. And no, I will not do a Fortnite dance.",
    "{name}, I hope this is about Sonoma history and not another question about 'the lore' of the bus driver.",
};

static const char *REPLY_ADDIE[3][2] = {
    {"Ha. ...That was so bad I almost forgot to lock the doors. Almost.", "Funny. Addie likes funny. Laugh again and I'll add you to the special guest list."},
    {"You noticed. Good. When the saws start, stand behind the yellow line. For legal reasons. It's a joke. ...It's not a joke.", "Keep your voice down. The bus hears everything. The bus and I are tight."},
    {"Enjoy the tour. It's the last one. ...I mean the last one today! Ha ha. School!", "Sure. Hyped. Just don't walk through the door first. Or do. I'm not your guidance counselor."},
};
// [personality][choice][variant]: curious, scared, class-clown, oblivious
static const char *REPLY_GENERIC[4][3][2] = {
    {
        {"Okay, that was terrible. I'm writing it in my notes. 'Best evidence for human extinction.'", "That was the worst joke I've ever heard. Do it again. I'm doing a study."},
        {"Fascinating. My hypothesis was 'normal trip', but your vibe suggests 'cursed field trip.' New hypothesis: run.", "You see it too? I thought I was losing it. Wait, I AM losing it. Cool, cool, cool."},
        {"Alright, I'm kinda excited now. History, tetanus, AND a questionable amount of energy!", "Your enthusiasm is statistically alarming. I'm in. For science."},
    },
    {
        {"Not funny. Okay, a little funny. Don't leave me. I'll cry and it'll be loud.", "I'm laughing so I don't cry. That's normal, right? Why is the bus cold?"},
        {"WHY WOULD YOU SAY THAT? Now I have to look. I don't want to look. I'm looking. AAAAAA.", "If I hear ONE chainsaw, I'm calling my mom. She's a lawyer."},
        {"Hyped? I feel like I'm gonna throw up. But with confidence! Okay. Stay where I can see you.", "I'll act brave! I've seen a movie about this. Don't go in the barn. We're going in the barn, aren't we?"},
    },
    {
        {"Ayy, that was mid. Okay, it was kinda funny. I'm stealing it and telling everyone it was mine.", "Bro, that joke just killed me. I'm a ghost now. I'm haunting this bus. Boo. Skibidi."},
        {"Nope. If a hook grabs me, I'm haunting you first. After I finish my snack.", "Grape juice, bro. Obviously. ...Why is it still warm? And why does it have a heartbeat?"},
        {"LET'S GOOOO! If a ghost shows up, I'm asking for a selfie and a duet!", "I'm so hyped I might actually pay attention. Nothing can stop us! Except maybe that suspicious door."},
    },
    {
        {"I don't get it. Wait, was that a joke? I'll laugh later. I wrote it down in my phone notes. 'Laugh at this.'", "Huh? Oh, you're being funny. Nice one! I guess. Is funny like a feeling? I love feelings."},
        {"Bro, it's a farm. Farms smell weird. You need to relax and sniff some air. Wait, not that air.", "Oh, those aren't for coats? Why are there so many? Are we doing a play about hooks?"},
        {"Same! I hope we see a cow. Or a tractor. Or a really big rock with a face!", "I love field trips! No math, no rules, and if I get lost, I'll just ask a cow for directions."},
    },
};
static const char *REPLY_BEST[3][2] = {
    {"That joke was so bad I felt my brain leave my body. Respect, bro.", "I'm screenshotting that to my therapist's group chat. We meet on Thursdays."},
    {"Dude, why would you say that out loud on a cursed bus? Now my soul is itchy.", "You're not funny when you're right, and you're being SO right right now."},
    {"LET'S GOOOO! If this turns into a horror movie, I call being the one who trips on nothing!", "You're doing the happy clap again. I love it. We're all gonna die of embarrassment."},
};
static const char *REPLY_TEACHER[3][2] = {
    {"Save the comedy for the yearbook, {name}. I am legally required to laugh. Ha. Ha. Ha.", "Very funny. Now let us focus on Sonoma's agricultural history and my retirement countdown."},
    {"That is not in the curriculum. Please stop using my full name as a spell.", "It's grape juice. Do not repeat that to the other students. Or the grapes."},
    {"I admire the spirit, {name}. Channel it into a worksheet. I have forty-two copies.", "That's the spirit! Stay close to the group. Closer. Like a baby duck. A loud baby duck."},
};

static std::string OpeningLine(int npc, int variant)
{
    if (npc == 0) return FormatText(OPEN_ADDIE[variant % 3]);
    if (npc == 2) return FormatText(OPEN_BEST[variant % 3]);
    if (npc == 1) return FormatText(OPEN_TEACHER[variant % 2]);
    int p = ClampF((float)gChars[npc].personality, 0.0f, 3.0f);
    return FormatText(OPEN_GENERIC[(int)p][variant % 2]);
}

static std::string ReplyLine(int npc, int choice, int variant)
{
    choice = choice < 0 ? 0 : (choice > 2 ? 2 : choice);
    if (npc == 0) return FormatText(REPLY_ADDIE[choice][variant % 2]);
    if (npc == 2) return FormatText(REPLY_BEST[choice][variant % 2]);
    if (npc == 1) return FormatText(REPLY_TEACHER[choice][variant % 2]);
    int p = ClampF((float)gChars[npc].personality, 0.0f, 3.0f);
    return FormatText(REPLY_GENERIC[(int)p][choice][variant % 2]);
}

static int ChoiceGain(int npc, int choice)
{
    int p = gChars[npc].personality;
    int base = 9;
    if (p == P_CURIOUS) base += (choice == 1) ? 7 : (choice == 2 ? 2 : 2);
    else if (p == P_SCARED) base += (choice == 1) ? 4 : (choice == 2 ? 1 : 0);
    else if (p == P_CLOWN) base += (choice == 0) ? 7 : (choice == 2 ? 3 : 2);
    else if (p == P_OBLIVIOUS) base += (choice == 2) ? 5 : (choice == 0 ? 1 : -1);
    if (npc == 0) base += 3;
    if (npc == 2) base += 3;
    if (npc == 1) base += 2;
    return base < 6 ? 6 : base;
}

struct TalkState
{
    bool active;
    int npc;
    int stage; // 0 = choose, 1 = reply
    std::string speaker;
    std::string line;
    int lastGain;
    float openGuard;
    int sel; // keyboard-highlighted choice (arrow keys / W-S)
};
static TalkState gTalk = {false, -1, 0, "", "", 0, 0.0f, 0};

static void BeginTalk(int npc)
{
    if (gTalk.active || npc < 0 || npc > 9) return;
    Character &c = gChars[npc];
    gTalk.active = true;
    gTalk.npc = npc;
    gTalk.stage = 0;
    gTalk.speaker = c.name;
    gTalk.line = OpeningLine(npc, c.talks);
    gTalk.lastGain = 0;
    gTalk.sel = 0;
    gTalk.openGuard = 0.20f; // the key that opened the talk must not confirm a choice in the same frame
    c.talks++;
    gSynth.SfxTalkBlip(npc);
}

static void ChooseTalk(int choice)
{
    if (!gTalk.active || gTalk.stage != 0) return;
    Character &c = gChars[gTalk.npc];
    int gain = ChoiceGain(gTalk.npc, choice);
    gTalk.lastGain = gain;
    gBond += gain;
    c.friendship = fminf(100.0f, c.friendship + (float)gain * 0.65f);
    gTalk.line = ReplyLine(gTalk.npc, choice, c.talks);
    gTalk.stage = 1;
    gSynth.SfxTalkBlip(gTalk.npc + choice + 1);
}

static void CloseTalk()
{
    gTalk.active = false;
    gTalk.npc = -1;
    gTalk.stage = 0;
    gTalk.sel = 0;
    gTalk.openGuard = 0.15f;
}

// ============================================================================
//  FULL-WIDTH MOVIE SUBTITLES (pinned to the very bottom, 100% width)
// ============================================================================

struct SubLine { std::string text; float dur; };
static std::vector<SubLine> gSubQueue;
static float gSubElapsed = 0.0f;
static int gSubLastReveal = 0;

static void ClearSubs()
{
    gSubQueue.clear();
    gSubElapsed = 0.0f;
    gSubLastReveal = 0;
}

static void SayNow(const std::string &text, float dur)
{
    ClearSubs();
    gSubQueue.push_back(SubLine{FormatText(text), dur});
}

static void Say(const std::string &text, float dur)
{
    std::string t = FormatText(text);
    float minDur = (float)t.size() / 62.0f + 0.9f;
    if (dur < minDur) dur = minDur;
    gSubQueue.push_back(SubLine{t, dur});
}

static void UpdateSubs(float dt)
{
    if (gSubQueue.empty()) return;
    gSubElapsed += dt;
    SubLine &cur = gSubQueue.front();
    int reveal = (int)(gSubElapsed * 62.0f);
    int len = (int)cur.text.size();
    if (reveal > len) reveal = len;
    if (reveal > gSubLastReveal)
    {
        int blipAt = gSubLastReveal + 3 - (gSubLastReveal % 3);
        if (blipAt <= reveal && blipAt > 0 && cur.text[(size_t)(blipAt - 1) % cur.text.size()] != ' ') gSynth.SfxBlip(blipAt);
    }
    gSubLastReveal = reveal;
    if (gSubElapsed >= cur.dur)
    {
        gSubQueue.erase(gSubQueue.begin());
        gSubElapsed = 0.0f;
        gSubLastReveal = 0;
    }
}

static std::string CurrentSubText()
{
    if (gSubQueue.empty()) return "";
    const std::string &t = gSubQueue.front().text;
    int reveal = (int)(gSubElapsed * 62.0f);
    if (reveal > (int)t.size()) reveal = (int)t.size();
    if (reveal < 0) reveal = 0;
    return t.substr(0, (size_t)reveal);
}

// ============================================================================
//  3D PARTICLES: Sonoma mist, dust motes, drizzle -> heavy red lockdown rain
// ============================================================================

enum ParticleType { PT_MIST = 0, PT_DUST, PT_RAIN, PT_GLOW, PT_SPARK };

struct Particle
{
    Vector3 pos, vel;
    float life, maxLife, size, drag, gravity;
    int type;
    Color color;
};

static std::vector<Particle> gParts;
static Texture2D gSoftTex = {0};
static float gEmitAcc[6] = {0, 0, 0, 0, 0, 0};
static float gWeatherRain = 0.0f; // 0 dry, 0.2 drizzle, 1 heavy red deluge
static float gWeatherRed = 0.0f;

static void InitParticles()
{
    gParts.clear();
    gParts.reserve(640);
    Image img = GenImageColor(48, 48, BLANK);
    for (int y = 0; y < 48; y++)
        for (int x = 0; x < 48; x++)
        {
            float dx = (float)x - 23.5f, dy = (float)y - 23.5f;
            float r = sqrtf(dx * dx + dy * dy) / 23.5f;
            float a = Clamp01(1.0f - r);
            a = a * a * (3.0f - 2.0f * a);
            ImageDrawPixel(&img, x, y, Color{255, 255, 255, (unsigned char)(a * 255.0f)});
        }
    gSoftTex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(gSoftTex, TEXTURE_FILTER_POINT); // chunky pixel particles
}

static void SpawnParticle(int type, Vector3 pos, Vector3 vel, float life, float size, Color color, float drag = 0.0f, float gravity = 0.0f)
{
    Particle p;
    p.type = type; p.pos = pos; p.vel = vel; p.life = life; p.maxLife = life; p.size = size; p.color = color; p.drag = drag; p.gravity = gravity;
    if (gParts.size() < 620) gParts.push_back(p);
    else
    {
        // replace a random weather particle
        int idx = RandInt(0, (int)gParts.size() - 1);
        if (gParts[idx].type == PT_MIST || gParts[idx].type == PT_DUST || gParts[idx].type == PT_RAIN) gParts[idx] = p;
    }
}

static void SpawnBurst(Vector3 pos, Color c, int count, float speed, float size, float life, float gravity, int type = PT_GLOW)
{
    for (int i = 0; i < count; i++)
    {
        Vector3 dir = VNorm(V3(RandRange(-1, 1), RandRange(-0.3f, 1.0f), RandRange(-1, 1)));
        float sp = speed * RandRange(0.35f, 1.0f);
        SpawnParticle(type, VAdd(pos, VMul(dir, RandRange(0.05f, 0.45f))), VMul(dir, sp), life * RandRange(0.55f, 1.0f), size * RandRange(0.6f, 1.25f), c, 0.6f, gravity);
    }
}

static void UpdateParticles(float dt, Vector3 focus, float floorY, bool indoorArena)
{
    // emit weather around the camera focus
    float mistRate = 5.5f + 3.0f * gWeatherRain;
    float dustRate = 8.0f;
    float rainRate = 1.0f + 46.0f * gWeatherRain;
    if (indoorArena) { mistRate *= 0.55f; dustRate *= 0.6f; }
    gEmitAcc[0] += dt * mistRate;
    gEmitAcc[1] += dt * dustRate;
    gEmitAcc[2] += dt * rainRate;
    while (gEmitAcc[0] >= 1.0f)
    {
        gEmitAcc[0] -= 1.0f;
        Vector3 p = V3(focus.x + RandRange(-26, 26), floorY + RandRange(0.3f, 2.6f), focus.z + RandRange(-26, 26));
        Color c = gWeatherRed > 0.2f ? ColMix(Col(144, 112, 106), Col(130, 34, 30), gWeatherRed) : Col(166, 134, 128);
        float a = 22.0f + 18.0f * gWeatherRed;
        c.a = (unsigned char)a;
        SpawnParticle(PT_MIST, p, V3(RandRange(-0.35f, 0.35f), RandRange(-0.03f, 0.10f), RandRange(-0.25f, 0.25f)), RandRange(5.0f, 10.0f), RandRange(2.2f, 4.8f), c);
    }
    while (gEmitAcc[1] >= 1.0f)
    {
        gEmitAcc[1] -= 1.0f;
        Vector3 p = V3(focus.x + RandRange(-11, 11), floorY + RandRange(0.4f, 4.2f), focus.z + RandRange(-11, 11));
        Color c = (gWeatherRed > 0.3f) ? Col(188, 78, 56, 155) : Col(216, 190, 142, 150);
        SpawnParticle(PT_DUST, p, V3(RandRange(-0.25f, 0.25f), RandRange(0.02f, 0.22f), RandRange(-0.25f, 0.25f)), RandRange(3.5f, 7.5f), RandRange(0.055f, 0.14f), c);
    }
    float wind = 1.8f + 3.8f * gWeatherRed;
    while (gEmitAcc[2] >= 1.0f)
    {
        gEmitAcc[2] -= 1.0f;
        Vector3 p = V3(focus.x + RandRange(-19, 17), floorY + RandRange(5.0f, 12.0f), focus.z + RandRange(-17, 19));
        float fall = RandRange(15.0f, 22.0f) + 9.0f * gWeatherRain;
        Color c = gWeatherRed > 0.25f ? Col((int)LerpF(176, 230, gWeatherRed), (int)LerpF(176, 38, gWeatherRed), (int)LerpF(184, 28, gWeatherRed), (int)LerpF(95, 190, gWeatherRed)) : Col(174, 182, 186, 105);
        SpawnParticle(PT_RAIN, p, V3(RandRange(-wind, -wind * 0.4f), -fall, RandRange(0.5f, 2.4f)), RandRange(0.9f, 1.5f), 1.0f, c, 0.0f, 0.0f);
    }
    for (size_t i = 0; i < gParts.size();)
    {
        Particle &p = gParts[i];
        p.life -= dt;
        bool dead = p.life <= 0.0f;
        p.vel.y += p.gravity * dt;
        if (p.drag > 0.0f)
        {
            float d = fmaxf(0.0f, 1.0f - p.drag * dt);
            p.vel.x *= d; p.vel.z *= d;
        }
        p.pos = VAdd(p.pos, VMul(p.vel, dt));
        if (p.type == PT_RAIN && p.pos.y < floorY - 0.05f) dead = true;
        if (p.type == PT_MIST && (fabsf(p.pos.x - focus.x) > 42.0f || fabsf(p.pos.z - focus.z) > 42.0f)) dead = true;
        if (dead) { gParts[i] = gParts.back(); gParts.pop_back(); }
        else i++;
    }
}

static void DrawParticles(Camera3D cam)
{
    // rain and spark lines first
    for (size_t i = 0; i < gParts.size(); i++)
    {
        const Particle &p = gParts[i];
        if (p.type == PT_RAIN)
        {
            float fade = Clamp01(p.life / 0.35f);
            Color c = p.color; c.a = (unsigned char)((float)c.a * fade);
            DrawLine3D(p.pos, VSub(p.pos, VMul(p.vel, 0.052f + 0.022f * gWeatherRain)), c);
        }
        else if (p.type == PT_SPARK)
        {
            Color c = p.color; c.a = (unsigned char)(255.0f * Clamp01(p.life / p.maxLife));
            DrawLine3D(p.pos, VSub(p.pos, VMul(p.vel, 0.05f)), c);
        }
    }
    // billboard puffs: mist, dust, glow/blood bursts
    Rectangle src = Rectangle{0, 0, (float)gSoftTex.width, (float)gSoftTex.height};
    for (size_t i = 0; i < gParts.size(); i++)
    {
        const Particle &p = gParts[i];
        if (p.type == PT_RAIN || p.type == PT_SPARK) continue;
        float k = Clamp01(p.life / p.maxLife);
        Color c = p.color;
        float fade = p.type == PT_MIST ? fminf(1.0f, fminf((1.0f - k) * 3.0f, k * 1.7f)) : k;
        c.a = (unsigned char)((float)c.a * fade);
        if (c.a < 2) continue;
        float sz = p.size;
        if (p.type == PT_MIST) sz *= 1.25f + (1.0f - k) * 0.6f;
        DrawBillboardRec(cam, gSoftTex, src, p.pos, Vector2{sz, sz}, c);
    }
}

// ============================================================================
//  GAME STATE, ACT I (BUS + FARM TOUR), ACT II (LOCKDOWN)
// ============================================================================

enum GameState { ST_TITLE = 0, ST_SETUP, ST_BUS, ST_TOUR, ST_LOCKDOWN, ST_ARENA, ST_DEATH, ST_ESCAPE, ST_WIN };
enum InteractMode { IM_NONE = 0, IM_TALK = 1, IM_ENTER_BARN = 2 };

static GameState gState = ST_TITLE;
static float gTime = 0.0f;
static float gStateTime = 0.0f;
static float gWorldTime = 0.0f;
static bool gQuitRequested = false;
static bool gShowControls = false;
static int gFocusField = -1;
static float gDoorOpen = 1.0f;
static float gLockT = 0.0f;
static int gLockEvIdx = 0;
static float gSkipHold = 0.0f;
static float gScreenFlash = 0.0f;
static float gCamShake = 0.0f;
static int gInteractNpc = -1;
static int gInteractMode = IM_NONE;

struct PlayerState
{
    Vector3 pos;
    float yaw, pitch;
    float bobPhase;
    float bobAmount;
};
static PlayerState gPlayer = {Vector3{26.2f, 0.0f, 30.0f}, -1.0f, 0.0f, 0.0f, 0.0f};
static Camera3D gCam = {0};
static float gCamFovy = 65.0f;
static const float EYE_HEIGHT = 1.68f;

// Bus suspension and player combat/health state (declared early: shared across states).
static float gBusSuspHeave = 0.0f, gBusSuspHeaveVel = 0.0f;
static float gBusSuspPitch = 0.0f, gBusSuspPitchVel = 0.0f;
static float gBusSuspRoll = 0.0f, gBusSuspRollVel = 0.0f;
// Free-driving escape state: bus pose and four independent wheel stations (FL, FR, RL, RR).
static float gBusZ = 27.0f;
static float gBusHeading = 0.0f;
static float gBusVelX = 0.0f, gBusVelZ = 0.0f;
static float gBusYawRate = 0.0f;
static float gBusSteer = 0.0f;
static float gBusWheelTravel[4] = {0, 0, 0, 0};
static float gBusWheelComp[4] = {0, 0, 0, 0};
static float gBusWheelSpin[4] = {0, 0, 0, 0};
static float gBusRideY = 0.0f; // ground height under the bus while driving to town
static float gBusPrevAx = 0.0f, gBusPrevAy = 0.0f; // smoothed body accelerations for weight transfer
static float gEscapeCamYaw = 0.0f, gEscapeCamPitch = 0.0f;
static float gEscapeLookGuard = 0.0f; // ignore pointer-lock mouse jumps right after entering the bus
static int gEscapePhase = 0; // 0 on foot, 1 driving, 2 arrived and fading out
static float gEscapeFade = 0.0f;
static bool gEscapeCanEnter = false;
static float gBusDriveSpeed = 0.0f;
static float gPunchT = 0.0f;
static float gPunchCd = 0.0f;
static bool gPunchActive = false;
static bool gPunchHitDone = false;
static const float PLAYER_MAX_HP = 100.0f;
static float gPlayerHp = PLAYER_MAX_HP;
static float gPlayerHurtCd = 0.0f;
static float gPlayerHurtFlash = 0.0f;

static void ResetArena(bool fromStory);
static void GoTitle();
static void InitTour(bool dragged = false);
static void StartLockdown();
static void CollideArena(Vector3 &p, float rad);

static inline Vector3 PlayerForwardXZ(float yaw) { return V3(sinf(yaw), 0.0f, -cosf(yaw)); }
static inline Vector3 PlayerRightXZ(float yaw) { return V3(cosf(yaw), 0.0f, sinf(yaw)); }
static Vector3 ForwardFromYawPitch(float yaw, float pitch)
{
    return V3(sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch));
}

// ---- collision helpers ----
struct AABB2 { float x0, x1, z0, z1; };
struct Circle2 { float x, z, r; };

static void PushOutAABB(Vector3 &p, float rad, float x0, float x1, float z0, float z1)
{
    float nx0 = x0 - rad, nx1 = x1 + rad, nz0 = z0 - rad, nz1 = z1 + rad;
    if (p.x > nx0 && p.x < nx1 && p.z > nz0 && p.z < nz1)
    {
        float dl = p.x - nx0, dr = nx1 - p.x, dn = p.z - nz0, df = nz1 - p.z;
        float m = fminf(fminf(dl, dr), fminf(dn, df));
        if (m == dl) p.x = nx0; else if (m == dr) p.x = nx1; else if (m == dn) p.z = nz0; else p.z = nz1;
    }
}

static void PushOutCircle(Vector3 &p, float rad, float cx, float cz, float cr)
{
    float dx = p.x - cx, dz = p.z - cz;
    float d = sqrtf(dx * dx + dz * dz);
    float minD = rad + cr;
    if (d < minD && d > 0.0001f)
    {
        p.x = cx + dx / d * minD;
        p.z = cz + dz / d * minD;
    }
}

static void CollideTourWorld(Vector3 &p, float rad)
{
    p.x = ClampF(p.x, -72.0f, 68.0f);
    p.z = ClampF(p.z, -43.0f, 45.0f);
    for (int pass = 0; pass < 2; pass++)
    {
        PushOutAABB(p, rad, -18.95f, -9.05f, 4.2f, 13.85f); // farmhouse + porch
        PushOutAABB(p, rad, 8.55f, 35.45f, -22.45f, -1.65f); // slaughterhouse
        PushOutAABB(p, rad, 15.1f, 24.9f, 25.1f, 28.9f); // parked bus
        PushOutCircle(p, rad, 1.2f, -3.2f, 2.35f); // silo A
        PushOutCircle(p, rad, 5.6f, -7.2f, 1.9f); // silo B
    }
}

// ---- generic state transitions ----
static void GoTitle()
{
    gState = ST_TITLE;
    gStateTime = 0.0f;
    gShowControls = false;
    gTalk.active = false;
    gDoorOpen = 1.0f;
    gFocusField = -1;
    gBusSuspHeave = gBusSuspHeaveVel = 0.0f;
    gBusSuspPitch = gBusSuspPitchVel = 0.0f;
    gBusSuspRoll = gBusSuspRollVel = 0.0f;
    gBusZ = 27.0f; gBusHeading = 0.0f; gBusVelX = gBusVelZ = 0.0f; gBusYawRate = 0.0f; gBusSteer = 0.0f;
    for (int i = 0; i < 4; i++) { gBusWheelTravel[i] = 0.0f; gBusWheelComp[i] = 0.0f; gBusWheelSpin[i] = 0.0f; }
    gEscapePhase = 0; gEscapeFade = 0.0f; gEscapeCanEnter = false; gBusDriveSpeed = 0.0f;
    gBusRideY = 0.0f; gBusPrevAx = 0.0f; gBusPrevAy = 0.0f;
    gEscapeCamYaw = 0.0f; gEscapeCamPitch = 0.0f;
    gScreenFlash = 0.0f; gCamShake = 0.0f;
    EnableCursor();
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    ClearSubs();
    gSynth.engineTarget = 0.0f;
    gSynth.sirenTarget = 0.0f;
    gSynth.sawTarget = 0.0f;
}

static void BeginSetup()
{
    gState = ST_SETUP;
    gStateTime = 0.0f;
    for (int i = 0; i < 5; i++) gFields[i].clear();
    gGender = -1;
    gFocusField = -1;
    gTalk.active = false;
    EnableCursor();
    ClearSubs();
    gSynth.Kick();
    gSynth.SfxUiClick();
}

// ---- ACT I: BUS RIDE ----
static const float BUS_START_X = -84.0f;
static const float BUS_SPEED = 2.1f; // about 50 seconds to the farm: long ride with plenty of bus dialogue
static int gBusChatNext = 0;
static float gBusChatTimer = 0.0f;
static const char *BUS_RIDE_CHATTER[] = {
    "{friend}: So we're just not gonna talk about the kid-shaped hole in that window? Cool. Cool cool cool.",
    "MR. BARNABY: Fun fact, class: Addie's Slaughterhouse has been in her family for six generations! Or seven. The paperwork is... wet.",
    "{n6}: Bro, every cow out there is staring at our bus. Blink twice if you need help, cows.",
    "ADDIE: Driver says we're almost there. He's been saying that for nine miles. He won't look at me.",
    "MR. BARNABY: Permission slips out, everyone! No slip, no tour! You go in the SPECIAL line!",
    "{friend}: If we pass a sign that says 'abandon all hope', I'm asking to use the bathroom and never coming back.",
    "MR. BARNABY: Look at those vines, class! Grapes! Probably not cursed at all! Probably!",
    "{n7}: This bus smells like pennies and old rain. I'm gonna be so normal about it.",
};
// idx: 0 Addie, 1 Mr. Barnaby, 2 best friend, 3-5 optional friends, 6-8 auto classmates, 9 phone kid
static const int BUS_CHAR_ROW[10] = {7, 8, 3, 2, 4, 4, 5, 5, 6, 2};
static const int BUS_CHAR_SIDE[10] = {1, -1, 1, -1, 1, -1, 1, -1, 1, 1};
static float gBusT = 0.0f;
static float gBusX = BUS_START_X;
static bool gBusArrived = false;
static bool gBusHornPlayed = false;
static float gBusYaw = PI_F * 0.5f;
static float gBusPitch = 0.0f;
static float gBusJumpH = 0.0f;
static float gBusJumpVel = 0.0f;
static Vector3 gBusLocalPlayer = {-1.10f, 1.04f, 0.0f};

// Suspension state lives near the top of the file so GoTitle()/InitBusRide() can reset it.

// Bus unloading: classmates walk down the aisle and out the door. If the player
// stays on the bus, Mr. Barnaby marches back and drags them out.
static bool gBusExiting = false;
static int gBusExitStage = 0; // 0 riding, 1 walk off with everyone, 2 Barnaby drag, 3 done
static float gBusExitT = 0.0f;
static float gBusDragT = 0.0f;
static Vector3 gBusDragPlayerStart = {-1.10f, 1.04f, 0.0f};
static Vector3 gBusNpcLocal[10];
static bool gBusNpcOff[10];

// Live bus-window incident state (teacher walks down the aisle to the phone kid).
static int gBusIncStage = 0; // 0 idle, 1 walking, 2 yelling, 3 returning, 4 done
static float gBusIncTimer = 0.0f;
static Vector3 gBusTeacherLocal = {0.0f, 1.92f, 0.0f};
static bool gPhoneThrown = false;
static bool gPhoneLanded = false;
static Vector3 gPhoneFlyPos = {0.0f, 0.0f, 0.0f};
static Vector3 gPhoneFlyVel = {0.0f, 0.0f, 0.0f};
static Vector3 gPhoneRestPos = {0.0f, 0.0f, 0.0f};
static float gPhoneFlyRot = 0.0f;
static int gPhoneBounces = 0;

static Vector3 BusSeatLocal(int idx)
{
    int row = BUS_CHAR_ROW[idx], side = BUS_CHAR_SIDE[idx];
    return V3(BUS_ROWS[row] - 0.02f, 1.92f, (float)side * 0.78f);
}

static void ResetBusIncident()
{
    gBusIncStage = 0;
    gBusIncTimer = 0.0f;
    gBusTeacherLocal = V3(BUS_ROWS[8], 1.92f, -0.78f);
    gPhoneThrown = false;
    gPhoneLanded = false;
    gPhoneFlyPos = V3(0.0f, 0.0f, 0.0f);
    gPhoneFlyVel = V3(0.0f, 0.0f, 0.0f);
    gPhoneRestPos = V3(0.0f, 0.0f, 0.0f);
    gPhoneFlyRot = 0.0f;
    gPhoneBounces = 0;
    for (int i = 0; i < 10; i++)
    {
        gBusNpcLocal[i] = BusSeatLocal(i);
        gBusNpcOff[i] = false;
    }
}

static Vector3 BusCharLocalCenter(int idx, float &outH)
{
    outH = 1.18f;
    if (idx == 1 && gState == ST_BUS && gBusIncStage >= 1 && gBusIncStage <= 3)
        return gBusTeacherLocal;
    if (gState == ST_BUS) return gBusNpcLocal[idx];
    return BusSeatLocal(idx);
}

static Vector3 BusRootPos()
{
    Vector3 r = V3(gBusX, 0.02f, gBusZ);
    if (gState == ST_BUS || gState == ST_ESCAPE)
    {
        r.y += gBusSuspHeave;
        if (gState == ST_BUS && !gBusArrived) r.x += sinf(gBusT * 9.1f) * 0.006f;
        if (gState == ST_ESCAPE) r.y += gBusRideY;
    }
    return r;
}

// Apply body pitch (around Z), roll (around X), then bus heading (around Y) to a local offset.
static Vector3 BusTiltVec(Vector3 v)
{
    float cp = cosf(gBusSuspPitch), sp = sinf(gBusSuspPitch);
    float x = v.x * cp - v.y * sp;
    float y = v.x * sp + v.y * cp;
    float cr = cosf(gBusSuspRoll), sr = sinf(gBusSuspRoll);
    float y2 = y * cr - v.z * sr;
    float z2 = y * sr + v.z * cr;
    float ch = cosf(gBusHeading), sh = sinf(gBusHeading);
    return V3(ch * x - sh * z2, y2, sh * x + ch * z2);
}

static void DrawModelWithMatrix(Model m, Matrix mat)
{
    for (int i = 0; i < m.meshCount; i++)
    {
        int mi = (m.meshMaterial != NULL) ? m.meshMaterial[i] : 0;
        DrawMesh(m.meshes[i], m.materials[mi], mat);
    }
}

static Matrix BusBodyMatrix(Vector3 root)
{
    // Matrices compose for row vectors (v' = v * A * B): tilt first, then heading, then translate.
    Matrix m = MatrixRotateZ(gBusSuspPitch);
    m = MatrixMultiply(m, MatrixRotateX(gBusSuspRoll));
    m = MatrixMultiply(m, MatrixRotateY(-gBusHeading));
    m = MatrixMultiply(m, MatrixTranslate(root.x, root.y, root.z));
    return m;
}

static void DrawBusTiltedModel(Model m, Vector3 root)
{
    DrawModelWithMatrix(m, BusBodyMatrix(root));
}

// Four separate wheels: front pair steers, each wheel spins and moves on its own suspension travel.
static void DrawBusWheels(Vector3 root)
{
    static const float WX[4] = {3.0f, 3.0f, -3.0f, -3.0f};
    static const float WZ[4] = {-1.33f, 1.33f, -1.33f, 1.33f};
    for (int i = 0; i < 4; i++)
    {
        Vector3 lp = V3(WX[i], 0.59f + gBusWheelTravel[i], WZ[i]);
        Vector3 wp = VAdd(root, BusTiltVec(lp));
        // Spin about the axle, steer the front pair, follow the body tilt and heading, then move to wp.
        Matrix wm = MatrixRotateZ(-gBusWheelSpin[i]);
        if (i < 2) wm = MatrixMultiply(wm, MatrixRotateY(-gBusSteer));
        wm = MatrixMultiply(wm, MatrixRotateZ(gBusSuspPitch));
        wm = MatrixMultiply(wm, MatrixRotateX(gBusSuspRoll));
        wm = MatrixMultiply(wm, MatrixRotateY(-gBusHeading));
        wm = MatrixMultiply(wm, MatrixTranslate(wp.x, wp.y, wp.z));
        DrawModelWithMatrix(gBusWheelModel, wm);
    }
}

static void UpdateBusSuspension(float dt, float drive, float t)
{
    if (dt <= 0.0f) return;
    float rumble = 0.62f + 0.38f * sinf(t * 1.7f + 0.4f);
    float roadHeave = drive * (0.023f * sinf(t * 11.3f) + 0.012f * sinf(t * 17.9f + 1.1f) + 0.007f * sinf(t * 27.1f + 0.4f)) * rumble;
    float roadPitch = drive * (0.010f * sinf(t * 6.8f + 0.5f) + 0.005f * sinf(t * 12.7f + 2.0f));
    float roadRoll = drive * (0.016f * sinf(t * 5.2f + 1.3f) + 0.007f * sinf(t * 9.4f + 0.2f));
    const float k = 70.0f, c = 6.2f;
    gBusSuspHeaveVel += (k * (roadHeave - gBusSuspHeave) - c * gBusSuspHeaveVel) * dt;
    gBusSuspHeave += gBusSuspHeaveVel * dt;
    gBusSuspPitchVel += (k * (roadPitch - gBusSuspPitch) - c * gBusSuspPitchVel) * dt;
    gBusSuspPitch += gBusSuspPitchVel * dt;
    gBusSuspRollVel += (k * (roadRoll - gBusSuspRoll) - c * gBusSuspRollVel) * dt;
    gBusSuspRoll += gBusSuspRollVel * dt;
    gBusSuspHeave = ClampF(gBusSuspHeave, -0.16f, 0.16f);
    gBusSuspPitch = ClampF(gBusSuspPitch, -0.075f, 0.075f);
    gBusSuspRoll = ClampF(gBusSuspRoll, -0.09f, 0.09f);
}

static void InitBusRide()
{
    gState = ST_BUS;
    gStateTime = 0.0f;
    gBusT = 0.0f;
    gBusX = BUS_START_X;
    gBusZ = 27.0f; gBusHeading = 0.0f; gBusVelX = gBusVelZ = 0.0f; gBusYawRate = 0.0f; gBusSteer = 0.0f;
    gBusDriveSpeed = 0.0f;
    gBusRideY = 0.0f; gBusPrevAx = 0.0f; gBusPrevAy = 0.0f;
    for (int i = 0; i < 4; i++) { gBusWheelTravel[i] = 0.0f; gBusWheelComp[i] = 0.0f; gBusWheelSpin[i] = 0.0f; }
    gBusArrived = false;
    gBusHornPlayed = false;
    gBusYaw = PI_F * 0.5f;
    gBusPitch = 0.0f;
    gBusJumpH = 0.0f;
    gBusJumpVel = 0.0f;
    gBusSuspHeave = gBusSuspHeaveVel = 0.0f;
    gBusSuspPitch = gBusSuspPitchVel = 0.0f;
    gBusSuspRoll = gBusSuspRollVel = 0.0f;
    gPlayerHp = PLAYER_MAX_HP;
    gPlayerHurtCd = 0.0f;
    gPlayerHurtFlash = 0.0f;
    gPunchActive = false; gPunchCd = 0.0f; gPunchT = 0.0f; gPunchHitDone = false;
    gBusLocalPlayer = V3(-1.10f, 1.04f, 0.0f);
    gInteractNpc = -1;
    gInteractMode = IM_NONE;
    gTalk.active = false;
    gFocusField = -1;
    gChars[9].alive = true;
    gBusExiting = false;
    gBusExitStage = 0;
    gBusExitT = 0.0f;
    gBusDragT = 0.0f;
    ResetBusIncident();
    DisableCursor(); // mouse look + WASD from the first bus frame
    ClearSubs();
    gParts.clear();
    gSynth.Kick();
    gSynth.SfxBusHorn();
    // Start directly on the bus with ridiculous dialogue - no inner monologue.
    SayNow("{friend}: {name}, if Mr. Barnaby makes us write an essay about dirt, I'm faking my own kidnapping.", 2.8f);
    Say("MR. BARNABY: Fifty miles to Addie's farm, class! Best field trip in Sonoma County! The permission slip was NOTARIZED!", 3.0f);
    Say("{n9}: Bro, why is my phone already on one bar? This bus is giving me Ohio vibes.", 2.6f);
    Say("ADDIE: ...Don't sit near the window, {name}. The glass is hungry.", 2.4f);
    Say("MR. BARNABY: Now, who can tell me what a slaughterhouse is? Anyone? {name}? ...Anyone?", 3.0f);
    Say("{friend}: I looked it up. The top review just said 'RUN.' Four stars.", 2.8f);
    gBusChatNext = 0;
    gBusChatTimer = 0.0f;
}

static Vector3 BusSeatWorld(int idx)
{
    float h = 1.18f;
    return BusCharLocalCenter(idx, h);
}

static int FindNearestBusNpc()
{
    int best = -1; float bd = 1.60f;
    for (int i = 0; i <= 9; i++)
    {
        if (!gChars[i].alive || gBusNpcOff[i]) continue;
        float h = 1.18f;
        Vector3 local = BusCharLocalCenter(i, h);
        float dx = gBusLocalPlayer.x - local.x;
        float dz = gBusLocalPlayer.z - local.z;
        float d = sqrtf(dx * dx + dz * dz);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void UpdatePhoneThrow(float dt)
{
    if (!gPhoneThrown || gPhoneLanded) return;
    gPhoneFlyVel.y -= 9.8f * dt;
    gPhoneFlyPos = VAdd(gPhoneFlyPos, VMul(gPhoneFlyVel, dt));
    gPhoneFlyRot += 430.0f * dt;
    float gy = TerrainH(gPhoneFlyPos.x, gPhoneFlyPos.z) + 0.30f;
    if (gPhoneFlyPos.y <= gy)
    {
        gPhoneFlyPos.y = gy;
        gPhoneBounces++;
        if (gPhoneBounces == 1)
        {
            gPhoneFlyVel = V3(gPhoneFlyVel.x * 0.28f, 2.2f, gPhoneFlyVel.z * 0.25f);
            gPhoneFlyRot = 68.0f;
            gSynth.SfxPipeClang(0.35f);
            SpawnBurst(VAdd(gPhoneFlyPos, V3(0, 0.2f, 0)), Col(150, 124, 92, 190), 10, 2.6f, 0.5f, 0.7f, -2.5f, PT_DUST);
        }
        else
        {
            gPhoneLanded = true;
            gPhoneRestPos = gPhoneFlyPos;
            gPhoneFlyRot = 82.0f;
            gPhoneFlyVel = V3(0.0f, 0.0f, 0.0f);
            gSynth.SfxPipeClang(0.28f);
        }
    }
}

static void UpdateBusIncident(float dt)
{
    if (gBusIncStage >= 4) return;
    if (gBusArrived)
    {
        gBusIncStage = 4;
        if (!gPhoneThrown) { gChars[9].alive = false; gPhoneThrown = true; gPhoneLanded = true; }
        return;
    }
    const float standX = BUS_ROWS[BUS_CHAR_ROW[9]] - 0.55f;
    const float standZ = 0.08f;
    if (gBusIncStage == 0)
    {
        // Let the whole opening conversation play out first, including the phone kid's line.
        if (gBusT >= 4.2f && gSubQueue.empty())
        {
            gBusIncStage = 1;
            gBusIncTimer = 0.0f;
            gBusTeacherLocal = V3(BUS_ROWS[8], 1.92f, -0.78f);
            gSynth.SfxTalkBlip(1);
            SayNow("MR. BARNABY: Phone away, {n9}! Whip out that device again and I'll give you a wedgie with my TEACHER OF THE YEAR hands!", 3.0f);
        }
        return;
    }
    if (gBusIncStage == 1)
    {
        Vector3 target = V3(standX, 1.92f, standZ);
        float dx = target.x - gBusTeacherLocal.x, dz = target.z - gBusTeacherLocal.z;
        float d = sqrtf(dx * dx + dz * dz);
        float step = 2.45f * dt;
        if (d <= step)
        {
            gBusTeacherLocal = target;
            // Wait at the kid's seat until Barnaby's warning has been fully shown.
            if (gSubQueue.empty())
            {
                gBusIncStage = 2;
                gBusIncTimer = 0.0f;
                gSynth.SfxTalkBlip(2);
                SayNow("MR. BARNABY: I said put it away! Look at me when I'm talking! I mastered the intense stare in 1987!", 2.6f);
                Say("{n9}: Bro, it's one text. You're acting very unskibidi right now.", 2.6f);
            }
        }
        else
        {
            gBusTeacherLocal.x += dx / d * step;
            gBusTeacherLocal.z += dz / d * step;
        }
        return;
    }
    if (gBusIncStage == 2)
    {
        gBusIncTimer += dt;
        // Hold the throw until both Barnaby's order and the phone kid's reply finish on screen.
        if (gBusIncTimer >= 4.5f && gSubQueue.empty())
        {
            gBusIncStage = 3;
            gBusIncTimer = 0.0f;
            float ph = 1.18f;
            Vector3 local = BusCharLocalCenter(9, ph);
            Vector3 root = BusRootPos();
            gPhoneFlyPos = VAdd(root, V3(local.x, local.y, local.z + 0.05f));
            gPhoneFlyVel = V3(-1.8f, 5.2f, 1.5f);
            gPhoneFlyRot = 0.0f;
            gPhoneBounces = 0;
            gPhoneThrown = true;
            gPhoneLanded = false;
            gChars[9].alive = false;
            if (gTalk.active && gTalk.npc == 9) CloseTalk();
            gSynth.SfxGlassCrash();
            gCamShake = fmaxf(gCamShake, 0.65f);
            gScreenFlash = 0.25f;
            SayNow("MR. BARNABY: NO PHONES! NO RIZZ! NO FUTURE!", 2.0f);
        }
        return;
    }
    if (gBusIncStage == 3)
    {
        Vector3 target = V3(BUS_ROWS[8], 1.92f, -0.78f);
        float dx = target.x - gBusTeacherLocal.x, dz = target.z - gBusTeacherLocal.z;
        float d = sqrtf(dx * dx + dz * dz);
        float step = 2.45f * dt;
        if (d <= step)
        {
            gBusTeacherLocal = target;
            if (gSubQueue.empty())
            {
                gBusIncStage = 4;
                SayNow("{friend}: Oh wow, Mr. Barnaby just threw {n9} out the door.", 3.0f);
                Say("MR. BARNABY: Eyes front, class! Fresh air builds character! We're almost at the farm!", 2.6f);
            }
        }
        else
        {
            gBusTeacherLocal.x += dx / d * step;
            gBusTeacherLocal.z += dz / d * step;
        }
    }
}

static Vector3 BusExitPath(int idx, float lt, float &outTotal)
{
    Vector3 seat = BusSeatLocal(idx);
    Vector3 aisle = V3(seat.x, 1.92f, 0.0f);
    const float t1 = 0.45f;
    float d2 = fabsf(3.28f - seat.x);
    float t2 = fmaxf(0.45f, d2 / 3.3f);
    const float t3 = 0.5f;
    Vector3 door = V3(3.84f, 1.92f, 0.72f);
    outTotal = t1 + t2 + t3;
    if (lt <= 0.0f) return seat;
    if (lt < t1) return VLerp(seat, aisle, SmoothStep(0.0f, t1, lt));
    if (lt < t1 + t2) return V3(LerpF(seat.x, 3.28f, SmoothStep(0.0f, t2, lt - t1)), 1.92f, 0.0f);
    if (lt < outTotal) return VLerp(V3(3.28f, 1.92f, 0.0f), door, SmoothStep(0.0f, t3, lt - t1 - t2));
    return door;
}

static void UpdateBusExit(float dt)
{
    if (!gBusExiting) return;
    if (gBusExitStage == 2)
    {
        gBusDragT += dt;
        gBusYaw = LerpF(gBusYaw, PI_F * 0.5f, fminf(1.0f, dt * 4.5f));
        if (gBusDragT < 0.85f)
        {
            float k = SmoothStep(0.0f, 0.85f, gBusDragT);
            Vector3 from = V3(3.28f, 1.92f, 0.10f);
            Vector3 grab = V3(gBusLocalPlayer.x + 0.36f, 1.92f, gBusLocalPlayer.z + 0.16f);
            gBusNpcLocal[1] = VLerp(from, grab, k);
            gBusNpcLocal[1].y = 1.92f;
        }
        else
        {
            float k = SmoothStep(0.85f, 2.35f, gBusDragT);
            Vector3 startP = gBusDragPlayerStart;
            Vector3 endP = V3(3.38f, 1.04f, 0.42f);
            gBusLocalPlayer = VLerp(startP, endP, k);
            gBusLocalPlayer.y = 1.04f;
            gBusNpcLocal[1] = V3(gBusLocalPlayer.x + 0.50f, 1.92f, gBusLocalPlayer.z + 0.18f);
            if (gBusDragT >= 2.35f)
            {
                gBusExitStage = 3;
                InitTour(true);
            }
        }
        return;
    }
    if (gBusExitStage != 1) return;
    gBusExitT += dt;
    static const int order[10] = {2, 3, 4, 5, 6, 7, 8, 0, 1, 9};
    for (int rank = 0; rank < 10; rank++)
    {
        int idx = order[rank];
        if (idx == 9 || !gChars[idx].alive) { gBusNpcOff[idx] = true; continue; }
        float delay = 0.9f + (float)rank * 0.36f;
        float total = 0.0f;
        gBusNpcLocal[idx] = BusExitPath(idx, gBusExitT - delay, total);
        gBusNpcOff[idx] = (gBusExitT - delay) >= total;
    }
    if (gBusExitT >= 7.0f && gBusExitStage == 1)
    {
        gBusExitStage = 2;
        gBusDragT = 0.0f;
        gBusJumpH = 0.0f;
        gBusJumpVel = 0.0f;
        gBusDragPlayerStart = gBusLocalPlayer;
        gBusNpcOff[1] = false;
        gBusNpcLocal[1] = V3(3.28f, 1.92f, 0.10f);
        gSynth.SfxTalkBlip(2);
        SayNow("MR. BARNABY: {name}! I did NOT get my teaching license out of a cereal box! GET OFF THIS BUS!", 3.2f);
    }
}

static void UpdateBus(float dt)
{
    if (!gBusArrived)
    {
        gBusT += dt;
        gBusX = fminf(BUS_START_X + gBusT * BUS_SPEED, BUS_PARKED.x);
        if (gBusX >= BUS_PARKED.x - 0.001f)
        {
            gBusX = BUS_PARKED.x;
            gBusArrived = true;
            gBusExiting = true;
            gBusExitStage = 1;
            gBusExitT = 0.0f;
            // Brakes bite: the body dives on the nose and rocks on its springs.
            gBusSuspPitchVel -= 1.25f;
            gBusSuspHeaveVel -= 0.52f;
            gBusSuspRollVel += 0.32f;
            if (!gBusHornPlayed) { gBusHornPlayed = true; gSynth.SfxBusHorn(); }
            SayNow("MR. BARNABY: We're here! Single file! Buddy system! No pushing, no biting, and NO FORTNITE DANCES!", 3.8f);
            Say("{friend}: Nobody's gonna talk about {n9}? Okay. Cool. Normal trip. I'm gonna dissociate.", 3.6f);
            Say("MR. BARNABY: Buses unload in an orderly fashion! Move it, move it! Your future awaits! It's shaped like a barn!", 3.8f);
        }
    }
    UpdateBusSuspension(dt, gBusArrived ? 0.06f : 1.0f, gBusT);
    UpdateBusIncident(dt);
    UpdatePhoneThrow(dt);
    // Once the phone-kid scene is over, keep the class talking all the way to the farm.
    if (!gBusArrived && gBusIncStage == 4 && !gTalk.active)
    {
        gBusChatTimer += dt;
        if (gBusChatTimer >= 4.6f && gSubQueue.empty())
        {
            gBusChatTimer = 0.0f;
            int n = (int)(sizeof(BUS_RIDE_CHATTER) / sizeof(BUS_RIDE_CHATTER[0]));
            SayNow(BUS_RIDE_CHATTER[gBusChatNext % n], 3.2f);
            gBusChatNext++;
        }
    }
    if (gTalk.active)
    {
        if (gTalk.openGuard > 0.0f) gTalk.openGuard -= dt;
        if (gTalk.npc == 9 && !gChars[9].alive) CloseTalk();
        return;
    }
    UpdateBusExit(dt);
    if (gBusExitStage >= 2) { gBusJumpH = 0.0f; gBusJumpVel = 0.0f; return; }
    // free 360-degree mouse-look and a real jump inside the bus
    Vector2 md = GetMouseDelta();
    gBusYaw += md.x * 0.0026f;
    gBusPitch -= md.y * 0.0024f;
    if (IsKeyDown(KEY_LEFT)) gBusYaw -= 1.65f * dt;
    if (IsKeyDown(KEY_RIGHT)) gBusYaw += 1.65f * dt;
    if (IsKeyDown(KEY_UP)) gBusPitch += 1.25f * dt;
    if (IsKeyDown(KEY_DOWN)) gBusPitch -= 1.25f * dt;
    if (gBusYaw > PI_F) gBusYaw -= 2.0f * PI_F;
    if (gBusYaw < -PI_F) gBusYaw += 2.0f * PI_F;
    gBusPitch = ClampF(gBusPitch, -1.20f, 1.20f);
    if (IsKeyPressed(KEY_SPACE) && gBusJumpH <= 0.0001f) gBusJumpVel = 3.15f;
    gBusJumpVel -= 12.5f * dt;
    gBusJumpH += gBusJumpVel * dt;
    if (gBusJumpH >= 0.30f) { gBusJumpH = 0.30f; if (gBusJumpVel > 0.0f) gBusJumpVel = -gBusJumpVel * 0.10f; }
    if (gBusJumpH <= 0.0f) { gBusJumpH = 0.0f; gBusJumpVel = 0.0f; }
    // shuffle along the aisle (bus-local axes); arrow keys are look-only on the bus
    float mx = 0.0f, mz = 0.0f;
    if (IsKeyDown(KEY_W)) mx += 1.0f;
    if (IsKeyDown(KEY_S)) mx -= 1.0f;
    if (IsKeyDown(KEY_D)) mz += 1.0f;
    if (IsKeyDown(KEY_A)) mz -= 1.0f;
    gBusLocalPlayer.x += mx * 2.9f * dt;
    gBusLocalPlayer.z += mz * 2.0f * dt;
    gBusLocalPlayer.x = ClampF(gBusLocalPlayer.x, -3.50f, 3.44f);
    gBusLocalPlayer.z = ClampF(gBusLocalPlayer.z, -0.43f, 0.43f);
    if (gBusExitStage == 1)
    {
        gInteractNpc = -1;
        gInteractMode = IM_NONE;
        // Walk to the front door to step off with everyone else.
        if (gBusLocalPlayer.x >= 3.02f) { InitTour(false); return; }
        return;
    }
    gInteractNpc = FindNearestBusNpc();
    gInteractMode = (gInteractNpc >= 0) ? IM_TALK : IM_NONE;
    if (gInteractNpc >= 0 && IsKeyPressed(KEY_E) && !gTalk.active)
    {
        gSynth.Kick();
        BeginTalk(gInteractNpc);
    }
}

// ---- ACT I: FARM TOUR ----
static const Vector2 TOUR_PTS[4] = {{13.0f, 21.5f}, {-19.3f, 15.4f}, {-6.2f, 15.9f}, {22.0f, 2.9f}};
// Offsets by character idx: 0 Addie, 1 teacher, 2..9 classmates. Everyone follows Mr. Barnaby.
static const Vector2 TOUR_OFFSETS[10] = {
    {-2.0f, 1.8f}, {0.0f, 0.0f}, {2.5f, 1.2f}, {0.8f, 2.9f}, {3.2f, -0.4f}, {2.1f, -2.0f},
    {0.0f, -3.1f}, {-2.1f, -2.5f}, {-3.2f, -0.8f}, {-2.7f, 0.9f}
};
static int gTourIdx = 0;
static bool gTourMoving = false;
static bool gTourDone = false;
static float gTourPause = 0.0f;
static Vector3 gTeacherPos = {28.2f, 0.0f, 30.6f};
static Vector3 gNpcPos[10];
static float gNpcBob[10];
static bool gNpcGone[10];
static bool gBarnabyChasing = false;
static bool gBarnabyDragging = false;
static bool gBarnabyReturning = false; // dragging the player back to the group, not into the barn
static float gTourDoneT = 0.0f;
static float gBarnabyDragT = 0.0f;
static float gBarnabyReturnDur = 1.8f;
static float gBarnabyFetchCd = 0.0f;
static Vector3 gBarnabyDragPlayerStart = {28.1f, 0.0f, 33.2f};
static Vector3 gBarnabyReturnTeacherStart = {28.2f, 0.0f, 30.6f};
static Vector3 gBarnabyReturnTarget = {28.2f, 0.0f, 30.6f};

static Vector3 TourTeacherPos() { return gTeacherPos; }

static void TourSpeech(int idx)
{
    if (idx == 0)
    {
        Say("MR. BARNABY: Alright, class, eyes up! These grape rows are older than my divorce! They're also older than the school!", 4.2f);
        Say("MR. BARNABY: Walk in pairs! Stay behind me! And don't touch the equipment! It touches back! HA HA! That was a joke! Please laugh!", 4.6f);
    }
    else if (idx == 1)
    {
        Say("MR. BARNABY: These vines were planted before any of us were born! Sonoma soil remembers everything! Especially your permanent records!", 4.8f);
        Say("MR. BARNABY: Don't worry about the red stains on the fence! It's grape juice! Artisanal! Locally sourced! ...Probably grape juice!", 4.4f);
        Say("ADDIE: ...Don't lean on that fence. It's older than it looks. And it bites.", 3.0f);
    }
    else if (idx == 2)
    {
        Say("MR. BARNABY: That's the old farmhouse! Those silos held grain for a hundred years! Now they hold secrets! And grain!", 4.6f);
        Say("MR. BARNABY: Addie's family ran this place! She's... very dedicated! She got a perfect attendance award once! For staying! Always staying!", 4.8f);
        Say("ADDIE: ...Doors are funny things. You don't miss them until they lock.", 3.0f);
    }
    else
    {
        Say("MR. BARNABY: Everybody inside the processing barn! Single file! Follow me! And ignore the smell! It's the smell of LEARNING!", 4.6f);
        Say("MR. BARNABY: Watch your step! Those floor drains are original! And so is the... ambiance!", 4.0f);
    }
}

static void PlaceTourGroupAtTeacher()
{
    gNpcPos[1] = gTeacherPos;
    gNpcBob[1] = 0.0f;
    for (int i = 0; i <= 9; i++)
    {
        if (i == 1) continue;
        Vector2 off = TOUR_OFFSETS[i];
        gNpcPos[i] = V3(gTeacherPos.x + off.x, 0.0f, gTeacherPos.z + off.y);
        gNpcPos[i].y = TerrainH(gNpcPos[i].x, gNpcPos[i].z);
        gNpcBob[i] = 0.0f;
    }
}

static Vector2 TourLeaderTarget()
{
    if (gTourIdx <= 0) return Vector2{28.2f, 23.6f}; // east side of the parked bus
    return TOUR_PTS[gTourIdx - 1];
}

static void InitTour(bool dragged)
{
    gState = ST_TOUR;
    gStateTime = 0.0f;
    gTalk.active = false;
    gInteractNpc = -1;
    gInteractMode = IM_NONE;
    DisableCursor(); // locked mouse-look + WASD
    gPlayer.pos = V3(28.1f, 0.0f, 33.2f);
    gPlayer.pos.y = TerrainH(gPlayer.pos.x, gPlayer.pos.z);
    gPlayer.yaw = 0.03f;
    gPlayer.pitch = 0.02f;
    gPlayer.bobPhase = 0.0f;
    gPlayer.bobAmount = 0.0f;
    for (int i = 0; i <= 8; i++) gChars[i].alive = true;
    gChars[9].alive = false; // the phone kid never got off the bus
    for (int i = 0; i < 10; i++) gNpcGone[i] = (i == 9);
    gTourIdx = 0;
    gTourMoving = true;
    gTourDone = false;
    gTourPause = 0.0f;
    gTourDoneT = 0.0f;
    gBarnabyChasing = false;
    gBarnabyDragging = false;
    gBarnabyReturning = false;
    gBarnabyFetchCd = 0.0f;
    gBarnabyReturnDur = 1.8f;
    gBarnabyDragT = 0.0f;
    gBusSuspHeave = gBusSuspHeaveVel = 0.0f;
    gBusSuspPitch = gBusSuspPitchVel = 0.0f;
    gBusSuspRoll = gBusSuspRollVel = 0.0f;
    gBusZ = 27.0f; gBusHeading = 0.0f; gBusVelX = gBusVelZ = 0.0f; gBusYawRate = 0.0f; gBusSteer = 0.0f;
    for (int i = 0; i < 4; i++) { gBusWheelTravel[i] = 0.0f; gBusWheelComp[i] = 0.0f; gBusWheelSpin[i] = 0.0f; }
    gTeacherPos = V3(28.2f, 0.0f, 30.6f);
    gTeacherPos.y = TerrainH(gTeacherPos.x, gTeacherPos.z);
    PlaceTourGroupAtTeacher();
    ClearSubs();
    if (dragged)
        SayNow("MR. BARNABY: Out you come, {name}! Field trip rule number one: NO LAGGING! I've got a permission slip for this!", 3.8f);
    else
        SayNow("MR. BARNABY: Everybody off the bus! Form a line! Buddy system! If you don't have a buddy, pick a bush and befriend it!", 3.8f);
    Say("ADDIE: ...The bus was safer. Too bad you all got off.", 2.8f);
    Say("MR. BARNABY: First stop: the grape rows! Follow me! Do NOT touch the grapes! They are NOT for snacking!", 3.4f);
}

static int FindNearestTourNpc()
{
    if (gTourDone) return -1; // after the tour, everyone heads inside
    int best = -1; float bd = 4.8f;
    for (int i = 0; i <= 9; i++)
    {
        if (!gChars[i].alive || gNpcGone[i]) continue;
        Vector3 p = (i == 1) ? gTeacherPos : gNpcPos[i];
        float d = DistXZ(gPlayer.pos, p);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void UpdateTour(float dt)
{
    if (gTalk.openGuard > 0.0f) gTalk.openGuard -= dt;
    if (gBarnabyFetchCd > 0.0f) gBarnabyFetchCd -= dt;
    if (gTalk.active) return; // the whole field trip waits while you chat

    // Mr. Barnaby caught the player.
    if (gBarnabyDragging)
    {
        gBarnabyDragT += dt;
        if (gBarnabyReturning)
        {
            // Fetch the stray player and haul them back to the group.
            float dur = fmaxf(0.8f, gBarnabyReturnDur);
            float k = SmoothStep(0.0f, dur, gBarnabyDragT);
            Vector3 pp = VLerp(gBarnabyDragPlayerStart, gBarnabyReturnTarget, k);
            pp.y = TerrainH(pp.x, pp.z);
            gPlayer.pos = pp;
            Vector3 dd = VSub(gBarnabyReturnTarget, gBarnabyDragPlayerStart);
            if (fabsf(dd.x) + fabsf(dd.z) > 0.001f) gPlayer.yaw = atan2f(dd.x, -dd.z);
            gPlayer.pitch = 0.0f;
            gPlayer.bobPhase += dt * 10.0f;
            gPlayer.bobAmount = 0.04f;
            Vector3 bEnd = VAdd(gBarnabyReturnTarget, V3(-1.15f, 0.0f, 1.35f));
            gTeacherPos = VLerp(gBarnabyReturnTeacherStart, bEnd, k);
            gTeacherPos.y = TerrainH(gTeacherPos.x, gTeacherPos.z);
            gNpcPos[1] = gTeacherPos;
            gNpcBob[1] += dt * 11.0f;
            if (gBarnabyDragT >= dur)
            {
                gBarnabyDragging = false;
                gBarnabyReturning = false;
                gBarnabyChasing = false;
                gBarnabyFetchCd = 2.5f;
                gPlayer.pitch = 0.0f;
                gSynth.SfxTalkBlip(2);
                SayNow("MR. BARNABY: And THAT is why we hold hands on field trips! Stay with the group, {name}!", 3.2f);
            }
            return;
        }
        const float dur = 1.95f;
        float k = SmoothStep(0.0f, dur, gBarnabyDragT);
        Vector3 seam = V3(22.0f, 0.0f, 0.25f);
        Vector3 inside = V3(22.0f, FLOOR_Y, -2.6f);
        Vector3 pp;
        if (k < 0.58f) pp = VLerp(gBarnabyDragPlayerStart, seam, SmoothStep(0.0f, 0.58f, k));
        else pp = VLerp(seam, inside, SmoothStep(0.58f, 1.0f, k));
        gPlayer.pos.x = pp.x;
        gPlayer.pos.z = pp.z;
        gPlayer.pos.y = (pp.z > -1.6f) ? TerrainH(pp.x, pp.z) : pp.y;
        float dirX = (k < 0.58f) ? (seam.x - gBarnabyDragPlayerStart.x) : (inside.x - seam.x);
        float dirZ = (k < 0.58f) ? (seam.z - gBarnabyDragPlayerStart.z) : (inside.z - seam.z);
        if (fabsf(dirX) + fabsf(dirZ) > 0.001f) gPlayer.yaw = atan2f(dirX, -dirZ);
        gPlayer.pitch = 0.0f;
        gPlayer.bobPhase += dt * 9.0f;
        gPlayer.bobAmount = 0.035f;
        Vector3 behind = V3(pp.x - sinf(gPlayer.yaw) * 0.82f, 0.0f, pp.z + cosf(gPlayer.yaw) * 0.82f);
        behind.y = (behind.z > -1.6f) ? TerrainH(behind.x, behind.z) : FLOOR_Y;
        gTeacherPos = behind;
        gNpcPos[1] = gTeacherPos;
        gNpcBob[1] += dt * 9.0f;
        if (gBarnabyDragT >= dur) { gBarnabyDragging = false; StartLockdown(); }
        return;
    }

    // During the tour, Mr. Barnaby leaves the group to fetch a player who strays too far.
    if (!gTourDone && gBarnabyChasing)
    {
        float dx = gPlayer.pos.x - gTeacherPos.x, dz = gPlayer.pos.z - gTeacherPos.z;
        float dist = sqrtf(dx * dx + dz * dz);
        const float sp = 8.4f;
        if (dist > 0.01f)
        {
            float step = fminf(sp * dt, dist);
            gTeacherPos.x += dx / dist * step;
            gTeacherPos.z += dz / dist * step;
            gNpcBob[1] += dt * 12.0f;
        }
        CollideTourWorld(gTeacherPos, 0.48f);
        gTeacherPos.y = TerrainH(gTeacherPos.x, gTeacherPos.z);
        gNpcPos[1] = gTeacherPos;
        if (dist < 1.50f)
        {
            gBarnabyDragging = true;
            gBarnabyReturning = true;
            gBarnabyDragT = 0.0f;
            gBarnabyReturnDur = ClampF(DistXZ(gPlayer.pos, gBarnabyReturnTarget) / 8.4f, 1.1f, 3.0f);
            gBarnabyDragPlayerStart = gPlayer.pos;
            gBarnabyReturnTeacherStart = gTeacherPos;
            gTalk.active = false;
            gPlayer.pitch = 0.0f;
            gSynth.SfxTalkBlip(2);
            SayNow("MR. BARNABY: GOT YOU! No wandering off! Back to the group, {name}!", 2.6f);
            return;
        }
    }
    else
    {
    // Mr. Barnaby leads the oblivious tour from the bus door to the barn.
    if (gTourMoving)
    {
        Vector2 tt = TourLeaderTarget();
        Vector3 target = V3(tt.x, 0.0f, tt.y);
        Vector3 d = V3(target.x - gTeacherPos.x, 0.0f, target.z - gTeacherPos.z);
        float dist = sqrtf(d.x * d.x + d.z * d.z);
        float step = 3.05f * dt;
        if (dist <= step)
        {
            gTeacherPos.x = target.x; gTeacherPos.z = target.z;
            gTourMoving = false;
            if (gTourIdx == 0)
            {
                gTourPause = 1.4f;
            }
            else
            {
                int speechIdx = gTourIdx - 1;
                gTourPause = (speechIdx == 3) ? 4.2f : 5.6f;
                TourSpeech(speechIdx);
            }
        }
        else
        {
            gTeacherPos.x += d.x / dist * step;
            gTeacherPos.z += d.z / dist * step;
        }
    }
    else if (!gTourDone)
    {
        gTourPause -= dt;
        if (gTourPause <= 0.0f)
        {
            if (gTourIdx >= 4)
            {
                gTourDone = true;
                gTourDoneT = 0.0f;
                SayNow("MR. BARNABY: Right this way, class! Inside the barn! Mind the gap! It's a metaphor! Probably a real gap too!", 3.8f);
                Say("MR. BARNABY: In! In! In! Single file! The barn isn't going to tour itself!", 3.2f);
            }
            else
            {
                gTourIdx++;
                gTourMoving = true;
            }
        }
    }
    gTeacherPos.y = TerrainH(gTeacherPos.x, gTeacherPos.z);
    gNpcPos[1] = gTeacherPos;
    gNpcBob[1] += dt * (gTourMoving ? 7.5f : 1.5f);

    if (!gTourDone)
    {
        // Addie and every classmate trail Mr. Barnaby in formation.
        for (int i = 0; i <= 9; i++)
        {
            if (i == 1 || !gChars[i].alive || gNpcGone[i]) continue;
            Vector2 off = TOUR_OFFSETS[i];
            float tx = gTeacherPos.x + off.x, tz = gTeacherPos.z + off.y;
            float dx = tx - gNpcPos[i].x, dz = tz - gNpcPos[i].z;
            float dist = sqrtf(dx * dx + dz * dz);
            float step = 4.45f * dt;
            if (dist > 0.12f)
            {
                float mv = fminf(step, dist);
                gNpcPos[i].x += dx / dist * mv;
                gNpcPos[i].z += dz / dist * mv;
                gNpcBob[i] += dt * 8.5f;
            }
            else gNpcBob[i] += dt * 1.2f;
            gNpcPos[i].y = TerrainH(gNpcPos[i].x, gNpcPos[i].z);
        }
    }
    else
    {
        // Everyone except Mr. Barnaby walks into the barn and disappears inside.
        for (int i = 0; i <= 9; i++)
        {
            if (i == 1 || !gChars[i].alive || gNpcGone[i]) continue;
            Vector3 door = V3(22.0f, 0.0f, -0.30f);
            Vector3 inside = V3(22.0f, FLOOR_Y, -4.8f);
            float toDoor = DistXZ(gNpcPos[i], door);
            Vector3 tgt = (toDoor > 0.55f) ? door : inside;
            float dx = tgt.x - gNpcPos[i].x, dz = tgt.z - gNpcPos[i].z;
            float dist = sqrtf(dx * dx + dz * dz);
            float step = 4.25f * dt;
            if (dist > 0.01f)
            {
                float mv = fminf(step, dist);
                gNpcPos[i].x += dx / dist * mv;
                gNpcPos[i].z += dz / dist * mv;
                gNpcBob[i] += dt * 9.0f;
            }
            gNpcPos[i].y = (gNpcPos[i].z > -1.6f) ? TerrainH(gNpcPos[i].x, gNpcPos[i].z) : FLOOR_Y;
            if (gNpcPos[i].z < -2.5f) gNpcGone[i] = true;
        }

        gTourDoneT += dt;
        if (!gBarnabyChasing)
        {
            // He waits right at the barn door, then comes after the lagging player.
            Vector3 doorStand = V3(22.0f, 0.0f, 0.35f);
            float dx = doorStand.x - gTeacherPos.x, dz = doorStand.z - gTeacherPos.z;
            float dist = sqrtf(dx * dx + dz * dz);
            float step = 3.5f * dt;
            if (dist > 0.10f)
            {
                float mv = fminf(step, dist);
                gTeacherPos.x += dx / dist * mv;
                gTeacherPos.z += dz / dist * mv;
                gNpcBob[1] += dt * 8.0f;
            }
            gTeacherPos.y = TerrainH(gTeacherPos.x, gTeacherPos.z);
            gNpcPos[1] = gTeacherPos;
            if (gTourDoneT >= 3.4f || (gTourDoneT > 1.5f && DistXZ(gPlayer.pos, doorStand) > 9.5f))
            {
                gBarnabyChasing = true;
                gSynth.SfxTalkBlip(2);
                SayNow("MR. BARNABY: {name}! You're lagging! LAGGING IS A CRIME IN MY CLASSROOM! I'm coming to get you!", 3.4f);
                Say("MR. BARNABY: This is called a TEACHABLE MOMENT!", 2.3f);
            }
        }
        else
        {
            float dx = gPlayer.pos.x - gTeacherPos.x, dz = gPlayer.pos.z - gTeacherPos.z;
            float dist = sqrtf(dx * dx + dz * dz);
            float sp = fminf(8.9f, 6.4f + gTourDoneT * 0.08f);
            if (dist > 0.01f)
            {
                float step = sp * dt;
                float mv = fminf(step, dist);
                gTeacherPos.x += dx / dist * mv;
                gTeacherPos.z += dz / dist * mv;
                gNpcBob[1] += dt * 11.0f;
            }
            CollideTourWorld(gTeacherPos, 0.48f);
            gTeacherPos.y = TerrainH(gTeacherPos.x, gTeacherPos.z);
            gNpcPos[1] = gTeacherPos;
            if (dist < 1.50f)
            {
                gBarnabyDragging = true;
                gBarnabyReturning = false;
                gBarnabyDragT = 0.0f;
                gBarnabyDragPlayerStart = gPlayer.pos;
                gTalk.active = false;
                gSynth.SfxTalkBlip(2);
                SayNow("MR. BARNABY: GOTCHA! You're getting the FULL field trip experience, whether you like it or not!", 3.2f);
            }
        }
    }
    }

    // Stray too far from the group during the tour and Mr. Barnaby fetches you.
    if (!gTourDone && !gBarnabyChasing && gBarnabyFetchCd <= 0.0f && DistXZ(gPlayer.pos, gTeacherPos) > 13.0f)
    {
        gBarnabyChasing = true;
        gTalk.active = false;
        gSynth.SfxTalkBlip(2);
        gBarnabyReturnTarget = V3(gTeacherPos.x - 1.0f, 0.0f, gTeacherPos.z + 1.4f);
        gBarnabyReturnTarget.y = TerrainH(gBarnabyReturnTarget.x, gBarnabyReturnTarget.z);
        SayNow("MR. BARNABY: {name}! You're too far from the group! I'm coming to get you!", 2.8f);
    }

    // Player movement: locked mouse-look, WASD move, shift sprints, arrows also look.
    Vector2 md = GetMouseDelta();
    gPlayer.yaw += md.x * 0.0029f;
    gPlayer.pitch -= md.y * 0.0025f;
    if (IsKeyDown(KEY_LEFT)) gPlayer.yaw -= 1.9f * dt;
    if (IsKeyDown(KEY_RIGHT)) gPlayer.yaw += 1.9f * dt;
    if (IsKeyDown(KEY_UP)) gPlayer.pitch += 1.4f * dt;
    if (IsKeyDown(KEY_DOWN)) gPlayer.pitch -= 1.4f * dt;
    gPlayer.pitch = ClampF(gPlayer.pitch, -1.25f, 1.25f);
    Vector3 f = PlayerForwardXZ(gPlayer.yaw), r = PlayerRightXZ(gPlayer.yaw);
    float mf = 0.0f, mr = 0.0f;
    if (IsKeyDown(KEY_W)) mf += 1.0f;
    if (IsKeyDown(KEY_S)) mf -= 1.0f;
    if (IsKeyDown(KEY_D)) mr += 1.0f;
    if (IsKeyDown(KEY_A)) mr -= 1.0f;
    Vector3 move = VAdd(VMul(f, mf), VMul(r, mr));
    float ml = VLen(move);
    if (ml > 0.001f)
    {
        move = VMul(move, 1.0f / ml);
        float sp = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 7.6f : 4.9f;
        gPlayer.pos.x += move.x * sp * dt;
        gPlayer.pos.z += move.z * sp * dt;
        gPlayer.bobPhase += dt * sp * 1.8f;
        gPlayer.bobAmount += (0.032f - gPlayer.bobAmount) * fminf(1.0f, dt * 10.0f);
    }
    else gPlayer.bobAmount += (0.0f - gPlayer.bobAmount) * fminf(1.0f, dt * 8.0f);
    CollideTourWorld(gPlayer.pos, 0.42f);
    gPlayer.pos.y = TerrainH(gPlayer.pos.x, gPlayer.pos.z);

    gInteractNpc = -1;
    gInteractMode = IM_NONE;
    if (gTourDone)
    {
        // Walk straight into the barn door to trigger the lockdown yourself.
        if (fabsf(gPlayer.pos.x - 22.0f) <= 2.35f && gPlayer.pos.z <= 0.95f)
        {
            StartLockdown();
            return;
        }
        return;
    }
    if (gBarnabyChasing) return;
    gInteractNpc = FindNearestTourNpc();
    gInteractMode = (gInteractNpc >= 0) ? IM_TALK : IM_NONE;
    if (IsKeyPressed(KEY_E) && !gTalk.active && gInteractNpc >= 0)
    {
        gSynth.Kick();
        BeginTalk(gInteractNpc);
    }
}

// ---- ACT II: ADDIE SNAPS -> REAL-TIME LOCKDOWN INSIDE THE SLAUGHTERHOUSE ----
// No cutscene wipeout: the doors slam, Addie turns hostile, and the player has
// full first-person control from the first frame. Classmates panic and die live.
static void StartLockdown()
{
    if (gTalk.active) CloseTalk();
    ClearSubs();
    gDoorOpen = 1.0f;
    gLockT = 0.0f;
    for (int i = 0; i <= 8; i++) gChars[i].alive = true;
    gChars[9].alive = false; // thrown off the bus earlier
    ResetArena(true);
    gSynth.SfxPaStatic();
    gSynth.SfxDoorSlam();
    gCamShake = 0.85f;
    gScreenFlash = 0.35f;
    SayNow("*CLANG!* The blast doors seal. Nobody is getting out.", 2.8f);
    Say("ADDIE: Everybody stays. You wanted the full Sonoma tour. Now you get the deluxe package.", 2.8f);
    Say("MR. BARNABY: Oh no! Oh geez! Class, stay calm! I'll... I'll go find the breaker! Or a door! Or an adultier adult!", 3.2f);
    Say("{friend}: Mr. Barnaby, don't leave us with her!", 2.2f);
    Say("MR. BARNABY: I'm not leaving! I'm scouting! From a safe distance! Like a brave leader!", 2.8f);
    Say("Smash the 3 lock generators with your pipe or fists! Then hit Addie 3 times!", 3.0f);
}
static void UpdateLockdown(float dt) { (void)dt; }

// ============================================================================
//  ACT III: DEADLY FIRST-PERSON REVENGE IN THE SLAUGHTERHOUSE
// ============================================================================

enum AddieMode { AM_IDLE = 0, AM_TELEGRAPH, AM_CHARGE, AM_RECOVER, AM_STAGGER };

struct Generator
{
    Vector3 pos;
    bool alive;
    float flash;
};
static Generator gGens[3];
static int gGensDown = 0;
static bool gShieldUp = true;
static int gAddieHits = 0;

struct AddieRuntime
{
    Vector3 pos, vel;
    int mode;
    float timer;
    float hitFlash;
    bool alive;
    int charges;
    float trailTimer;
};
static AddieRuntime gAddie;

struct HookRuntime { Vector3 pivot; int axis; float amp, len, speed, phase; Vector3 top; };
static HookRuntime gHooks[2];
struct SawRuntime { int kind; float radius; Vector3 pos; float spinDeg; };
static SawRuntime gSaws[3];

static float gArenaT = 0.0f;
static float gSwingT = 0.0f;
static float gSwingCd = 0.0f;
static bool gSwingActive = false;
static bool gSwingHitDone = false;
static const Vector3 PLAYER_SPAWN = {22.0f, FLOOR_Y, -5.2f};
static const float ARENA_PILLAR[4][2] = {{11.6f, -5.6f}, {32.4f, -5.6f}, {11.6f, -18.4f}, {32.4f, -18.4f}};

// Death / victory camera state
static float gDeathTimer = 0.0f;
static Vector3 gDeathCamStart = {0};
static Vector3 gDeathFocus = {0};
static std::string gDeathCause;
static float gDeathTint = 0.0f;
static float gWinTimer = 0.0f;

// Survive Addie, walk to the bus, press F to get in, then drive east to town.
static float gEscapeT = 0.0f;
static const float ESC_TOWN_X = TOWN_GATE_X;
static const float ESC_FADE_TIME = 1.6f;
static const float ESC_TOP_SPEED = 53.6448f; // 120 mph
static const float ESC_TOTAL_MI = 20.0f;
static float gBusHp = 100.0f, gBusCrashCd = 0.0f;
static bool gBusWrecked = false;

static void InitArenaConstants()
{
    gGens[0].pos = V3(12.8f, FLOOR_Y, -7.0f);
    gGens[1].pos = V3(31.2f, FLOOR_Y, -7.0f);
    gGens[2].pos = V3(22.0f, FLOOR_Y, -19.55f);
    gHooks[0] = HookRuntime{V3(14.2f, 5.72f, -14.8f), 0, 0.68f, 5.0f, 2.1f, 0.0f, V3(14.2f, 0.72f, -14.8f)};
    gHooks[1] = HookRuntime{V3(29.8f, 5.72f, -10.0f), 1, 0.68f, 4.9f, 2.4f, 1.0f, V3(29.8f, 0.82f, -10.0f)};
    gSaws[0] = SawRuntime{0, 1.04f, V3(22.0f, FLOOR_Y + 0.10f, -11.2f), 0.0f};
    gSaws[1] = SawRuntime{1, 0.94f, V3(17.0f, FLOOR_Y + 0.10f, -12.0f), 0.0f};
    gSaws[2] = SawRuntime{2, 0.94f, V3(22.0f, FLOOR_Y + 0.10f, -12.0f), 0.0f};
}

static void UpdateHazardsPositions()
{
    gSaws[0].pos = V3(22.0f + sinf(gArenaT * 0.58f) * 8.2f, FLOOR_Y + 0.10f, -11.2f);
    gSaws[0].spinDeg = gArenaT * 880.0f;
    gSaws[1].pos = V3(17.0f, FLOOR_Y + 0.10f, -12.0f + sinf(gArenaT * 0.70f + 1.3f) * 6.2f);
    gSaws[1].spinDeg = -gArenaT * 760.0f;
    float oa = gArenaT * 0.64f + 2.0f;
    gSaws[2].pos = V3(22.0f + cosf(oa) * 5.8f, FLOOR_Y + 0.10f, -12.0f + sinf(oa) * 4.2f);
    gSaws[2].spinDeg = gArenaT * 960.0f;
    for (int i = 0; i < 2; i++)
    {
        HookRuntime &h = gHooks[i];
        float th = sinf(gArenaT * h.speed + h.phase) * h.amp;
        Vector3 dir = (h.axis == 0) ? V3(1, 0, 0) : V3(0, 0, 1);
        h.top = VAdd(h.pivot, VAdd(VMul(dir, sinf(th) * h.len), V3(0, -cosf(th) * h.len, 0)));
    }
}

static Vector3 HookKillPoint(int i)
{
    return VAdd(gHooks[i].top, V3(0, -0.34f, 0));
}

// ---- LIVE ARENA CROWD, SLICING HALVES AND BLOOD POOLS ----
struct ArenaNpcRuntime
{
    Vector3 pos, target, vel;
    float speed, phase, bob, retarget;
    bool alive;
};
static ArenaNpcRuntime gArenaNpc[10];

struct SliceHalf
{
    int idx;          // character index, -1 = the player's own body halves
    bool top;
    Vector3 pos, vel, floor;
    float rot, rotVel, age, life, w, h;
    Color tint;
};
static std::vector<SliceHalf> gSliceHalves;

struct BloodPool { Vector3 pos; float radius; };
static std::vector<BloodPool> gBloodPools;

static bool gArenaDoorClosing = false;
static bool gArenaDoorSlammed = true;
static float gArenaDoorT = 0.0f;
static float gTeacherTauntT = 0.0f;

static void ArenaPickTarget(int idx)
{
    ArenaNpcRuntime &n = gArenaNpc[idx];
    float ang = RandRange(0.0f, 2.0f * PI_F);
    float rad = RandRange(4.0f, 11.0f);
    n.target.x = ClampF(n.pos.x + cosf(ang) * rad, 10.9f, 33.1f);
    n.target.z = ClampF(n.pos.z + sinf(ang) * rad, -20.6f, -3.6f);
    n.retarget = RandRange(0.9f, 2.3f);
}

static void ResetArenaNpcs()
{
    static const Vector2 spawn[8] = {
        {21.6f, -8.9f}, {23.9f, -8.8f}, {18.7f, -10.3f}, {25.3f, -10.4f},
        {22.8f, -13.0f}, {24.0f, -12.4f}, {26.4f, -8.2f}, {27.4f, -12.8f}
    };
    for (int i = 0; i < 10; i++)
    {
        gArenaNpc[i].pos = V3(22.0f, FLOOR_Y, -8.0f);
        gArenaNpc[i].target = gArenaNpc[i].pos;
        gArenaNpc[i].vel = V3(0, 0, 0);
        gArenaNpc[i].speed = 4.2f;
        gArenaNpc[i].phase = (float)i * 0.77f;
        gArenaNpc[i].bob = 0.0f;
        gArenaNpc[i].retarget = 0.0f;
        gArenaNpc[i].alive = false;
    }
    for (int i = 2; i <= 9; i++)
    {
        bool alive = (i != 9); // phone kid is already gone from the bus incident
        gChars[i].alive = alive;
        gArenaNpc[i].alive = alive;
        Vector2 sp = spawn[i - 2];
        gArenaNpc[i].pos = V3(sp.x, FLOOR_Y, sp.y);
        gArenaNpc[i].target = gArenaNpc[i].pos;
        gArenaNpc[i].speed = 3.2f + (float)(i % 3) * 0.45f;
        gArenaNpc[i].phase = (float)i * 0.77f;
        gArenaNpc[i].bob = 0.0f;
        gArenaNpc[i].retarget = 0.0f;
        if (alive) ArenaPickTarget(i);
    }
    gChars[9].alive = false;
    gArenaNpc[9].alive = false;
    gChars[0].alive = true;
    gChars[1].alive = true;
    // Mr. Barnaby starts near the wall and runs from the danger like everyone else.
    gTeacherPos = V3(33.0f, FLOOR_Y, -4.0f);
    gTeacherTauntT = 12.0f;
    gSliceHalves.clear();
    gBloodPools.clear();
}

static void AddBloodPool(Vector3 feet, float radius)
{
    if (gBloodPools.size() >= 36) gBloodPools.erase(gBloodPools.begin());
    gBloodPools.push_back(BloodPool{V3(feet.x, FLOOR_Y + 0.025f, feet.z), radius});
}

static void SpawnCharacterSlice(int idx, Vector3 feet, float height, Vector3 dir)
{
    float w = height * (idx < 0 ? 0.62f : CharAspect(idx));
    for (int half = 0; half < 2; half++)
    {
        SliceHalf h;
        h.idx = idx;
        h.top = (half == 0);
        h.floor = feet;
        h.pos = V3(feet.x, feet.y + (h.top ? height * 0.73f : height * 0.27f), feet.z);
        Vector3 n = V3(RandRange(-0.7f, 0.7f), 0.0f, RandRange(-0.7f, 0.7f));
        h.vel = V3(dir.x * (h.top ? 2.0f : 1.4f) + n.x, (h.top ? 3.0f : 1.7f) + RandRange(0.0f, 0.8f), dir.z * (h.top ? 2.0f : 1.4f) + n.z);
        h.rot = RandRange(-14.0f, 14.0f);
        h.rotVel = (h.top ? 1.0f : -1.0f) * RandRange(150.0f, 310.0f) + RandRange(-70.0f, 70.0f);
        h.age = 0.0f;
        h.life = 7.5f;
        h.w = w;
        h.h = height;
        h.tint = (idx < 0) ? (h.top ? Col(104, 118, 142, 255) : Col(52, 58, 74, 255)) : WHITE;
        gSliceHalves.push_back(h);
    }
}

static void SliceNpc(int idx, Vector3 hazardPos)
{
    if (idx < 2 || idx > 8 || !gArenaNpc[idx].alive) return;
    Vector3 p = gArenaNpc[idx].pos;
    Vector3 dir = V3(p.x - hazardPos.x, 0.0f, p.z - hazardPos.z);
    float dl = sqrtf(dir.x * dir.x + dir.z * dir.z);
    if (dl < 0.01f) { dir = V3(1, 0, 0); dl = 1.0f; }
    dir = VMul(dir, 1.0f / dl);
    gArenaNpc[idx].alive = false;
    gChars[idx].alive = false;
    SpawnCharacterSlice(idx, V3(p.x, FLOOR_Y, p.z), 2.86f, dir);
    SpawnBurst(V3(p.x, FLOOR_Y + 1.0f, p.z), Col(196, 24, 18, 240), 30, 5.2f, 0.58f, 0.95f, -5.0f, PT_GLOW);
    SpawnBurst(V3(p.x, FLOOR_Y + 0.2f, p.z), Col(132, 10, 8, 235), 22, 3.4f, 0.42f, 1.1f, -1.8f, PT_GLOW);
    AddBloodPool(p, RandRange(0.85f, 1.25f));
    gSynth.SfxSlice();
    gCamShake = fmaxf(gCamShake, 0.35f);
}

static void UpdateArenaNpcs(float dt)
{
    for (int i = 2; i <= 8; i++)
    {
        ArenaNpcRuntime &n = gArenaNpc[i];
        if (!n.alive) continue;
        n.retarget -= dt;
        float dx = n.target.x - n.pos.x, dz = n.target.z - n.pos.z;
        float dist = sqrtf(dx * dx + dz * dz);
        if (dist < 0.45f || n.retarget <= 0.0f) { ArenaPickTarget(i); dx = n.target.x - n.pos.x; dz = n.target.z - n.pos.z; dist = sqrtf(dx * dx + dz * dz); }
        if (dist > 0.001f)
        {
            float sp = n.speed * (n.retarget < 0.42f ? 1.24f : 1.0f);
            Vector3 v = V3(dx / dist * sp, 0.0f, dz / dist * sp);
            // panic-steer away from sawblades and low swinging hooks
            for (int s = 0; s < 3; s++)
            {
                float sx = n.pos.x - gSaws[s].pos.x, sz = n.pos.z - gSaws[s].pos.z;
                float sd = sqrtf(sx * sx + sz * sz);
                float avoid = gSaws[s].radius + 1.95f;
                if (sd < avoid && sd > 0.001f)
                {
                    float k = (avoid - sd) / avoid;
                    v.x += sx / sd * sp * k * 2.6f;
                    v.z += sz / sd * sp * k * 2.6f;
                }
            }
            for (int h = 0; h < 2; h++)
            {
                Vector3 hk = HookKillPoint(h);
                if (hk.y > 3.0f) continue;
                float hx = n.pos.x - hk.x, hz = n.pos.z - hk.z;
                float hd = sqrtf(hx * hx + hz * hz);
                if (hd < 1.35f && hd > 0.001f)
                {
                    float k = (1.35f - hd) / 1.35f;
                    v.x += hx / hd * sp * k * 2.2f;
                    v.z += hz / hd * sp * k * 2.2f;
                }
            }
            n.vel = v;
            n.pos.x += v.x * dt;
            n.pos.z += v.z * dt;
            n.bob += dt * 8.5f;
        }
        // keep the panicked students inside the killing floor
        if (n.pos.x < 10.9f) { n.pos.x = 10.9f; ArenaPickTarget(i); }
        if (n.pos.x > 33.1f) { n.pos.x = 33.1f; ArenaPickTarget(i); }
        if (n.pos.z < -20.6f) { n.pos.z = -20.6f; ArenaPickTarget(i); }
        if (n.pos.z > -3.6f) { n.pos.z = -3.6f; ArenaPickTarget(i); }
        n.pos.y = FLOOR_Y;
        for (int s = 0; s < 3; s++)
        {
            if (DistXZ(n.pos, gSaws[s].pos) < gSaws[s].radius + 0.30f)
            {
                SliceNpc(i, gSaws[s].pos);
                break;
            }
        }
        if (!n.alive) continue;
        for (int h = 0; h < 2; h++)
        {
            Vector3 hk = HookKillPoint(h);
            if (DistXZ(n.pos, hk) < 0.82f && hk.y < 2.45f) { SliceNpc(i, hk); break; }
        }
        if (!n.alive) continue;
        if (gAddie.mode == AM_CHARGE && DistXZ(n.pos, gAddie.pos) < 1.35f) SliceNpc(i, gAddie.pos);
    }
    // Mr. Barnaby runs from the danger like everyone else (he is suspiciously lucky).
    if (gState == ST_ARENA && gChars[1].alive)
    {
        float vx = 0.0f, vz = 0.0f;
        auto repel = [&](Vector3 src, float range, float weight)
        {
            float rx = gTeacherPos.x - src.x, rz = gTeacherPos.z - src.z;
            float rd = sqrtf(rx * rx + rz * rz);
            if (rd < range && rd > 0.001f)
            {
                float k = (range - rd) / range;
                vx += rx / rd * weight * k;
                vz += rz / rd * weight * k;
            }
        };
        if (gAddie.alive) repel(gAddie.pos, 8.5f, 2.2f);
        for (int s = 0; s < 3; s++) repel(gSaws[s].pos, 6.2f, 3.0f);
        for (int h = 0; h < 2; h++)
        {
            Vector3 hk = HookKillPoint(h);
            if (hk.y < 2.8f) repel(hk, 2.6f, 2.6f);
        }
        float vl = sqrtf(vx * vx + vz * vz);
        if (vl < 0.05f)
        {
            float ang = gArenaT * 0.65f + 1.3f;
            vx = cosf(ang); vz = sinf(ang); vl = 1.0f;
        }
        vx /= vl; vz /= vl;
        gTeacherPos.x += vx * 4.7f * dt;
        gTeacherPos.z += vz * 4.7f * dt;
        gTeacherPos.x = ClampF(gTeacherPos.x, 10.8f, 33.2f);
        gTeacherPos.z = ClampF(gTeacherPos.z, -20.7f, -3.5f);
        for (int s = 0; s < 3; s++)
        {
            float rx = gTeacherPos.x - gSaws[s].pos.x, rz = gTeacherPos.z - gSaws[s].pos.z;
            float rd = sqrtf(rx * rx + rz * rz);
            float minD = gSaws[s].radius + 1.3f;
            if (rd < minD && rd > 0.001f)
            {
                gTeacherPos.x = gSaws[s].pos.x + rx / rd * minD;
                gTeacherPos.z = gSaws[s].pos.z + rz / rd * minD;
            }
        }
        gTeacherPos.y = FLOOR_Y;
    }
    if (gTeacherTauntT > 0.0f) gTeacherTauntT -= dt;
    else if (gState == ST_ARENA)
    {
        gTeacherTauntT = RandRange(16.0f, 25.0f);
        static const char *taunts[4] = {
            "MR. BARNABY: This is NOT what the permission slip promised!",
            "MR. BARNABY: I'm calling the school board! As soon as I find a phone!",
            "MR. BARNABY: Stay behind me, class! Wait, no, I'll stand behind YOU!",
            "MR. BARNABY: Addie, this is a very unsafe learning environment! I'm writing you up!",
        };
        Say(taunts[RandInt(0, 3)], 2.6f);
    }
}

static void UpdateSlices(float dt)
{
    for (size_t k = 0; k < gSliceHalves.size();)
    {
        SliceHalf &h = gSliceHalves[k];
        h.age += dt;
        if (h.age >= h.life) { gSliceHalves.erase(gSliceHalves.begin() + (long)k); continue; }
        h.vel.y -= 11.0f * dt;
        h.pos = VAdd(h.pos, VMul(h.vel, dt));
        h.rot += h.rotVel * dt;
        float minY = h.floor.y + (h.top ? 0.30f : 0.22f);
        if (h.pos.y < minY)
        {
            h.pos.y = minY;
            if (h.vel.y < -1.2f)
            {
                h.vel.y = -h.vel.y * 0.28f;
                h.vel.x *= 0.55f;
                h.vel.z *= 0.55f;
                h.rotVel *= 0.55f;
            }
            else
            {
                h.vel.y = 0.0f;
                h.vel.x *= 0.72f;
                h.vel.z *= 0.72f;
                h.rotVel *= 0.72f;
                if (fabsf(h.rotVel) < 8.0f) h.rotVel = 0.0f;
            }
        }
        k++;
    }
}

static inline void SetF1(int loc, float v);

static void DrawArenaBloodAndSlices()
{
    BeginBlendMode(BLEND_ALPHA);
    rlDisableDepthMask();
    for (size_t i = 0; i < gBloodPools.size(); i++)
    {
        const BloodPool &b = gBloodPools[i];
        DrawCylinderEx(V3(b.pos.x, FLOOR_Y + 0.024f, b.pos.z), V3(b.pos.x, FLOOR_Y + 0.030f, b.pos.z), b.radius, b.radius, 18, Color{82, 8, 7, 188});
        DrawCylinderEx(V3(b.pos.x + 0.12f, FLOOR_Y + 0.031f, b.pos.z - 0.08f), V3(b.pos.x + 0.12f, FLOOR_Y + 0.036f, b.pos.z - 0.08f), b.radius * 0.58f, b.radius * 0.58f, 14, Color{128, 14, 10, 170});
    }
    rlEnableDepthMask();
    EndBlendMode();
    // Sliced body chunks are real tumbling low-poly blocks (shirt/meat cube, gore cube, bone cylinder)
    // instead of flat sprite halves.
    SetF1(gLocs.shine, 0.0f);
    SetF1(gLocs.emissive, 0.0f);
    SetF1(gLocs.alpha, 1.0f);
    SetF1(gLocs.uvScale, 1.0f);
    Vector3 spinAxis = VNorm(V3(0.45f, 0.35f, 0.82f));
    for (size_t i = 0; i < gSliceHalves.size(); i++)
    {
        const SliceHalf &h = gSliceHalves[i];
        float fade = Clamp01((h.life - h.age) / 1.2f);
        float s = ClampF(fminf(h.w, 1.8f) * 0.5f + 0.24f, 0.45f, 1.2f);
        Color baseCol = (h.idx >= 0) ? gChars[h.idx].accent : h.tint;
        Color cloth = ColMix(baseCol, Col(98, 16, 14), 0.42f);
        Color meat = ColMix(Col(124, 22, 18), Col(74, 10, 10), h.top ? 0.25f : 0.65f);
        unsigned char a = (unsigned char)(255.0f * fade);
        meat.a = a;
        cloth.a = a;
        DrawModelEx(gChrCube, h.pos, spinAxis, h.rot, V3(s, s * 0.74f, s * 0.62f), h.top ? cloth : meat);
        DrawModelEx(gChrCube, VAdd(h.pos, V3(sinf(h.rot * DEG2RAD) * s * 0.42f, -s * 0.10f, cosf(h.rot * DEG2RAD) * s * 0.42f)), spinAxis, h.rot + 55.0f, V3(s * 0.55f, s * 0.55f, s * 0.50f), meat);
        DrawModelEx(gChrCyl, VAdd(h.pos, V3(0.0f, s * (h.top ? -0.36f : 0.36f), 0.0f)), spinAxis, h.rot + 30.0f, V3(s * 0.24f, s * 0.95f, s * 0.24f), Color{228, 216, 196, a});
    }
}

static void ResetArena(bool fromStory)
{
    gState = ST_ARENA;
    gStateTime = 0.0f;
    gDoorOpen = fromStory ? 1.0f : 0.0f;
    gArenaDoorClosing = fromStory;
    gArenaDoorSlammed = !fromStory;
    gArenaDoorT = 0.0f;
    gLockT = 0.0f;
    gGensDown = 0;
    gShieldUp = true;
    gAddieHits = 0;
    for (int i = 0; i < 3; i++) { gGens[i].alive = true; gGens[i].flash = 0.0f; }
    gAddie.pos = V3(22.0f, FLOOR_Y, -14.2f);
    gAddie.vel = V3(0, 0, 0);
    gAddie.mode = AM_IDLE;
    gAddie.timer = fromStory ? 3.2f : 1.45f;
    gAddie.hitFlash = 0.0f;
    gAddie.alive = true;
    gAddie.charges = 0;
    gAddie.trailTimer = 0.0f;
    gArenaT = 0.0f;
    gSwingActive = false; gSwingCd = 0.0f; gSwingT = 0.0f; gSwingHitDone = false;
    gPunchActive = false; gPunchCd = 0.0f; gPunchT = 0.0f; gPunchHitDone = false;
    gPlayerHp = PLAYER_MAX_HP;
    gPlayerHurtCd = 0.0f;
    gPlayerHurtFlash = 0.0f;
    gPlayer.pos = PLAYER_SPAWN;
    gPlayer.yaw = 0.0f; // look north (-Z) at Addie
    gPlayer.pitch = 0.0f;
    gPlayer.bobPhase = 0.0f; gPlayer.bobAmount = 0.0f;
    gTalk.active = false;
    gInteractMode = IM_NONE; gInteractNpc = -1;
    gDeathTimer = 0.0f; gWinTimer = 0.0f; gDeathTint = 0.0f; gScreenFlash = 0.0f; gCamShake = 0.0f;
    gWeatherRed = 1.0f; gWeatherRain = 1.0f;
    gFocusField = -1;
    ResetArenaNpcs();
    UpdateHazardsPositions();
    ClearSubs();
    DisableCursor(); // locked mouse-look + WASD
    if (!fromStory)
    {
        gSynth.SfxRespawn();
        SayNow("The generators hum back to life. Smash all 3 again.", 3.2f);
    }
}

static void KillPlayerNow(const char *cause, Vector3 focus)
{
    if (gState != ST_ARENA) return;
    gState = ST_DEATH;
    gStateTime = 0.0f;
    gDeathTimer = 0.0f;
    gDeathCause = cause;
    gDeathFocus = focus;
    float bobY = gPlayer.pos.y + EYE_HEIGHT + 0.02f * sinf(gPlayer.bobPhase * 2.0f) * gPlayer.bobAmount;
    gDeathCamStart = V3(gPlayer.pos.x, bobY, gPlayer.pos.z);
    gSwingActive = false;
    gPunchActive = false;
    gScreenFlash = 0.55f;
    gCamShake = 1.0f;
    gSynth.SfxDeath();
    ClearSubs();
    EnableCursor();
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    SpawnBurst(VAdd(gPlayer.pos, V3(0, 1.2f, 0)), Col(200, 26, 20, 235), 26, 5.0f, 0.5f, 0.8f, -5.0f, PT_GLOW);
}

static void WinGame()
{
    if (gState != ST_ARENA) return;
    gState = ST_ESCAPE;
    gStateTime = 0.0f;
    gEscapeT = 0.0f;
    gEscapePhase = 0; // playable: walk to the bus yourself
    gEscapeFade = 0.0f;
    gEscapeCanEnter = false;
    gEscapeCamYaw = 0.0f; gEscapeCamPitch = 0.0f;
    gWinTimer = 0.0f;
    gAddie.alive = false;
    gSwingActive = false;
    gPunchActive = false;
    gDoorOpen = 1.0f;
    gArenaDoorClosing = false;
    gArenaDoorSlammed = false;
    gBusX = BUS_PARKED.x;
    gBusZ = 27.0f;
    gBusHeading = 0.0f;
    gBusVelX = gBusVelZ = 0.0f; gBusYawRate = 0.0f; gBusSteer = 0.0f;
    for (int i = 0; i < 4; i++) { gBusWheelTravel[i] = 0.0f; gBusWheelComp[i] = 0.0f; gBusWheelSpin[i] = 0.0f; }
    gBusT = 0.0f;
    gBusDriveSpeed = 0.0f;
    gBusHp = 100.0f; gBusWrecked = false; gBusCrashCd = 0.0f;
    gBusRideY = 0.0f; gBusPrevAx = 0.0f; gBusPrevAy = 0.0f;
    gBusSuspHeave = gBusSuspHeaveVel = 0.0f;
    gBusSuspPitch = gBusSuspPitchVel = 0.0f;
    gBusSuspRoll = gBusSuspRollVel = 0.0f;
    gScreenFlash = 0.75f;
    gCamShake = 0.8f;
    ClearSubs();
    // Stand the player up where Addie fell and face the open barn door.
    bool insideBarn = (gPlayer.pos.x > BARN_X0 && gPlayer.pos.x < BARN_X1 && gPlayer.pos.z < BARN_Z1 + 0.5f);
    if (insideBarn)
    {
        gPlayer.pos.x = ClampF(gPlayer.pos.x, BARN_X0 + 0.9f, BARN_X1 - 0.9f);
        gPlayer.pos.z = ClampF(gPlayer.pos.z, BARN_Z0 + 0.9f, BARN_Z1 - 0.75f);
        gPlayer.pos.y = FLOOR_Y;
    }
    else gPlayer.pos.y = TerrainH(gPlayer.pos.x, gPlayer.pos.z);
    gPlayer.yaw = atan2f(22.0f - gPlayer.pos.x, -(0.9f - gPlayer.pos.z));
    gPlayer.pitch = 0.0f;
    gPlayer.bobPhase = 0.0f; gPlayer.bobAmount = 0.0f;
    gSynth.SfxVictory();
    Vector3 c = VAdd(gAddie.pos, V3(0, 1.3f, 0));
    SpawnBurst(c, Col(255, 190, 80, 255), 35, 8.0f, 1.0f, 0.65f, -9.0f, PT_SPARK);
    SpawnBurst(c, Col(180, 22, 18, 230), 40, 5.5f, 0.8f, 1.1f, -4.0f, PT_GLOW);
    DisableCursor(); // full first-person control from this frame on
}

// Lose HP instead of dying instantly. Brief invulnerability lets the player escape.
static bool HurtPlayer(float dmg, const char *cause, Vector3 focus, Vector3 knock)
{
    if (gState != ST_ARENA) return false;
    if (gPlayerHurtCd > 0.0f) return false;
    gPlayerHp = fmaxf(0.0f, gPlayerHp - dmg);
    gPlayerHurtCd = 0.85f;
    gPlayerHurtFlash = 1.0f;
    gScreenFlash = fmaxf(gScreenFlash, 0.30f);
    gCamShake = fmaxf(gCamShake, 0.70f);
    Vector3 c = VAdd(gPlayer.pos, V3(0, 1.1f, 0));
    SpawnBurst(c, Col(200, 32, 24, 235), 18, 4.0f, 0.5f, 0.7f, -4.0f, PT_GLOW);
    AddBloodPool(gPlayer.pos, 0.55f);
    gSynth.SfxPipeClang(0.62f);
    gPlayer.pos.x += knock.x;
    gPlayer.pos.z += knock.z;
    CollideArena(gPlayer.pos, 0.38f);
    if (gPlayerHp <= 0.001f)
    {
        KillPlayerNow(cause, focus);
        return true;
    }
    return true;
}

static void DestroyGenerator(int gi)
{
    if (gi < 0 || gi > 2 || !gGens[gi].alive) return;
    gGens[gi].alive = false;
    gGens[gi].flash = 1.0f;
    gGensDown++;
    Vector3 c = VAdd(gGens[gi].pos, V3(0, 1.0f, 0));
    gSynth.SfxGeneratorBreak();
    gScreenFlash = 0.55f;
    gCamShake = 0.85f;
    SpawnBurst(c, Col(255, 160, 48, 255), 30, 8.0f, 1.0f, 0.5f, -8.0f, PT_SPARK);
    SpawnBurst(c, Col(255, 92, 30, 235), 24, 4.5f, 0.75f, 0.8f, -2.0f, PT_GLOW);
    if (gGensDown >= 3)
    {
        gShieldUp = false;
        gAddie.mode = AM_STAGGER;
        gAddie.vel = V3(0, 0, 0);
        gAddie.timer = 0.95f;
        gSynth.SfxShieldDown();
        gScreenFlash = 0.8f;
        SayNow("Security shield offline! Addie is vulnerable. Hit Addie 3 times.", 3.8f);
    }
    else
    {
        char buf[128];
        snprintf(buf, sizeof(buf), "Lock generator destroyed. %d remaining.", 3 - gGensDown);
        SayNow(buf, 2.3f);
    }
}

static void UpdateAddie(float dt)
{
    if (!gAddie.alive) return;
    gAddie.hitFlash = fmaxf(0.0f, gAddie.hitFlash - dt * 2.8f);
    float dx = gPlayer.pos.x - gAddie.pos.x, dz = gPlayer.pos.z - gAddie.pos.z;
    float d = sqrtf(dx * dx + dz * dz);
    gAddie.timer -= dt;
    if (gAddie.mode == AM_IDLE)
    {
        if (gAddie.timer <= 0.0f)
        {
            gAddie.mode = AM_TELEGRAPH;
            gAddie.timer = gShieldUp ? 1.10f : 1.15f;
            gSynth.SfxChargeTele();
        }
    }
    else if (gAddie.mode == AM_TELEGRAPH)
    {
        if (gAddie.timer <= 0.0f)
        {
            if (d < 0.01f) { dx = 0.0f; dz = 1.0f; d = 1.0f; }
            float speed = 10.2f + (gShieldUp ? 0.0f : 2.0f) + (float)gAddieHits * 0.70f;
            gAddie.vel = V3(dx / d * speed, 0.0f, dz / d * speed);
            gAddie.mode = AM_CHARGE;
            gAddie.timer = 0.82f;
            gAddie.charges++;
            gAddie.trailTimer = 0.0f;
            gSynth.SfxChargeLaunch();
        }
    }
    else if (gAddie.mode == AM_CHARGE)
    {
        float nx = gAddie.pos.x + gAddie.vel.x * dt;
        float nz = gAddie.pos.z + gAddie.vel.z * dt;
        bool hitWall = false;
        if (nx < 11.5f) { nx = 11.5f; hitWall = true; }
        if (nx > 32.5f) { nx = 32.5f; hitWall = true; }
        if (nz < -20.6f) { nz = -20.6f; hitWall = true; }
        if (nz > -4.0f) { nz = -4.0f; hitWall = true; }
        gAddie.pos.x = nx; gAddie.pos.z = nz;
        gAddie.trailTimer -= dt;
        if (gAddie.trailTimer <= 0.0f)
        {
            gAddie.trailTimer = 0.035f;
            SpawnParticle(PT_GLOW, VAdd(gAddie.pos, V3(RandRange(-0.3f, 0.3f), RandRange(0.5f, 2.2f), RandRange(-0.3f, 0.3f))), V3(RandRange(-0.4f, 0.4f), RandRange(0.2f, 0.9f), RandRange(-0.4f, 0.4f)), 0.45f, RandRange(0.6f, 1.1f), Col(210, 32, 24, 180), 0.8f, 0.0f);
        }
        if (d < 1.12f)
        {
            Vector3 kd = (d > 0.01f) ? V3(dx / d, 0.0f, dz / d) : V3(0.0f, 0.0f, 1.0f);
            HurtPlayer(38.0f, "ADDIE'S HIGH-SPEED CHARGE", VAdd(gAddie.pos, V3(0, 1.45f, 0)), VMul(kd, 1.15f));
            if (gState != ST_ARENA) return;
            gAddie.vel = V3(0, 0, 0);
            gAddie.mode = AM_RECOVER;
            gAddie.timer = 1.05f;
            gAddie.pos.x = ClampF(gAddie.pos.x - kd.x * 0.9f, 11.5f, 32.5f);
            gAddie.pos.z = ClampF(gAddie.pos.z - kd.z * 0.9f, -20.6f, -4.0f);
            return;
        }
        if (hitWall)
        {
            gSynth.SfxPipeClang(0.55f);
            gCamShake = fmaxf(gCamShake, 0.35f);
            gAddie.vel = V3(0, 0, 0);
            gAddie.mode = AM_RECOVER;
            gAddie.timer = gShieldUp ? 1.35f : 1.05f;
        }
        else
        {
            gAddie.timer -= dt;
            if (gAddie.timer <= 0.0f)
            {
                gAddie.vel = V3(0, 0, 0);
                gAddie.mode = AM_RECOVER;
                gAddie.timer = gShieldUp ? 1.25f : 1.02f;
            }
        }
    }
    else if (gAddie.mode == AM_RECOVER)
    {
        if (gAddie.timer <= 0.0f)
        {
            gAddie.mode = AM_IDLE;
            gAddie.timer = gShieldUp ? 1.15f : 0.88f;
        }
    }
    else if (gAddie.mode == AM_STAGGER)
    {
        if (gAddie.timer <= 0.0f)
        {
            gAddie.mode = AM_RECOVER;
            gAddie.timer = 0.65f;
        }
    }
}

static Rectangle DeathBtnRespawn() { return UR(390, 478, 500, 76); }
static Rectangle DeathBtnQuit() { return UR(420, 566, 440, 62); }
static Rectangle WinBtnAgain() { return UR(390, 492, 500, 76); }
static Rectangle WinBtnQuit() { return UR(420, 580, 440, 62); }

static void ResolveSwingHit(bool punch = false)
{
    Vector3 f = PlayerForwardXZ(gPlayer.yaw);
    float genReach = punch ? 2.35f : 3.15f;
    float addieReach = punch ? 2.65f : 3.25f;
    int gi = -1; float best = genReach;
    for (int i = 0; i < 3; i++)
    {
        if (!gGens[i].alive) continue;
        float dx = gGens[i].pos.x - gPlayer.pos.x, dz = gGens[i].pos.z - gPlayer.pos.z;
        float d = sqrtf(dx * dx + dz * dz);
        float dot = d > 0.001f ? (dx * f.x + dz * f.z) / d : 0.0f;
        if (d < best && dot > 0.10f) { best = d; gi = i; }
    }
    if (gi >= 0)
    {
        gSwingHitDone = true;
        gPunchHitDone = true;
        DestroyGenerator(gi);
        return;
    }
    if (gAddie.alive)
    {
        float dx = gAddie.pos.x - gPlayer.pos.x, dz = gAddie.pos.z - gPlayer.pos.z;
        float d = sqrtf(dx * dx + dz * dz);
        float dot = d > 0.001f ? (dx * f.x + dz * f.z) / d : 0.0f;
        if (d < addieReach && dot > 0.10f)
        {
            gSwingHitDone = true;
            gPunchHitDone = true;
            Vector3 hitPos = V3(gPlayer.pos.x + dx * 0.55f, FLOOR_Y + 1.3f, gPlayer.pos.z + dz * 0.55f);
            if (gShieldUp)
            {
                gSynth.SfxPipeClang(punch ? 0.85f : 1.45f);
                gCamShake = 0.5f;
                gScreenFlash = 0.18f;
                SpawnBurst(hitPos, Col(150, 200, 255, 240), 16, 6.0f, 0.95f, 0.35f, -7.0f, PT_SPARK);
                SpawnBurst(hitPos, Col(100, 150, 255, 175), 8, 2.2f, 0.65f, 0.45f, 0.0f, PT_GLOW);
                SayNow("The security shield sparks. Smash the 3 lock generators first.", 2.4f);
            }
            else
            {
                gAddieHits++;
                gAddie.hitFlash = 1.0f;
                gAddie.vel = V3(0, 0, 0);
                gAddie.mode = AM_STAGGER;
                gAddie.timer = 0.62f;
                float kd = fmaxf(d, 0.01f);
                gAddie.pos.x = ClampF(gAddie.pos.x + dx / kd * 1.15f, 11.5f, 32.5f);
                gAddie.pos.z = ClampF(gAddie.pos.z + dz / kd * 1.15f, -20.6f, -4.0f);
                gSynth.SfxPipeClang(punch ? 0.78f : 1.15f);
                gCamShake = 0.65f;
                gScreenFlash = 0.35f;
                SpawnBurst(hitPos, Col(210, 30, 24, 235), 26, 5.5f, 0.7f, 0.8f, -6.0f, PT_GLOW);
                SpawnBurst(hitPos, Col(255, 160, 80, 255), 18, 8.0f, 1.0f, 0.45f, -8.0f, PT_SPARK);
                if (gAddieHits >= 3)
                {
                    WinGame();
                    return;
                }
                char buf[96];
                snprintf(buf, sizeof(buf), "Direct hit! Addie has %d more before she drops.", 3 - gAddieHits);
                SayNow(buf, 2.3f);
            }
        }
    }
}

static void CollideArena(Vector3 &p, float rad)
{
    for (int pass = 0; pass < 2; pass++)
    {
        p.x = ClampF(p.x, 9.95f, 34.05f);
        p.z = ClampF(p.z, -21.25f, -2.68f);
        for (int i = 0; i < 3; i++)
            if (gGens[i].alive) PushOutAABB(p, rad, gGens[i].pos.x - 0.82f, gGens[i].pos.x + 0.82f, gGens[i].pos.z - 0.72f, gGens[i].pos.z + 0.72f);
        for (int i = 0; i < 4; i++)
            PushOutAABB(p, rad, ARENA_PILLAR[i][0] - 0.24f, ARENA_PILLAR[i][0] + 0.24f, ARENA_PILLAR[i][1] - 0.24f, ARENA_PILLAR[i][1] + 0.24f);
    }
}

static void UpdateArena(float dt)
{
    gArenaT += dt;
    gPlayerHurtCd = fmaxf(0.0f, gPlayerHurtCd - dt);
    gPlayerHurtFlash = fmaxf(0.0f, gPlayerHurtFlash - dt * 2.2f);
    gPunchCd -= dt;
    // the blast doors slam shut during the first second of live control
    if (gArenaDoorClosing)
    {
        gArenaDoorT += dt;
        gDoorOpen = Clamp01(1.0f - gArenaDoorT / 0.85f);
        if (gArenaDoorT >= 0.85f && !gArenaDoorSlammed)
        {
            gArenaDoorSlammed = true;
            gArenaDoorClosing = false;
            gDoorOpen = 0.0f;
            gSynth.SfxDoorSlam();
            gCamShake = fmaxf(gCamShake, 0.9f);
            gScreenFlash = fmaxf(gScreenFlash, 0.4f);
        }
    }
    // smooth mouse-look
    Vector2 md = GetMouseDelta();
    gPlayer.yaw += md.x * 0.0029f;
    gPlayer.pitch -= md.y * 0.0025f;
    if (IsKeyDown(KEY_LEFT)) gPlayer.yaw -= 2.2f * dt;
    if (IsKeyDown(KEY_RIGHT)) gPlayer.yaw += 2.2f * dt;
    if (IsKeyDown(KEY_UP)) gPlayer.pitch += 1.5f * dt;
    if (IsKeyDown(KEY_DOWN)) gPlayer.pitch -= 1.5f * dt;
    gPlayer.pitch = ClampF(gPlayer.pitch, -1.35f, 1.35f);

    Vector3 f = PlayerForwardXZ(gPlayer.yaw), r = PlayerRightXZ(gPlayer.yaw);
    float mf = 0.0f, mr = 0.0f;
    if (IsKeyDown(KEY_W)) mf += 1.0f;
    if (IsKeyDown(KEY_S)) mf -= 1.0f;
    if (IsKeyDown(KEY_D)) mr += 1.0f;
    if (IsKeyDown(KEY_A)) mr -= 1.0f;
    Vector3 move = VAdd(VMul(f, mf), VMul(r, mr));
    float ml = VLen(move);
    bool sprint = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (ml > 0.001f)
    {
        move = VMul(move, 1.0f / ml);
        float sp = sprint ? 8.1f : 5.3f;
        gPlayer.pos.x += move.x * sp * dt;
        gPlayer.pos.z += move.z * sp * dt;
        gPlayer.bobPhase += dt * sp * 1.65f;
        gPlayer.bobAmount += (0.036f - gPlayer.bobAmount) * fminf(1.0f, dt * 10.0f);
    }
    else gPlayer.bobAmount += (0.0f - gPlayer.bobAmount) * fminf(1.0f, dt * 8.0f);
    CollideArena(gPlayer.pos, 0.38f);
    gPlayer.pos.y = FLOOR_Y;

    // steel pipe swing
    gSwingCd -= dt;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && gSwingCd <= 0.0f)
    {
        gSwingActive = true;
        gSwingT = 0.0f;
        gSwingCd = 0.56f;
        gSwingHitDone = false;
        gSynth.SfxPipeWhoosh();
    }
    if (gSwingActive)
    {
        gSwingT += dt;
        if (!gSwingHitDone && gSwingT >= 0.10f && gSwingT <= 0.27f)
        {
            ResolveSwingHit();
            if (gState != ST_ARENA) return;
        }
        if (gSwingT >= 0.40f) gSwingActive = false;
    }

    // quick right-hand punch (RMB or F), shorter reach but faster than the pipe
    if ((IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_F)) && gPunchCd <= 0.0f)
    {
        gPunchActive = true;
        gPunchT = 0.0f;
        gPunchCd = 0.34f;
        gPunchHitDone = false;
        gSynth.SfxPipeWhoosh();
    }
    if (gPunchActive)
    {
        gPunchT += dt;
        if (!gPunchHitDone && gPunchT >= 0.045f && gPunchT <= 0.14f)
        {
            ResolveSwingHit(true);
            if (gState != ST_ARENA) return;
        }
        if (gPunchT >= 0.28f) gPunchActive = false;
    }

    UpdateHazardsPositions();
    // Saws, hooks and charges now cost HP and knock the player clear. Zero HP is fatal.
    for (int i = 0; i < 3; i++)
    {
        float hitR = gSaws[i].radius + 0.28f;
        if (DistXZ(gPlayer.pos, gSaws[i].pos) < hitR)
        {
            Vector3 d = V3(gPlayer.pos.x - gSaws[i].pos.x, 0.0f, gPlayer.pos.z - gSaws[i].pos.z);
            float dl = sqrtf(d.x * d.x + d.z * d.z);
            if (dl < 0.01f) { d = V3(1, 0, 0); dl = 1.0f; }
            Vector3 n = VMul(d, 1.0f / dl);
            float push = hitR + 0.55f - dl;
            gPlayer.pos.x += n.x * push;
            gPlayer.pos.z += n.z * push;
            CollideArena(gPlayer.pos, 0.38f);
            gPlayer.pos.y = FLOOR_Y;
            if (HurtPlayer(42.0f, "SPINNING FLOOR SAWBLADE", V3(gSaws[i].pos.x, FLOOR_Y + 0.4f, gSaws[i].pos.z), VMul(n, 0.45f)))
            {
                if (gState != ST_ARENA) return;
            }
        }
    }
    for (int i = 0; i < 2; i++)
    {
        Vector3 hk = HookKillPoint(i);
        if (DistXZ(gPlayer.pos, hk) < 0.72f && hk.y < 2.35f)
        {
            Vector3 d = V3(gPlayer.pos.x - hk.x, 0.0f, gPlayer.pos.z - hk.z);
            float dl = sqrtf(d.x * d.x + d.z * d.z);
            if (dl < 0.01f) { d = V3(0, 0, 1); dl = 1.0f; }
            Vector3 n = VMul(d, 1.0f / dl);
            gPlayer.pos.x += n.x * 0.65f;
            gPlayer.pos.z += n.z * 0.65f;
            CollideArena(gPlayer.pos, 0.38f);
            gPlayer.pos.y = FLOOR_Y;
            if (HurtPlayer(34.0f, "SWINGING MEAT HOOK", V3(hk.x, hk.y + 0.2f, hk.z), VMul(n, 0.40f)))
            {
                if (gState != ST_ARENA) return;
            }
        }
    }
    UpdateAddie(dt);
    if (gState == ST_ARENA) UpdateArenaNpcs(dt);
    UpdateSlices(dt);
}

static void UpdateDeathScreen(float dt)
{
    gDeathTimer += dt;
    float slow = LerpF(0.13f, 0.012f, Clamp01(gDeathTimer / 1.25f));
    gArenaT += dt * slow;
    UpdateHazardsPositions();
    UpdateSlices(dt * 0.35f);
    gDeathTint = SmoothStep(0.0f, 1.05f, gDeathTimer);
    if (gAddie.alive)
    {
        if (gAddie.mode == AM_CHARGE)
        {
            gAddie.pos.x += gAddie.vel.x * dt * slow;
            gAddie.pos.z += gAddie.vel.z * dt * slow;
        }
    }
    if (gDeathTimer > 1.15f)
    {
        Vector2 m = GetMousePosition();
        if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && InRect(DeathBtnRespawn(), m)))
        {
            ResetArena(false);
            return;
        }
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_Q) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && InRect(DeathBtnQuit(), m)))
        {
            GoTitle();
            return;
        }
    }
}

// Foot collision on the way to the bus: leave the barn only through the door, then cross the yard.
static void CollideEscapeFoot(Vector3 &p, float rad)
{
    p.x = ClampF(p.x, -72.0f, 79.0f);
    p.z = ClampF(p.z, -43.0f, 48.0f);
    float doorHalf = 2.72f - rad * 0.4f;
    bool aligned = fabsf(p.x - 22.0f) <= doorHalf;
    if (p.z < BARN_Z1 - rad)
    {
        if (p.x > BARN_X0 - 0.2f && p.x < BARN_X1 + 0.2f)
        {
            p.x = ClampF(p.x, BARN_X0 + rad, BARN_X1 - rad);
            if (!aligned) p.z = fminf(p.z, BARN_Z1 - rad);
            else p.z = fminf(p.z, 0.75f);
        }
        else if (p.z > BARN_Z0 && p.z < BARN_Z1)
        {
            if (p.x <= BARN_X0) p.x = BARN_X0 - 0.2f - rad;
            else p.x = BARN_X1 + 0.2f + rad;
        }
    }
    else if (p.z < 0.75f)
    {
        if (!aligned) p.z = fmaxf(p.z, 0.75f);
        else p.x = ClampF(p.x, 22.0f - doorHalf, 22.0f + doorHalf);
    }
    PushOutAABB(p, rad, -18.95f, -9.05f, 4.2f, 13.85f);
    PushOutCircle(p, rad, 1.2f, -3.2f, 2.35f);
    PushOutCircle(p, rad, 5.6f, -7.2f, 1.9f);
    PushOutAABB(p, rad, gBusX - 4.9f, gBusX + 4.9f, gBusZ - 1.45f, gBusZ + 1.45f);
}

static float EscapeBusEnterDist()
{
    float cx = ClampF(gPlayer.pos.x, gBusX - 4.9f, gBusX + 4.9f);
    float cz = ClampF(gPlayer.pos.z, gBusZ - 1.45f, gBusZ + 1.45f);
    float dx = gPlayer.pos.x - cx, dz = gPlayer.pos.z - cz;
    return sqrtf(dx * dx + dz * dz);
}

static void EnterEscapeBus()
{
    gEscapePhase = 1;
    gEscapeT = 0.0f;
    gEscapeFade = 0.0f;
    gEscapeCanEnter = false;
    gBusT = 0.0f;
    gBusHeading = 0.0f;
    gBusSteer = 0.0f; gBusYawRate = 0.0f;
    gBusVelX = 0.0f; gBusVelZ = 0.0f; gBusDriveSpeed = 0.0f;
    gBusRideY = 0.0f; gBusPrevAx = 0.0f; gBusPrevAy = 0.0f;
    gEscapeCamYaw = 0.0f; gEscapeCamPitch = 0.0f;
    gEscapeLookGuard = 0.25f;
    gBusHp = 100.0f; gBusWrecked = false; gBusCrashCd = 0.0f;
    for (int i = 0; i < 4; i++) { gBusWheelTravel[i] = 0.0f; gBusWheelComp[i] = 0.0f; gBusWheelSpin[i] = 0.0f; }
    gBusSuspHeave = gBusSuspHeaveVel = 0.0f;
    gBusSuspPitch = gBusSuspPitchVel = 0.0f;
    gBusSuspRoll = gBusSuspRollVel = 0.0f;
    gSynth.Kick();
}

static const float BUS_WX[4] = {3.0f, 3.0f, -3.0f, -3.0f};  // FL, FR, RL, RR
static const float BUS_WZ[4] = {-1.33f, 1.33f, -1.33f, 1.33f};

// Crash damage: the bus is tough. Small scrapes do nothing; a hard hit costs a few points.
static void BusCrashDamage(float closing)
{
    if (closing < 6.5f || gBusCrashCd > 0.0f || gBusWrecked) return;
    gBusCrashCd = 0.30f;
    float dmg = (closing - 6.5f) * 1.0f;
    gBusHp = fmaxf(0.0f, gBusHp - dmg);
    gCamShake = fmaxf(gCamShake, 0.22f + 0.85f * Clamp01(closing / 35.0f));
    gScreenFlash = fmaxf(gScreenFlash, 0.10f * Clamp01(closing / 30.0f));
    gSynth.SfxGlassCrash();
    if (closing > 10.0f) gSynth.SfxPipeClang(0.55f + 0.35f * fminf(1.0f, closing / 40.0f));
    if (gBusHp <= 0.0f) { gBusHp = 0.0f; gBusWrecked = true; }
}

static void ResolveBusRect(const BusRectCol &r)
{
    float minx = r.x0 - r.margin, maxx = r.x1 + r.margin, minz = r.z0 - r.margin, maxz = r.z1 + r.margin;
    if (gBusX <= minx || gBusX >= maxx || gBusZ <= minz || gBusZ >= maxz) return;
    float dl = gBusX - minx, dr = maxx - gBusX, dtp = gBusZ - minz, db = maxz - gBusZ;
    float m = fminf(fminf(dl, dr), fminf(dtp, db));
    float closing = 0.0f;
    if (m == dl) { gBusX = minx; if (gBusVelX > 0.0f) { closing = gBusVelX; gBusVelX *= -0.14f; gBusVelZ *= 0.92f; } }
    else if (m == dr) { gBusX = maxx; if (gBusVelX < 0.0f) { closing = -gBusVelX; gBusVelX *= -0.14f; gBusVelZ *= 0.92f; } }
    else if (m == dtp) { gBusZ = minz; if (gBusVelZ > 0.0f) { closing = gBusVelZ; gBusVelZ *= -0.14f; gBusVelX *= 0.92f; } }
    else { gBusZ = maxz; if (gBusVelZ < 0.0f) { closing = -gBusVelZ; gBusVelZ *= -0.14f; gBusVelX *= 0.92f; } }
    gBusYawRate *= 0.75f;
    gCamShake = fmaxf(gCamShake, 0.22f * Clamp01(sqrtf(gBusVelX * gBusVelX + gBusVelZ * gBusVelZ) / 12.0f));
    if (closing > 0.0f) BusCrashDamage(closing);
}

// Bus body against round obstacles (trees, poles, bales, silos, tank legs): three circles along the chassis.
static void ResolveBusCircles()
{
    const float R = 1.42f;
    const float LX[3] = {2.65f, 0.0f, -2.65f};
    float ch = cosf(gBusHeading), sh = sinf(gBusHeading);
    for (const BusCircleCol &c : gBusCircles)
    {
        for (int k = 0; k < 3; k++)
        {
            float bx = gBusX + ch * LX[k], bz = gBusZ + sh * LX[k];
            float dx = bx - c.x, dz = bz - c.z;
            float rs = R + c.r;
            float d2 = dx * dx + dz * dz;
            if (d2 >= rs * rs) continue;
            float d = sqrtf(d2);
            float nx, nz;
            if (d > 0.001f) { nx = dx / d; nz = dz / d; }
            else { nx = -ch; nz = -sh; }
            float pen = rs - d;
            gBusX += nx * pen; gBusZ += nz * pen;
            float vn = gBusVelX * nx + gBusVelZ * nz;
            if (vn < 0.0f)
            {
                float closing = -vn;
                gBusVelX -= 1.16f * vn * nx;
                gBusVelZ -= 1.16f * vn * nz;
                gBusVelX *= 0.96f; gBusVelZ *= 0.96f;
                float ox = ch * LX[k], oz = sh * LX[k];
                gBusYawRate += (ox * nz - oz * nx) * closing * (k == 0 ? -0.05f : (k == 2 ? 0.05f : 0.0f));
                BusCrashDamage(closing);
            }
        }
    }
}

static void RestartEscapeBus()
{
    gBusX = ClampF(gBusX, BUS_PARKED.x + 6.0f, ESC_TOWN_X - 10.0f);
    gBusZ = 27.0f;
    gBusHeading = 0.0f; gBusSteer = 0.0f; gBusYawRate = 0.0f;
    gBusVelX = gBusVelZ = 0.0f; gBusDriveSpeed = 0.0f;
    gBusHp = 100.0f; gBusWrecked = false; gBusCrashCd = 0.0f;
    gBusRideY = 0.0f; gBusPrevAx = 0.0f; gBusPrevAy = 0.0f;
    gEscapeCamYaw = 0.0f; gEscapeCamPitch = 0.0f;
    gEscapeLookGuard = 0.20f;
    for (int i = 0; i < 4; i++) { gBusWheelTravel[i] = 0.0f; gBusWheelComp[i] = 0.0f; }
}

// Ground height under a wheel: the dirt road sits slightly above the flattened terrain.
static float EscapeGroundH(float x, float z, float &roadW)
{
    roadW = 1.0f - SmoothStep(3.2f, 5.4f, fabsf(z - 27.0f));
    return TerrainH(x, z) * (1.0f - 0.9f * roadW) + 0.045f * roadW + 0.02f * (1.0f - roadW);
}

// Pacejka magic formula for lateral tyre force (same shape as the reference car-physics-pacejka
// model): peak grip then a smooth falloff as the slip angle grows. muFz is grip * wheel load.
static float BusTyreForce(float alpha, float muFz)
{
    const float B = 9.0f, C = 1.65f, E = 0.97f;
    float x = B * alpha;
    return muFz * sinf(C * atanf(x - E * (x - atanf(x))));
}

// Real vehicle model: four wheels with slip angles and Pacejka tyre forces, load transfer,
// friction-circle limits, rear-wheel drive, brakes and a rigid body with yaw inertia.
// Runs in small fixed steps so it stays stable at any frame rate.
static void StepEscapeBusPhysics(float h, float throttle, float brake, float steerInput, bool handbrake, bool arrived)
{
    const float G = 9.81f, HCG = 1.4f, TRACK = 2.66f, LWB = 6.0f, IZ_M = 5.5f;
    const float ENGINE_ACCEL = 4.2f, ENGINE_POWER = 150.0f, BRAKE_DECEL = 6.5f, REV_ACCEL = 2.4f, REV_POWER = 35.0f;

    float sp = sqrtf(gBusVelX * gBusVelX + gBusVelZ * gBusVelZ);
    float steerLimit = 0.52f / (1.0f + (sp / 7.5f) * (sp / 7.5f));
    float steerTarget = arrived ? 0.0f : steerInput * steerLimit;
    float steerRate = (fabsf(steerTarget) > 0.001f) ? 1.6f : 2.4f;
    gBusSteer += ClampF(steerTarget - gBusSteer, -steerRate * h, steerRate * h);
    gBusSteer = ClampF(gBusSteer, -0.55f, 0.55f);

    float ch = cosf(gBusHeading), sh = sinf(gBusHeading);
    float vx = gBusVelX * ch + gBusVelZ * sh;    // forward speed
    float vz = -gBusVelX * sh + gBusVelZ * ch;   // rightward slip speed
    float r = gBusYawRate;

    // Wheel loads: static split, longitudinal weight transfer and lateral load transfer.
    float fzFront = 0.5f * G - gBusPrevAx * (HCG / LWB);
    float fzRear  = 0.5f * G + gBusPrevAx * (HCG / LWB);
    float latTransfer = gBusPrevAy * HCG / TRACK;
    float fz[4];
    fz[0] = fzFront * 0.5f + 0.45f * latTransfer * 0.5f; // FL
    fz[1] = fzFront * 0.5f - 0.45f * latTransfer * 0.5f; // FR
    fz[2] = fzRear * 0.5f + 0.55f * latTransfer * 0.5f;  // RL
    fz[3] = fzRear * 0.5f - 0.55f * latTransfer * 0.5f;  // RR
    for (int i = 0; i < 4; i++) fz[i] = fmaxf(fz[i], 0.15f * G);

    // Engine and brakes.
    float drive = 0.0f, brakeDemand = 0.0f;
    if (!arrived)
    {
        if (throttle > 0.0f)
        {
            if (vx < -0.3f) brakeDemand = 5.0f;
            else drive = fminf(ENGINE_ACCEL, ENGINE_POWER / fmaxf(vx, 1.5f));
        }
        if (brake > 0.0f)
        {
            if (vx > 0.3f) brakeDemand = BRAKE_DECEL;
            else drive = -fminf(REV_ACCEL, REV_POWER / fmaxf(fabsf(vx), 1.5f));
        }
        if (handbrake) brakeDemand = fmaxf(brakeDemand, 3.0f);
    }
    else brakeDemand = 5.0f; // roll to a stop once the bus crosses the town gate

    float fxTotal = 0.0f, fzTotal = 0.0f, mYaw = 0.0f;
    float spinRate[4] = {0, 0, 0, 0};
    float offRoad = 0.0f;
    for (int i = 0; i < 4; i++)
    {
        float xi = BUS_WX[i], zi = BUS_WZ[i];
        float delta = (i < 2) ? gBusSteer : 0.0f;
        float u = vx - r * zi, w = vz + r * xi; // velocity at this wheel contact
        float cd = cosf(delta), sd = sinf(delta);
        float uW = u * cd + w * sd;             // along the wheel
        float wW = -u * sd + w * cd;            // sideways across the wheel
        float wx = gBusX + ch * xi - sh * zi;
        float wz = gBusZ + sh * xi + ch * zi;
        float roadW;
        EscapeGroundH(wx, wz, roadW);
        float mu = 0.92f - 0.32f * (1.0f - roadW); // grippy dirt road, loose grass off it
        float muFz = mu * fz[i];
        float alpha = atan2f(wW, fmaxf(fabsf(uW), 0.35f)); // tyre slip angle
        float Fy = -BusTyreForce(alpha, muFz);
        if (i >= 2 && handbrake) Fy *= 0.55f; // rear wheels break loose under the handbrake
        float fxCap = sqrtf(fmaxf(0.0f, muFz * muFz - Fy * Fy)); // friction circle
        float fxReq = 0.0f;
        if (drive != 0.0f && i >= 2) fxReq += drive * fz[i] / (fz[2] + fz[3]); // rear-wheel drive
        if (brakeDemand > 0.0f && fabsf(uW) > 0.05f) fxReq -= (uW > 0.0f ? 1.0f : -1.0f) * brakeDemand * fz[i] / G;
        float Fx = ClampF(fxReq, -fxCap, fxCap);
        float fxB = Fx * cd - Fy * sd;
        float fzB = Fx * sd + Fy * cd;
        fxTotal += fxB;
        fzTotal += fzB;
        mYaw += xi * fzB - zi * fxB;
        spinRate[i] = uW / 0.57f;
        offRoad += (1.0f - roadW) * 0.25f;
    }

    // Rolling resistance and aero drag (loose grass slows the bus a lot at speed).
    float dragLong = (0.30f + 0.4f * offRoad) + (0.00085f + 0.0035f * offRoad) * vx * fabsf(vx);
    if (fabsf(vx) > 0.01f) fxTotal -= (vx > 0.0f ? dragLong : -dragLong);
    fzTotal -= vz * 0.5f;

    float ax = fxTotal + r * vz;
    float az = fzTotal - r * vx;
    float rDot = mYaw / IZ_M;

    // Low-speed blend toward the kinematic bicycle model: no tyre slip at parking speeds.
    float spb = sqrtf(vx * vx + vz * vz);
    if (spb < 3.0f)
    {
        float k = 1.0f - spb / 3.0f;
        float rKin = vx * tanf(gBusSteer) / LWB;
        rDot = LerpF(rDot, (rKin - r) * 8.0f, k);
        az = LerpF(az, -vz * 8.0f, k);
    }

    vx += ax * h; vz += az * h; r += rDot * h;
    r = ClampF(r, -1.8f, 1.8f);
    vx = ClampF(vx, -11.0f, ESC_TOP_SPEED); // 120 mph forward, slow reverse
    if (fabsf(vx) < 0.08f && fabsf(vz) < 0.08f && throttle <= 0.0f && brake <= 0.0f && fabsf(r) < 0.05f)
        vx = vz = r = 0.0f;

    gBusHeading += r * h;
    if (gBusHeading > PI_F) gBusHeading -= 2.0f * PI_F;
    if (gBusHeading < -PI_F) gBusHeading += 2.0f * PI_F;
    ch = cosf(gBusHeading); sh = sinf(gBusHeading);
    gBusVelX = ch * vx - sh * vz;
    gBusVelZ = sh * vx + ch * vz;
    gBusYawRate = r;
    gBusX += gBusVelX * h;
    gBusZ += gBusVelZ * h;

    // World limits and solid buildings on the way and in town.
    if (gBusX < -82.0f) { gBusX = -82.0f; if (gBusVelX < 0.0f) gBusVelX = 0.0f; }
    if (gBusX > ESC_TOWN_X + 30.0f) { gBusX = ESC_TOWN_X + 30.0f; if (gBusVelX > 0.0f) gBusVelX = 0.0f; }
    if (gBusZ < -62.0f) { gBusZ = -62.0f; if (gBusVelZ < 0.0f) gBusVelZ = 0.0f; }
    if (gBusZ > 62.0f) { gBusZ = 62.0f; if (gBusVelZ > 0.0f) gBusVelZ = 0.0f; }
    for (const BusRectCol &r : gBusRects) ResolveBusRect(r);
    ResolveBusCircles();

    gBusPrevAx += (fxTotal - gBusPrevAx) * fminf(1.0f, h * 8.0f);
    gBusPrevAy += (fzTotal - gBusPrevAy) * fminf(1.0f, h * 8.0f);
    for (int i = 0; i < 4; i++)
        gBusWheelSpin[i] = fmodf(gBusWheelSpin[i] + spinRate[i] * h, 2.0f * PI_F);
}

static void UpdateEscapeBusPhysics(float dt)
{
    gBusT += dt;
    bool arrived = (gEscapePhase == 2);
    float throttle = 0.0f, brake = 0.0f, steerInput = 0.0f;
    if (!arrived)
    {
        if (IsKeyDown(KEY_W)) throttle = 1.0f;
        if (IsKeyDown(KEY_S)) brake = 1.0f;
        if (IsKeyDown(KEY_A)) steerInput -= 1.0f;
        if (IsKeyDown(KEY_D)) steerInput += 1.0f;
    }
    bool handbrake = !arrived && IsKeyDown(KEY_SPACE);
    if (gBusWrecked) { throttle = 0.0f; brake = 1.0f; handbrake = false; }
    if (gBusCrashCd > 0.0f) gBusCrashCd -= dt;
    if (gBusWrecked && IsKeyPressed(KEY_R)) { RestartEscapeBus(); return; }
    // Driver can look around the cockpit with the mouse while the bus keeps its heading.
    // Pointer lock can report one huge jump when it engages: skip that so the view stays level.
    Vector2 md = GetMouseDelta();
    if (gEscapeLookGuard > 0.0f) gEscapeLookGuard -= dt;
    else if (fabsf(md.x) < 140.0f && fabsf(md.y) < 140.0f)
    {
        gEscapeCamYaw = ClampF(gEscapeCamYaw + md.x * 0.0026f, -2.4f, 2.4f);
        gEscapeCamPitch = ClampF(gEscapeCamPitch - md.y * 0.0023f, -0.85f, 0.75f);
    }

    // Fixed small steps so the tyre model and suspension stay stable at any frame rate.
    float remain = dt;
    int guard = 0;
    while (remain > 0.0001f && guard++ < 8)
    {
        float h = fminf(remain, 1.0f / 120.0f);
        StepEscapeBusPhysics(h, throttle, brake, steerInput, handbrake, arrived);
        remain -= h;
    }

    // ---- BODY POSE AND FOUR INDEPENDENT WHEELS ----
    float ch = cosf(gBusHeading), sh = sinf(gBusHeading);
    float gh[4];
    for (int i = 0; i < 4; i++)
    {
        float wx = gBusX + ch * BUS_WX[i] - sh * BUS_WZ[i];
        float wz = gBusZ + sh * BUS_WX[i] + ch * BUS_WZ[i];
        float rw;
        gh[i] = EscapeGroundH(wx, wz, rw);
    }
    float avg = (gh[0] + gh[1] + gh[2] + gh[3]) * 0.25f;
    float frontAvg = (gh[0] + gh[1]) * 0.5f, rearAvg = (gh[2] + gh[3]) * 0.5f;
    float leftAvg = (gh[0] + gh[2]) * 0.5f, rightAvg = (gh[1] + gh[3]) * 0.5f;
    float sdt = fminf(dt, 0.05f);
    gBusRideY += (avg - gBusRideY) * fminf(1.0f, sdt * 9.0f);
    gBusSuspHeave += (0.0f - gBusSuspHeave) * fminf(1.0f, sdt * 10.0f);
    gBusSuspHeaveVel = 0.0f;
    // Body follows the ground slope, squats on throttle and leans out of corners.
    float targetPitch = atan2f(frontAvg - rearAvg, 6.0f) + ClampF(gBusPrevAx * 0.0075f, -0.035f, 0.035f);
    float targetRoll = atan2f(leftAvg - rightAvg, 2.66f) - ClampF(gBusPrevAy * 0.009f, -0.05f, 0.05f);
    targetPitch = ClampF(targetPitch, -0.06f, 0.06f);
    targetRoll = ClampF(targetRoll, -0.09f, 0.09f);
    gBusSuspPitchVel += (64.0f * (targetPitch - gBusSuspPitch) - 16.0f * gBusSuspPitchVel) * sdt;
    gBusSuspPitch += gBusSuspPitchVel * sdt;
    gBusSuspPitchVel = ClampF(gBusSuspPitchVel, -0.8f, 0.8f);
    gBusSuspRollVel += (64.0f * (targetRoll - gBusSuspRoll) - 16.0f * gBusSuspRollVel) * sdt;
    gBusSuspRoll += gBusSuspRollVel * sdt;
    gBusSuspRollVel = ClampF(gBusSuspRollVel, -0.8f, 0.8f);
    gBusSuspPitch = ClampF(gBusSuspPitch, -0.07f, 0.07f);
    gBusSuspRoll = ClampF(gBusSuspRoll, -0.10f, 0.10f);
    // Each wheel follows the ground under it on its own spring travel.
    float rootY = 0.02f + gBusSuspHeave + gBusRideY;
    float cp = cosf(gBusSuspPitch), sp = sinf(gBusSuspPitch);
    float cr = cosf(gBusSuspRoll), sr = sinf(gBusSuspRoll);
    for (int i = 0; i < 4; i++)
    {
        float y1 = BUS_WX[i] * sp + 0.59f * cp;
        float hubY = rootY + (y1 * cr - BUS_WZ[i] * sr);
        float travel = ClampF(gh[i] + 0.57f - hubY, -0.16f, 0.16f);
        gBusWheelTravel[i] += (travel - gBusWheelTravel[i]) * fminf(1.0f, sdt * 18.0f);
        gBusWheelComp[i] = gBusWheelTravel[i];
    }

    gBusDriveSpeed = gBusVelX * ch + gBusVelZ * sh;
    gCamShake = fmaxf(gCamShake, 0.012f * Clamp01(fabsf(gBusDriveSpeed) / ESC_TOP_SPEED));

    // Reach the town gate: brake to a stop, fade to white, then the YOU SURVIVED screen.
    if (gEscapePhase == 1 && gBusX >= ESC_TOWN_X)
    {
        gEscapePhase = 2;
        gEscapeFade = 0.0f;
        gSynth.SfxVictory();
    }
}

static void UpdateEscape(float dt)
{
    gEscapeT += dt;
    gArenaT += dt * 0.05f;
    UpdateSlices(dt * 0.20f);
    if (gEscapePhase == 0)
    {
        // On foot: full mouse-look, WASD walk, SHIFT sprint, barn door and yard collision.
        Vector2 md = GetMouseDelta();
        gPlayer.yaw += md.x * 0.0029f;
        gPlayer.pitch -= md.y * 0.0025f;
        if (IsKeyDown(KEY_LEFT)) gPlayer.yaw -= 1.9f * dt;
        if (IsKeyDown(KEY_RIGHT)) gPlayer.yaw += 1.9f * dt;
        if (IsKeyDown(KEY_UP)) gPlayer.pitch += 1.4f * dt;
        if (IsKeyDown(KEY_DOWN)) gPlayer.pitch -= 1.4f * dt;
        gPlayer.pitch = ClampF(gPlayer.pitch, -1.25f, 1.25f);
        Vector3 f = PlayerForwardXZ(gPlayer.yaw), r = PlayerRightXZ(gPlayer.yaw);
        float mf = 0.0f, mr = 0.0f;
        if (IsKeyDown(KEY_W)) mf += 1.0f;
        if (IsKeyDown(KEY_S)) mf -= 1.0f;
        if (IsKeyDown(KEY_D)) mr += 1.0f;
        if (IsKeyDown(KEY_A)) mr -= 1.0f;
        Vector3 move = VAdd(VMul(f, mf), VMul(r, mr));
        float ml = VLen(move);
        if (ml > 0.001f)
        {
            move = VMul(move, 1.0f / ml);
            float sp = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 7.6f : 4.9f;
            gPlayer.pos.x += move.x * sp * dt;
            gPlayer.pos.z += move.z * sp * dt;
            gPlayer.bobPhase += dt * sp * 1.8f;
            gPlayer.bobAmount += (0.032f - gPlayer.bobAmount) * fminf(1.0f, dt * 10.0f);
        }
        else gPlayer.bobAmount += (0.0f - gPlayer.bobAmount) * fminf(1.0f, dt * 8.0f);
        CollideEscapeFoot(gPlayer.pos, 0.42f);
        bool inBarn = (gPlayer.pos.x > BARN_X0 && gPlayer.pos.x < BARN_X1 && gPlayer.pos.z < BARN_Z1 - 0.15f);
        gPlayer.pos.y = inBarn ? FLOOR_Y : TerrainH(gPlayer.pos.x, gPlayer.pos.z);
        gEscapeCanEnter = EscapeBusEnterDist() < 2.6f;
        if (gEscapeCanEnter && IsKeyPressed(KEY_F)) EnterEscapeBus();
        return;
    }
    UpdateEscapeBusPhysics(dt);
    if (gEscapePhase == 2)
    {
        gEscapeFade = Clamp01(gEscapeFade + dt / ESC_FADE_TIME);
        if (gEscapeFade >= 1.0f)
        {
            gState = ST_WIN;
            gStateTime = 0.0f;
            gWinTimer = 0.0f;
            EnableCursor();
            SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        }
    }
}

static void UpdateWinScreen(float dt)
{
    gWinTimer += dt;
    gArenaT += dt * 0.05f;
    UpdateSlices(dt * 0.20f);
    if (gWinTimer > 0.9f)
    {
        Vector2 m = GetMousePosition();
        if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && InRect(WinBtnAgain(), m)))
        {
            ResetArena(false);
            return;
        }
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_Q) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && InRect(WinBtnQuit(), m)))
        {
            GoTitle();
            return;
        }
    }
}

// ---- weather ramps, audio target levels ----
static void UpdateWeatherAndAudio(float dt)
{
    float tr = 0.04f, ta = 0.16f, rate = 1.6f;
    switch (gState)
    {
        case ST_TITLE: tr = 0.30f; ta = 0.30f; rate = 2.5f; break;
        case ST_SETUP: tr = 0.27f; ta = 0.27f; rate = 2.5f; break;
        case ST_BUS: tr = 0.02f; ta = 0.13f; rate = 1.4f; break;
        case ST_TOUR: tr = 0.02f; ta = 0.16f; rate = 1.4f; break;
        case ST_LOCKDOWN: tr = 1.0f; ta = 1.0f; rate = 1.9f; break;
        case ST_ARENA: tr = 0.48f; ta = 0.55f; rate = 2.5f; break;
        case ST_DEATH: tr = 1.0f; ta = 1.0f; rate = 2.5f; break;
        case ST_ESCAPE: tr = 0.10f; ta = 0.24f; rate = 0.9f; break;
        case ST_WIN: tr = 0.0f; ta = 0.0f; rate = 0.75f; break;
        default: break;
    }
    float k = 1.0f - expf(-dt * rate);
    gWeatherRed += (tr - gWeatherRed) * k;
    gWeatherRain += (ta - gWeatherRain) * k;
    gScreenFlash = fmaxf(0.0f, gScreenFlash - dt * 2.2f);
    gCamShake = fmaxf(0.0f, gCamShake - dt * 2.1f);

    float engineT = 0.0f, sirenT = 0.0f, sawT = 0.0f, windT = 0.30f;
    if (gState == ST_BUS)
    {
        engineT = gBusArrived ? 0.26f : 0.92f;
        gSynth.enginePitch = gBusArrived ? 0.72f : 1.0f + 0.055f * sinf(gBusT * 5.1f);
        windT = 0.22f;
    }
    else if (gState == ST_TITLE || gState == ST_SETUP) { windT = 0.34f; }
    else if (gState == ST_TOUR) { windT = 0.32f; }
    else if (gState == ST_LOCKDOWN) { sirenT = 0.165f; windT = 0.52f; }
    else if (gState == ST_ARENA)
    {
        sirenT = gShieldUp ? 0.095f : 0.070f;
        windT = 0.36f;
        float minD = 99.0f;
        for (int i = 0; i < 3; i++) minD = fminf(minD, DistXZ(gPlayer.pos, gSaws[i].pos));
        sawT = 0.055f + 0.16f * (1.0f - Clamp01((minD - 1.4f) / 15.0f));
    }
    else if (gState == ST_DEATH) { sirenT = 0.035f; windT = 0.25f; }
    else if (gState == ST_ESCAPE)
    {
        float drive = 0.0f;
        if (gEscapePhase == 1) drive = Clamp01(0.15f + fabsf(gBusDriveSpeed) / ESC_TOP_SPEED * 0.85f);
        else if (gEscapePhase == 2) drive = fmaxf(0.0f, 0.4f * (1.0f - gEscapeFade));
        engineT = 0.85f * drive;
        gSynth.enginePitch = 0.72f + 0.22f * drive + 0.035f * sinf(gBusT * 5.3f);
        windT = 0.20f + ((gEscapePhase == 1) ? 0.50f * Clamp01(fabsf(gBusDriveSpeed) / ESC_TOP_SPEED) : 0.0f);
    }
    else if (gState == ST_WIN) { windT = 0.0f; }
    gSynth.engineTarget = engineT;
    gSynth.sirenTarget = sirenT;
    gSynth.sawTarget = sawT;
    gSynth.windTarget = windT;
}

// ============================================================================
//  3D WORLD RENDERER, CAMERA, POST PASS
// ============================================================================

struct FrameEnv
{
    Vector3 fog, sunDir, sunColor, ambient, beaconColor;
    Vector3 beaconPos[4];
    float fogDensity, wetness, beaconPower, redAlert, rainPost, death, damage, flash;
};
static FrameEnv gEnv;

static inline void SetF1(int loc, float v) { if (loc >= 0) SetShaderValue(gWorldShader, loc, &v, SHADER_UNIFORM_FLOAT); }
static inline void SetI1(int loc, int v) { if (loc >= 0) SetShaderValue(gWorldShader, loc, &v, SHADER_UNIFORM_INT); }
static inline void SetF3(int loc, Vector3 v)
{
    if (loc < 0) return;
    float a[3] = {v.x, v.y, v.z};
    SetShaderValue(gWorldShader, loc, a, SHADER_UNIFORM_VEC3);
}

static void ApplyCamShake(Vector3 &pos, Vector3 &tgt, float amount)
{
    if (amount <= 0.001f) return;
    float t = gTime;
    pos.x += (sinf(t * 83.0f) + sinf(t * 47.0f + 1.3f) * 0.5f) * 0.075f * amount;
    pos.y += (cosf(t * 97.0f) + sinf(t * 59.0f) * 0.5f) * 0.055f * amount;
    pos.z += sinf(t * 71.0f + 0.7f) * 0.065f * amount;
    tgt.x += sinf(t * 67.0f + 2.0f) * 0.16f * amount;
    tgt.y += cosf(t * 73.0f + 0.4f) * 0.12f * amount;
}

static void UpdateCameraAndEnv(float dt)
{
    Vector3 pos = V3(0, 3, 10), tgt = V3(0, 2, 0);
    float fovy = 65.0f;
    Vector3 up = V3(0, 1, 0);

    if (gState == ST_TITLE || gState == ST_SETUP)
    {
        float pan = 1.15f * sinf(gTime * 0.07f);
        pos = V3(25.5f + sinf(pan) * 4.2f, 4.9f + sinf(pan * 1.3f) * 0.6f, 42.0f + cosf(pan * 0.8f) * 1.2f);
        tgt = V3(13.2f + sinf(pan) * 2.0f, 2.4f, 8.5f);
        fovy = 56.0f;
    }
    else if (gState == ST_BUS)
    {
        Vector3 root = BusRootPos();
        Vector3 localEye = V3(gBusLocalPlayer.x, gBusLocalPlayer.y + 1.53f + gBusJumpH, gBusLocalPlayer.z);
        pos = VAdd(root, BusTiltVec(localEye));
        Vector3 fw = BusTiltVec(ForwardFromYawPitch(gBusYaw, gBusPitch));
        tgt = VAdd(pos, VMul(fw, 3.0f));
        up = VNorm(BusTiltVec(V3(0.0f, 1.0f, 0.0f)));
        fovy = 84.0f;
    }
    else if (gState == ST_TOUR)
    {
        float bob = sinf(gPlayer.bobPhase * 2.0f) * gPlayer.bobAmount * 0.72f;
        pos = V3(gPlayer.pos.x, gPlayer.pos.y + EYE_HEIGHT + bob, gPlayer.pos.z);
        tgt = VAdd(pos, VMul(ForwardFromYawPitch(gPlayer.yaw, gPlayer.pitch), 5.0f));
        fovy = 78.0f;
    }
    else if (gState == ST_LOCKDOWN)
    {
        float t = gLockT;
        if (t < 2.3f)
        {
            float k = SmoothStep(0.0f, 2.3f, t);
            pos = VLerp(V3(21.25f, 2.72f, -4.15f), V3(22.0f, 2.60f, -3.15f), k);
            tgt = VLerp(V3(22.0f, 2.42f, 0.4f), V3(22.0f, 2.45f, 1.2f), k);
            fovy = 55.0f;
        }
        else
        {
            const float kt[5] = {2.3f, 9.0f, 20.5f, 30.5f, 37.2f};
            const Vector3 kp[5] = {V3(22.0f, 2.66f, -4.35f), V3(18.2f, 2.25f, -5.0f), V3(26.2f, 3.0f, -5.4f), V3(22.6f, 2.2f, -3.2f), V3(22.0f, 1.98f, -5.2f)};
            const Vector3 ktgt[5] = {V3(22.0f, 2.45f, -11.5f), V3(22.0f, 2.4f, -13.0f), V3(22.0f, 1.9f, -14.4f), V3(22.0f, 2.0f, -14.0f), V3(22.0f, 1.98f, -12.0f)};
            int seg = 0;
            while (seg < 3 && t > kt[seg + 1]) seg++;
            float k = SmoothStep(kt[seg], kt[seg + 1], t);
            pos = VLerp(kp[seg], kp[seg + 1], k);
            tgt = VLerp(ktgt[seg], ktgt[seg + 1], k);
            fovy = LerpF(60.0f, 70.0f, Clamp01((t - 2.3f) / 35.0f));
        }
        ApplyCamShake(pos, tgt, gCamShake);
    }
    else if (gState == ST_ARENA)
    {
        float bob = sinf(gPlayer.bobPhase * 2.0f) * gPlayer.bobAmount * 0.75f + 0.012f * sinf(gArenaT * 1.7f);
        pos = V3(gPlayer.pos.x, gPlayer.pos.y + EYE_HEIGHT + bob, gPlayer.pos.z);
        Vector3 f3 = ForwardFromYawPitch(gPlayer.yaw, gPlayer.pitch);
        tgt = VAdd(pos, VMul(f3, 5.0f));
        pos.x += sinf(gArenaT * 36.0f) * gPlayer.bobAmount * 0.08f;
        ApplyCamShake(pos, tgt, gCamShake);
        fovy = 90.0f;
    }
    else if (gState == ST_DEATH)
    {
        float e = gDeathTimer;
        float zt = SmoothStep(0.0f, 1.55f, e);
        Vector3 dir = VSub(gDeathFocus, gDeathCamStart);
        float dist = VLen(dir);
        Vector3 nd = dist > 0.001f ? VMul(dir, 1.0f / dist) : V3(0, 0, -1);
        float travel = fminf(dist * 0.36f, 2.3f);
        Vector3 camEnd = VAdd(VSub(gDeathFocus, VMul(nd, travel)), V3(0, 0.30f, 0));
        pos = VLerp(gDeathCamStart, camEnd, zt);
        Vector3 startLook = VAdd(gDeathCamStart, VMul(nd, 5.0f));
        tgt = VLerp(startLook, gDeathFocus, zt);
        float slamShake = 0.0f;
        if (e > 0.50f && e < 1.05f) slamShake = (1.0f - Clamp01((e - 0.50f) / 0.55f)) * 1.6f;
        ApplyCamShake(pos, tgt, gCamShake * 0.7f + slamShake);
        fovy = LerpF(90.0f, 39.0f, zt) + sinf(e * 55.0f) * 0.8f * slamShake;
    }
    else if (gState == ST_ESCAPE)
    {
        if (gEscapePhase == 0)
        {
            // On foot: first-person view from where Addie fell, heading for the bus.
            float bob = sinf(gPlayer.bobPhase * 2.0f) * gPlayer.bobAmount * 0.75f;
            pos = V3(gPlayer.pos.x, gPlayer.pos.y + EYE_HEIGHT + bob, gPlayer.pos.z);
            Vector3 f3 = ForwardFromYawPitch(gPlayer.yaw, gPlayer.pitch);
            tgt = VAdd(pos, VMul(f3, 5.0f));
            pos.x += sinf(gPlayer.bobPhase) * gPlayer.bobAmount * 0.06f;
            ApplyCamShake(pos, tgt, gCamShake * 0.5f);
            fovy = 82.0f;
        }
        else
        {
            // Behind the wheel: the camera rides the four-wheel suspension and the steering heading.
            Vector3 root = BusRootPos();
            Vector3 localEye = V3(3.20f, 2.70f, 0.42f);
            pos = VAdd(root, BusTiltVec(localEye));
            float cy = gEscapeCamYaw, cp = gEscapeCamPitch;
            Vector3 localLook = VNorm(V3(cosf(cy) * cosf(cp), sinf(cp), sinf(cy) * cosf(cp)));
            tgt = VAdd(pos, VMul(BusTiltVec(localLook), 5.0f));
            up = VNorm(BusTiltVec(V3(0.0f, 1.0f, 0.0f)));
            ApplyCamShake(pos, tgt, gCamShake * 0.35f);
            fovy = 84.0f;
        }
    }
    else if (gState == ST_WIN)
    {
        float a = 0.55f + gWinTimer * 0.20f;
        Vector3 c = V3(22.0f, 1.25f, -12.0f);
        pos = VAdd(c, V3(cosf(a) * 8.0f, 2.6f + sinf(a * 0.7f) * 0.5f, sinf(a) * 6.8f));
        tgt = V3(22.0f, 1.15f, -12.5f);
        ApplyCamShake(pos, tgt, gCamShake * 0.4f);
        fovy = 62.0f;
    }

    gCam.position = pos;
    gCam.target = tgt;
    gCam.up = up;
    gCam.fovy = fovy;
    gCam.projection = CAMERA_PERSPECTIVE;
    gCamFovy = fovy;

    // environment
    Vector3 fog1 = V3(0.52f, 0.35f, 0.31f), fog2 = V3(0.125f, 0.018f, 0.017f), fog3 = V3(0.35f, 0.15f, 0.14f);
    Vector3 fogMist = V3(0.67f, 0.62f, 0.53f); // warm late-afternoon dust haze
    gEnv.fog = fog1;
    gEnv.sunDir = VNorm(V3(-0.42f, 0.74f, 0.38f));
    gEnv.sunColor = V3(0.92f, 0.65f, 0.48f);
    gEnv.ambient = V3(0.33f, 0.29f, 0.28f);
    gEnv.fogDensity = 0.0105f;
    gEnv.wetness = 0.48f;
    gEnv.beaconPower = 0.12f;
    gEnv.beaconColor = V3(1.0f, 0.15f, 0.09f);
    if (gState == ST_TITLE || gState == ST_SETUP || gState == ST_BUS || gState == ST_TOUR)
    {
        // Warm late-afternoon dust haze outdoors and on the bus, before anyone enters the farmhouse.
        gEnv.fog = fogMist; gEnv.fogDensity = (gState == ST_BUS) ? 0.034f : 0.040f;
        gEnv.wetness = 0.72f; gEnv.beaconPower = 0.22f;
        gEnv.sunColor = V3(0.88f, 0.76f, 0.58f); gEnv.ambient = V3(0.42f, 0.39f, 0.35f);
        gEnv.sunDir = VNorm(V3(-0.38f, 0.78f, 0.36f));
    }
    else if (gState == ST_LOCKDOWN)
    {
        gEnv.fog = fog2; gEnv.fogDensity = 0.022f; gEnv.wetness = 0.90f; gEnv.beaconPower = 1.25f;
        gEnv.sunColor = V3(0.36f, 0.12f, 0.10f); gEnv.ambient = V3(0.30f, 0.17f, 0.16f);
        gEnv.sunDir = VNorm(V3(-0.25f, 0.85f, 0.30f));
    }
    else if (gState == ST_ARENA)
    {
        // Much brighter, clearer arena so saws, hooks and Addie are easy to read.
        gEnv.fog = V3(0.30f, 0.22f, 0.20f); gEnv.fogDensity = 0.008f; gEnv.wetness = 0.72f; gEnv.beaconPower = 0.75f;
        gEnv.sunColor = V3(0.78f, 0.64f, 0.58f); gEnv.ambient = V3(0.56f, 0.52f, 0.50f);
        gEnv.sunDir = VNorm(V3(-0.25f, 0.85f, 0.30f));
    }
    else if (gState == ST_DEATH)
    {
        gEnv.fog = fog2; gEnv.fogDensity = 0.022f; gEnv.wetness = 1.0f; gEnv.beaconPower = 1.25f;
        gEnv.sunColor = V3(0.36f, 0.12f, 0.10f); gEnv.ambient = V3(0.30f, 0.17f, 0.16f);
        gEnv.sunDir = VNorm(V3(-0.25f, 0.85f, 0.30f));
    }
    else if (gState == ST_ESCAPE)
    {
        // Warm dusty haze outside as the bus pulls away: light enough to see the road ahead at speed.
        gEnv.fog = fogMist; gEnv.fogDensity = (gEscapePhase == 0) ? 0.022f : 0.0042f; gEnv.wetness = 0.60f; gEnv.beaconPower = 0.15f;
        gEnv.sunColor = V3(0.92f, 0.80f, 0.62f); gEnv.ambient = V3(0.52f, 0.47f, 0.40f);
        gEnv.sunDir = VNorm(V3(-0.38f, 0.78f, 0.36f));
    }
    else if (gState == ST_WIN)
    {
        gEnv.fog = V3(0.48f, 0.38f, 0.34f); gEnv.fogDensity = 0.018f; gEnv.wetness = 0.9f; gEnv.beaconPower = 0.9f;
        gEnv.sunColor = V3(0.42f, 0.20f, 0.17f); gEnv.ambient = V3(0.30f, 0.19f, 0.18f);
        gEnv.sunDir = VNorm(V3(-0.25f, 0.85f, 0.30f));
    }
    gEnv.beaconPos[0] = V3(12.3f, 4.95f, -13.5f);
    gEnv.beaconPos[1] = V3(31.7f, 4.95f, -8.5f);
    gEnv.beaconPos[2] = V3(22.0f, 5.05f, -16.0f);
    gEnv.beaconPos[3] = V3(22.0f, 4.82f, -4.5f);
    gEnv.redAlert = Clamp01(gWeatherRed);
    gEnv.rainPost = Clamp01(gWeatherRain);
    gEnv.death = (gState == ST_DEATH) ? gDeathTint : 0.0f;
    gEnv.damage = (gState == ST_DEATH) ? (0.35f + 0.35f * gDeathTint) * (1.0f - Clamp01(gDeathTimer / 2.0f))
                 : ((gState == ST_ARENA) ? gPlayerHurtFlash * 0.55f : 0.0f);
    gEnv.flash = gScreenFlash;
}

static void UploadWorldUniforms()
{
    SetI1(gLocs.mode, 0);
    SetF1(gLocs.time, gWorldTime);
    SetF1(gLocs.redAlert, gEnv.redAlert);
    SetF1(gLocs.rain, gEnv.rainPost);
    SetF1(gLocs.wetness, gEnv.wetness);
    SetF1(gLocs.shine, 0.0f);
    SetF1(gLocs.fogDensity, gEnv.fogDensity);
    SetF1(gLocs.beaconPower, gEnv.beaconPower);
    SetF1(gLocs.uvScale, 1.0f);
    SetF3(gLocs.fogColor, gEnv.fog);
    SetF3(gLocs.sunDir, gEnv.sunDir);
    SetF3(gLocs.sunColor, gEnv.sunColor);
    SetF3(gLocs.ambient, gEnv.ambient);
    SetF3(gLocs.beaconColor, gEnv.beaconColor);
    Vector3 cp = gCam.position;
    SetF3(gLocs.camPos, cp);
    if (gLocs.beacons >= 0)
    {
        float b[12];
        for (int i = 0; i < 4; i++) { b[i * 3] = gEnv.beaconPos[i].x; b[i * 3 + 1] = gEnv.beaconPos[i].y; b[i * 3 + 2] = gEnv.beaconPos[i].z; }
        SetShaderValueV(gWorldShader, gLocs.beacons, b, SHADER_UNIFORM_VEC3, 4);
    }
}

// ============================================================================
//  LOW-POLY 3D CHARACTERS (shared cube / cylinder / sphere primitives + cloth pixel texture)
//  Replaces the old flat 2D character billboards. All parts share gChrCube/gChrCyl/gChrSphere.
// ============================================================================
static Color ColTint(Color c, Color tint)
{
    return Color{(unsigned char)((int)c.r * (int)tint.r / 255), (unsigned char)((int)c.g * (int)tint.g / 255), (unsigned char)((int)c.b * (int)tint.b / 255), (unsigned char)((int)c.a * (int)tint.a / 255)};
}

struct PersonColors { Color skin, hair, shirt, pants, shoes, accent; int style; }; // style 0 kid, 1 Addie, 2 Barnaby, 3 phone kid

static PersonColors PersonColorsFor(int idx)
{
    static const Color skins[6] = {Col(228, 190, 158), Col(206, 164, 128), Col(176, 132, 98), Col(140, 100, 72), Col(110, 78, 56), Col(236, 206, 180)};
    static const Color hairs[6] = {Col(44, 34, 28), Col(84, 56, 34), Col(132, 96, 52), Col(28, 26, 28), Col(150, 120, 80), Col(96, 34, 24)};
    static const Color jeans[3] = {Col(56, 70, 104), Col(48, 46, 54), Col(96, 84, 64)};
    static const Color shoes[2] = {Col(224, 218, 206), Col(40, 36, 36)};
    PersonColors p;
    if (idx == 0)
    {
        p.skin = Col(236, 206, 180); p.hair = Col(224, 198, 116); p.shirt = Col(226, 146, 164);
        p.pants = Col(32, 30, 36); p.shoes = Col(26, 24, 26); p.accent = Col(124, 26, 22); p.style = 1;
    }
    else if (idx == 1)
    {
        p.skin = Col(220, 182, 150); p.hair = Col(128, 114, 100); p.shirt = Col(118, 124, 132);
        p.pants = Col(74, 78, 86); p.shoes = Col(32, 30, 30); p.accent = Col(128, 28, 24); p.style = 2;
    }
    else if (idx == 9)
    {
        p.skin = Col(116, 82, 58); p.hair = Col(26, 24, 24); p.shirt = Col(238, 236, 230);
        p.pants = Col(52, 64, 92); p.shoes = Col(230, 228, 220); p.accent = Col(206, 226, 236); p.style = 3;
    }
    else
    {
        int h = (idx * 3 + 1) % 6;
        p.skin = skins[h]; p.hair = hairs[(idx * 2 + 1) % 6]; p.shirt = gChars[idx].accent;
        p.pants = jeans[idx % 3]; p.shoes = shoes[idx % 2]; p.accent = Col(230, 208, 150); p.style = 0;
    }
    return p;
}

// Person-local (fwd, up, side) -> world, with roll around the forward axis, then heading yaw.
static Vector3 PersonPoint(Vector3 base, float yaw, float roll, float fwd, float up, float side)
{
    float cr = cosf(roll), sr = sinf(roll);
    float u = up * cr - side * sr;
    float s = up * sr + side * cr;
    float ch = cosf(yaw), sh = sinf(yaw);
    return V3(base.x + ch * fwd - sh * s, base.y + u, base.z + sh * fwd + ch * s);
}

static void PersonPart(Model &m, Vector3 pivot, float yaw, float roll, float fwd, float up, float side,
                       float sx, float sy, float sz, Color col, Color tint)
{
    Vector3 c = PersonPoint(pivot, yaw, roll, fwd, up, side);
    Matrix mat = MatrixScale(sx, sy, sz);
    if (roll != 0.0f) mat = MatrixMultiply(mat, MatrixRotateX(roll));
    mat = MatrixMultiply(mat, MatrixRotateY(-yaw));
    mat = MatrixMultiply(mat, MatrixTranslate(c.x, c.y, c.z));
    m.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = ColTint(col, tint);
    DrawModelWithMatrix(m, mat);
}

enum { PERSON_STAND = 0, PERSON_SIT = 1, PERSON_LIE = 2 };

// Draws a full multi-part low-poly person. `base` is the floor contact point (feet, seat base or lying spot).
// height: standing 1.72 (kids/Addie) .. 2.86 (arena world scale); seated use 1.52; lying use 1.75.
static void DrawPerson(int idx, Vector3 base, float height, float yaw, int pose, float anim, float roll, Color tint)
{
    float h = height;
    PersonColors pc = PersonColorsFor(idx);
    if (pose == PERSON_STAND)
    {
        float sw = sinf(anim);
        for (int k = 0; k < 2; k++)
        {
            float sd = (k == 0) ? -1.0f : 1.0f;
            float legFwd = sw * 0.13f * h * (k == 0 ? 1.0f : -1.0f);
            float lift = fmaxf(0.0f, legFwd) * 0.45f;
            PersonPart(gChrCube, base, yaw, roll, legFwd, 0.22f * h + lift, sd * 0.095f * h, 0.155f * h, 0.44f * h, 0.12f * h, pc.pants, tint);
            PersonPart(gChrCube, base, yaw, roll, legFwd + 0.045f * h, 0.035f * h + lift, sd * 0.095f * h, 0.23f * h, 0.07f * h, 0.135f * h, pc.shoes, tint);
        }
        PersonPart(gChrCube, base, yaw, roll, 0.0f, 0.455f * h, 0.0f, 0.215f * h, 0.13f * h, 0.36f * h, pc.pants, tint);
        PersonPart(gChrCube, base, yaw, roll, 0.0f, 0.635f * h, 0.0f, 0.235f * h, 0.34f * h, 0.40f * h, pc.shirt, tint);
        for (int k = 0; k < 2; k++)
        {
            float sd = (k == 0) ? -1.0f : 1.0f;
            float armFwd = -sw * 0.115f * h * (k == 0 ? 1.0f : -1.0f);
            if (pc.style == 3 && k == 1) armFwd = 0.14f * h; // phone kid holds the phone up
            PersonPart(gChrCube, base, yaw, roll, armFwd, 0.605f * h, sd * 0.255f * h, 0.115f * h, 0.37f * h, 0.11f * h, pc.shirt, tint);
            PersonPart(gChrCube, base, yaw, roll, armFwd, 0.415f * h, sd * 0.255f * h, 0.10f * h, 0.08f * h, 0.095f * h, pc.skin, tint);
        }
        // head, hair cap, eyes
        PersonPart(gChrSphere, base, yaw, roll, 0.0f, 0.905f * h, 0.0f, 0.215f * h, 0.235f * h, 0.205f * h, pc.skin, tint);
        PersonPart(gChrSphere, base, yaw, roll, -0.02f * h, 0.96f * h, 0.0f, 0.228f * h, 0.155f * h, 0.218f * h, pc.hair, tint);
        PersonPart(gChrCube, base, yaw, roll, 0.10f * h, 0.92f * h, -0.048f * h, 0.035f * h, 0.045f * h, 0.045f * h, Col(20, 18, 18), tint);
        PersonPart(gChrCube, base, yaw, roll, 0.10f * h, 0.92f * h, 0.048f * h, 0.035f * h, 0.045f * h, 0.045f * h, Col(20, 18, 18), tint);
        if (pc.style == 1)
        {
            PersonPart(gChrCube, base, yaw, roll, -0.085f * h, 0.815f * h, 0.0f, 0.085f * h, 0.26f * h, 0.235f * h, pc.hair, tint); // long hair
            PersonPart(gChrCube, base, yaw, roll, 0.118f * h, 0.56f * h, 0.0f, 0.035f * h, 0.36f * h, 0.31f * h, pc.accent, tint); // butcher apron
        }
        else if (pc.style == 2)
            PersonPart(gChrCube, base, yaw, roll, 0.118f * h, 0.67f * h, 0.0f, 0.03f * h, 0.17f * h, 0.055f * h, pc.accent, tint); // tie
        else if (pc.style == 3)
            PersonPart(gChrCube, base, yaw, roll, 0.21f * h, 0.60f * h, 0.24f * h, 0.045f * h, 0.125f * h, 0.075f * h, pc.accent, tint); // phone slab
    }
    else if (pose == PERSON_SIT)
    {
        float sway = sinf(anim) * 0.006f * h;
        for (int k = 0; k < 2; k++)
        {
            float sd = (k == 0) ? -1.0f : 1.0f;
            PersonPart(gChrCube, base, yaw, roll, 0.16f * h, 0.34f * h, sd * 0.085f * h, 0.30f * h, 0.14f * h, 0.12f * h, pc.pants, tint);   // thighs
            PersonPart(gChrCube, base, yaw, roll, 0.29f * h, 0.17f * h, sd * 0.085f * h, 0.12f * h, 0.33f * h, 0.11f * h, pc.pants, tint);   // shins
            PersonPart(gChrCube, base, yaw, roll, 0.325f * h, 0.035f * h, sd * 0.085f * h, 0.20f * h, 0.07f * h, 0.13f * h, pc.shoes, tint); // shoes
        }
        PersonPart(gChrCube, base, yaw, roll, -0.03f * h, 0.40f * h, 0.0f, 0.22f * h, 0.14f * h, 0.36f * h, pc.pants, tint);
        PersonPart(gChrCube, base, yaw, roll, 0.0f, 0.60f * h + sway, 0.0f, 0.225f * h, 0.34f * h, 0.395f * h, pc.shirt, tint);
        for (int k = 0; k < 2; k++)
        {
            float sd = (k == 0) ? -1.0f : 1.0f;
            PersonPart(gChrCube, base, yaw, roll, 0.075f * h, 0.56f * h + sway, sd * 0.25f * h, 0.10f * h, 0.32f * h, 0.105f * h, pc.shirt, tint);
            PersonPart(gChrCube, base, yaw, roll, 0.10f * h, 0.40f * h + sway, sd * 0.25f * h, 0.09f * h, 0.07f * h, 0.09f * h, pc.skin, tint);
        }
        float hu = 0.875f * h + sway;
        PersonPart(gChrSphere, base, yaw, roll, 0.02f * h, hu, 0.0f, 0.215f * h, 0.235f * h, 0.205f * h, pc.skin, tint);
        PersonPart(gChrSphere, base, yaw, roll, 0.0f, hu + 0.055f * h, 0.0f, 0.228f * h, 0.155f * h, 0.218f * h, pc.hair, tint);
        PersonPart(gChrCube, base, yaw, roll, 0.118f * h, hu + 0.015f * h, -0.048f * h, 0.035f * h, 0.045f * h, 0.045f * h, Col(20, 18, 18), tint);
        PersonPart(gChrCube, base, yaw, roll, 0.118f * h, hu + 0.015f * h, 0.048f * h, 0.035f * h, 0.045f * h, 0.045f * h, Col(20, 18, 18), tint);
        if (pc.style == 1)
        {
            PersonPart(gChrCube, base, yaw, roll, -0.07f * h, hu - 0.09f * h, 0.0f, 0.085f * h, 0.24f * h, 0.235f * h, pc.hair, tint);
            PersonPart(gChrCube, base, yaw, roll, 0.115f * h, 0.55f * h + sway, 0.0f, 0.035f * h, 0.31f * h, 0.30f * h, pc.accent, tint);
        }
        else if (pc.style == 2)
            PersonPart(gChrCube, base, yaw, roll, 0.116f * h, 0.63f * h + sway, 0.0f, 0.03f * h, 0.16f * h, 0.055f * h, pc.accent, tint);
        else if (pc.style == 3)
            PersonPart(gChrCube, base, yaw, roll, 0.19f * h, 0.66f * h + sway, 0.23f * h, 0.045f * h, 0.12f * h, 0.07f * h, pc.accent, tint);
    }
    else
    {
        // lying flat on the ground, head toward +forward
        PersonPart(gChrCube, base, yaw, roll, 0.0f, 0.12f * h, 0.0f, 0.42f * h, 0.24f * h, 0.36f * h, pc.shirt, tint);
        for (int k = 0; k < 2; k++)
        {
            float sd = (k == 0) ? -1.0f : 1.0f;
            PersonPart(gChrCube, base, yaw, roll, -0.39f * h, 0.085f * h, sd * 0.09f * h, 0.40f * h, 0.15f * h, 0.12f * h, pc.pants, tint);
            PersonPart(gChrCube, base, yaw, roll, -0.60f * h, 0.085f * h, sd * 0.09f * h, 0.11f * h, 0.16f * h, 0.13f * h, pc.shoes, tint);
            PersonPart(gChrCube, base, yaw, roll, 0.04f * h, 0.055f * h, sd * 0.245f * h, 0.30f * h, 0.10f * h, 0.10f * h, pc.shirt, tint);
            PersonPart(gChrCube, base, yaw, roll, 0.21f * h, 0.05f * h, sd * 0.245f * h, 0.09f * h, 0.08f * h, 0.09f * h, pc.skin, tint);
        }
        PersonPart(gChrSphere, base, yaw, roll, 0.30f * h, 0.115f * h, 0.0f, 0.225f * h, 0.22f * h, 0.21f * h, pc.skin, tint);
        PersonPart(gChrSphere, base, yaw, roll, 0.26f * h, 0.14f * h, 0.0f, 0.23f * h, 0.17f * h, 0.215f * h, pc.hair, tint);
    }
}

// Soft ground contact shadows are drawn in DrawWorldShadows; characters keep the helper below for HUD/UI code.
static void DrawCharacterBillboard(int idx, Vector3 center, float height, Color tint)
{
    (void)idx; (void)center; (void)height; (void)tint;
}

static void DrawGeneratorsOpaque()
{
    SetF1(gLocs.shine, 0.55f);
    for (int i = 0; i < 3; i++)
    {
        Vector3 p = gGens[i].pos;
        bool on = gGens[i].alive;
        Color body = on ? Col(64, 62, 58) : Col(40, 37, 35);
        Color trim = on ? Col(94, 84, 68) : Col(54, 46, 40);
        // concrete pad
        DrawModelEx(gDynCube, V3(p.x, FLOOR_Y + 0.045f, p.z), V3(0, 1, 0), 0, V3(1.95f, 0.09f, 1.65f), Col(62, 60, 58));
        // skid frame and housing
        DrawModelEx(gDynCube, V3(p.x, p.y + 0.20f, p.z), V3(0, 1, 0), 0, V3(1.72f, 0.20f, 1.40f), Col(44, 44, 44));
        DrawModelEx(gDynCube, V3(p.x, p.y + 0.72f, p.z), V3(0, 1, 0), 0, V3(1.42f, 0.86f, 1.12f), body);
        DrawModelEx(gDynCube, V3(p.x, p.y + 1.18f, p.z), V3(0, 1, 0), 0, V3(1.56f, 0.11f, 1.24f), trim);
        // copper coil stacks left and right
        for (int s = -1; s <= 1; s += 2)
        {
            Vector3 cp = V3(p.x + (float)s * 0.54f, p.y + 0.95f, p.z + 0.48f);
            DrawModelEx(gDynCyl, cp, V3(0, 1, 0), 0, V3(0.25f, 1.28f, 0.25f), on ? Col(122, 82, 48) : Col(62, 48, 40));
            for (int k = 0; k < 5; k++)
                DrawModelEx(gDynCyl, V3(cp.x, p.y + 0.43f + (float)k * 0.26f, cp.z), V3(0, 1, 0), 0, V3(0.33f, 0.065f, 0.33f), on ? Col(158, 106, 58) : Col(74, 56, 44));
        }
        // conduit pipes into the floor
        for (int s = -1; s <= 1; s += 2)
            DrawModelEx(gDynCyl, V3(p.x + (float)s * 0.62f, p.y + 0.18f, p.z - 0.66f), V3(0, 1, 0), 0, V3(0.13f, 0.36f, 0.13f), Col(40, 42, 44));
        // dial plate
        DrawModelEx(gDynCube, V3(p.x, p.y + 0.82f, p.z + 0.58f), V3(0, 1, 0), 0, V3(0.72f, 0.28f, 0.04f), Col(30, 30, 30));
    }
    SetF1(gLocs.shine, 0.0f);
}

static void DrawGeneratorsEmissive()
{
    for (int i = 0; i < 3; i++)
    {
        if (!gGens[i].alive) continue;
        Vector3 p = gGens[i].pos;
        float pulse = 0.62f + 0.38f * sinf(gWorldTime * 6.2f + (float)i * 2.1f);
        Color hot = ColMix(Col(255, 112, 22), Col(255, 36, 22), 0.35f + 0.4f * pulse);
        Color hotB = ColMix(hot, Col(255, 226, 140), 0.45f * pulse);
        // central glowing lock core
        DrawModelEx(gDynCube, V3(p.x, p.y + 0.78f, p.z + 0.59f), V3(0, 1, 0), 0, V3(0.42f, 0.48f, 0.08f), hotB);
        DrawModelEx(gDynCube, V3(p.x, p.y + 0.78f, p.z - 0.59f), V3(0, 1, 0), 0, V3(0.42f, 0.48f, 0.08f), hot);
        // top transformer coil glow
        DrawModelEx(gDynCyl, V3(p.x, p.y + 1.38f, p.z), V3(0, 1, 0), 0, V3(0.72f, 0.24f, 0.72f), hotB);
        DrawModelEx(gDynCube, V3(p.x, p.y + 1.14f, p.z + 0.63f), V3(0, 1, 0), 0, V3(0.78f, 0.09f, 0.06f), hotB);
        for (int s = -1; s <= 1; s += 2)
            DrawModelEx(gDynCube, V3(p.x + (float)s * 0.54f, p.y + 1.50f, p.z + 0.48f), V3(0, 1, 0), 0, V3(0.20f, 0.07f, 0.20f), hotB);
    }
}

static void DrawArenaHazardGeo()
{
    // spinning saws, polished steel
    float prevEm = 0.32f;
    SetF1(gLocs.emissive, prevEm);
    SetF1(gLocs.shine, 0.90f);
    for (int i = 0; i < 3; i++)
    {
        DrawModelEx(gSawModel, gSaws[i].pos, V3(0, 1, 0), gSaws[i].spinDeg, V3(gSaws[i].radius, 1.0f, gSaws[i].radius), WHITE);
    }
    SetF1(gLocs.emissive, 0.0f);
    SetF1(gLocs.shine, 0.0f);
    // swinging chains and hooks
    for (int i = 0; i < 2; i++)
    {
        HookRuntime &h = gHooks[i];
        int links = 8;
        for (int k = 0; k < links; k++)
        {
            Vector3 a = VLerp(h.pivot, h.top, (float)k / (float)links);
            Vector3 b = VLerp(h.pivot, h.top, (float)(k + 1) / (float)links);
            float r = (k % 2 == 0) ? 0.060f : 0.044f;
            DrawCylinderEx(a, b, r, r, 6, (k % 2 == 0) ? Col(70, 66, 62, 255) : Col(100, 92, 82, 255));
        }
        Vector3 dir = (h.axis == 0) ? V3(1, 0, 0) : V3(0, 0, 1);
        Vector3 p1 = VAdd(h.top, V3(0, -0.34f, 0));
        Vector3 p2 = VAdd(p1, VMul(dir, 0.27f));
        Vector3 p3 = VAdd(p2, V3(0, 0.30f, 0));
        Vector3 p4 = VAdd(p3, VMul(dir, -0.17f));
        DrawCylinderEx(h.top, p1, 0.075f, 0.075f, 8, Col(118, 110, 98, 255));
        DrawCylinderEx(p1, p2, 0.085f, 0.075f, 8, Col(154, 144, 124, 255));
        DrawCylinderEx(p2, p3, 0.075f, 0.05f, 8, Col(146, 134, 114, 255));
        DrawCylinderEx(p3, p4, 0.05f, 0.012f, 8, Col(190, 180, 158, 255));
    }
    // bright warning rings on the floor make every saw and hook easier to read and dodge
    SetF1(gLocs.emissive, 0.55f);
    for (int i = 0; i < 3; i++)
        DrawCircle3D(V3(gSaws[i].pos.x, FLOOR_Y + 0.075f, gSaws[i].pos.z), gSaws[i].radius + 0.34f, V3(1, 0, 0), 90.0f, Color{255, 150, 40, 210});
    for (int i = 0; i < 2; i++)
    {
        Vector3 hk = HookKillPoint(i);
        DrawCircle3D(V3(hk.x, FLOOR_Y + 0.07f, hk.z), 0.76f, V3(1, 0, 0), 90.0f, Color{255, 82, 44, 175});
        DrawCircle3D(V3(hk.x, FLOOR_Y + 0.075f, hk.z), 0.42f, V3(1, 0, 0), 90.0f, Color{255, 190, 70, 215});
    }
    SetF1(gLocs.emissive, 0.0f);
}

static void DrawFirstPersonPipe()
{
    if (gState != ST_ARENA) return;
    if (gPunchActive) return;
    Vector3 f3 = VNorm(VSub(gCam.target, gCam.position));
    Vector3 r3 = VNorm(VCross(f3, V3(0, 1, 0)));
    Vector3 u3 = VNorm(VCross(r3, f3));
    float p = gSwingActive ? Clamp01(gSwingT / 0.40f) : 0.0f;
    float arc = gSwingActive ? sinf(p * PI_F) : 0.0f;
    float wind = gSwingActive ? sinf(Clamp01(p / 0.28f) * PI_F * 0.5f) : 0.0f;
    Vector3 eye = gCam.position;
    Vector3 start = VAdd(eye, VAdd(VMul(r3, 0.48f - 0.56f * arc + 0.06f * wind), VAdd(VMul(u3, -0.43f - 0.07f * arc + 0.08f * wind), VMul(f3, 0.62f))));
    Vector3 v = VAdd(VMul(u3, 0.86f - 0.58f * arc), VAdd(VMul(r3, -0.42f + 1.02f * arc), VMul(f3, 0.48f + 0.36f * arc)));
    v = VNorm(v);
    Vector3 end = VAdd(start, VMul(v, 1.20f));
    Color steel = Col(122, 124, 126, 255), hilite = Col(190, 192, 190, 255), dark = Col(78, 80, 82, 255), rust = Col(128, 74, 44, 255);
    // handle elbow behind the grip
    DrawCylinderEx(start, VAdd(start, VAdd(VMul(f3, -0.18f), VMul(u3, -0.20f))), 0.055f, 0.050f, 8, dark);
    // main heavy pipe
    DrawCylinderEx(start, end, 0.050f, 0.056f, 10, steel);
    Vector3 hp = VNorm(VCross(v, f3));
    DrawCylinderEx(VAdd(start, VMul(hp, 0.022f)), VAdd(end, VMul(hp, 0.022f)), 0.014f, 0.016f, 6, hilite);
    // threaded couplings / flanges
    for (int k = 0; k < 3; k++)
    {
        float tt = k == 0 ? 0.20f : (k == 1 ? 0.62f : 0.94f);
        Vector3 c = VAdd(start, VMul(v, 0.20f + 1.0f * tt));
        DrawCylinderEx(VSub(c, VMul(v, 0.045f)), VAdd(c, VMul(v, 0.045f)), 0.076f, 0.076f, 10, (k == 1) ? rust : dark);
    }
    DrawCylinderEx(VSub(end, VMul(v, 0.06f)), VAdd(end, VMul(v, 0.035f)), 0.064f, 0.052f, 10, hilite);
    // grip wrap
    Vector3 ga = VAdd(start, VMul(v, 0.05f)), gb = VAdd(start, VMul(v, 0.20f));
    DrawCylinderEx(ga, gb, 0.060f, 0.060f, 8, Col(54, 40, 30, 255));
}

static void DrawFirstPersonFist()
{
    if (gState != ST_ARENA || !gPunchActive) return;
    Vector3 f3 = VNorm(VSub(gCam.target, gCam.position));
    Vector3 r3 = VNorm(VCross(f3, V3(0, 1, 0)));
    Vector3 u3 = VNorm(VCross(r3, f3));
    float p = Clamp01(gPunchT / 0.28f);
    float ext = SmoothStep(0.0f, 0.42f, p) * (1.0f - 0.55f * SmoothStep(0.50f, 1.0f, p));
    Vector3 eye = gCam.position;
    Vector3 shoulder = VAdd(eye, VAdd(VMul(r3, 0.60f), VAdd(VMul(u3, -0.56f), VMul(f3, 0.08f))));
    Vector3 fist = VAdd(eye, VAdd(VMul(r3, 0.43f - 0.31f * ext), VAdd(VMul(u3, -0.36f + 0.17f * ext), VMul(f3, 0.42f + 0.46f * ext))));
    Color skin = Col(208, 152, 116, 255), skinD = Col(168, 112, 84, 255), sleeve = Col(52, 66, 82, 255), cuff = Col(214, 204, 184, 255);
    DrawCylinderEx(shoulder, fist, 0.074f, 0.066f, 10, skin);
    Vector3 cuffA = VLerp(shoulder, fist, 0.16f);
    Vector3 cuffB = VLerp(shoulder, fist, 0.24f);
    DrawCylinderEx(shoulder, cuffA, 0.108f, 0.102f, 10, sleeve);
    DrawCylinderEx(cuffA, cuffB, 0.098f, 0.094f, 10, cuff);
    DrawSphereEx(fist, 0.094f, 8, 10, skin);
    DrawSphereEx(VAdd(fist, VAdd(VMul(r3, -0.048f), VMul(u3, 0.032f))), 0.036f, 6, 8, skinD);
    DrawSphereEx(VAdd(fist, VMul(u3, 0.047f)), 0.037f, 6, 8, skinD);
    DrawSphereEx(VAdd(fist, VAdd(VMul(r3, 0.050f), VMul(u3, 0.028f))), 0.035f, 6, 8, skinD);
}

static void DrawWorldShadows(Vector3 busRoot, bool arenaView)
{
    BeginBlendMode(BLEND_ALPHA);
    rlDisableDepthMask();
    if (!arenaView)
    {
        // moving bus shadow (follows the bus position and heading) + projected character shadows during the tour
        rlPushMatrix();
        rlTranslatef(busRoot.x, TerrainH(busRoot.x, busRoot.z) * 0.10f + 0.075f, busRoot.z);
        rlRotatef(-gBusHeading * RAD2DEG, 0.0f, 1.0f, 0.0f);
        DrawCubeV(V3(0.0f, 0.0f, 0.0f), V3(8.6f, 0.012f, 2.8f), Color{0, 0, 0, 108});
        rlPopMatrix();
        if (gState == ST_TOUR)
        {
            for (int i = 0; i <= 9; i++)
            {
                if (!gChars[i].alive || gNpcGone[i]) continue;
                Vector3 base = (i == 1) ? gTeacherPos : gNpcPos[i];
                float gy = TerrainH(base.x, base.z) + 0.035f;
                DrawCylinderEx(V3(base.x + 0.30f, gy, base.z - 0.22f), V3(base.x + 0.30f, gy + 0.006f, base.z - 0.22f), 0.62f, 0.58f, 8, Color{0, 0, 0, 88});
                DrawCylinderEx(V3(base.x + 0.60f, gy, base.z - 0.44f), V3(base.x + 0.60f, gy + 0.006f, base.z - 0.44f), 0.34f, 0.30f, 7, Color{0, 0, 0, 58});
            }
        }
    }
    else
    {
        auto blob = [&](Vector3 p, float r, float a)
        {
            DrawCylinderEx(V3(p.x + 0.30f, FLOOR_Y + 0.028f, p.z - 0.24f), V3(p.x + 0.30f, FLOOR_Y + 0.034f, p.z - 0.24f), r, r * 0.92f, 8, Color{0, 0, 0, (unsigned char)a});
            DrawCylinderEx(V3(p.x + 0.58f, FLOOR_Y + 0.027f, p.z - 0.44f), V3(p.x + 0.58f, FLOOR_Y + 0.032f, p.z - 0.44f), r * 0.55f, r * 0.48f, 7, Color{0, 0, 0, (unsigned char)(a * 0.62f)});
        };
        if (gAddie.alive) blob(gAddie.pos, 0.82f, 112);
        if (gChars[1].alive) blob(gTeacherPos, 0.66f, 98);
        for (int i = 2; i <= 8; i++) if (gArenaNpc[i].alive) blob(gArenaNpc[i].pos, 0.60f, 94);
        for (int i = 0; i < 3; i++)
            if (gGens[i].alive) DrawCubeV(V3(gGens[i].pos.x + 0.36f, FLOOR_Y + 0.030f, gGens[i].pos.z - 0.26f), V3(2.15f, 0.01f, 1.85f), Color{0, 0, 0, 92});
    }
    rlEnableDepthMask();
    EndBlendMode();
}

static void RenderWorld(float dt)
{
    (void)dt;
    BeginTextureMode(gSceneRT);
    int sw = gSceneRT.texture.width, sh = gSceneRT.texture.height;
    // dusty sky gradient (world backdrop, not UI)
    Color top = ColF(gEnv.fog.x * 0.50f, gEnv.fog.y * 0.52f, gEnv.fog.z * 0.55f + 0.015f);
    Color bot = ColF(gEnv.fog.x * 1.12f, gEnv.fog.y * 1.06f, gEnv.fog.z * 1.02f);
    ClearBackground(top);
    DrawRectangleGradientV(0, 0, sw, sh, top, bot);

    BeginMode3D(gCam);
    UploadWorldUniforms();
    SetF1(gLocs.alpha, 1.0f);
    SetF1(gLocs.emissive, 0.0f);

    Vector3 busRoot = (gState == ST_BUS || gState == ST_ESCAPE) ? BusRootPos() : BUS_PARKED;
    bool arenaView = (gState == ST_ARENA || gState == ST_DEATH);

    // ---- opaque merged world (each surface gets its generated tiled texture) ----
    SetF1(gLocs.uvScale, 1.0f);
    DrawModel(gTerrainModel, V3(0, 0, 0), 1.0f, WHITE);
    DrawModel(gRoadModel, V3(0, 0, 0), 1.0f, WHITE);
    DrawModel(gVegModel, V3(0, 0, 0), 1.0f, WHITE);
    SetF1(gLocs.uvScale, 2.0f);
    DrawModel(gFarmModel, V3(0, 0, 0), 1.0f, WHITE);
    DrawModel(gRouteModel, V3(0, 0, 0), 1.0f, WHITE);
    DrawModel(gSlaughterModel, V3(0, 0, 0), 1.0f, WHITE);
    // Bus body is drawn double-sided and shiny so its roof, walls and metal trim catch light.
    rlDisableBackfaceCulling();
    SetF1(gLocs.shine, 1.0f);
    DrawBusTiltedModel(gBusModel, busRoot);
    DrawBusWheels(busRoot);
    SetF1(gLocs.shine, 0.0f);
    rlEnableBackfaceCulling();
    SetF1(gLocs.uvScale, 1.5f);
    float doorY = FLOOR_Y + 4.45f * 0.5f;
    DrawModelEx(gDoorModel, V3(20.5f - gDoorOpen * 3.0f, doorY, BARN_Z1), V3(0, 1, 0), 0.0f, V3(1, 1, 1), WHITE);
    DrawModelEx(gDoorModel, V3(23.5f + gDoorOpen * 3.0f, doorY, BARN_Z1), V3(0, 1, 0), 0.0f, V3(1, 1, 1), WHITE);
    if (arenaView)
    {
        DrawGeneratorsOpaque();
        DrawArenaHazardGeo();
    }

    // ---- semi-transparent tinted bus glass ----
    SetF1(gLocs.alpha, 0.42f);
    SetF1(gLocs.emissive, 0.0f);
    BeginBlendMode(BLEND_ALPHA);
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    SetF1(gLocs.shine, 0.80f);
    DrawBusTiltedModel(gBusGlassModel, busRoot);
    SetF1(gLocs.shine, 0.0f);
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    EndBlendMode();
    SetF1(gLocs.alpha, 1.0f);

    // ---- emissive pass: sun, lamps, headlights, generator cores ----
    SetF1(gLocs.emissive, 1.0f);
    DrawModel(gFarmEmModel, V3(0, 0, 0), 1.0f, WHITE);
    rlDisableBackfaceCulling();
    DrawBusTiltedModel(gBusEmModel, busRoot);
    rlEnableBackfaceCulling();
    // flickering emergency beacons
    float bNorm = Clamp01(gEnv.beaconPower / 1.25f);
    for (int i = 0; i < 4; i++)
    {
        float pulse = 0.50f + 0.50f * sinf(gWorldTime * (5.2f + (float)i * 1.37f) + (float)i * 2.4f);
        float b = (0.28f + 0.72f * bNorm) * (0.35f + 0.65f * pulse);
        Color lc = ColF(Clamp01(1.15f * b), 0.12f * b + 0.03f, 0.06f * b + 0.02f);
        DrawModelEx(gDynSphere, gEnv.beaconPos[i], V3(0, 1, 0), 0.0f, V3(0.44f + 0.05f * pulse, 0.50f + 0.05f * pulse, 0.44f + 0.05f * pulse), lc);
    }
    if (arenaView) DrawGeneratorsEmissive();
    rlDrawRenderBatchActive();

    // ---- additive volumetric headlight cones ----
    if (!arenaView)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        for (int s = -1; s <= 1; s += 2)
        {
            Vector3 head = VAdd(busRoot, BusTiltVec(V3(4.86f, 1.56f, (float)s * 0.96f)));
            Vector3 dir = VAdd(busRoot, BusTiltVec(V3(11.8f, 0.02f, (float)s * 1.15f)));
            Vector3 dir2 = VAdd(busRoot, BusTiltVec(V3(10.2f, 0.08f, (float)s * 1.55f)));
            DrawCylinderEx(head, dir, 0.16f, 1.95f, 16, Color{255, 212, 132, 10});
            DrawCylinderEx(head, dir2, 0.14f, 1.15f, 14, Color{255, 228, 156, 9});
            DrawCylinderEx(head, VAdd(busRoot, BusTiltVec(V3(7.4f, 1.10f, (float)s * 1.0f))), 0.12f, 0.5f, 12, Color{255, 240, 190, 13});
            DrawSphereEx(head, 0.17f, 8, 10, Color{255, 236, 178, 80});
        }
        rlEnableDepthMask();
        EndBlendMode();
    }

    DrawWorldShadows(busRoot, arenaView);

    // ---- low-poly 3D characters (shared primitives, world shader, cloth pixel texture) ----
    SetF1(gLocs.shine, 0.0f);
    SetF1(gLocs.emissive, 0.0f);
    SetF1(gLocs.alpha, 1.0f);
    SetF1(gLocs.uvScale, 1.0f);
    if (gState == ST_BUS)
    {
        for (int i = 0; i <= 9; i++)
        {
            if (!gChars[i].alive || gBusNpcOff[i]) continue;
            float seatH = 1.18f;
            Vector3 local = BusCharLocalCenter(i, seatH);
            // seated on the bus bench (local bus coords -> world), facing the aisle
            Vector3 foot = V3(local.x, 1.04f, local.z);
            Vector3 base = VAdd(busRoot, BusTiltVec(foot));
            float yawLocal;
            if (i == 1 && gBusIncStage == 1) yawLocal = 0.0f;                       // Mr. Barnaby marches down the aisle (+x)
            else if (i == 1 && gBusIncStage == 3) yawLocal = PI_F;                 // ...and stomps back (-x)
            else yawLocal = (local.z >= 0.0f) ? -PI_F * 0.5f : PI_F * 0.5f;
            float seatWorldYaw = gBusHeading + yawLocal;
            if (i == 1 && gBusIncStage >= 1 && gBusIncStage <= 3)
                DrawPerson(i, base, 1.72f, seatWorldYaw, PERSON_STAND, gBusT * 14.0f, 0.0f, Color{236, 238, 244, 255});
            else
                DrawPerson(i, base, 1.52f, seatWorldYaw, PERSON_SIT, gBusT * 2.2f + (float)i, 0.0f, (i == 2) ? Color{255, 244, 224, 255} : WHITE);
        }
        // phone kid tumbling out the window onto the road (3D body spinning about its centre)
        if (gPhoneThrown)
        {
            float H = 1.72f;
            float yaw = gBusHeading + 1.1f;
            float roll = gPhoneFlyRot * DEG2RAD;
            Vector3 off = PersonPoint(V3(0, 0, 0), yaw, roll, 0.0f, 0.86f * H, 0.0f);
            Vector3 base = VSub(gPhoneFlyPos, off);
            DrawPerson(9, base, H, yaw, PERSON_STAND, gBusT * 26.0f, roll, WHITE);
        }
    }
    else if (gState == ST_TOUR)
    {
        for (int i = 0; i <= 9; i++)
        {
            if (!gChars[i].alive || gNpcGone[i]) continue;
            Vector3 base = (i == 1) ? gTeacherPos : gNpcPos[i];
            float bob = 0.035f * fabsf(sinf(gNpcBob[i]));
            float yaw = atan2f(gCam.position.z - base.z, gCam.position.x - base.x);
            DrawPerson(i, V3(base.x, base.y + bob, base.z), 2.86f, yaw, PERSON_STAND, gNpcBob[i] * 2.4f, 0.0f, (i == 2) ? Color{255, 246, 228, 255} : WHITE);
        }
        if (gPhoneLanded)
        {
            Vector3 rp = V3(gPhoneRestPos.x, TerrainH(gPhoneRestPos.x, gPhoneRestPos.z) + 0.05f, gPhoneRestPos.z);
            DrawPerson(9, rp, 1.75f, 0.7f, PERSON_LIE, 0.0f, 0.0f, WHITE);
        }
    }
    else if (arenaView)
    {
        if (gAddie.alive)
        {
            float bob = 0.09f * sinf(gWorldTime * 2.7f);
            float h = 2.88f;
            float yaw = atan2f(gPlayer.pos.z - gAddie.pos.z, gPlayer.pos.x - gAddie.pos.x);
            float anim = (gAddie.mode == AM_CHARGE) ? gWorldTime * 16.0f : 0.0f;
            Color tint = WHITE;
            if (gAddie.hitFlash > 0.0f) tint = ColMix(WHITE, Col(255, 190, 160, 255), Clamp01(gAddie.hitFlash));
            DrawPerson(0, V3(gAddie.pos.x, FLOOR_Y + 0.10f + bob, gAddie.pos.z), h, yaw, PERSON_STAND, anim, 0.0f, tint);
        }
        // Mr. Barnaby runs around like a very lucky chaperone
        if (gChars[1].alive)
        {
            float tb = 0.055f * fabsf(sinf(gWorldTime * 8.5f));
            float yaw = atan2f(gCam.position.z - gTeacherPos.z, gCam.position.x - gTeacherPos.x);
            DrawPerson(1, V3(gTeacherPos.x, FLOOR_Y + tb, gTeacherPos.z), 2.86f, yaw, PERSON_STAND, gWorldTime * 15.0f, 0.0f, Color{236, 238, 244, 255});
        }
        // panicking classmates running through the live hazards, plus gore
        for (int i = 2; i <= 8; i++)
        {
            if (!gArenaNpc[i].alive) continue;
            Vector3 np = gArenaNpc[i].pos;
            float bob = 0.065f * fabsf(sinf(gArenaNpc[i].bob));
            float vx = gArenaNpc[i].vel.x, vz = gArenaNpc[i].vel.z;
            float yaw = (vx * vx + vz * vz > 0.25f) ? atan2f(vz, vx) : atan2f(gPlayer.pos.z - np.z, gPlayer.pos.x - np.x);
            DrawPerson(i, V3(np.x, FLOOR_Y + bob, np.z), 2.86f, yaw, PERSON_STAND, gArenaNpc[i].bob * 2.3f, 0.0f, (i == 2) ? Color{255, 244, 224, 255} : WHITE);
        }
        DrawArenaBloodAndSlices();
    }

    // hazards in 3D: shields, charge telegraphs, hooks, saws are already drawn
    if (gState == ST_ARENA || gState == ST_DEATH)
    {
        if (gAddie.alive)
        {
            Vector3 ac = V3(gAddie.pos.x, FLOOR_Y + 1.55f, gAddie.pos.z);
            if (gShieldUp)
            {
                BeginBlendMode(BLEND_ALPHA);
                rlDisableDepthMask();
                float sp = 0.5f + 0.5f * sinf(gWorldTime * 4.0f);
                DrawSphereEx(ac, 1.62f, 12, 14, Color{88, 142, 255, (unsigned char)(18 + 16 * sp)});
                DrawSphereWires(ac, 1.64f, 8, 12, Color{255, 92, 66, (unsigned char)(130 + 70 * sp)});
                rlEnableDepthMask();
                EndBlendMode();
            }
            if (gState == ST_ARENA && gAddie.mode == AM_TELEGRAPH)
            {
                float warn = 0.5f + 0.5f * sinf(gWorldTime * 24.0f);
                DrawCircle3D(V3(gAddie.pos.x, FLOOR_Y + 0.04f, gAddie.pos.z), 1.55f + 0.25f * warn, V3(1, 0, 0), 90.0f, Color{255, 48, 30, (unsigned char)(140 + 90 * warn)});
                DrawCircle3D(V3(gAddie.pos.x, FLOOR_Y + 0.05f, gAddie.pos.z), 0.9f + 0.45f * (1.0f - warn), V3(1, 0, 0), 90.0f, Color{255, 170, 70, (unsigned char)(110 + 100 * warn)});
            }
        }
    }
    if (arenaView)
    {
        // Hooks and chains drawn above in opaque call; particles follow below.
    }

    DrawParticles(gCam);
    DrawFirstPersonPipe();
    DrawFirstPersonFist();
    EndMode3D();
    EndTextureMode();
}

// ============================================================================
//  POST PASS, HUD, RADAR, SUBTITLES, DIALOGUE PANEL, PROMPTS
// ============================================================================

static float gClockMinutes = 9.0f * 60.0f + 15.0f;

static std::string ClockString()
{
    int mins = (int)floorf(gClockMinutes);
    int h24 = ((mins / 60) % 24 + 24) % 24;
    int mm = ((mins % 60) + 60) % 60;
    int h12 = h24 % 12;
    if (h12 == 0) h12 = 12;
    char buf[32];
    snprintf(buf, sizeof(buf), "%d:%02d %s", h12, mm, h24 < 12 ? "AM" : "PM");
    return std::string(buf);
}

static void DrawBlockRight(const std::string &text, float right, float y, float px, Color fill, Color outline, float outlinePx,
                           Color shadow = Color{0, 0, 0, 0}, float shadowOff = 0.0f)
{
    float w = BlockWidth(text, px);
    DrawBlockRaw(text, right - w, y, px, fill, outline, outlinePx, shadow, shadowOff);
}

static void DrawScenePostPass()
{
    rlDrawRenderBatchActive();
    SetI1(gLocs.mode, 1);
    SetF1(gLocs.time, gWorldTime);
    SetF1(gLocs.redAlert, gEnv.redAlert);
    SetF1(gLocs.rain, gEnv.rainPost);
    SetF1(gLocs.death, gEnv.death);
    SetF1(gLocs.damage, gEnv.damage);
    SetF1(gLocs.flash, gEnv.flash);
    if (gLocs.resolution >= 0)
    {
        float res[2] = {(float)gSceneRT.texture.width, (float)gSceneRT.texture.height};
        SetShaderValue(gWorldShader, gLocs.resolution, res, SHADER_UNIFORM_VEC2);
    }
    BeginShaderMode(gWorldShader);
    DrawTexturePro(gSceneRT.texture,
                   Rectangle{0, 0, (float)gSceneRT.texture.width, -(float)gSceneRT.texture.height},
                   Rectangle{0, 0, gW, gH}, Vector2{0, 0}, 0.0f, WHITE);
    EndShaderMode();
    rlDrawRenderBatchActive();
    SetI1(gLocs.mode, 0);
}

static float SubtitleBarHeight()
{
    if (gTalk.active || gSubQueue.empty()) return 0.0f;
    if (gState == ST_TITLE || gState == ST_SETUP || gState == ST_WIN) return 0.0f;
    float fs = 22.0f * gUiS;
    float maxW = gW - 92.0f * gUiS;
    float lineH = 28.0f * gUiS;
    int lines = (int)WrapBody(gSubQueue.front().text, fs, maxW, 1.0f).size();
    return (float)lines * lineH + 26.0f * gUiS;
}

static void DrawSubtitles()
{
    if (gTalk.active || gSubQueue.empty()) return;
    if (gState == ST_TITLE || gState == ST_SETUP || gState == ST_WIN) return;
    const std::string &full = gSubQueue.front().text;
    float fs = 22.0f * gUiS;
    float maxW = gW - 92.0f * gUiS; // GetScreenWidth() - margin; bar itself spans GetScreenWidth()
    float lineH = 28.0f * gUiS;
    std::vector<std::string> lines = WrapBody(full, fs, maxW, 1.0f);
    float barH = (float)lines.size() * lineH + 26.0f * gUiS;
    float width = (float)GetScreenWidth();
    float barY = (float)GetScreenHeight() - barH;
    DrawRectangle(0, (int)floorf(barY + 0.5f), (int)ceilf(width), (int)ceilf(barH) + 1, Color{0, 0, 0, 200});
    int reveal = (int)(gSubElapsed * 62.0f);
    if (reveal > (int)full.size()) reveal = (int)full.size();
    int remaining = reveal;
    float y = barY + 12.0f * gUiS;
    for (size_t i = 0; i < lines.size(); i++)
    {
        int take = remaining > 0 ? (int)fminf((float)remaining, (float)lines[i].size()) : 0;
        remaining -= (int)lines[i].size() + 1;
        if (take <= 0) break;
        std::string part = lines[i].substr(0, (size_t)take);
        float w = BodyWidth(part, fs, 1.0f);
        DrawBodyOutlined(part, (width - w) * 0.5f, y, fs, WHITE, Color{0, 0, 0, 255}, 2.0f * gUiS, 1.0f);
        y += lineH;
    }
}

static bool arenaViewState() { return gState == ST_ARENA || gState == ST_DEATH || gState == ST_WIN; }

static void DrawHudPanel(Rectangle r, bool alert = false)
{
    unsigned seed = 260u + (unsigned)((int)(r.y / fmaxf(gUiS, 0.001f)) * 7);
    DrawWoodPlank(r, seed, gUiS, false, false, 0.58f);
    if (alert) DrawRectangleRec(Rectangle{r.x, r.y + r.height - 4.0f * gUiS, r.width, 4.0f * gUiS}, Col(128, 36, 28, 165));
}

static float SubtitleRadarLift()
{
    float sb = SubtitleBarHeight();
    return sb > 0.0f ? sb + 8.0f * gUiS : 0.0f;
}

static void DrawRadarBlip(Vector2 center, float radarR, Vector2 rel, Color color, float size)
{
    float scale = radarR / 42.0f;
    float px = rel.x * scale, py = rel.y * scale;
    float d = sqrtf(px * px + py * py);
    float maxR = radarR - 11.0f * gUiS;
    if (d > maxR && d > 0.001f) { px = px / d * maxR; py = py / d * maxR; }
    float s = size * gUiS;
    float x = center.x + px, y = center.y + py;
    DrawRectangle((int)(x - s * 0.5f - 2.0f * gUiS), (int)(y - s * 0.5f - 2.0f * gUiS), (int)(s + 4.0f * gUiS), (int)(s + 4.0f * gUiS), Color{0, 0, 0, 235});
    DrawRectangle((int)(x - s * 0.5f), (int)(y - s * 0.5f), (int)s, (int)s, color);
}

static void DrawRadar()
{
    float R = 82.0f * gUiS;
    float margin = 18.0f * gUiS;
    float cx = margin + R;
    float cy = gH - margin - R - SubtitleRadarLift();
    if (cy - R < 12.0f * gUiS) cy = 12.0f * gUiS + R;
    Vector2 c = Vector2{cx, cy};
    bool alert = (gState == ST_ARENA || gState == ST_LOCKDOWN || gState == ST_DEATH);
    DrawCircleV(Vector2{c.x + 4.0f * gUiS, c.y + 5.0f * gUiS}, R + 3.0f * gUiS, Color{0, 0, 0, 110});
    DrawCircleV(c, R, Color{7, 7, 7, 178});
    DrawRing(c, R - 7.0f * gUiS, R, 0.0f, 360.0f, 56, Color{8, 7, 7, 255});
    DrawRing(c, R - 10.0f * gUiS, R - 7.0f * gUiS, 0.0f, 360.0f, 56, alert ? Col(172, 46, 34, 255) : Col(188, 172, 142, 255));
    DrawRing(c, R * 0.50f - 1.0f * gUiS, R * 0.50f, 0.0f, 360.0f, 40, Color{170, 158, 136, 45});
    // cross axes (hard pixel lines, no gradient)
    DrawLineEx(Vector2{c.x - R + 12.0f * gUiS, c.y}, Vector2{c.x + R - 12.0f * gUiS, c.y}, 1.3f * gUiS, Color{180, 168, 144, 58});
    DrawLineEx(Vector2{c.x, c.y - R + 12.0f * gUiS}, Vector2{c.x, c.y + R - 12.0f * gUiS}, 1.3f * gUiS, Color{180, 168, 144, 58});
    // north marker
    float npx = 2.2f * gUiS;
    DrawBlockRaw("N", c.x - 2.5f * npx, c.y - R + 12.0f * gUiS, npx, alert ? Col(255, 120, 92, 255) : ColBone, Color{0, 0, 0, 255}, 2.0f * gUiS);

    Vector3 ppos = gPlayer.pos;
    Vector3 fwd = PlayerForwardXZ(gPlayer.yaw);
    float t = gWorldTime;
    if (gState == ST_BUS)
    {
        ppos = V3(gBusLocalPlayer.x, 0, gBusLocalPlayer.z);
        fwd = V3(1, 0, 0);
        for (int i = 0; i <= 9; i++)
        {
            if (!gChars[i].alive || gBusNpcOff[i]) continue;
            float hh = 1.18f;
            Vector3 lp = BusCharLocalCenter(i, hh);
            Color bc = (i == 2) ? Col(255, 196, 64, 255) : (i == 0 ? Col(235, 64, 48, 255) : (i == 1 ? Col(228, 226, 214, 255) : gChars[i].accent));
            DrawRadarBlip(c, R, V2(lp.x - ppos.x, lp.z - ppos.z), bc, i == 2 ? 10.0f : 8.0f);
        }
    }
    else if (gState == ST_TOUR)
    {
        for (int i = 0; i <= 9; i++)
        {
            if (!gChars[i].alive || gNpcGone[i]) continue;
            Vector3 p = (i == 1) ? gTeacherPos : gNpcPos[i];
            Color bc = (i == 2) ? Col(255, 196, 64, 255) : (i == 0 ? Col(235, 64, 48, 255) : (i == 1 ? Col(228, 226, 214, 255) : gChars[i].accent));
            DrawRadarBlip(c, R, V2(p.x - ppos.x, p.z - ppos.z), bc, i == 2 ? 10.0f : 8.0f);
        }
    }
    else if (arenaViewState())
    {
        // friends (yellow = best friend, accent = classmates, light grey = teacher)
        for (int i = 2; i <= 8; i++)
        {
            if (!gArenaNpc[i].alive) continue;
            Color bc = (i == 2) ? Col(255, 196, 64, 255) : gChars[i].accent;
            DrawRadarBlip(c, R, V2(gArenaNpc[i].pos.x - ppos.x, gArenaNpc[i].pos.z - ppos.z), bc, i == 2 ? 10.0f : 8.0f);
        }
        if (gChars[1].alive) DrawRadarBlip(c, R, V2(gTeacherPos.x - ppos.x, gTeacherPos.z - ppos.z), Col(228, 226, 214, 255), 8.0f);
        for (int i = 0; i < 3; i++)
        {
            if (!gGens[i].alive) continue;
            float pulse = 0.65f + 0.35f * sinf(t * 6.0f + (float)i * 2.0f);
            DrawRadarBlip(c, R, V2(gGens[i].pos.x - ppos.x, gGens[i].pos.z - ppos.z), ColF(0.55f + 0.35f * pulse, 1.0f, 0.35f + 0.2f * pulse), 9.0f);
        }
        if (gAddie.alive)
        {
            float pulse = 0.65f + 0.35f * sinf(t * 8.0f);
            DrawRadarBlip(c, R, V2(gAddie.pos.x - ppos.x, gAddie.pos.z - ppos.z), ColF(1.0f, 0.10f + 0.15f * pulse, 0.08f), 12.0f);
        }
    }
    // player arrow (triangle) at radar center
    Vector2 fs = Vector2{fwd.x, fwd.z};
    Vector2 rs = Vector2{-fwd.z, fwd.x}; // screen-right relative to facing (for +X east / +Z south)
    float tri = 9.0f * gUiS;
    Vector2 tip = Vector2{c.x + fs.x * tri * 1.20f, c.y + fs.y * tri * 1.20f};
    Vector2 bl = Vector2{c.x - fs.x * tri * 0.72f - rs.x * tri * 0.75f, c.y - fs.y * tri * 0.72f - rs.y * tri * 0.75f};
    Vector2 br = Vector2{c.x - fs.x * tri * 0.72f + rs.x * tri * 0.75f, c.y - fs.y * tri * 0.72f + rs.y * tri * 0.75f};
    DrawTriangle(tip, bl, br, Color{246, 242, 230, 255});
    DrawTriangleLines(tip, bl, br, Color{0, 0, 0, 255});
}

static void DrawHUD()
{
    if (gState == ST_TITLE || gState == ST_SETUP || gState == ST_DEATH || gState == ST_ESCAPE || gState == ST_WIN) return;
    float s = gUiS;
    float pw = 276.0f * s, ph = 66.0f * s, gap = 8.0f * s;
    float x = gW - 20.0f * s - pw, y = 16.0f * s;
    float outlinePx = 1.4f * s;
    Color fill = Col(236, 222, 198, 255), labelCol = Col(208, 188, 156, 255), black = Color{18, 12, 9, 165};
    bool alert = (gState == ST_ARENA || gState == ST_LOCKDOWN);

    // CLOCK
    Rectangle b1 = Rectangle{x, y, pw, ph};
    DrawHudPanel(b1, alert);
    DrawBlockRaw("CLOCK", x + 12.0f * s, y + 8.0f * s, 2.35f * s, labelCol, black, outlinePx);
    DrawBlockRight(ClockString(), x + pw - 12.0f * s, y + 28.0f * s, 4.0f * s, fill, black, outlinePx);

    // FRIENDS ALIVE
    y += ph + gap;
    Rectangle b2 = Rectangle{x, y, pw, ph};
    DrawHudPanel(b2, alert);
    int alive = FriendsAliveCount();
    DrawBlockRaw("FRIENDS ALIVE", x + 12.0f * s, y + 8.0f * s, 2.35f * s, labelCol, black, outlinePx);
    char fbuf[24];
    snprintf(fbuf, sizeof(fbuf), "%d / 8", alive);
    DrawBlockRight(fbuf, x + pw - 12.0f * s, y + 28.0f * s, 4.0f * s, alive == 0 ? Col(236, 96, 76, 255) : fill, black, outlinePx);

    // WEAPON
    y += ph + gap;
    Rectangle b3 = Rectangle{x, y, pw, 60.0f * s};
    DrawHudPanel(b3, alert);
    DrawBlockRaw("WEAPON", x + 12.0f * s, y + 8.0f * s, 2.35f * s, labelCol, black, outlinePx);
    const char *wpn = (gState == ST_ARENA) ? "PIPE + FISTS" : "FISTS";
    DrawBlockRight(wpn, x + pw - 12.0f * s, y + 29.0f * s, 2.85f * s, fill, black, outlinePx);

    // HP BAR
    y += 60.0f * s + gap;
    Rectangle b4 = Rectangle{x, y, pw, 62.0f * s};
    DrawHudPanel(b4, alert);
    DrawBlockRaw("HP", x + 12.0f * s, y + 8.0f * s, 2.35f * s, labelCol, black, outlinePx);
    char hbuf[24];
    snprintf(hbuf, sizeof(hbuf), "%d / %d", (int)ceilf(fmaxf(0.0f, gPlayerHp)), (int)PLAYER_MAX_HP);
    DrawBlockRight(hbuf, x + pw - 12.0f * s, y + 8.0f * s, 2.05f * s, fill, black, outlinePx);
    float hpFrac = Clamp01(gPlayerHp / PLAYER_MAX_HP);
    Rectangle hpBar = Rectangle{x + 12.0f * s, y + 36.0f * s, pw - 24.0f * s, 14.0f * s};
    DrawRectangleRec(hpBar, Col(28, 22, 18, 238));
    Color hpCol = (hpFrac > 0.55f) ? Col(104, 190, 108, 255) : (hpFrac > 0.28f ? Col(230, 176, 74, 255) : Col(214, 70, 52, 255));
    if (gPlayerHurtFlash > 0.0f) hpCol = ColScale(hpCol, 0.62f + 0.38f * sinf(gWorldTime * 30.0f));
    DrawRectangleRec(Rectangle{hpBar.x, hpBar.y, hpBar.width * hpFrac, hpBar.height}, hpCol);
    for (int k = 1; k < 4; k++)
        DrawRectangleRec(Rectangle{hpBar.x + hpBar.width * (float)k * 0.25f, hpBar.y, 1.0f * s, hpBar.height}, Color{20, 16, 13, 150});
    DrawRectangleRec(Rectangle{hpBar.x, hpBar.y, hpBar.width, 2.0f * s}, Color{255, 255, 255, 48});

    // minimal objective line top-left
    std::string obj;
    if (gState == ST_BUS) obj = gBusArrived ? (gBusExitStage == 2 ? "MR. BARNABY IS DRAGGING YOU OFF" : "WALK OFF THE BUS") : "RIDE TO ADDIE'S FARM";
    else if (gState == ST_TOUR)
    {
        if (gBarnabyDragging) obj = gBarnabyReturning ? "MR. BARNABY IS BRINGING YOU BACK" : "BEING DRAGGED INSIDE";
        else if (gBarnabyChasing) obj = gTourDone ? "GET INSIDE THE BARN!" : "STAY NEAR MR. BARNABY!";
        else obj = gTourDone ? "ENTER THE BARN" : "FOLLOW MR. BARNABY";
    }
    else if (gState == ST_ARENA)
    {
        char ob[64];
        if (gShieldUp) snprintf(ob, sizeof(ob), "LOCK GENERATORS %d/3", gGensDown);
        else snprintf(ob, sizeof(ob), "HIT ADDIE %d/3", gAddieHits);
        obj = ob;
    }
    if (!obj.empty())
    {
        DrawBlockRaw(obj, 22.0f * s, 22.0f * s, 2.7f * s, alert ? Col(242, 180, 150, 255) : Col(236, 222, 198, 255), Color{20, 14, 10, 215}, 2.0f * s);
    }
    DrawRadar();
}

static void DrawPromptStrip(const std::string &text, float yVirtual, Color fill = COL_BONE)
{
    if (text.empty()) return;
    float s = gUiS;
    float px = 2.8f * s;
    float tw = BlockWidth(text, px);
    float w = tw + 44.0f * s, h = 42.0f * s;
    float x = (gW - w) * 0.5f, y = gUiY + yVirtual * s;
    DrawRectangleRec(Rectangle{x, y, w, h}, Color{26, 20, 15, 210});
    DrawRectangleRec(Rectangle{x, y + 4.0f * s, w, 1.0f * s}, Color{104, 82, 58, 105});
    DrawRectangleRec(Rectangle{x, y + h - 5.0f * s, w, 1.0f * s}, Color{104, 82, 58, 105});
    DrawBlockCentered(text, Rectangle{x, y, w, h}, px, fill, Color{0, 0, 0, 0}, 0.0f, Color{0, 0, 0, 0}, 0.0f, 0.95f * s);
}

static void DrawInteractionPrompt()
{
    if (gTalk.active) return;
    if (gState == ST_BUS)
    {
        if (gBusArrived && gBusExitStage == 1) DrawPromptStrip("[W] WALK OFF THE BUS WITH EVERYONE", 18.0f, Col(236, 224, 198, 240));
        else if (gBusArrived && gBusExitStage == 2) DrawPromptStrip("MR. BARNABY HAS YOU! NO LAGGING!", 18.0f, Col(236, 224, 198, 240));
        else if (gInteractNpc >= 0 && !gBusArrived) DrawPromptStrip("[E] TALK TO " + UpperStr(gChars[gInteractNpc].name), 18.0f, Col(236, 210, 172, 245));
        else if (!gBusArrived && gStateTime < 16.0f) DrawPromptStrip("MOUSE / WASD / SPACE JUMP / E TALK", 18.0f, Col(214, 198, 170, 230));
    }
    else if (gState == ST_TOUR)
    {
        if (gBarnabyDragging) DrawPromptStrip(gBarnabyReturning ? "MR. BARNABY IS BRINGING YOU BACK!" : "MR. BARNABY HAS YOU! NO LAGGING!", 18.0f, Col(238, 216, 186, 240));
        else if (gBarnabyChasing) DrawPromptStrip(gTourDone ? "RUN TO THE BARN DOOR! MR. BARNABY IS CHASING YOU!" : "MR. BARNABY IS COMING TO GET YOU!", 18.0f, Col(238, 216, 186, 240));
        else if (gTourDone) DrawPromptStrip("WALK INTO THE BARN DOOR", 18.0f, Col(236, 224, 198, 240));
        else if (gInteractMode == IM_TALK && gInteractNpc >= 0) DrawPromptStrip("[E] TALK TO " + UpperStr(gChars[gInteractNpc].name), 18.0f, Col(236, 210, 172, 245));
        else if (gStateTime < 7.0f) DrawPromptStrip("MOUSE / WASD / SHIFT SPRINT", 18.0f, Col(214, 198, 170, 230));
    }
    else if (gState == ST_ARENA)
    {
        if (gStateTime < 11.0f) DrawPromptStrip("WASD / LMB PIPE / RMB OR F PUNCH", 66.0f, Col(226, 208, 178, 230));
    }
}

// Interactive dialogue panel with three nailed wooden-plank choices.
static void DrawDialoguePanel()
{
    if (!gTalk.active) return;
    float s = gUiS;
    float w = 800.0f * s;
    float maxW = w - 76.0f * s;
    float fs = 22.0f * s, lineH = 27.0f * s;
    std::vector<std::string> lines = WrapBody(gTalk.line, fs, maxW, 1.0f);
    float lineBlockH = (float)lines.size() * lineH;
    float choiceH = 42.0f * s, choiceGap = 8.0f * s;
    float panelH;
    if (gTalk.stage == 0) panelH = 18.0f * s + 30.0f * s + 8.0f * s + lineBlockH + 16.0f * s + 3.0f * choiceH + 2.0f * choiceGap + 20.0f * s;
    else panelH = 18.0f * s + 30.0f * s + 8.0f * s + lineBlockH + 18.0f * s + 28.0f * s + 18.0f * s;
    float x = (gW - w) * 0.5f;
    float y = gH - 18.0f * s - panelH;
    // panel: plain wood board with soft dark inset
    DrawWoodPlank(Rectangle{x, y, w, panelH}, 811u + (unsigned)gTalk.npc, s, false, false, 0.90f);
    DrawWoodPlank(Rectangle{x + 16.0f * s, y + 12.0f * s, w - 32.0f * s, 38.0f * s}, 77u + (unsigned)gTalk.npc, s, false, false, 0.72f);
    DrawRectangleRec(Rectangle{x + 22.0f * s, y + 56.0f * s, w - 44.0f * s, panelH - 66.0f * s}, Color{22, 17, 13, 210});

    // speaker name
    std::string spk = UpperStr(gTalk.speaker);
    if (gTalk.stage == 1 && gTalk.lastGain > 0)
    {
        char gb[32]; snprintf(gb, sizeof(gb), "BOND +%d", gTalk.lastGain);
        DrawBlockRight(gb, x + w - 40.0f * s, y + 23.0f * s, 2.3f * s, Col(186, 214, 172, 255), Color{0, 0, 0, 0}, 0.0f);
    }
    else if (gTalk.stage == 0)
    {
        DrawBlockRight("UP/DOWN + ENTER", x + w - 40.0f * s, y + 24.0f * s, 1.9f * s, Col(206, 186, 156, 255), Color{0, 0, 0, 0}, 0.0f);
    }
    DrawBlockRaw(spk, x + 38.0f * s, y + 22.0f * s, 2.5f * s, Col(240, 224, 196, 255), Color{0, 0, 0, 0}, 0.0f);

    // spoken line
    float ty = y + 68.0f * s;
    for (size_t i = 0; i < lines.size(); i++)
    {
        DrawTextEx(GetFontDefault(), lines[i].c_str(), Vector2{x + 38.0f * s, ty}, fs, 1.0f, Col(238, 228, 210, 255));
        ty += lineH;
    }

    if (gTalk.stage == 0)
    {
        float cy = ty + 16.0f * s;
        for (int k = 0; k < 3; k++)
        {
            Rectangle r = Rectangle{x + 38.0f * s, cy + (float)k * (choiceH + choiceGap), w - 76.0f * s, choiceH};
            bool selected = (k == gTalk.sel);
            DrawWoodPlank(r, 930u + (unsigned)k * 13u + (unsigned)gTalk.npc, s, selected, false, selected ? 1.08f : 0.95f);
            if (selected) DrawRectangleRec(Rectangle{r.x, r.y, 6.0f * s, r.height}, Col(244, 202, 118, 255));
            char num[4]; snprintf(num, sizeof(num), "%d", k + 1);
            DrawBlockRaw(num, r.x + 18.0f * s, r.y + (r.height - 2.3f * s * 7.0f) * 0.5f, 2.3f * s, selected ? Col(248, 232, 204, 255) : Col(198, 174, 142, 255), Color{0, 0, 0, 0}, 0.0f);
            std::string label = TALK_CHOICES[k];
            Rectangle ta = Rectangle{r.x + 44.0f * s, r.y, r.width - 56.0f * s, r.height};
            DrawBlockFit(label, ta, 2.85f * s, selected ? Col(248, 234, 208, 255) : Col(214, 196, 168, 255), Color{0, 0, 0, 0}, 0.0f, 12.0f * s, Color{0, 0, 0, 0}, 0.0f, 0.94f);
        }
    }
    else
    {
        DrawBlockRaw("[E] / ENTER TO CONTINUE", x + 38.0f * s, ty + 20.0f * s, 2.4f * s, Col(190, 214, 176, 255), Color{0, 0, 0, 0}, 0.0f);
    }

    // keyboard-only input (the mouse stays locked to the camera; no pointer unlock needed)
    if (gTalk.openGuard > 0.0f) return;
    if (gTalk.stage == 0)
    {
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) { gTalk.sel = (gTalk.sel + 2) % 3; gSynth.SfxUiClick(); }
        else if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) { gTalk.sel = (gTalk.sel + 1) % 3; gSynth.SfxUiClick(); }
        else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE)) { gSynth.SfxUiClick(); ChooseTalk(gTalk.sel); }
        else if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1)) { gTalk.sel = 0; gSynth.SfxUiClick(); ChooseTalk(0); }
        else if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2)) { gTalk.sel = 1; gSynth.SfxUiClick(); ChooseTalk(1); }
        else if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3)) { gTalk.sel = 2; gSynth.SfxUiClick(); ChooseTalk(2); }
    }
    else
    {
        if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE))
        {
            gSynth.SfxUiClick();
            CloseTalk();
        }
    }
}

// ============================================================================
//  TITLE SCREEN (GTA III-style live 3D backdrop + nailed planks)
// ============================================================================

static Rectangle TitleStartRect() { return UR(58, 408, 432, 72); }
static Rectangle TitleControlsRect() { return UR(58, 492, 432, 64); }
static Rectangle TitleQuitRect() { return UR(58, 568, 432, 58); }
static Rectangle ControlsCloseRect() { return UR(540, 596, 200, 48); }

static void UpdateTitleInput()
{
    Vector2 m = GetMousePosition();
    if (gShowControls)
    {
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && InRect(ControlsCloseRect(), m)))
        {
            gShowControls = false;
            gSynth.SfxUiClick();
        }
        return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (InRect(TitleStartRect(), m)) { BeginSetup(); return; }
        if (InRect(TitleControlsRect(), m)) { gShowControls = true; gSynth.Kick(); gSynth.SfxUiClick(); return; }
        if (InRect(TitleQuitRect(), m)) { gQuitRequested = true; return; }
    }
    if (IsKeyPressed(KEY_ENTER)) BeginSetup();
}

static void DrawTitleScreen()
{
    float s = gUiS;
    // hard-edged darken sheet on the left so the title reads over the live farm
    DrawRectangle(0, 0, (int)(gW * 0.57f), (int)gH, Color{0, 0, 0, 92});
    DrawRectangle(0, 0, (int)(gW * 0.57f) - (int)(10.0f * s), (int)gH, Color{0, 0, 0, 52});

    float x = 58.0f * s, y = 48.0f * s;
    // massive distressed block logo with thick hard outline + blood shadow
    DrawBlockRaw("ADDIE'S", x, y, 21.0f * s, Col(234, 224, 198, 255), Color{8, 7, 6, 255}, 5.2f * s, Col(102, 18, 13, 238), 5.5f * s, 18.5f * s);
    DrawBlockRaw("SLAUGHTERHOUSE", x + 4.0f * s, y + 164.0f * s, 10.25f * s, Col(176, 34, 22, 255), Color{8, 7, 6, 255}, 4.6f * s, Col(38, 5, 4, 240), 4.2f * s, 9.0f * s);
    // scraped paint highlights on the logo
    DrawRectangleRec(Rectangle{x + 112.0f * s, y + 169.0f * s, 120.0f * s, 4.0f * s}, Col(226, 110, 82, 150));
    DrawRectangleRec(Rectangle{x + 476.0f * s, y + 158.0f * s, 64.0f * s, 5.0f * s}, Col(230, 200, 166, 110));

    // rusted metal location plate
    Rectangle plate = UR(58, 318, 602, 56);
    DrawMetalSign(plate, 501u, s, 0.96f);
    DrawBlockFit("SONOMA COUNTY, CALIFORNIA  -  EST. 1967", plate, 2.55f * s, Col(236, 222, 192, 255), Color{0, 0, 0, 0}, 0.0f, 42.0f * s, Color{0, 0, 0, 0}, 0.0f, 0.95f);

    // wooden plank menu
    DrawPlankButton(TitleStartRect(), "START FIELD TRIP", 601u, !gShowControls);
    DrawPlankButton(TitleControlsRect(), "HOW TO PLAY", 602u, !gShowControls);
    DrawPlankButton(TitleQuitRect(), "QUIT", 603u, !gShowControls);

    // tagline on a narrow plank
    Rectangle tag = UR(58, 640, 510, 38);
    DrawWoodPlank(tag, 611u, s, false, false, 0.72f);
    DrawBlockFit("A FIELD TRIP YOU WILL NOT FORGET", tag, 2.05f * s, Col(214, 196, 168, 235), Color{0, 0, 0, 0}, 0.0f, 28.0f * s, Color{0, 0, 0, 0}, 0.0f, 0.92f);

    // runtime fallback status
    int fallbackCount = 0;
    for (int i = 0; i < 10; i++) if (!gChars[i].hasRaw) fallbackCount++;
    if (fallbackCount > 0)
    {
        char fb[96];
        snprintf(fb, sizeof(fb), "SPRITES: %d MISSING FRAMES", fallbackCount);
        float px = 1.95f * s;
        float w = BlockWidth(fb, px);
        DrawBlockRaw(fb, gW - w - 22.0f * s, gH - 34.0f * s, px, Col(226, 208, 178, 210), Color{0, 0, 0, 120}, 1.4f * s);
    }
    // small controls hint bottom-right
    DrawBlockRight("CLICK A PLANK  /  ENTER", gW - 22.0f * s, gH - 62.0f * s, 1.9f * s, Col(214, 198, 170, 210), Color{0, 0, 0, 170}, 1.2f * s);

    if (gShowControls)
    {
        // modal overlay, square corners, metal sign + wood board
        DrawRectangle(0, 0, (int)gW, (int)gH, Color{0, 0, 0, 186});
        Rectangle panel = UR(150, 74, 980, 596);
        DrawWoodPlank(panel, 733u, s, false, false, 0.86f);
        DrawMetalSign(Rectangle{panel.x + 20.0f * s, panel.y + 16.0f * s, panel.width - 40.0f * s, 58.0f * s}, 734u, s, 0.92f);
        DrawBlockFit("HOW TO PLAY", Rectangle{panel.x + 20.0f * s, panel.y + 16.0f * s, panel.width - 40.0f * s, 58.0f * s}, 4.2f * s, Col(236, 220, 192, 255), Color{0, 0, 0, 0}, 0.0f, 40.0f * s, Color{0, 0, 0, 0}, 0.0f, 0.95f);
        DrawRectangleRec(Rectangle{panel.x + 28.0f * s, panel.y + 82.0f * s, panel.width - 56.0f * s, panel.height - 150.0f * s}, Color{22, 17, 13, 226});

        float tx = panel.x + 52.0f * s, ty = panel.y + 98.0f * s;
        float body = 19.0f * s, lh = 23.0f * s, innerW = panel.width - 104.0f * s;
        auto section = [&](const char *head, const char *bodyText)
        {
            DrawBlockRaw(head, tx, ty, 2.7f * s, Col(232, 216, 188, 255), Color{0, 0, 0, 0}, 0.0f);
            ty += 30.0f * s;
            ty += DrawWrappedLeft(bodyText, tx, ty, body, innerW, lh, Col(234, 224, 204, 255), 1.0f);
            ty += 12.0f * s;
        };
        section("ACT I  -  BUS RIDE + FARM TOUR", "MOUSE looks all around. WASD walks. SPACE jumps on the bus. E talks; press 1, 2 or 3 to reply. When the bus stops, walk out with everyone, or Mr. Barnaby drags you out.");
        section("ACT II  -  LOCKDOWN", "Follow Mr. Barnaby. Stray too far and he grabs you and brings you back. Walk into the barn door to go inside; lag at the end and he drags you in. Addie locks the doors and your classmates panic.");
        section("ACT III  -  DEADLY REVENGE", "MOUSE looks, WASD moves, SHIFT sprints. LMB swings the pipe; RMB or F punches. Smash 3 generators, then hit Addie 3 times. Saws, hooks and charges cost HP; at 0 HP you die.");
        section("TIPS", "Keep moving. Watch the bright floor rings around saws and hooks. Radar: green squares are generators, red is Addie.");
        DrawPlankButton(ControlsCloseRect(), "CLOSE", 735u, true);
    }
}

// ============================================================================
//  CHARACTER SETUP BOARD - weathered plank inputs, nailed gender toggles
// ============================================================================

static Rectangle SetupNameRect() { return UR(62, 84, 528, 70); }
static Rectangle SetupBestRect() { return UR(62, 258, 528, 70); }
static Rectangle SetupGenderRect(int k) { return UR(62.0f + (float)k * 177.0f, 198.0f, 165.0f, 46.0f); }
static Rectangle SetupOptRect(int k) { return UR(650, 156.0f + (float)k * 82.0f, 566, 70); }
static Rectangle SetupRosterRect() { return UR(62, 342, 528, 148); }
static Rectangle SetupStartRect() { return UR(62, 586, 346, 74); }
static Rectangle SetupBackRect() { return UR(424, 596, 166, 56); }
static Rectangle SetupInfoRect() { return UR(650, 404, 566, 134); }
static Rectangle SetupStatusRect() { return UR(650, 550, 566, 104); }

static const char *FIELD_LABELS[5] = {
    "YOUR NAME",
    "BEST FRIEND (SITS NEXT TO YOU)",
    "FRIEND 2 (OPTIONAL)",
    "FRIEND 3 (OPTIONAL)",
    "FRIEND 4 (OPTIONAL)",
};

static Rectangle SetupFieldRect(int i)
{
    if (i == 0) return SetupNameRect();
    if (i == 1) return SetupBestRect();
    return SetupOptRect(i - 2);
}

static bool ValidNameChar(int ch, const std::string &cur)
{
    if (ch < 32 || ch > 126) return false;
    if (ch == ' ') return !cur.empty() && cur.back() != ' ';
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) return true;
    return ch == '\'' || ch == '-' || ch == '.' || ch == '!' || ch == '_';
}

// Virtual-canvas hitboxes for the setup screen. Mouse coordinates are converted
// to the same 1280x720 virtual space that draws the UI, so clicks always match.
static Vector2 MouseVirtual()
{
    Vector2 m = GetMousePosition();
    float s = fmaxf(gUiS, 0.0001f);
    return Vector2{(m.x - gUiX) / s, (m.y - gUiY) / s};
}
static bool InVirtual(float vx, float vy, float vw, float vh, Vector2 mv)
{
    return mv.x >= vx && mv.x <= vx + vw && mv.y >= vy && mv.y <= vy + vh;
}
static Rectangle SetupNameV() { return Rectangle{62, 84, 528, 70}; }
static Rectangle SetupBestV() { return Rectangle{62, 258, 528, 70}; }
static Rectangle SetupGenderV(int k) { return Rectangle{62.0f + (float)k * 177.0f, 198.0f, 165.0f, 46.0f}; }
static Rectangle SetupOptV(int k) { return Rectangle{650, 156.0f + (float)k * 82.0f, 566, 70}; }
static Rectangle SetupStartV() { return Rectangle{62, 586, 346, 74}; }
static Rectangle SetupBackV() { return Rectangle{424, 596, 166, 56}; }
static Rectangle SetupFieldV(int i)
{
    if (i == 0) return SetupNameV();
    if (i == 1) return SetupBestV();
    return SetupOptV(i - 2);
}

static bool SetupReady()
{
    return !TrimStr(gFields[0]).empty() && gGender >= 0 && gGender <= 2 && !TrimStr(gFields[1]).empty();
}

static void StartTripFromSetup()
{
    if (!SetupReady())
    {
        if (TrimStr(gFields[0]).empty()) gFocusField = 0;
        else if (TrimStr(gFields[1]).empty()) gFocusField = 1;
        else gFocusField = -1;
        gSynth.Kick();
        gSynth.SfxBlip(1);
        return;
    }
    ApplyRoster();
    gFocusField = -1;
    gSynth.Kick();
    gSynth.SfxUiClick();
    InitBusRide();
}

static void UpdateSetupInput()
{
    Vector2 mv = MouseVirtual();
    if (IsKeyPressed(KEY_ESCAPE))
    {
        if (gFocusField >= 0) { gFocusField = -1; gSynth.SfxUiClick(); }
        else { GoTitle(); gSynth.SfxUiClick(); }
        return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        gSynth.Kick();
        int f = -1;
        for (int i = 0; i < 5; i++)
            if (InVirtual(SetupFieldV(i).x, SetupFieldV(i).y, SetupFieldV(i).width, SetupFieldV(i).height, mv)) { f = i; break; }
        if (f >= 0)
        {
            gFocusField = f;
            gSynth.SfxUiClick();
            return;
        }
        for (int k = 0; k < 3; k++)
        {
            Rectangle gr = SetupGenderV(k);
            if (InVirtual(gr.x, gr.y, gr.width, gr.height, mv)) { gGender = k; gFocusField = -1; gSynth.SfxUiClick(); return; }
        }
        if (InVirtual(SetupStartV().x, SetupStartV().y, SetupStartV().width, SetupStartV().height, mv)) { StartTripFromSetup(); return; }
        if (InVirtual(SetupBackV().x, SetupBackV().y, SetupBackV().width, SetupBackV().height, mv)) { GoTitle(); gSynth.SfxUiClick(); return; }
        gFocusField = -1;
    }
    if (gFocusField >= 0 && gFocusField < 5)
    {
        std::string &fld = gFields[gFocusField];
        int ch;
        bool typed = false;
        while ((ch = GetCharPressed()) != 0)
        {
            if (ch == 8 || ch == 127) continue;
            if (ValidNameChar(ch, fld) && fld.size() < 14)
            {
                fld.push_back((char)ch);
                typed = true;
                if ((int)fld.size() % 2 == 0) gSynth.SfxBlip((int)fld.size());
            }
        }
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
        {
            if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && !fld.empty())
            {
                while (!fld.empty() && fld.back() == ' ') fld.pop_back();
                while (!fld.empty() && fld.back() != ' ') fld.pop_back();
            }
            else if (!fld.empty()) fld.pop_back();
            typed = true;
            gSynth.SfxBlip(1);
        }
        if (typed) gSynth.Kick();
    }
    if (IsKeyPressed(KEY_TAB))
    {
        gSynth.Kick();
        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) gFocusField = gFocusField <= 0 ? 4 : gFocusField - 1;
        else gFocusField = (gFocusField + 1) % 5;
        gSynth.SfxUiClick();
    }
    if (IsKeyPressed(KEY_ENTER))
    {
        gSynth.Kick();
        if (gFocusField >= 0 && gFocusField < 4) { gFocusField++; gSynth.SfxUiClick(); }
        else StartTripFromSetup();
    }
}

static void DrawPlankInput(Rectangle r, const std::string &label, const std::string &value, bool focused, unsigned seed)
{
    float s = gUiS;
    DrawWoodPlank(r, seed, s, focused, false, focused ? 1.06f : 0.96f);
    DrawBlockFit(label, Rectangle{r.x + 18.0f * s, r.y + 6.0f * s, r.width - 36.0f * s, 20.0f * s}, 1.95f * s,
                 focused ? Col(240, 224, 198, 255) : Col(204, 184, 154, 255), Color{0, 0, 0, 0}, 0.0f, 4.0f * s, Color{0, 0, 0, 0}, 0.0f, 0.92f);
    Rectangle in = Rectangle{r.x + 14.0f * s, r.y + 28.0f * s, r.width - 28.0f * s, r.height - 39.0f * s};
    DrawRectangleRec(in, Col(30, 23, 17, 225));
    // subtle grain lines inside the writing area, no border
    DrawRectangleRec(Rectangle{in.x + 4.0f * s, in.y + in.height * 0.42f, in.width - 8.0f * s, 1.0f * s}, Color{96, 74, 52, 55});
    DrawRectangleRec(Rectangle{in.x + 4.0f * s, in.y + in.height * 0.78f, in.width - 8.0f * s, 1.0f * s}, Color{96, 74, 52, 45});
    float fs = 22.0f * s;
    float ty = in.y + (in.height - fs * 1.20f) * 0.5f - 1.0f * s;
    Color tc = value.empty() ? Col(160, 142, 120, 255) : Col(238, 228, 208, 255);
    std::string shown = value.empty() ? "(type a name)" : value;
    DrawTextEx(GetFontDefault(), shown.c_str(), Vector2{in.x + 12.0f * s, ty}, fs, 1.0f, tc);
    if (focused && fmodf(gTime, 0.86f) < 0.56f)
    {
        float cw = value.empty() ? 0.0f : BodyWidth(value, fs, 1.0f);
        DrawRectangle((int)(in.x + 12.0f * s + cw + 1.0f * s), (int)(in.y + 6.0f * s), (int)fmaxf(2.0f, 3.0f * s), (int)(in.height - 12.0f * s), Col(228, 212, 184, 255));
    }
}

static std::string PreviewRosterName(int idx)
{
    if (idx == 2) return TrimStr(gFields[1]).empty() ? "(best friend)" : TrimStr(gFields[1]);
    int fi = idx - 1; // idx3 -> gFields[2], idx4 -> gFields[3], idx5 -> gFields[4]
    if (fi >= 2 && fi <= 4)
    {
        std::string v = TrimStr(gFields[fi]);
        return v.empty() ? "(auto)" : v;
    }
    return "(auto)";
}

static void DrawSetupScreen()
{
    float s = gUiS;
    DrawRectangle(0, 0, (int)gW, (int)gH, Color{0, 0, 0, 104});

    // header sign
    Rectangle head = UR(52, 14, 620, 58);
    DrawMetalSign(head, 701u, s, 0.96f);
    DrawBlockFit("FIELD TRIP PERMISSION SLIP", head, 3.5f * s, Col(236, 220, 192, 255), Color{0, 0, 0, 0}, 0.0f, 40.0f * s, Color{0, 0, 0, 0}, 0.0f, 0.94f);
    DrawBlockRight("ADDIE'S SLAUGHTERHOUSE", gW - 28.0f * s, 24.0f * s, 2.55f * s, Col(242, 214, 178, 245), Color{0, 0, 0, 150}, 1.4f * s);
    DrawBlockRight("BUS 14  /  SONOMA COUNTY UNIFIED", gW - 28.0f * s, 52.0f * s, 1.8f * s, Col(214, 190, 158, 220), Color{0, 0, 0, 140}, 1.2f * s);

    // left column: name, gender, best friend, roster
    DrawPlankInput(SetupNameRect(), FIELD_LABELS[0], gFields[0], gFocusField == 0, 801u);
    DrawBlockRaw("I AM:", gUiX + 64.0f * s, gUiY + 166.0f * s, 2.6f * s, Col(236, 222, 198, 255), Color{0, 0, 0, 150}, 1.4f * s);
    for (int k = 0; k < 3; k++)
    {
        Rectangle gr = SetupGenderRect(k);
        DrawPlankButton(gr, GENDER_LABELS[k], 810u + (unsigned)k, true, gGender == k ? 1.08f : 0.90f);
        if (gGender == k)
            DrawRectangle((int)(gr.x + 18.0f * s), (int)(gr.y + gr.height - 8.0f * s), (int)(34.0f * s), (int)(2.0f * s), Col(230, 210, 178, 165));
    }
    DrawPlankInput(SetupBestRect(), FIELD_LABELS[1], gFields[1], gFocusField == 1, 802u);

    // roster preview board
    Rectangle rb = SetupRosterRect();
    DrawMetalSign(rb, 821u, s, 0.88f);
    DrawBlockRaw("CLASS ROSTER", rb.x + 22.0f * s, rb.y + 12.0f * s, 2.15f * s, Col(236, 220, 192, 255), Color{0, 0, 0, 0}, 0.0f);
    DrawBlockRight("8 STUDENTS + MR. BARNABY", rb.x + rb.width - 22.0f * s, rb.y + 14.0f * s, 1.72f * s, Col(224, 208, 184, 230), Color{0, 0, 0, 0}, 0.0f);
    DrawRectangleRec(Rectangle{rb.x + 18.0f * s, rb.y + 36.0f * s, rb.width - 36.0f * s, rb.height - 50.0f * s}, Color{26, 20, 15, 210});
    float nfs = 17.0f * s, nlh = 22.0f * s;
    for (int c = 0; c < 2; c++)
    {
        for (int r = 0; r < 4; r++)
        {
            int idx = 2 + c * 4 + r;
            std::string nm = PreviewRosterName(idx);
            bool autoFill = (nm == "(auto)");
            char line[64];
            snprintf(line, sizeof(line), "%d. %s%s", idx - 1, nm.c_str(), idx == 2 ? "  [BEST]" : "");
            float lx = rb.x + 30.0f * s + (float)c * (rb.width * 0.5f - 10.0f * s);
            float ly = rb.y + 43.0f * s + (float)r * nlh;
            DrawTextEx(GetFontDefault(), line, Vector2{lx, ly}, nfs, 0.8f, autoFill ? Col(156, 144, 124, 255) : (idx == 2 ? Col(238, 220, 188, 255) : Col(224, 210, 186, 255)));
        }
    }

    // start and back
    bool ready = SetupReady();
    DrawPlankButton(SetupStartRect(), "START FIELD TRIP", 831u, ready, ready ? 1.04f : 0.72f);
    DrawPlankButton(SetupBackRect(), "BACK TO TITLE", 832u, true, 0.88f);
    if (ready)
    {
        DrawBodyOutlined("CLICK A BOARD TO TYPE  /  TAB NEXT FIELD  /  ENTER START", 64.0f * s + gUiX, 672.0f * s + gUiY, 15.5f * s, Col(224, 208, 182, 240), Color{0, 0, 0, 170}, 1.1f * s, 0.9f);
    }
    else
    {
        const char *need = "TYPE YOUR NAME TO START";
        if (!TrimStr(gFields[0]).empty() && gGender < 0) need = "PICK I AM: MALE, FEMALE OR OTHER TO START";
        else if (!TrimStr(gFields[0]).empty() && TrimStr(gFields[1]).empty()) need = "TYPE YOUR BEST FRIEND'S NAME TO START";
        DrawBodyOutlined(need, 64.0f * s + gUiX, 672.0f * s + gUiY, 15.5f * s, Col(244, 204, 138, 248), Color{0, 0, 0, 190}, 1.1f * s, 0.9f);
    }

    // right column: optional friends
    DrawSignHeader(UR(650, 82, 566, 58), "OPTIONAL FRIENDS - UP TO THREE", 841u, 2.7f * s);
    for (int k = 0; k < 3; k++)
        DrawPlankInput(SetupOptRect(k), FIELD_LABELS[2 + k], gFields[2 + k], gFocusField == 2 + k, 803u + (unsigned)k);

    Rectangle info = SetupInfoRect();
    DrawMetalSign(info, 851u, s, 0.82f);
    DrawRectangleRec(Rectangle{info.x + 18.0f * s, info.y + 16.0f * s, info.width - 36.0f * s, info.height - 32.0f * s}, Color{14, 12, 11, 195});
    DrawBlockRaw("HOW THE TRIP WORKS", info.x + 30.0f * s, info.y + 8.0f * s, 1.9f * s, Col(236, 220, 192, 255), Color{0, 0, 0, 0}, 0.0f);
    DrawWrappedLeft("Empty friend seats get randomized names from the class roster. Every classmate has a personality (curious, scared, class-clown, oblivious) and remembers how you talk to them. Bond with them before the tour reaches the barn.", info.x + 30.0f * s, info.y + 34.0f * s, 15.5f * s, info.width - 60.0f * s, 19.0f * s, Col(234, 224, 204, 255), 0.8f);

    Rectangle st = SetupStatusRect();
    DrawMetalSign(st, 861u, s, 0.76f);
    DrawRectangleRec(Rectangle{st.x + 18.0f * s, st.y + 14.0f * s, st.width - 36.0f * s, st.height - 28.0f * s}, Color{14, 12, 11, 195});
    int loaded = 0;
    for (int i = 0; i < 10; i++) if (gChars[i].hasRaw) loaded++;
    char sb[80];
    snprintf(sb, sizeof(sb), "SPRITE FILES: %d LOADED  /  %d MISSING FRAMES", loaded, 10 - loaded);
    DrawBlockRaw(sb, st.x + 30.0f * s, st.y + 9.0f * s, 1.65f * s, Col(236, 220, 192, 255), Color{0, 0, 0, 0}, 0.0f);
    DrawWrappedLeft("assets/addie.png, teacher.png, phone_kid.png and classmate1..7.png load at startup. If a file is missing, only a white-bordered transparent frame with MISSING: assets/filename.png is shown.", st.x + 30.0f * s, st.y + 31.0f * s, 14.5f * s, st.width - 60.0f * s, 18.0f * s, Col(224, 214, 194, 255), 0.8f);
}

// ============================================================================
//  DEATH SCREEN ("FATALISIZED"), VICTORY SCREEN, MASTER UI RENDER, MAIN LOOP
// ============================================================================

static void DrawDeathScreen()
{
    float s = gUiS;
    float t = gDeathTimer;
    int oa = (int)(Clamp01(t / 1.1f) * 122.0f);
    DrawRectangle(0, 0, (int)gW, (int)gH, Color{28, 0, 0, (unsigned char)oa});
    // subtle horizontal hard-edged bleed bars (no gradients, no rounded shapes)
    DrawRectangle(0, 0, (int)gW, (int)(34.0f * s), Color{0, 0, 0, (unsigned char)(oa + 40)});
    DrawRectangle(0, (int)gH - (int)(34.0f * s), (int)gW, (int)(34.0f * s), Color{0, 0, 0, (unsigned char)(oa + 40)});

    float appear = t - 0.52f;
    if (appear > 0.0f)
    {
        float sk = Clamp01(appear / 0.24f);
        float wide = 1.0f + 1.15f * (1.0f - sk) * (1.0f - sk);
        float buzz = (1.0f - sk) * 16.0f * s;
        float px = 16.3f * s * wide;
        float gap = 15.0f * s * wide;
        std::string word = "FATALISIZED";
        float w = BlockWidth(word, px, gap);
        float cx = gUiX + gW * 0.5f + sinf(t * 58.0f) * buzz + sinf(gTime * 43.0f) * 1.3f * s;
        float cy = gUiY + 232.0f * s + cosf(t * 67.0f) * buzz * 0.45f;
        DrawBlockRaw(word, cx - w * 0.5f, cy - 3.5f * px, px, Col(236, 224, 198, 255), Color{6, 4, 4, 255}, 5.8f * s * (1.0f + 0.4f * (1.0f - sk)), Col(104, 17, 12, 242), 5.5f * s, gap);
        // hard blood-red backing bars behind the letters
        DrawRectangle((int)(cx - w * 0.5f - 18.0f * s), (int)(cy - 1.0f * s), (int)(w + 36.0f * s), (int)(5.0f * s), Col(136, 22, 16, 215));
        DrawRectangle((int)(cx - w * 0.5f - 18.0f * s), (int)(cy - 1.0f * s) - (int)(5.0f * s), (int)(w * 0.27f), (int)(5.0f * s), Col(205, 64, 44, 200));
    }
    if (t > 0.94f)
    {
        std::string cause = "CAUSE OF DEATH: " + UpperStr(gDeathCause);
        float px = 3.15f * s;
        float w = BlockWidth(cause, px);
        float maxW = 1120.0f * s;
        if (w > maxW) { px *= maxW / w; w = BlockWidth(cause, px); }
        float cx = gUiX + gW * 0.5f;
        DrawBlockRaw(cause, cx - w * 0.5f, gUiY + 344.0f * s, px, Col(255, 196, 108, 255), Color{8, 6, 5, 255}, 3.0f * s, Col(36, 8, 6, 210), 2.5f * s);
        DrawBlockRaw("THE SLAUGHTERHOUSE CLAIMS ANOTHER", cx - BlockWidth("THE SLAUGHTERHOUSE CLAIMS ANOTHER", 2.15f * s) * 0.5f, gUiY + 392.0f * s, 2.15f * s, Col(212, 186, 164, 228), Color{8, 6, 5, 255}, 2.2f * s);
    }
    if (t > 1.15f)
    {
        DrawPlankButton(DeathBtnRespawn(), "RESPAWN", 901u, true, 1.05f);
        DrawPlankButton(DeathBtnQuit(), "QUIT TO TITLE", 902u, true, 0.84f);
        DrawBlockRaw("[R] RESPAWN  /  [ESC] TITLE", gUiX + gW * 0.5f - BlockWidth("[R] RESPAWN  /  [ESC] TITLE", 1.95f * s) * 0.5f, gUiY + 648.0f * s, 1.95f * s, Col(214, 196, 168, 210), Color{0, 0, 0, 235}, 2.0f * s);
    }
}

static void DrawEscapeOverlay()
{
    float s = gUiS;
    if (gEscapePhase == 0)
    {
        DrawPromptStrip("STEAL THE SCHOOL BUS AND DRIVE TO TOWN", 18.0f, Col(244, 232, 212, 245));
        if (gEscapeCanEnter) DrawPromptStrip("[F] ENTER THE SCHOOL BUS", 650.0f, Col(255, 224, 132, 250));
        else DrawPromptStrip("WALK TO THE SCHOOL BUS", 650.0f, Col(240, 228, 208, 235));
    }
    else
    {
        if (gEscapePhase == 2) DrawPromptStrip("YOU MADE IT TO TOWN", 18.0f, Col(244, 232, 212, 245));
        else DrawPromptStrip("STEAL THE SCHOOL BUS AND DRIVE TO TOWN", 18.0f, Col(244, 232, 212, 245));
        char sp[48], td[48], st[64];
        float mph = fabsf(gBusDriveSpeed) * 2.23694f;
        if (mph > 120.0f) mph = 120.0f;
        snprintf(sp, sizeof(sp), "SPEED %d MPH", (int)roundf(mph));
        DrawBlockRaw(sp, gUiX + 24.0f * s, gUiY + 72.0f * s, 2.7f * s, Col(240, 228, 208, 235), Col(20, 14, 10, 210), 2.0f * s);
        Color hpCol = (gBusHp > 60.0f) ? Col(196, 210, 178, 235) : ((gBusHp > 25.0f) ? Col(246, 206, 120, 238) : Col(246, 120, 96, 240));
        snprintf(st, sizeof(st), "TOP 120 MPH  BUS %d%%", (int)ceilf(gBusHp));
        DrawBlockRaw(st, gUiX + 26.0f * s, gUiY + 108.0f * s, 1.85f * s, hpCol, Col(20, 14, 10, 200), 1.6f * s);
        float frac = ClampF((gBusX - BUS_PARKED.x) / (ESC_TOWN_X - BUS_PARKED.x), 0.0f, 1.0f);
        float miles = (1.0f - frac) * ESC_TOTAL_MI;
        if (miles < 0.05f) miles = 0.0f;
        snprintf(td, sizeof(td), "TOWN %.1f MI", miles);
        float tw = BlockWidth(td, 2.7f * s);
        Color tcol = (gEscapePhase == 2) ? Col(146, 206, 128, 240) : Col(240, 228, 208, 235);
        DrawBlockRaw(td, gUiX + gW - 24.0f * s - tw, gUiY + 72.0f * s, 2.7f * s, tcol, Col(20, 14, 10, 210), 2.0f * s);
        // Route map strip: 20 miles at the start, TOWN at the right end, with the bus marker.
        {
            float bx0 = gUiX + gW * 0.5f - 200.0f * s, bx1 = gUiX + gW * 0.5f + 200.0f * s;
            float by = gUiY + 86.0f * s;
            DrawRectangle((int)(bx0 - 5.0f * s), (int)(by - 5.0f * s), (int)((bx1 - bx0) + 10.0f * s), (int)(20.0f * s), Col(20, 14, 10, 205));
            DrawRectangle((int)bx0, (int)by, (int)(bx1 - bx0), (int)(10.0f * s), Col(78, 64, 50, 230));
            DrawRectangle((int)bx0, (int)by, (int)((bx1 - bx0) * frac), (int)(10.0f * s), Col(214, 186, 124, 235));
            for (int k = 1; k < 4; k++)
                DrawRectangle((int)(bx0 + (bx1 - bx0) * (float)k * 0.25f) - (int)(1.0f * s), (int)by, (int)(2.0f * s), (int)(10.0f * s), Col(40, 32, 24, 220));
            float mkx = bx0 + (bx1 - bx0) * frac;
            DrawRectangle((int)(mkx - 5.0f * s), (int)(by - 4.0f * s), (int)(10.0f * s), (int)(18.0f * s), Col(246, 232, 206, 250));
            DrawBlockRaw("20 MI", bx0 - 5.0f * s, by + 13.0f * s, 1.55f * s, Col(214, 198, 170, 225), Color{0, 0, 0, 0}, 0.0f);
            float townW = BlockWidth("TOWN", 1.55f * s);
            DrawBlockRaw("TOWN", bx1 + 5.0f * s - townW, by + 13.0f * s, 1.55f * s, Col(214, 198, 170, 225), Color{0, 0, 0, 0}, 0.0f);
        }
        if (gBusWrecked)
        {
            const char *wt = "BUS WRECKED - PRESS R TO RESTART THE DRIVE";
            float wpx = 3.2f * s, ww = BlockWidth(wt, wpx);
            DrawBlockRaw(wt, gUiX + gW * 0.5f - ww * 0.5f, gUiY + 300.0f * s, wpx, Col(255, 128, 100, 255), Col(22, 8, 6, 235), 2.6f * s);
        }
        if (gEscapePhase == 1) DrawPromptStrip("W / S DRIVE / A / D STEER / SPACE BRAKE", 650.0f, Col(226, 208, 178, 235));
    }
    if (gEscapeFade > 0.001f)
    {
        float a = SmoothStep(0.0f, 1.0f, gEscapeFade);
        DrawRectangle(0, 0, (int)gW, (int)gH, Color{255, 255, 255, (unsigned char)(255.0f * a)});
    }
}

static void DrawWinScreen()
{
    float s = gUiS;
    float t = gWinTimer;
    // The ending fades to pure white: bright, calm, no dark overlay.
    DrawRectangle(0, 0, (int)gW, (int)gH, Color{250, 247, 240, 255});
    DrawRectangle(0, 0, (int)gW, (int)(18.0f * s), Color{226, 214, 196, 255});
    DrawRectangle(0, (int)gH - (int)(18.0f * s), (int)gW, (int)(18.0f * s), Color{226, 214, 196, 255});
    float alpha = Clamp01(t / 0.45f);
    if (alpha <= 0.0f) return;
    unsigned char a = (unsigned char)(255.0f * alpha);
    float cx = gUiX + gW * 0.5f;
    auto centered = [&](const std::string &text, float y, float px, Color fill, Color outline, float outlinePx, float gap = 0.0f)
    {
        float w = BlockWidth(text, px, gap);
        if (w > 1140.0f * s) { px *= (1140.0f * s) / w; gap *= (1140.0f * s) / w; w = BlockWidth(text, px, gap); }
        fill.a = a; outline.a = (unsigned char)((int)outline.a * alpha);
        DrawBlockRaw(text, cx - w * 0.5f, gUiY + y * s, px, fill, outline, outlinePx, Color{0, 0, 0, 0}, 0.0f, gap);
    };
    centered("YOU SURVIVED", 108.0f, 11.8f * s, Col(128, 28, 22, 255), Col(250, 247, 240, 255), 3.5f * s, 11.0f * s);
    centered("ADDIE'S SLAUGHTERHOUSE IS QUIET.", 232.0f, 3.2f * s, Col(58, 36, 26, 255), Color{0, 0, 0, 0}, 0.0f);
    centered("YOU STOLE THE SCHOOL BUS AND DROVE IT TO TOWN.", 280.0f, 2.25f * s, Col(98, 64, 44, 255), Color{0, 0, 0, 0}, 0.0f);
    DrawRectangle((int)(cx - 280.0f * s), (int)(gUiY + 326.0f * s), (int)(560.0f * s), (int)(4.0f * s), Col(196, 162, 120, 255));
    DrawRectangle((int)(cx - 280.0f * s), (int)(gUiY + 326.0f * s), (int)(90.0f * s), (int)(4.0f * s), Col(146, 58, 42, 255));
    char line1[96], line2[96], forLine[128];
    snprintf(line1, sizeof(line1), "FRIENDS AVENGED: %d / 8", 8 - FriendsAliveCount());
    snprintf(line2, sizeof(line2), "FRIENDSHIP BOND: %d", gBond);
    snprintf(forLine, sizeof(forLine), "FOR %s. SONOMA COUNTY IS QUIET AGAIN.", UpperStr(gProfile.friendName).c_str());
    centered(line1, 350.0f, 2.9f * s, Col(58, 36, 26, 255), Color{0, 0, 0, 0}, 0.0f);
    centered(line2, 386.0f, 2.9f * s, Col(58, 36, 26, 255), Color{0, 0, 0, 0}, 0.0f);
    centered(forLine, 422.0f, 2.05f * s, Col(106, 74, 52, 255), Color{0, 0, 0, 0}, 0.0f);
    centered("MR. BARNABY IS STILL MISSING.", 452.0f, 2.15f * s, Col(150, 52, 38, 255), Color{0, 0, 0, 0}, 0.0f);
    if (t > 0.9f)
    {
        DrawPlankButton(WinBtnAgain(), "FIGHT AGAIN", 921u, true, 1.02f);
        DrawPlankButton(WinBtnQuit(), "QUIT TO TITLE", 922u, true, 0.84f);
        float hx = cx - BlockWidth("[R] FIGHT AGAIN  /  [ESC] TITLE", 1.95f * s) * 0.5f;
        DrawBlockRaw("[R] FIGHT AGAIN  /  [ESC] TITLE", hx, gUiY + 654.0f * s, 1.95f * s, Col(92, 68, 50, 235), Color{250, 247, 240, 255}, 0.0f);
    }
}

static void RenderUI()
{
    BeginDrawing();
    ClearBackground(BLACK);
    DrawScenePostPass();
    switch (gState)
    {
        case ST_TITLE:
            DrawTitleScreen();
            break;
        case ST_SETUP:
            DrawSetupScreen();
            break;
        case ST_BUS:
        case ST_TOUR:
        case ST_LOCKDOWN:
        case ST_ARENA:
            DrawHUD();
            DrawSubtitles();
            DrawInteractionPrompt();
            DrawDialoguePanel();
            break;
        case ST_DEATH:
            DrawDeathScreen();
            break;
        case ST_ESCAPE:
            DrawEscapeOverlay();
            break;
        case ST_WIN:
            DrawWinScreen();
            break;
        default:
            break;
    }
    EndDrawing();
}

static void MakeSceneTarget()
{
    // Render the world at a capped, PS2-ish internal resolution and upscale with nearest sampling.
    float k = fminf(1.0f, fminf(960.0f / gW, 540.0f / gH));
    int rw = (int)(gW * k + 0.5f);
    int rh = (int)(gH * k + 0.5f);
    if (rw < 64) rw = 64;
    if (rh < 64) rh = 64;
    if (gSceneRT.id != 0) UnloadRenderTexture(gSceneRT);
    gSceneRT = LoadRenderTexture(rw, rh);
    SetTextureFilter(gSceneRT.texture, TEXTURE_FILTER_POINT);
}

static void CleanupGame()
{
    gSynth.Close();
    if (gSceneRT.id != 0) UnloadRenderTexture(gSceneRT);
    if (gSoftTex.id != 0) UnloadTexture(gSoftTex);
    for (int i = 0; i < 10; i++)
    {
        if (gChars[i].hasRaw && gChars[i].raw.id != 0) UnloadTexture(gChars[i].raw);
        if (gChars[i].hasFallback && gChars[i].fallback.id != 0) UnloadRenderTexture(gChars[i].fallback);
        if (gChars[i].display.id != 0) UnloadTexture(gChars[i].display);
    }
    if (gWhiteTex.id != 0) UnloadTexture(gWhiteTex);
    if (gGrassTex.id != 0) UnloadTexture(gGrassTex);
    if (gDirtTex.id != 0) UnloadTexture(gDirtTex);
    if (gWoodTex.id != 0) UnloadTexture(gWoodTex);
    if (gConcreteTex.id != 0) UnloadTexture(gConcreteTex);
    if (gMetalTex.id != 0) UnloadTexture(gMetalTex);
    if (gClothTex.id != 0) UnloadTexture(gClothTex);
    UnloadModel(gChrCube);
    UnloadModel(gChrCyl);
    UnloadModel(gChrSphere);
    UnloadModel(gTerrainModel);
    UnloadModel(gRoadModel);
    UnloadModel(gVegModel);
    UnloadModel(gFarmModel);
    UnloadModel(gRouteModel);
    UnloadModel(gSlaughterModel);
    UnloadModel(gBusModel);
    UnloadModel(gBusWheelModel);
    UnloadModel(gDoorModel);
    UnloadModel(gSawModel);
    UnloadShader(gWorldShader);
}

int main()
{
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(BASE_W, BASE_H, "ADDIE'S SLAUGHTERHOUSE");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    gW = (float)GetScreenWidth();
    gH = (float)GetScreenHeight();
    gUiS = fminf(gW / (float)BASE_W, gH / (float)BASE_H);
    gUiX = (gW - (float)BASE_W * gUiS) * 0.5f;
    gUiY = (gH - (float)BASE_H * gUiS) * 0.5f;

    InitWorldAssets();
    InitCharacters();
    InitParticles();
    InitArenaConstants();
    SetTextureFilter(GetFontDefault().texture, TEXTURE_FILTER_POINT);
    MakeSceneTarget();

    gSynth.Init();
    gWeatherRed = 0.30f;
    gWeatherRain = 0.30f;
    gClockMinutes = 9.0f * 60.0f + 15.0f;
    gBusX = BUS_START_X;
    gState = ST_TITLE;
    EnableCursor();

    while (!gQuitRequested && !WindowShouldClose())
    {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.0f) dt = 0.0f;
        gTime += dt;
        gStateTime += dt;

        float nw = (float)GetScreenWidth(), nh = (float)GetScreenHeight();
        if (nw < 64.0f) nw = 64.0f;
        if (nh < 64.0f) nh = 64.0f;
        if ((int)nw != (int)gW || (int)nh != (int)gH)
        {
            gW = nw; gH = nh;
            MakeSceneTarget();
        }
        gUiS = fminf(gW / (float)BASE_W, gH / (float)BASE_H);
        gUiX = (gW - (float)BASE_W * gUiS) * 0.5f;
        gUiY = (gH - (float)BASE_H * gUiS) * 0.5f;

        switch (gState)
        {
            case ST_TITLE: UpdateTitleInput(); break;
            case ST_SETUP: UpdateSetupInput(); break;
            case ST_BUS: UpdateBus(dt); break;
            case ST_TOUR: UpdateTour(dt); break;
            case ST_ARENA: UpdateArena(dt); break;
            case ST_DEATH: UpdateDeathScreen(dt); break;
            case ST_ESCAPE: UpdateEscape(dt); break;
            case ST_WIN: UpdateWinScreen(dt); break;
            default: break;
        }

        // Keep the mouse captured during play. If the browser released pointer lock (Esc),
        // the next click on the canvas re-acquires it instead of leaving the player stuck with a cursor.
        bool playState = (gState == ST_BUS || gState == ST_TOUR || gState == ST_LOCKDOWN || gState == ST_ARENA || gState == ST_ESCAPE);
        if (playState && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) DisableCursor();

        // story clock
        if (gState == ST_TITLE || gState == ST_SETUP) gClockMinutes = 9.0f * 60.0f + 15.0f;
        else if (gState == ST_LOCKDOWN || gState == ST_ARENA || gState == ST_DEATH || gState == ST_ESCAPE || gState == ST_WIN)
        {
            if (gClockMinutes < 23.0f * 60.0f + 59.0f) gClockMinutes = 23.0f * 60.0f + 59.0f;
        }
        else gClockMinutes += dt * 1.5f;

        UpdateSubs(dt);
        UpdateWeatherAndAudio(dt);
        UpdateCameraAndEnv(dt);
        bool inArenaView = (gState == ST_ARENA || gState == ST_DEATH || gState == ST_WIN);
        if (gState != ST_BUS) UpdateParticles(dt, gCam.position, inArenaView ? FLOOR_Y : 0.0f, inArenaView);
        gWorldTime += dt;
        gSynth.Update();

        RenderWorld(dt);
        RenderUI();
    }

    CleanupGame();
    CloseWindow();
    return 0;
}

