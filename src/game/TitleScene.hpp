#pragma once
#include "hummingbird.hpp"
#include <memory>
#include <vector>

namespace addies {

class Game;

// Foggy exterior of Addie's Slaughterhouse with the parked bus: the live backdrop
// behind the title, help and permission-slip menus.
class TitleScene {
public:
    void Build(Game& g);
    void Enter(Game& g);
    void Update(Game& g, float dt);
    void Render(Game& g);
    hb::Camera CineCamera() const;

private:
    std::vector<std::unique_ptr<hb::Mesh>> meshes_;
    std::vector<hb::DrawItem> items_;
    std::vector<hb::Light> lights_;
    hb::RenderSettings settings_;
    hb::Model* bus_ = nullptr;
    hb::Model* addie_ = nullptr;
    hb::Model* pine_ = nullptr;
    hb::Model* dead_ = nullptr;
    float time_ = 0.0f;
    float addieYaw_ = 0.0f;
    hb::Vec3 addiePos_{0.0f, 0.0f, -1.85f};
};

} // namespace addies
