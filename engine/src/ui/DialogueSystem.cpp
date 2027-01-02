#include "DialogueSystem.hpp"
#include <emscripten.h>

EM_JS(void, hb_dialog_ensure_dom, (), {
    if (typeof document === 'undefined' || !document.body) return;
    if (document.getElementById('hb-dialogue')) return;
    const root = document.createElement('div');
    root.id = 'hb-dialogue';
    root.setAttribute('role', 'status');
    root.innerHTML =
        '<div class="hb-dlg-board">' +
        '<div class="hb-dlg-head"><span id="hb-dialogue-speaker"></span><span id="hb-dialogue-hint"></span></div>' +
        '<div class="hb-dlg-body"><div id="hb-dialogue-text"></div><div class="hb-dlg-choices" id="hb-dialogue-choices"></div></div>' +
        '</div>';
    document.body.appendChild(root);
    window.__hbDialogueClick = -1;
});

EM_JS(void, hb_dialog_show, (const char* speaker, const char* text, int hasChoices, int autoMode), {
    hb_dialog_ensure_dom();
    const root = document.getElementById('hb-dialogue');
    if (!root) return;
    document.getElementById('hb-dialogue-speaker').textContent = UTF8ToString(speaker);
    document.getElementById('hb-dialogue-text').textContent = UTF8ToString(text);
    document.getElementById('hb-dialogue-hint').textContent = hasChoices ? '1-9 / UP-DOWN + ENTER' : (autoMode ? '' : 'E / ENTER');
    const list = document.getElementById('hb-dialogue-choices');
    list.innerHTML = '';
    window.__hbDialogueClick = -1;
    root.className = 'hb-dialogue open' + (autoMode ? ' auto' : '');
    root.setAttribute('aria-hidden', 'false');
});

EM_JS(void, hb_dialog_add_choice, (int index, const char* text), {
    const list = document.getElementById('hb-dialogue-choices');
    if (!list) return;
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'hb-dialogue-choice';
    btn.setAttribute('data-index', String(index));
    const num = document.createElement('span');
    num.className = 'num';
    num.textContent = String(index + 1);
    const label = document.createElement('span');
    label.className = 'label';
    label.textContent = UTF8ToString(text);
    btn.appendChild(num);
    btn.appendChild(label);
    btn.addEventListener('click', function () { window.__hbDialogueClick = index; });
    list.appendChild(btn);
});

EM_JS(void, hb_dialog_set_active, (int active), {
    const list = document.getElementById('hb-dialogue-choices');
    if (!list) return;
    const btns = list.querySelectorAll('.hb-dialogue-choice');
    for (let i = 0; i < btns.length; ++i) btns[i].classList.toggle('active', i === active);
});

EM_JS(void, hb_dialog_end, (), {
    const root = document.getElementById('hb-dialogue');
    if (!root) return;
    root.className = 'hb-dialogue';
    root.setAttribute('aria-hidden', 'true');
    const list = document.getElementById('hb-dialogue-choices');
    if (list) list.innerHTML = '';
    window.__hbDialogueClick = -1;
});

EM_JS(int, hb_dialog_take_click, (), {
    const v = (typeof window.__hbDialogueClick === 'number') ? window.__hbDialogueClick : -1;
    window.__hbDialogueClick = -1;
    return v;
});

namespace hb {

void DialogueSystem::Init() {
    hb_dialog_ensure_dom();
    hb_dialog_end();
    mode_ = Closed;
}

void DialogueSystem::Shutdown() { Close(); }

void DialogueSystem::SetNodes(std::vector<DialogueNode> nodes, int startIndex) {
    nodes_ = std::move(nodes);
    startIndex_ = startIndex;
    currentNode_ = -1;
}

void DialogueSystem::OpenNode(int index) {
    if (index < 0 || index >= (int)nodes_.size()) {
        Close();
        return;
    }
    currentNode_ = index;
    const DialogueNode& n = nodes_[(size_t)index];
    OpenText(n.speaker, n.text, n.choices);
}

void DialogueSystem::OpenText(const std::string& speaker, const std::string& text,
                              const std::vector<DialogueChoice>& choices) {
    bool wasOpen = mode_ != Closed;
    speaker_ = speaker;
    text_ = text;
    choices_ = choices;
    selected_ = 0;
    mode_ = choices_.empty() ? Reply : Asking;
    hb_dialog_show(speaker_.c_str(), text_.c_str(), choices_.empty() ? 0 : 1, 0);
    for (int i = 0; i < (int)choices_.size(); ++i) {
        hb_dialog_add_choice(i, choices_[(size_t)i].text.c_str());
    }
    if (!choices_.empty()) hb_dialog_set_active(selected_);
    if (!wasOpen && onOpen_) onOpen_();
}

void DialogueSystem::OpenLine(const std::string& speaker, const std::string& text, float seconds) {
    bool wasOpen = mode_ != Closed;
    speaker_ = speaker;
    text_ = text;
    choices_.clear();
    selected_ = 0;
    mode_ = Auto;
    autoTimer_ = seconds;
    hb_dialog_show(speaker_.c_str(), text_.c_str(), 0, 1);
    if (!wasOpen && onOpen_) onOpen_();
}

void DialogueSystem::Close() {
    if (mode_ == Closed) return;
    mode_ = Closed;
    autoTimer_ = 0.0f;
    hb_dialog_end();
    if (onClose_) onClose_();
}

bool DialogueSystem::HandleKey(const std::string& key) {
    if (mode_ == Closed) return false;
    if (mode_ == Asking) {
        if (key == "arrowup") {
            Select(selected_ - 1);
            return true;
        }
        if (key == "arrowdown") {
            Select(selected_ + 1);
            return true;
        }
        if (key == "enter" || key == "e") {
            Confirm();
            return true;
        }
        if (key.size() == 1 && key[0] >= '1' && key[0] <= '9') {
            int index = key[0] - '1';
            if (index >= 0 && index < (int)choices_.size()) {
                Select(index);
                Confirm();
            }
            return true;
        }
        return false;
    }
    if (key == "enter" || key == "e") {
        if (mode_ == Auto) {
            Close();
        } else {
            Confirm();
        }
        return true;
    }
    return false;
}

void DialogueSystem::Select(int index) {
    if (choices_.empty()) return;
    int count = (int)choices_.size();
    int next = ((index % count) + count) % count;
    if (next == selected_) {
        hb_dialog_set_active(selected_);
        return;
    }
    selected_ = next;
    hb_dialog_set_active(selected_);
    if (onMove_) onMove_();
}

void DialogueSystem::Confirm() {
    if (mode_ == Closed) return;
    if (mode_ != Asking) {
        Close();
        return;
    }
    if (selected_ < 0 || selected_ >= (int)choices_.size()) return;
    DialogueChoice choice = choices_[(size_t)selected_];
    int index = selected_;
    if (onSelect_) {
        onSelect_(index, choice);
        return;
    }
    if (choice.next >= 0) OpenNode(choice.next);
    else Close();
}

void DialogueSystem::Update(float dt) {
    if (mode_ == Closed) return;
    if (mode_ == Auto) {
        autoTimer_ -= dt;
        if (autoTimer_ <= 0.0f) {
            Close();
            return;
        }
    }
    int click = hb_dialog_take_click();
    if (mode_ == Asking && click >= 0 && click < (int)choices_.size()) {
        Select(click);
        Confirm();
    }
}

} // namespace hb
