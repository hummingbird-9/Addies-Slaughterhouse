#include "Menu.hpp"
#include "../core/InputManager.hpp"
#include <cstdlib>
#include <emscripten.h>

EM_JS(void, hb_menu_ensure_dom, (), {
    if (typeof document === 'undefined' || !document.body) return;
    if (document.getElementById('hb-menu')) return;
    const root = document.createElement('div');
    root.id = 'hb-menu';
    root.className = 'hb-menu';
    document.body.appendChild(root);
    window.__hbMenuClick = '';
});

EM_JS(void, hb_menu_render, (const char* layout, const char* kicker, const char* title, const char* subtitle,
                             const char* body, const char* note), {
    const root = document.getElementById('hb-menu');
    if (!root) return;
    const L = UTF8ToString(layout);
    const K = UTF8ToString(kicker), T = UTF8ToString(title), S = UTF8ToString(subtitle);
    const B = UTF8ToString(body), N = UTF8ToString(note);
    root.className = 'hb-menu hb-menu-' + L + ' open';
    if (L === 'title') {
        root.innerHTML = '<div class="hb-title-col">'
            + (K ? '<div class="hb-kicker">' + K + '</div>' : '')
            + (T ? '<div class="hb-logo">' + T + '</div>' : '')
            + (S ? '<div class="hb-tagline">' + S + '</div>' : '')
            + '<div class="hb-actions">' + B + '</div>'
            + (N ? '<div class="hb-note" id="hb-menu-note">' + N + '</div>' : '')
            + '</div>';
    } else {
        root.innerHTML = '<div class="hb-panel-wrap"><div class="hb-board">'
            + '<div class="hb-board-head">'
            + (K ? '<div class="hb-kicker">' + K + '</div>' : '')
            + (T ? '<div class="hb-board-title">' + T + '</div>' : '')
            + (S ? '<div class="hb-board-sub">' + S + '</div>' : '')
            + '</div><div class="hb-board-body">' + B + '</div>'
            + (N ? '<div class="hb-board-note" id="hb-menu-note">' + N + '</div>' : '')
            + '</div></div>';
    }
    window.__hbMenuClick = '';
    const btns = root.querySelectorAll('[data-hbid]');
    for (let i = 0; i < btns.length; ++i) {
        btns[i].addEventListener('click', function (ev) {
            ev.preventDefault();
            const id = this.getAttribute('data-hbid');
            window.__hbMenuClick = id;
            if (this.getAttribute('data-lock') === '1') {
                if (document.activeElement && document.activeElement.blur) document.activeElement.blur();
                const c = document.getElementById('canvas');
                if (c && c.requestPointerLock) { try { c.requestPointerLock(); } catch (e) {} }
            }
        });
    }
    if (L !== 'title') {
        const first = root.querySelector('.hb-input');
        if (first) window.setTimeout(function () { try { first.focus(); } catch (e) {} }, 60);
    }
});

EM_JS(void, hb_menu_show, (int on), {
    const root = document.getElementById('hb-menu');
    if (!root) return;
    root.classList.toggle('open', !!on);
    if (!on) {
        root.innerHTML = '';
        if (document.activeElement && document.activeElement.blur) document.activeElement.blur();
    }
});

EM_JS(void, hb_menu_set_focus, (int index), {
    const root = document.getElementById('hb-menu');
    if (!root) return;
    const btns = root.querySelectorAll('[data-hbid]');
    for (let i = 0; i < btns.length; ++i) btns[i].classList.toggle('hb-focus', i === index);
});

EM_JS(void, hb_menu_set_note, (const char* text), {
    const el = document.getElementById('hb-menu-note');
    if (el) el.textContent = UTF8ToString(text);
});

EM_JS(char*, hb_menu_take_click, (), {
    const id = window.__hbMenuClick || '';
    window.__hbMenuClick = '';
    return stringToNewUTF8(id);
});

EM_JS(void, hb_menu_read_input, (const char* id, char* out, int cap), {
    const el = document.getElementById('hb-in-' + UTF8ToString(id));
    const v = el ? String(el.value) : '';
    stringToUTF8(v, out, cap);
});

