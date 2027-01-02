#include "Models.hpp"
#include <cstdio>
#include <string>

namespace addies {

hb::Model* ModelBank::Load(hb::WebGL3DRenderer& renderer, const char* name) {
    std::string key(name);
    auto it = models_.find(key);
    if (it != models_.end()) return it->second.get();
    auto model = std::make_unique<hb::Model>();
    std::string path = "assets/models/" + key + ".glb";
    std::string error;
    if (!hb::GlbLoader::LoadFile(renderer, path.c_str(), *model, &error)) {
        printf("[addies] failed to load model %s: %s\n", path.c_str(), error.c_str());
        return nullptr;
    }
    int tris = 0;
    for (const auto& prim : model->primitives) tris += prim.mesh.IndexCount() / 3;
    printf("[addies] model %s: %d nodes, %d primitives, %d tris, %d clips\n", key.c_str(), (int)model->nodes.size(),
           (int)model->primitives.size(), tris, (int)model->clips.size());
    hb::Model* raw = model.get();
    models_[key] = std::move(model);
    return raw;
}

hb::Model* ModelBank::Get(const char* name) {
    auto it = models_.find(std::string(name));
    return it == models_.end() ? nullptr : it->second.get();
}

} // namespace addies
