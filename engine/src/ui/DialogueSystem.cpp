// HummingbirdSRC - arrow-key dialogue controller implementation
#include "DialogueSystem.hpp"
#include "Dom.hpp"
#include "../core/InputManager.hpp"
#include <emscripten.h>
#include <cstdio>

EM_JS(void, hb_dialogue_ensure_dom, (), {
    if (typeof document === 'undefined' || !document.body) return;
    if (!document.getElementById('hb-dialogue-style')) {
        const st = document.createElement('style');
        st.id = 'hb-dialogue-style';
        st.textContent =
            '.hb-dialogue{position:fixed;left:50%;bottom:34px;transform:translateX(-50%);width:min(760px,calc(100vw - 40px));' +
            'background:rgba(10,8,7,.94);border:3px solid #d9c08a;border-radius:0;box-shadow:0 0 0 3px #1a120c,0 12px 40px rgba(0,0,0,.6);' +
            'padding:18px 22px 12px;color:#f3e7cf;font-family:"Courier New",Courier,monospace;z-index:30;display:none;pointer-events:auto;}' +
            '.hb-dialogue.open{display:block;}' +
            '.hb-dialogue-speaker{color:#ff4b2e;font-weight:700;letter-spacing:3px;font-size:15px;margin-bottom:6px;text-transform:uppercase;' +
            'text-shadow:1px 1px 0 #000;}' +
            '.hb-dialogue-text{font-size:17px;line-height:1.5;margin-bottom:14px;white-space:pre-wrap;}' +
            '.hb-dialogue-choices{display:flex;flex-direction:column;gap:6px;margin-bottom:2px;}' +
            '.hb-dialogue-choice{display:flex;align-items:baseline;width:100%;text-align:left;background:#17110d;color:#d8c8a8;' +
            'border:2px solid #3a2a1e;border-radius:0;padding:9px 12px;font:700 15px "Courier New",Courier,monospace;letter-spacing:1px;' +
            'cursor:pointer;outline:none;box-sizing:border-box;}' +
            '.hb-dialogue-choice .arrow{display:inline-block;width:20px;flex:none;color:#6b5a44;}' +
            '.hb-dialogue-choice:hover{border-color:#8a6f4c;color:#f3e7cf;}' +
            '.hb-dialogue-choice.active,.hb-dialogue-choice.selected{background:#ffcf4a;color:#1a1208;border-color:#fff2c0;' +
            'box-shadow:0 0 0 2px #1a120c,0 0 14px rgba(255,207,74,.35);}' +
            '.hb-dialogue-choice.active .arrow,.hb-dialogue-choice.selected .arrow{color:#1a1208;}' +
            '.hb-dialogue-hint{margin-top:10px;font-size:12px;color:#8b7a60;letter-spacing:2px;text-align:right;}' +
            '.hb-dialogue-hint b{color:#e0c48a;}';
        document.head.appendChild(st);
    }
    if (document.getElementById('hb-dialogue')) return;
    const root = document.createElement('div');
    root.id = 'hb-dialogue';
    root.className = 'hb-dialogue';
    root.setAttribute('role', 'dialog');
    root.setAttribute('aria-modal', 'false');
    root.innerHTML =
        '<div class="hb-dialogue-speaker" id="hb-dialogue-speaker"></div>' +
        '<div class="hb-dialogue-text" id="hb-dialogue-text"></div>' +
        '<div class="hb-dialogue-choices" id="hb-dialogue-choices"></div>' +
        '<div class="hb-dialogue-hint" id="hb-dialogue-hint">UP/DOWN + ENTER</div>';
    document.body.appendChild(root);
    window.__hbDialogueClick = -1;
});

EM_JS(void, hb_dialogue_begin_dom, (const char* speaker, const char* text, int hasChoices), {
    hb_dialogue_ensure_dom();
    const root = document.getElementById('hb-dialogue');
    if (!root) return;
    document.getElementById('hb-dialogue-speaker').textContent = UTF8ToString(speaker);
    document.getElementById('hb-dialogue-text').textContent = UTF8ToString(text);
    const list = document.getElementById('hb-dialogue-choices');
    list.innerHTML = "";
    document.getElementById('hb-dialogue-hint').textContent = hasChoices ? 'UP/DOWN + ENTER' : 'ENTER TO CONTINUE';
    window.__hbDialogueClick = -1;
    root.classList.add('open');
    root.setAttribute('aria-hidden', 'false');
});

