#pragma once
#include "hummingbird.hpp"
#include <map>
#include <memory>
#include <string>

namespace addies {

// Loads assets/models/<name>.glb once and keeps the Model alive for the whole run.
class ModelBank {
public:
    hb::Model* Load(hb::WebGL3DRenderer& renderer, const char* name);
    hb::Model* Get(const char* name);

private:
    std::map<std::string, std::unique_ptr<hb::Model>> models_;
};

} // namespace addies
