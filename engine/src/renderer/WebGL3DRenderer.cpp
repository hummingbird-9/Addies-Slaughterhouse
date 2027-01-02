// HummingbirdSRC - WebGL2 3D renderer implementation
#include "WebGL3DRenderer.hpp"
#include "../shaders/EmbeddedShaders.hpp"

#include <emscripten.h>
#include <emscripten/html5.h>
#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../loaders/PngDecoder.hpp"

namespace hb {

#ifndef GL_UNMASKED_RENDERER_WEBGL
#define GL_UNMASKED_RENDERER_WEBGL 0x9246
#define GL_UNMASKED_VENDOR_WEBGL 0x9245
#endif

EM_JS(int, hb_query_quality_override, (), {
    try {
        const q = new URLSearchParams(window.location.search).get('quality');
        if (q === 'high') return 1;
        if (q === 'low') return 0;
    } catch (err) {}
    return -1;
});

namespace {

GLuint CompileStage(GLenum type, const char* src, const char* label, const char* stage) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        GLsizei len = 0;
        glGetShaderInfoLog(s, sizeof(log) - 1, &len, log);
        log[len] = 0;
        printf("[hb][shader] %s (%s) compile error:\n%s\n", label, stage, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint LinkProgram(const char* vsSrc, const char* fsSrc, const char* label) {
    GLuint v = CompileStage(GL_VERTEX_SHADER, vsSrc, label, "vertex");
    GLuint f = CompileStage(GL_FRAGMENT_SHADER, fsSrc, label, "fragment");
    if (!v || !f) {
        if (v) glDeleteShader(v);
        if (f) glDeleteShader(f);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        GLsizei len = 0;
        glGetProgramInfoLog(p, sizeof(log) - 1, &len, log);
        log[len] = 0;
        printf("[hb][shader] %s link error:\n%s\n", label, log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

Vec3 SafeUp(const Vec3& dir) {
    return std::fabs(dir.y) > 0.95f ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(0.0f, 1.0f, 0.0f);
}

} // namespace

WebGL3DRenderer::WebGL3DRenderer() = default;

WebGL3DRenderer::~WebGL3DRenderer() {
    Shutdown();
}

bool WebGL3DRenderer::InitContext(const char* canvasSelector) {
    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 2;
    attrs.minorVersion = 0;
    attrs.alpha = EM_FALSE;
    attrs.depth = EM_TRUE;
    attrs.stencil = EM_FALSE;
    attrs.antialias = EM_FALSE;
    attrs.premultipliedAlpha = EM_FALSE;
    attrs.preserveDrawingBuffer = EM_FALSE;
    attrs.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    attrs.failIfMajorPerformanceCaveat = EM_FALSE;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx = emscripten_webgl_create_context(canvasSelector, &attrs);
    if (ctx <= 0) {
        printf("[hb][renderer] failed to create a WebGL2 context (%ld)\n", (long)ctx);
        return false;
    }
    emscripten_webgl_make_context_current(ctx);
    EMSCRIPTEN_RESULT floatExt = emscripten_webgl_enable_extension(ctx, "EXT_color_buffer_float");
    if (floatExt != EMSCRIPTEN_RESULT_SUCCESS) {
        emscripten_webgl_enable_extension(ctx, "EXT_color_buffer_half_float");
    }

    // Identify the GPU (unmasked when the debug extension is available).
    emscripten_webgl_enable_extension(ctx, "WEBGL_debug_renderer_info");
    const char* rendererStr = reinterpret_cast<const char*>(glGetString(GL_UNMASKED_RENDERER_WEBGL));
    if (!rendererStr || !rendererStr[0]) rendererStr = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    if (!rendererStr) rendererStr = "unknown";
    gpuName_ = rendererStr;

    std::string lower = gpuName_;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    bool software = lower.find("swiftshader") != std::string::npos || lower.find("llvmpipe") != std::string::npos ||
                    lower.find("software") != std::string::npos || lower.find("basic render") != std::string::npos ||
                    lower.find("swangle") != std::string::npos;
    int overrideQuality = hb_query_quality_override();
    qualityReduced_ = overrideQuality == 0 ? true : (overrideQuality == 1 ? false : software);

    hdr_ = floatExt == EMSCRIPTEN_RESULT_SUCCESS;
    printf("[hb][renderer] GPU: %s | WebGL2 | HDR=%d | reduced-quality=%d\n", gpuName_.c_str(), hdr_ ? 1 : 0,
           qualityReduced_ ? 1 : 0);
    return true;
}

bool WebGL3DRenderer::InitPrograms() {
    pbrProg_ = LinkProgram(shaders::HB_SHADER_PBR_VERT, shaders::HB_SHADER_PBR_COOK_TORRANCE_FRAG, "pbr_cook_torrance");
    depthProg_ = LinkProgram(shaders::HB_SHADER_DEPTH_VERT, shaders::HB_SHADER_DEPTH_FRAG, "depth");
    ssaoProg_ = LinkProgram(shaders::HB_SHADER_FULLSCREEN_VERT, shaders::HB_SHADER_SSAO_FRAG, "ssao");
    blurProg_ = LinkProgram(shaders::HB_SHADER_FULLSCREEN_VERT, shaders::HB_SHADER_SSAO_BLUR_FRAG, "ssao_blur");
    fogProg_ = LinkProgram(shaders::HB_SHADER_FULLSCREEN_VERT, shaders::HB_SHADER_VOLUMETRIC_FOG_FRAG, "volumetric_fog");
    bloomProg_ = LinkProgram(shaders::HB_SHADER_FULLSCREEN_VERT, shaders::HB_SHADER_BLOOM_FRAG, "bloom");
    postProg_ = LinkProgram(shaders::HB_SHADER_FULLSCREEN_VERT, shaders::HB_SHADER_POST_PROCESS_FRAG, "post_process");
    return pbrProg_ && depthProg_ && ssaoProg_ && blurProg_ && fogProg_ && bloomProg_ && postProg_;
}

bool WebGL3DRenderer::InitFullscreen() {
    glGenVertexArrays(1, &emptyVao_);
    return emptyVao_ != 0;
}

bool WebGL3DRenderer::InitShadowTarget() {
    shadowSize_ = 2048;
    glGenFramebuffers(1, &shadowFbo_);
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize_, shadowSize_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        printf("[hb][renderer] shadow framebuffer incomplete (0x%x)\n", status);
        return false;
    }
    return true;
}

bool WebGL3DRenderer::InitNoiseTexture() {
    uint8_t data[4 * 4 * 4];
    uint32_t state = 0xC0FFEE11u;
    auto rnd = [&state]() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float)(state & 0xFFFFFFu) / (float)0x1000000u;
    };
    for (int i = 0; i < 16; ++i) {
        float x = rnd() * 2.0f - 1.0f, y = rnd() * 2.0f - 1.0f, z = rnd() * 2.0f - 1.0f;
        float len = std::sqrt(x * x + y * y + z * z);
        if (len < 1e-4f) len = 1.0f;
        data[i * 4 + 0] = (uint8_t)((x / len * 0.5f + 0.5f) * 255.0f);
        data[i * 4 + 1] = (uint8_t)((y / len * 0.5f + 0.5f) * 255.0f);
        data[i * 4 + 2] = (uint8_t)((z / len * 0.5f + 0.5f) * 255.0f);
        data[i * 4 + 3] = 255;
    }
    glGenTextures(1, &noiseTex_);
    glBindTexture(GL_TEXTURE_2D, noiseTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    // SSAO hemisphere kernel, deterministic and biased toward the origin.
    uint32_t kstate = 0x1234567u;
    auto krnd = [&kstate]() {
        kstate ^= kstate << 13;
        kstate ^= kstate >> 17;
        kstate ^= kstate << 5;
        return (float)(kstate & 0xFFFFFFu) / (float)0x1000000u;
    };
    for (int i = 0; i < 32; ++i) {
        Vec3 s(krnd() * 2.0f - 1.0f, krnd() * 2.0f - 1.0f, krnd() * 0.95f + 0.05f);
        s = s.Normalized();
        s *= krnd();
        float t = (float)i / 31.0f;
        float scale = Lerp(0.12f, 1.0f, t * t);
        kernel_[i] = s * scale;
    }
    return noiseTex_ != 0;
}

bool WebGL3DRenderer::Init(const char* canvasSelector) {
    if (initialized_) return true;
    if (!InitContext(canvasSelector)) return false;
    if (!InitPrograms()) return false;
    if (!InitFullscreen()) return false;
    if (!InitShadowTarget()) return false;
    if (!InitNoiseTexture()) return false;

    uint8_t white[4] = {255, 255, 255, 255};
    whiteTex_ = CreateTextureRGBA(1, 1, white, false, true, true, false, true);
    uint8_t flatN[4] = {128, 128, 255, 255};
    flatNormalTex_ = CreateTextureRGBA(1, 1, flatN, false, true, true, false, true);
    uint8_t black[4] = {0, 0, 0, 255};
    blackTex_ = CreateTextureRGBA(1, 1, black, false, true, true, false, true);
    roughOneTex_ = CreateTextureRGBA(1, 1, white, false, true, true, false, true);
    initialized_ = true;
    return true;
}

void WebGL3DRenderer::Shutdown() {
    if (!initialized_ && !pbrProg_) return;
    DestroyTargets();
    GLuint progs[] = {pbrProg_, depthProg_, ssaoProg_, blurProg_, fogProg_, bloomProg_, postProg_};
    for (GLuint& p : progs) {
        if (p) glDeleteProgram(p);
        p = 0;
    }
    if (emptyVao_) glDeleteVertexArrays(1, &emptyVao_);
    if (shadowFbo_) glDeleteFramebuffers(1, &shadowFbo_);
    if (shadowTex_) glDeleteTextures(1, &shadowTex_);
    if (noiseTex_) glDeleteTextures(1, &noiseTex_);
    emptyVao_ = shadowFbo_ = shadowTex_ = noiseTex_ = 0;
    for (Texture* t : rawTextures_) {
        if (t) {
            if (t->id) glDeleteTextures(1, &t->id);
            delete t;
        }
    }
    rawTextures_.clear();
    textures_.clear();
    whiteTex_ = flatNormalTex_ = blackTex_ = roughOneTex_ = nullptr;
    uniformCache_.clear();
    initialized_ = false;
}

// ------------------------------------------------------------ Textures ----

Texture* WebGL3DRenderer::AddTexture(Texture* t) {
    rawTextures_.push_back(t);
    return t;
}

Texture* WebGL3DRenderer::CreateTextureRGBA(int width, int height, const uint8_t* rgba, bool srgb, bool repeat,
                                            bool nearestOnly, bool mipmaps, bool clampToEdge) {
    if (width <= 0 || height <= 0 || !rgba) return nullptr;
    Texture* t = new Texture();
    t->width = width;
    t->height = height;
    t->srgb = srgb;
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    GLint internal = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    glTexImage2D(GL_TEXTURE_2D, 0, internal, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    GLint wrap = (clampToEdge || !repeat) ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    if (mipmaps) {
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearestOnly ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearestOnly ? GL_NEAREST : GL_LINEAR);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearestOnly ? GL_NEAREST : GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return AddTexture(t);
}

Texture* WebGL3DRenderer::CreateTextureRGBAFloat(int width, int height, const float* rgba, bool repeat) {
    if (width <= 0 || height <= 0 || !rgba) return nullptr;
    Texture* t = new Texture();
    t->width = width;
    t->height = height;
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, rgba);
    GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return AddTexture(t);
}

Texture* WebGL3DRenderer::CreateSolidTexture(const Vec3& linearColor) {
    uint8_t c[4] = {
        (uint8_t)(Clampf(linearColor.x, 0.0f, 1.0f) * 255.0f),
        (uint8_t)(Clampf(linearColor.y, 0.0f, 1.0f) * 255.0f),
        (uint8_t)(Clampf(linearColor.z, 0.0f, 1.0f) * 255.0f),
        255
    };
    return CreateTextureRGBA(1, 1, c, false, true, true, false, true);
}

Texture* WebGL3DRenderer::LoadTextureFile(const char* path, bool srgb, bool repeat, bool nearest, bool mipmaps,
                                          bool clampToEdge) {
    int w = 0, h = 0;
    std::vector<uint8_t> pixels;
    std::string decodeError;
    if (!PngDecoder::LoadRGBA(path, pixels, w, h, &decodeError)) {
        printf("[hb][renderer] failed to load texture: %s (%s)\n", path, decodeError.c_str());
        return nullptr;
    }
    return CreateTextureRGBA(w, h, pixels.data(), srgb, repeat, nearest, mipmaps, clampToEdge);
}

// -------------------------------------------------------------- Targets ----

void WebGL3DRenderer::DestroyTargets() {
    Target* targets[] = {&sceneTarget_, &aoTarget_, &aoBlurTarget_, &fogTarget_, &bloomA_, &bloomB_};
    for (Target* t : targets) {
        if (t->fbo) glDeleteFramebuffers(1, &t->fbo);
        if (t->color) glDeleteTextures(1, &t->color);
        if (t->depth) glDeleteTextures(1, &t->depth);
        *t = Target();
    }
}

void WebGL3DRenderer::CreateTargets() {
    DestroyTargets();
    if (width_ <= 0 || height_ <= 0) return;
    auto make = [&](Target& t, int w, int h, bool withDepth, bool hdrColor, GLint overrideInternal) {
        t.width = w;
        t.height = h;
        glGenFramebuffers(1, &t.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        glGenTextures(1, &t.color);
        glBindTexture(GL_TEXTURE_2D, t.color);
        GLint internal = overrideInternal ? overrideInternal : ((hdrColor && hdr_) ? GL_RGBA16F : GL_RGBA8);
        if (internal == GL_R8) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
        } else {
            GLenum type = (internal == GL_RGBA16F) ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;
            glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, GL_RGBA, type, nullptr);
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0);
        if (withDepth) {
            glGenTextures(1, &t.depth);
            glBindTexture(GL_TEXTURE_2D, t.depth);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, t.depth, 0);
        }
        GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            printf("[hb][renderer] framebuffer incomplete (0x%x) at %dx%d\n", status, w, h);
        }
    };

