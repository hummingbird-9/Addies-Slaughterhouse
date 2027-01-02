// Addie's Slaughterhouse - 3D level builder (room, props, lights, colliders)
#pragma once
#include "hummingbird.hpp"
#include <memory>
#include <vector>

namespace addies {

struct Hook {
    hb::Vec3 pivot{0.0f, 0.0f, 0.0f};
    float phase = 0.0f;
    float swayScale = 1.0f;
    size_t itemBegin = 0;
    size_t itemEnd = 0;
};

struct AudioSpot {
    hb::Vec3 position{0.0f, 0.0f, 0.0f};
    float refDistance = 3.0f;
    float maxDistance = 26.0f;
};

class Level {
public:
    void Build(hb::WebGL3DRenderer& renderer, hb::ProceduralTextures& textures);
    void Update(float time);

    const std::vector<hb::DrawItem>& Items() const { return items_; }
    const std::vector<hb::AABB>& Colliders() const { return colliders_; }
    const std::vector<hb::Light>& Lights() const { return lights_; }
    const std::vector<Hook>& Hooks() const { return hooks_; }
    const std::vector<AudioSpot>& PipeSpots() const { return pipeSpots_; }

    hb::AABB AddieBounds() const { return addieBounds_; }
    hb::Vec3 AddieStandPos() const { return addiePos_; }
    hb::Vec3 KeyLightPos() const { return keyLightPos_; }
    hb::Vec3 KeyLightDir() const { return keyLightDir_; }
    const hb::RenderSettings& DefaultSettings() const { return settings_; }

private:
    template <typename T>
    T* Store(std::vector<std::unique_ptr<T>>& store, std::unique_ptr<T> value) {
        T* raw = value.get();
        store.push_back(std::move(value));
        return raw;
    }
    hb::Material* MakeSurfaceMaterial(const hb::SurfaceSet& set, float roughnessMultiplier, float metallic,
                                      hb::Vec3 baseColor = hb::Vec3(1.0f, 1.0f, 1.0f));
    hb::Material* MakeEmissiveMaterial(const hb::Texture* map, hb::Vec3 emissive, float strength,
                                       const hb::Texture* albedo = nullptr);
    hb::Mesh* Upload(std::unique_ptr<hb::MeshBuilder>& builder);
    void AddStatic(hb::Mesh* mesh, const hb::Material* material, bool castShadow, bool receiveShadow = true);
    void AddDynamic(hb::Mesh* mesh, const hb::Material* material, const hb::Mat4& local, bool castShadow);
    void AddCollider(const hb::Vec3& min, const hb::Vec3& max);
    void AddHook(const hb::Vec3& pivot, const hb::Mat4& swayBase, float chainLength, bool withMeat, float meatScale,
                 float phase, float swayScale, hb::Mesh* trolleyMesh, hb::Mesh* chainMesh, hb::Mesh* hookMesh,
                 hb::Mesh* meatMesh, const hb::Material* steelMat, const hb::Material* darkSteelMat,
                 const hb::Material* meatMat);

    std::vector<std::unique_ptr<hb::Mesh>> meshes_;
    std::vector<std::unique_ptr<hb::MeshBuilder>> builders_;
    std::vector<std::unique_ptr<hb::Material>> materials_;
    std::vector<hb::DrawItem> items_;
    std::vector<hb::Mat4> hookLocal_;
    std::vector<hb::AABB> colliders_;
    std::vector<hb::Light> lights_;
    std::vector<Hook> hooks_;
    std::vector<AudioSpot> pipeSpots_;
    hb::AABB addieBounds_{hb::Vec3(-0.6f, 0.0f, -4.35f), hb::Vec3(0.6f, 1.9f, -3.45f)};
    hb::Vec3 addiePos_{0.0f, 0.0f, -3.9f};
    hb::Vec3 keyLightPos_{0.9f, 3.55f, -2.3f};
    hb::Vec3 keyLightDir_{0.0f, -1.0f, 0.0f};
    hb::RenderSettings settings_;
};

} // namespace addies