namespace hb {

std::string Menu::Escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

void Menu::Init(InputManager* input) {
    input_ = input;
    hb_menu_ensure_dom();
    hb_menu_show(0);
    visible_ = false;
}

void Menu::Begin(const std::string& layout) {
    layout_ = layout == "title" ? "title" : "panel";
    kicker_.clear();
    titleHtml_.clear();
    subtitle_.clear();
    body_.clear();
    note_.clear();
    buttons_.clear();
    focus_ = -1;
    pending_ = -1;
    clickedId_.clear();
}

void Menu::SetHeader(const std::string& kicker, const std::string& titleHtml, const std::string& subtitle) {
    kicker_ = Escape(kicker);
    titleHtml_ = titleHtml;
    subtitle_ = Escape(subtitle);
}

void Menu::AddParagraph(const std::string& text) { body_ += "<p>" + Escape(text) + "</p>"; }

void Menu::AddSection(const std::string& text) { body_ += "<div class=\"hb-section\">" + Escape(text) + "</div>"; }

void Menu::AddKbd(const std::string& keys, const std::string& text) {
    body_ += "<p><span class=\"hb-kbd\">" + Escape(keys) + "</span> &nbsp;" + Escape(text) + "</p>";
}

void Menu::AddButton(const std::string& id, const std::string& label, bool primary, bool lockMouse) {
    buttons_.push_back(Button{id, primary});
    body_ += "<button type=\"button\" class=\"hb-btn";
    if (primary) body_ += " hb-primary";
    body_ += "\" data-hbid=\"" + Escape(id) + "\"";
    if (lockMouse) body_ += " data-lock=\"1\"";
    body_ += ">" + Escape(label) + "</button>";
}

void Menu::AddInput(const std::string& id, const std::string& label, const std::string& value) {
    body_ += "<label class=\"hb-field\"><span>" + Escape(label) + "</span><input class=\"hb-input\" id=\"hb-in-" +
             Escape(id) + "\" type=\"text\" maxlength=\"16\" autocomplete=\"off\" spellcheck=\"false\" value=\"" +
             Escape(value) + "\"></label>";
}

void Menu::AddRowBegin() { body_ += "<div class=\"hb-row\">"; }
void Menu::AddRowEnd() { body_ += "</div>"; }

void Menu::End(const std::string& note) {
    note_ = Escape(note);
    hb_menu_render(layout_.c_str(), kicker_.c_str(), titleHtml_.c_str(), subtitle_.c_str(), body_.c_str(),
                   note_.c_str());
    visible_ = true;
    focus_ = -1;
}

void Menu::Show() {
    hb_menu_show(1);
    visible_ = true;
}

void Menu::Hide() {
    hb_menu_show(0);
    visible_ = false;
    focus_ = -1;
    pending_ = -1;
    clickedId_.clear();
}

void Menu::SetNote(const std::string& note) {
    note_ = note;
    hb_menu_set_note(note.c_str());
}

void Menu::QueueClick(int index) {
    if (index < 0 || index >= (int)buttons_.size()) return;
    clickedId_ = buttons_[(size_t)index].id;
    pending_ = index;
    focus_ = index;
    hb_menu_set_focus(index);
    if (onClick_) onClick_();
}

int Menu::Update() {
    if (!visible_) return -1;
    if (pending_ >= 0) {
        int index = pending_;
        pending_ = -1;
        return index;
    }
    char* raw = hb_menu_take_click();
    std::string id;
    if (raw) {
        id = raw;
        std::free(raw);
    }
    if (id.empty()) return -1;
    for (size_t i = 0; i < buttons_.size(); ++i) {
        if (buttons_[i].id == id) {
            focus_ = (int)i;
            clickedId_ = id;
            if (onClick_) onClick_();
            return (int)i;
        }
    }
    return -1;
}

std::string Menu::InputValue(const std::string& id) const {
    char buffer[128];
    buffer[0] = '\0';
    hb_menu_read_input(id.c_str(), buffer, (int)sizeof(buffer));
    return std::string(buffer);
}

bool Menu::HandleKey(const std::string& key) {
    if (!visible_ || buttons_.empty()) return false;
    int count = (int)buttons_.size();
    if (key == "arrowdown" || key == "arrowup") {
        int dir = key == "arrowdown" ? 1 : -1;
        if (focus_ < 0) focus_ = dir > 0 ? 0 : count - 1;
        else focus_ = ((focus_ + dir) % count + count) % count;
        hb_menu_set_focus(focus_);
        return true;
    }
    if (key == "enter") {
        if (focus_ >= 0 && focus_ < count) {
            QueueClick(focus_);
        } else {
            for (int i = 0; i < count; ++i) {
                if (buttons_[(size_t)i].primary) {
                    QueueClick(i);
                    break;
                }
            }
        }
        return true;
    }
    if (key == "escape") {
        for (int i = 0; i < count; ++i) {
            if (buttons_[(size_t)i].id == "back") {
                QueueClick(i);
                break;
            }
        }
        return true;
    }
    return false;
}

} // namespace hb