    make(sceneTarget_, width_, height_, true, true, 0);
    int aoDivisor = qualityReduced_ ? 3 : 2;
    int aw = std::max(1, width_ / aoDivisor);
    int ah = std::max(1, height_ / aoDivisor);
    make(aoTarget_, aw, ah, false, false, GL_R8);
    make(aoBlurTarget_, aw, ah, false, false, GL_R8);
    make(fogTarget_, width_, height_, false, true, 0);
    int bw = std::max(1, width_ / 2);
    int bh = std::max(1, height_ / 2);
    make(bloomA_, bw, bh, false, true, 0);
    make(bloomB_, bw, bh, false, true, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void WebGL3DRenderer::Resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width == width_ && height == height_ && sceneTarget_.fbo) return;
    width_ = width;
    height_ = height;
    if (initialized_) CreateTargets();
}

// ---------------------------------------------------------- Submission ----

GLint WebGL3DRenderer::UniformLocation(GLuint program, const char* name) {
    std::string key = std::to_string(program) + ":" + name;
    auto it = uniformCache_.find(key);
    if (it != uniformCache_.end()) return it->second;
    GLint loc = glGetUniformLocation(program, name);
    uniformCache_[key] = loc;
    return loc;
}

void WebGL3DRenderer::Begin(const Camera& camera, const RenderSettings& settings) {
    camera_ = camera;
    settings_ = settings;
    items_.clear();
}

