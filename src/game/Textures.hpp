#pragma once
#include "hummingbird.hpp"
#include <map>
#include <memory>
#include <string>

namespace addies {

// Loads the PNG texture set from assets/textures once and hands out shared materials.
class TextureLib {
public:
    void Init(hb::WebGL3DRenderer& renderer, hb::ProceduralTextures& proc);
    hb::Texture* Tex(const char* name);
    hb::Texture* Sign(const std::string& key, const std::string& text, int width, int height, hb::Vec3 bg, hb::Vec3 fg,
                      hb::Vec3 glow, float glowStrength = 0.5f);

    hb::Material* Surface(const std::string& key, const char* tex, float roughness, hb::Vec3 tint = hb::Vec3(1.0f, 1.0f, 1.0f),
                          float uvScale = 1.0f);
    hb::Material* GlowTex(const std::string& key, const hb::Texture* tex, hb::Vec3 emissive, float strength,
                          hb::Vec3 base = hb::Vec3(1.0f, 1.0f, 1.0f));
    hb::Material* Flat(const std::string& key, hb::Vec3 color, float roughness, hb::Vec3 emissive = hb::Vec3(0.0f, 0.0f, 0.0f),
                       float emissiveStrength = 0.0f, float alpha = 1.0f, bool doubleSided = false);
    hb::Material* Glass(const std::string& key);

private:
    hb::WebGL3DRenderer* renderer_ = nullptr;
    hb::ProceduralTextures* proc_ = nullptr;
    std::map<std::string, hb::Texture*> textures_;
    std::map<std::string, std::unique_ptr<hb::Material>> materials_;
};

} // namespace addies
