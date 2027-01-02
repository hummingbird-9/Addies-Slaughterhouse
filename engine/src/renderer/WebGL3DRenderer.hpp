// HummingbirdSRC - WebGL2 3D renderer
// Full-screen HDR forward renderer with PBR (Cook-Torrance), a 2048x2048
// PCF-soft shadow map, SSAO, volumetric fog, bloom and ACES post-processing.
#pragma once
#include "Types.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace hb {

class WebGL3DRenderer {
public:
    WebGL3DRenderer();
    ~WebGL3DRenderer();

    WebGL3DRenderer(const WebGL3DRenderer&) = delete;
    WebGL3DRenderer& operator=(const WebGL3DRenderer&) = delete;

    // Creates the WebGL2 context on the canvas, compiles every shader program
    // and builds the full-screen pass assets.
    bool Init(const char* canvasSelector = "#canvas");
    void Shutdown();

    // Drawing-buffer size in pixels (CSS pixels * DPR * quality scale).
    void Resize(int width, int height);
    int Width() const { return width_; }
    int Height() const { return height_; }
    bool QualityReduced() const { return qualityReduced_; }
    bool HdrEnabled() const { return hdr_; }
    const char* GpuRendererName() const { return gpuName_.c_str(); }

    // Texture creation. RGBA8 pixel data, row 0 = top row.
    Texture* CreateTextureRGBA(int width, int height, const uint8_t* rgba, bool srgb, bool repeat,
                               bool nearestOnly = false, bool mipmaps = true, bool clampToEdge = false);
    Texture* CreateTextureRGBAFloat(int width, int height, const float* rgba, bool repeat);
    Texture* LoadTextureFile(const char* path, bool srgb, bool repeat, bool nearest = true,
                             bool mipmaps = true, bool clampToEdge = false);
    Texture* CreateSolidTexture(const Vec3& linearColor);

    // Frame submission.
    void Begin(const Camera& camera, const RenderSettings& settings = RenderSettings());
    void Submit(const Mesh& mesh, const Material& material, const Mat4& model,
                bool castShadow = true, bool receiveShadow = true);
    void Submit(const DrawItem& item) { items_.push_back(item); }
    void SetLights(const std::vector<Light>& lights) { lights_ = lights; }
    void RenderFrame();

    RenderSettings& Settings() { return settings_; }
    const RenderSettings& Settings() const { return settings_; }
    RenderStats LastStats() const { return stats_; }
    GLuint DefaultShaderProgram() const { return pbrProg_; }
    GLint UniformLocation(GLuint program, const char* name);

private:
    bool InitContext(const char* canvasSelector);
    bool InitPrograms();
    bool InitFullscreen();
    bool InitShadowTarget();
    bool InitNoiseTexture();
    void CreateTargets();
    void DestroyTargets();
    void RenderShadowPass();
    void RenderScenePass();
    void RenderSSAOPass();
    void RenderFogPass();
    void RenderBloomPass();
    void RenderPostPass();
    void DrawFullscreen(GLuint fbo, int w, int h);
    void BindTexture(int unit, GLuint tex);
    Texture* AddTexture(Texture* t);
    void ReleaseTexture(Texture* t);

    struct Target {
        GLuint fbo = 0;
        GLuint color = 0;
        GLuint depth = 0;
        int width = 0;
        int height = 0;
    };

    bool initialized_ = false;
    GLuint pbrProg_ = 0, depthProg_ = 0, ssaoProg_ = 0, blurProg_ = 0;
    GLuint fogProg_ = 0, bloomProg_ = 0, postProg_ = 0;
    GLuint emptyVao_ = 0;

    Target sceneTarget_;
    Target aoTarget_;
    Target aoBlurTarget_;
    Target fogTarget_;
    Target bloomA_;
    Target bloomB_;
    GLuint shadowFbo_ = 0;
    GLuint shadowTex_ = 0;
    int shadowSize_ = 2048;
    GLuint noiseTex_ = 0;
    Texture* whiteTex_ = nullptr;
    Texture* flatNormalTex_ = nullptr;
    Texture* blackTex_ = nullptr;
    Texture* roughOneTex_ = nullptr;

    int width_ = 0;
    int height_ = 0;
    bool hdr_ = false;
    bool qualityReduced_ = false;
    std::string gpuName_;

    Camera camera_;
    RenderSettings settings_;
    Mat4 view_, proj_, invProj_, invView_, shadowMatrix_;
    std::vector<DrawItem> items_;
    std::vector<Light> lights_;
    int shadowLightIndex_ = -1;
    float sceneTime_ = 0.0f;
    RenderStats stats_;

    Vec3 kernel_[32];
    std::vector<std::unique_ptr<Texture>> textures_;
    std::vector<Texture*> rawTextures_;
    std::unordered_map<std::string, GLint> uniformCache_;
};

} // namespace hb
