// HummingbirdSRC - tiny DOM helpers
#include "Dom.hpp"
#include <emscripten.h>

EM_JS(void, hb_dom_set_text, (const char* id, const char* text), {
    const el = document.getElementById(UTF8ToString(id));
    if (el) el.textContent = UTF8ToString(text);
});

EM_JS(void, hb_dom_set_visible, (const char* id, int visible), {
    const el = document.getElementById(UTF8ToString(id));
    if (!el) return;
    if (visible) el.classList.remove('hb-hidden');
    else el.classList.add('hb-hidden');
});

EM_JS(void, hb_dom_set_class, (const char* id, const char* cls, int on), {
    const el = document.getElementById(UTF8ToString(id));
    if (!el) return;
    if (on) el.classList.add(UTF8ToString(cls));
    else el.classList.remove(UTF8ToString(cls));
});

EM_JS(void, hb_dom_set_style, (const char* id, const char* prop, const char* value), {
    const el = document.getElementById(UTF8ToString(id));
    if (el) el.style.setProperty(UTF8ToString(prop), UTF8ToString(value));
});

EM_JS(int, hb_dom_exists, (const char* id), {
    return document.getElementById(UTF8ToString(id)) ? 1 : 0;
});

namespace hb {
namespace Dom {

void SetText(const std::string& id, const std::string& text) { hb_dom_set_text(id.c_str(), text.c_str()); }
void SetVisible(const std::string& id, bool visible) { hb_dom_set_visible(id.c_str(), visible ? 1 : 0); }
void SetClass(const std::string& id, const std::string& cls, bool on) { hb_dom_set_class(id.c_str(), cls.c_str(), on ? 1 : 0); }
void SetStyle(const std::string& id, const std::string& property, const std::string& value) {
    hb_dom_set_style(id.c_str(), property.c_str(), value.c_str());
}
bool Exists(const std::string& id) { return hb_dom_exists(id.c_str()) != 0; }

} // namespace Dom
} // namespace hb
