// HummingbirdSRC - tiny DOM helpers for HUD and dialogue overlays
#pragma once
#include <string>

namespace hb {
namespace Dom {

void SetText(const std::string& id, const std::string& text);
void SetVisible(const std::string& id, bool visible); // toggles the .hb-hidden class
void SetClass(const std::string& id, const std::string& cls, bool on);
void SetStyle(const std::string& id, const std::string& property, const std::string& value);
bool Exists(const std::string& id);

} // namespace Dom
} // namespace hb
