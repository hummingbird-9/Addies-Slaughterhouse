#include "Textures.hpp"
#include <cstdio>

namespace addies {

using namespace hb;

void TextureLib::Init(WebGL3DRenderer& renderer, ProceduralTextures& proc) {
    renderer_ = &renderer;
    proc_ = &proc;
}

Texture* TextureLib::Tex(const char* name) {
    auto it = textures_.find(name);
    if (it != textures_.end()) return it->second;
    std::string path = std::string("assets/textures/") + name + ".png";
    Texture* t = renderer_->LoadTextureFile(path.c_str(), true, true, false, true, false);
    if (!t) printf("[addies] texture missing: %s\n", path.c_str());
    textures_[name] = t;
    return t;
}

Texture* TextureLib::Sign(const std::string& key, const std::string& text, int width, int height, Vec3 bg, Vec3 fg, Vec3 glow,
                          float glowStrength) {
    auto it = textures_.find("sign:" + key);
    if (it != textures_.end()) return it->second;
    Texture* t = const_cast<Texture*>(proc_->MakeSign(text, width, height, bg, fg, glow, glowStrength));
    textures_["sign:" + key] = t;
    return t;
}

Material* TextureLib::Surface(const std::string& key, const char* tex, float roughness, Vec3 tint, float uvScale) {
    auto it = materials_.find(key);
    if (it != materials_.end()) return it->second.get();
    auto m = std::make_unique<Material>();
    m->albedo = tex ? Tex(tex) : nullptr;
    m->roughness = roughness;
    m->metallic = 0.0f;
    m->baseColor = tint;
    m->uvScale = Vec2(uvScale, uvScale);
    m->useVertexColors = true;
    Material* raw = m.get();
    materials_[key] = std::move(m);
    return raw;
}

Material* TextureLib::GlowTex(const std::string& key, const Texture* tex, Vec3 emissive, float strength, Vec3 base) {
    auto it = materials_.find(key);
    if (it != materials_.end()) return it->second.get();
    auto m = std::make_unique<Material>();
    m->albedo = tex;
    m->emissiveMap = tex;
    m->baseColor = base;
    m->emissiveColor = emissive;
    m->emissiveStrength = strength;
    m->roughness = 0.7f;
    m->useVertexColors = false;
    Material* raw = m.get();
    materials_[key] = std::move(m);
    return raw;
}

Material* TextureLib::Flat(const std::string& key, Vec3 color, float roughness, Vec3 emissive, float emissiveStrength, float alpha,
                           bool doubleSided) {
    auto it = materials_.find(key);
    if (it != materials_.end()) return it->second.get();
    auto m = std::make_unique<Material>();
    m->baseColor = color;
    m->roughness = roughness;
    m->emissiveColor = emissive;
    m->emissiveStrength = emissiveStrength;
    m->alpha = alpha;
    m->doubleSided = doubleSided;
    m->useVertexColors = true;
    m->transparent = alpha < 0.999f;
    Material* raw = m.get();
    materials_[key] = std::move(m);
    return raw;
}

Material* TextureLib::Glass(const std::string& key) {
    auto it = materials_.find(key);
    if (it != materials_.end()) return it->second.get();
    auto m = std::make_unique<Material>();
    m->baseColor = Vec3(0.62f, 0.72f, 0.74f);
    m->roughness = 0.08f;
    m->metallic = 0.0f;
    m->alpha = 0.30f;
    m->doubleSided = true;
    m->transparent = true;
    m->useVertexColors = false;
    Material* raw = m.get();
    materials_[key] = std::move(m);
    return raw;
}

} // namespace addies