void WebGL3DRenderer::Submit(const Mesh& mesh, const Material& material, const Mat4& model, bool castShadow,
                             bool receiveShadow) {
    DrawItem item;
    item.mesh = &mesh;
    item.material = &material;
    item.model = model;
    item.castShadow = castShadow;
    item.receiveShadow = receiveShadow;
    items_.push_back(item);
}

void WebGL3DRenderer::BindTexture(int unit, GLuint tex) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, tex);
}

void WebGL3DRenderer::DrawFullscreen(GLuint fbo, int w, int h) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    stats_.drawCalls++;
}

// --------------------------------------------------------------- Passes ----

void WebGL3DRenderer::RenderShadowPass() {
    if (shadowLightIndex_ < 0) return;
    const Light& light = lights_[shadowLightIndex_];
    Vec3 dir = light.direction.Normalized();
    Mat4 lview, lproj;
    if (light.type == LightType::Spot) {
        float fov = Radians(std::min(light.outerConeDeg * 2.0f + 10.0f, 160.0f));
        lview = Mat4::LookAt(light.position, light.position + dir, SafeUp(dir));
        lproj = Mat4::Perspective(fov, 1.0f, 0.15f, std::max(light.range, 3.0f));
    } else {
        lview = Mat4::LookAt(light.position, light.position + dir, SafeUp(dir));
        lproj = Mat4::Ortho(-12.0f, 12.0f, -12.0f, 12.0f, 0.1f, 45.0f);
    }
    shadowMatrix_ = lproj * lview;

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, shadowSize_, shadowSize_);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.2f, 4.0f);

    glUseProgram(depthProg_);
    glUniformMatrix4fv(UniformLocation(depthProg_, "uLightVP"), 1, GL_FALSE, shadowMatrix_.m);
    for (const DrawItem& item : items_) {
        if (!item.mesh || !item.material || !item.castShadow || item.material->transparent) continue;
        glUniformMatrix4fv(UniformLocation(depthProg_, "uModel"), 1, GL_FALSE, item.model.m);
        item.mesh->Draw();
        stats_.drawCalls++;
        stats_.triangles += item.mesh->IndexCount() / 3;
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}