EM_JS(void, hb_dialogue_add_choice_dom, (int index, const char* text), {
    const list = document.getElementById('hb-dialogue-choices');
    if (!list) return;
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'hb-dialogue-choice';
    btn.setAttribute('data-index', String(index));
    const arrow = document.createElement('span');
    arrow.className = 'arrow';
    arrow.textContent = String.fromCharCode(0x25B8);
    const label = document.createElement('span');
    label.className = 'label';
    label.textContent = UTF8ToString(text);
    btn.appendChild(arrow);
    btn.appendChild(label);
    btn.addEventListener('click', function () { window.__hbDialogueClick = index; });
    list.appendChild(btn);
});

EM_JS(void, hb_dialogue_set_active_dom, (int active), {
    const list = document.getElementById('hb-dialogue-choices');
    if (!list) return;
    const btns = list.querySelectorAll('.hb-dialogue-choice');
    for (let i = 0; i < btns.length; ++i) {
        const on = i === active;
        btns[i].classList.toggle('active', on);
        btns[i].classList.toggle('selected', on);
    }
});

EM_JS(void, hb_dialogue_end_dom, (), {
    const root = document.getElementById('hb-dialogue');
    if (!root) return;
    root.classList.remove('open');
    root.setAttribute('aria-hidden', 'true');
    const list = document.getElementById('hb-dialogue-choices');
    if (list) list.innerHTML = "";
    window.__hbDialogueClick = -1;
});

EM_JS(int, hb_dialogue_take_click_dom, (), {
    const v = (typeof window.__hbDialogueClick === 'number') ? window.__hbDialogueClick : -1;
    window.__hbDialogueClick = -1;
    return v;
});

namespace hb {

void DialogueSystem::Init(InputManager* input) {
    input_ = input;
    hb_dialogue_ensure_dom();
    hb_dialogue_end_dom();
}

void DialogueSystem::Shutdown() {
    if (open_) Close();
    input_ = nullptr;
}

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
    const DialogueNode& n = nodes_[index];
    OpenText(n.speaker, n.text, n.choices, n.choices.empty());
}

void DialogueSystem::OpenText(const std::string& speaker, const std::string& text,
                              const std::vector<DialogueChoice>& choices, bool allowCloseOnEnter) {
    speaker_ = speaker;
    text_ = text;
    choices_ = choices;
    allowEnterClose_ = allowCloseOnEnter;
    selected_ = 0;
    bool firstOpen = !open_;
    open_ = true;

    hb_dialogue_begin_dom(speaker_.c_str(), text_.c_str(), choices_.empty() ? 0 : 1);
    for (int i = 0; i < (int)choices_.size(); ++i) {
        hb_dialogue_add_choice_dom(i, choices_[i].text.c_str());
    }
    if (!choices_.empty()) hb_dialogue_set_active_dom(selected_);

    if (firstOpen) {
        if (input_) {
            input_->SetEnabled(false);
            input_->ExitPointerLock();
        }
    }
    if (onOpen_) onOpen_();
}

void DialogueSystem::Close() {
    if (!open_) return;
    open_ = false;
    hb_dialogue_end_dom();
    if (input_) {
        input_->SetEnabled(true);
        input_->RequestPointerLock();
    }
    if (onClose_) onClose_();
}

bool DialogueSystem::HandleKey(const std::string& key) {
    if (!open_) return false;
    if (key == "arrowup" || key == "w") {
        Select(selected_ - 1);
        return true;
    }
    if (key == "arrowdown" || key == "s") {
        Select(selected_ + 1);
        return true;
    }
    if (key == "enter") {
        Confirm();
        return true;
    }
    if (key == "e" && choices_.empty()) {
        Confirm();
        return true;
    }
    return false;
}

void DialogueSystem::Select(int index) {
    if (choices_.empty()) return;
    int count = (int)choices_.size();
    int next = ((index % count) + count) % count;
    if (next == selected_) {
        hb_dialogue_set_active_dom(selected_);
        return;
    }
    selected_ = next;
    hb_dialogue_set_active_dom(selected_);
    if (onMove_) onMove_();
}

void DialogueSystem::Confirm() {
    if (!open_) return;
    if (choices_.empty()) {
        if (allowEnterClose_) Close();
        return;
    }
    if (selected_ < 0 || selected_ >= (int)choices_.size()) return;
    DialogueChoice choice = choices_[selected_];
    int index = selected_;
    if (onSelect_) {
        onSelect_(index, choice);
        return;
    }
    if (choice.next >= 0) OpenNode(choice.next);
    else Close();
}

void DialogueSystem::Update() {
    int click = hb_dialogue_take_click_dom();
    if (!open_ || click < 0 || click >= (int)choices_.size()) return;
    if (click != selected_) {
        selected_ = click;
        hb_dialogue_set_active_dom(selected_);
    }
    Confirm();
}

} // namespace hb
