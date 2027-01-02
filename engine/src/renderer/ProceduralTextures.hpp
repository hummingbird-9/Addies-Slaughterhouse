// HummingbirdSRC - procedural pixel-art PBR texture factory
#pragma once
#include "Types.hpp"
#include <cstdint>
#include <string>

namespace hb {

class WebGL3DRenderer;

struct SurfaceSet {
    const Texture* albedo = nullptr;
    const Texture* normal = nullptr;
    const Texture* roughness = nullptr;
};

// Generates deterministic albedo + normal + roughness maps for the engine's
// built-in materials. All maps are crisp, nearest-filtered pixel textures.
class ProceduralTextures {
public:
    explicit ProceduralTextures(WebGL3DRenderer& renderer) : renderer_(renderer) {}

    SurfaceSet MakeConcrete(uint32_t seed = 1, float brightness = 1.0f, float normalStrength = 2.2f);
    SurfaceSet MakeTiles(uint32_t seed = 2, float normalStrength = 2.0f);
    SurfaceSet MakeBrick(uint32_t seed = 3, float normalStrength = 2.2f);
    SurfaceSet MakeWood(uint32_t seed = 4, float normalStrength = 2.0f);
    SurfaceSet MakeSteel(uint32_t seed = 5, Vec3 tint = Vec3(0.70f, 0.73f, 0.77f), float baseRoughness = 0.40f);
    SurfaceSet MakeMeat(uint32_t seed = 6, float normalStrength = 1.6f);
    SurfaceSet MakeCeiling(uint32_t seed = 7);

    // Emissive signs, blood decals and night windows (single RGBA textures).
    const Texture* MakeSign(const std::string& text, int width, int height, Vec3 bgColor, Vec3 fgColor,
                            Vec3 glowColor, float glowStrength = 0.55f);
    const Texture* MakeBloodDecal(uint32_t seed = 8, int size = 128);
    const Texture* MakeWindow(uint32_t width = 128, uint32_t height = 96, uint32_t seed = 9);

private:
    struct Buffers {
        int w = 0;
        int h = 0;
        std::vector<Vec3> albedo;
        std::vector<float> height;
        std::vector<float> rough;
    };
    SurfaceSet Upload(const Buffers& b, float normalStrength);

    WebGL3DRenderer& renderer_;
};

} // namespace hb