void WebGL3DRenderer::RenderScenePass() {
    glBindFramebuffer(GL_FRAMEBUFFER, sceneTarget_.fbo);
    glViewport(0, 0, width_, height_);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    GLuint p = pbrProg_;
    glUseProgram(p);
    glUniformMatrix4fv(UniformLocation(p, "uView"), 1, GL_FALSE, view_.m);
    glUniformMatrix4fv(UniformLocation(p, "uProj"), 1, GL_FALSE, proj_.m);
    glUniform3f(UniformLocation(p, "uCamPos"), camera_.position.x, camera_.position.y, camera_.position.z);
    glUniform3f(UniformLocation(p, "uAmbientSky"), settings_.ambientSky.x, settings_.ambientSky.y, settings_.ambientSky.z);
    glUniform3f(UniformLocation(p, "uAmbientGround"), settings_.ambientGround.x, settings_.ambientGround.y,
                settings_.ambientGround.z);
    glUniform1f(UniformLocation(p, "uAmbientIntensity"), settings_.ambientIntensity);

    glUniform1i(UniformLocation(p, "uShadowMap"), 0);
    glUniform1i(UniformLocation(p, "uAlbedoMap"), 1);
    glUniform1i(UniformLocation(p, "uNormalMap"), 2);
    glUniform1i(UniformLocation(p, "uRoughnessMap"), 3);
    glUniform1i(UniformLocation(p, "uEmissiveMap"), 4);
    BindTexture(0, shadowTex_);

    glUniform1i(UniformLocation(p, "uShadowLightIndex"), shadowLightIndex_);
    glUniformMatrix4fv(UniformLocation(p, "uShadowMatrix"), 1, GL_FALSE, shadowMatrix_.m);
    float bias = shadowLightIndex_ >= 0 ? lights_[shadowLightIndex_].shadowBias : 0.0012f;
    glUniform1f(UniformLocation(p, "uShadowBias"), bias);
    glUniform1f(UniformLocation(p, "uShadowTexel"), 1.0f / float(shadowSize_));

    // Dynamic lights (with flicker modulation).
    float time = (float)(emscripten_get_now() * 0.001);
    int count = std::min((int)lights_.size(), 16);
    glUniform1i(UniformLocation(p, "uLightCount"), count);
    for (int i = 0; i < count; ++i) {
        const Light& l = lights_[i];
        std::string base = "uLights[" + std::to_string(i) + "].";
        float intensity = l.intensity;
        if (l.flickerAmount > 0.0f) {
            float n1 = std::sin(time * l.flickerSpeed * 11.3f + l.flickerPhase);
            float n2 = std::sin(time * l.flickerSpeed * 27.7f + l.flickerPhase * 2.7f);
            float n3 = std::sin(time * l.flickerSpeed * 4.1f + l.flickerPhase * 0.6f);
            float f = 1.0f - l.flickerAmount * Clampf(0.5f + 0.33f * (n1 + n2 * 0.6f + n3 * 0.5f), 0.0f, 1.0f);
            intensity *= f;
        }
        Vec3 dir = l.direction.Normalized();
        glUniform1i(UniformLocation(p, (base + "type").c_str()), (int)l.type);
        glUniform3f(UniformLocation(p, (base + "color").c_str()), l.color.x, l.color.y, l.color.z);
        glUniform1f(UniformLocation(p, (base + "intensity").c_str()), intensity);
        glUniform3f(UniformLocation(p, (base + "position").c_str()), l.position.x, l.position.y, l.position.z);
        glUniform1f(UniformLocation(p, (base + "range").c_str()), l.range);
        glUniform3f(UniformLocation(p, (base + "direction").c_str()), dir.x, dir.y, dir.z);
        float inner = std::cos(Radians(Clampf(l.innerConeDeg, 1.0f, 85.0f)));
        float outer = std::cos(Radians(Clampf(l.outerConeDeg, l.innerConeDeg + 1.0f, 89.0f)));
        glUniform1f(UniformLocation(p, (base + "innerCos").c_str()), inner);
        glUniform1f(UniformLocation(p, (base + "outerCos").c_str()), outer);
    }

    auto drawItem = [&](const DrawItem& item) {
        const Material& m = *item.material;
        glUniformMatrix4fv(UniformLocation(p, "uModel"), 1, GL_FALSE, item.model.m);
        glUniform2f(UniformLocation(p, "uUVScale"), m.uvScale.x, m.uvScale.y);
        glUniform3f(UniformLocation(p, "uBaseColor"), m.baseColor.x, m.baseColor.y, m.baseColor.z);
        glUniform1f(UniformLocation(p, "uRoughness"), m.roughness);
        glUniform1f(UniformLocation(p, "uMetallic"), m.metallic);
        glUniform3f(UniformLocation(p, "uEmissive"), m.emissiveColor.x * m.emissiveStrength,
                    m.emissiveColor.y * m.emissiveStrength, m.emissiveColor.z * m.emissiveStrength);
        glUniform1f(UniformLocation(p, "uAlpha"), m.alpha);
        glUniform1i(UniformLocation(p, "uUseVertexColors"), m.useVertexColors ? 1 : 0);
        glUniform1i(UniformLocation(p, "uHasAlbedo"), m.albedo ? 1 : 0);
        glUniform1i(UniformLocation(p, "uHasNormalMap"), m.normalMap ? 1 : 0);
        glUniform1i(UniformLocation(p, "uHasRoughnessMap"), m.roughnessMap ? 1 : 0);
        glUniform1i(UniformLocation(p, "uHasEmissiveMap"), m.emissiveMap ? 1 : 0);
        BindTexture(1, m.albedo ? m.albedo->id : whiteTex_->id);
        BindTexture(2, m.normalMap ? m.normalMap->id : flatNormalTex_->id);
        BindTexture(3, m.roughnessMap ? m.roughnessMap->id : roughOneTex_->id);
        BindTexture(4, m.emissiveMap ? m.emissiveMap->id : blackTex_->id);
        if (m.doubleSided) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
        item.mesh->Draw();
        stats_.drawCalls++;
        stats_.triangles += item.mesh->IndexCount() / 3;
    };

    for (const DrawItem& item : items_) {
        if (!item.mesh || !item.material || item.material->transparent) continue;
        drawItem(item);
    }
    // Transparent pass (blood decals and similar), drawn back-to-front-ish.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (const DrawItem& item : items_) {
        if (!item.mesh || !item.material || !item.material->transparent) continue;
        drawItem(item);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void WebGL3DRenderer::RenderSSAOPass() {
    if (!settings_.ssaoEnabled) return;
    GLuint p = ssaoProg_;
    glUseProgram(p);
    BindTexture(0, sceneTarget_.depth);
    BindTexture(1, noiseTex_);
    glUniform1i(UniformLocation(p, "uDepth"), 0);
    glUniform1i(UniformLocation(p, "uNoise"), 1);
    glUniformMatrix4fv(UniformLocation(p, "uProj"), 1, GL_FALSE, proj_.m);
    glUniformMatrix4fv(UniformLocation(p, "uInvProj"), 1, GL_FALSE, invProj_.m);
    glUniform2f(UniformLocation(p, "uNoiseScale"), float(aoTarget_.width) / 4.0f, float(aoTarget_.height) / 4.0f);
    glUniform1f(UniformLocation(p, "uRadius"), settings_.aoRadius);
    glUniform1f(UniformLocation(p, "uBias"), settings_.aoBias);
    glUniform1f(UniformLocation(p, "uIntensity"), settings_.aoIntensity);
    glUniform1i(UniformLocation(p, "uSamples"), qualityReduced_ ? 12 : 32);
    glUniform3fv(UniformLocation(p, "uKernel[0]"), 32, &kernel_[0].x);
    DrawFullscreen(aoTarget_.fbo, aoTarget_.width, aoTarget_.height);

    GLuint b = blurProg_;
    glUseProgram(b);
    BindTexture(0, aoTarget_.color);
    BindTexture(1, sceneTarget_.depth);
    glUniform1i(UniformLocation(b, "uAO"), 0);
    glUniform1i(UniformLocation(b, "uDepth"), 1);
    glUniform2f(UniformLocation(b, "uTexel"), 1.0f / float(aoTarget_.width), 1.0f / float(aoTarget_.height));
    DrawFullscreen(aoBlurTarget_.fbo, aoBlurTarget_.width, aoBlurTarget_.height);
}

void WebGL3DRenderer::RenderFogPass() {
    GLuint p = fogProg_;
    glUseProgram(p);
    BindTexture(0, sceneTarget_.color);
    BindTexture(1, sceneTarget_.depth);
    BindTexture(2, settings_.ssaoEnabled ? aoBlurTarget_.color : whiteTex_->id);
    glUniform1i(UniformLocation(p, "uScene"), 0);
    glUniform1i(UniformLocation(p, "uDepth"), 1);
    glUniform1i(UniformLocation(p, "uAO"), 2);
    glUniformMatrix4fv(UniformLocation(p, "uInvProj"), 1, GL_FALSE, invProj_.m);
    glUniformMatrix4fv(UniformLocation(p, "uInvView"), 1, GL_FALSE, invView_.m);
    glUniform3f(UniformLocation(p, "uCamPos"), camera_.position.x, camera_.position.y, camera_.position.z);
    glUniform1f(UniformLocation(p, "uFogDensity"), settings_.fogDensity);
    glUniform1f(UniformLocation(p, "uFogHeight"), settings_.fogHeightFalloff);
    glUniform1f(UniformLocation(p, "uFogGroundY"), settings_.fogGroundY);
    glUniform3f(UniformLocation(p, "uFogColor"), settings_.fogColor.x, settings_.fogColor.y, settings_.fogColor.z);
    glUniform3f(UniformLocation(p, "uFogLightColor"), settings_.fogLightColor.x, settings_.fogLightColor.y,
                settings_.fogLightColor.z);
    glUniform3f(UniformLocation(p, "uFogLightDir"), settings_.fogLightDir.x, settings_.fogLightDir.y,
                settings_.fogLightDir.z);
    glUniform1f(UniformLocation(p, "uFogScatterPower"), settings_.fogScatterPower);
    glUniform1f(UniformLocation(p, "uAoStrength"), settings_.ssaoEnabled ? settings_.aoStrength : 0.0f);
    int steps = qualityReduced_ ? std::min(settings_.fogSteps, 12) : settings_.fogSteps;
    glUniform1i(UniformLocation(p, "uFogSteps"), std::max(1, std::min(steps, 32)));
    glUniform1i(UniformLocation(p, "uFogEnabled"), (settings_.fogEnabled && settings_.fogDensity > 0.0f) ? 1 : 0);
    DrawFullscreen(fogTarget_.fbo, width_, height_);
}

void WebGL3DRenderer::RenderBloomPass() {
    if (!settings_.bloomEnabled) return;
    GLuint p = bloomProg_;
    glUseProgram(p);
    glUniform1i(UniformLocation(p, "uSource"), 0);

    // Prefilter bright areas.
    BindTexture(0, fogTarget_.color);
    glUniform1i(UniformLocation(p, "uMode"), 0);
    glUniform1f(UniformLocation(p, "uThreshold"), settings_.bloomThreshold);
    glUniform2f(UniformLocation(p, "uDirection"), 1.0f, 0.0f);
    glUniform2f(UniformLocation(p, "uTexel"), 1.0f / float(bloomA_.width), 1.0f / float(bloomA_.height));
    DrawFullscreen(bloomA_.fbo, bloomA_.width, bloomA_.height);

    glUniform1i(UniformLocation(p, "uMode"), 1);
    int iterations = qualityReduced_ ? 1 : 2;
    for (int k = 0; k < iterations; ++k) {
        BindTexture(0, bloomA_.color);
        glUniform2f(UniformLocation(p, "uTexel"), 1.0f / float(bloomA_.width), 1.0f / float(bloomA_.height));
        glUniform2f(UniformLocation(p, "uDirection"), 1.0f, 0.0f);
        DrawFullscreen(bloomB_.fbo, bloomB_.width, bloomB_.height);

        BindTexture(0, bloomB_.color);
        glUniform2f(UniformLocation(p, "uTexel"), 1.0f / float(bloomB_.width), 1.0f / float(bloomB_.height));
        glUniform2f(UniformLocation(p, "uDirection"), 0.0f, 1.0f);
        DrawFullscreen(bloomA_.fbo, bloomA_.width, bloomA_.height);
    }
}

void WebGL3DRenderer::RenderPostPass() {
    GLuint p = postProg_;
    glUseProgram(p);
    BindTexture(0, fogTarget_.color);
    BindTexture(1, settings_.bloomEnabled ? bloomA_.color : blackTex_->id);
    glUniform1i(UniformLocation(p, "uScene"), 0);
    glUniform1i(UniformLocation(p, "uBloom"), 1);
    glUniform1f(UniformLocation(p, "uExposure"), settings_.exposure);
    glUniform1f(UniformLocation(p, "uBloomStrength"), settings_.bloomEnabled ? settings_.bloomStrength : 0.0f);
    glUniform1f(UniformLocation(p, "uVignette"), settings_.vignetteEnabled ? settings_.vignette : 0.0f);
    glUniform1f(UniformLocation(p, "uTime"), (float)(emscripten_get_now() * 0.001));
    DrawFullscreen(0, width_, height_);
}

void WebGL3DRenderer::RenderFrame() {
    if (!initialized_ || width_ <= 0 || height_ <= 0) return;
    if (!sceneTarget_.fbo) CreateTargets();
    if (!sceneTarget_.fbo) return;
    stats_ = RenderStats();

    float aspect = float(width_) / float(height_);
    view_ = camera_.View();
    proj_ = camera_.Projection(aspect);
    invProj_ = Mat4::Inverse(proj_);
    invView_ = Mat4::Inverse(view_);

    shadowLightIndex_ = -1;
    for (int i = 0; i < (int)lights_.size() && i < 16; ++i) {
        if (lights_[i].castShadow) {
            shadowLightIndex_ = i;
            break;
        }
    }
    shadowMatrix_ = Mat4::Identity();

    RenderShadowPass();
    RenderScenePass();
    RenderSSAOPass();
    RenderFogPass();
    RenderBloomPass();
    RenderPostPass();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
}

} // namespace hb
