#pragma once
#include <functional>
#include <string>
#include <vector>

namespace hb {

class InputManager;

// DOM menu screens ("title" layout over the live scene, or "panel" board layout).
// Mouse clicks, keyboard navigation (Up/Down + Enter, Escape = back) and text
// inputs are supported. A button marked `lockMouse` requests pointer lock
// directly inside the click event so the browser accepts it.
class Menu {
public:
    void Init(InputManager* input = nullptr);

    void Begin(const std::string& layout);
    void SetHeader(const std::string& kicker, const std::string& titleHtml, const std::string& subtitle);
    void AddParagraph(const std::string& text);
    void AddSection(const std::string& text);
    void AddKbd(const std::string& keys, const std::string& text);
    void AddButton(const std::string& id, const std::string& label, bool primary = false, bool lockMouse = false);
    void AddInput(const std::string& id, const std::string& label, const std::string& value);
    void AddRowBegin();
    void AddRowEnd();
    void End(const std::string& note = "");

    void Show();
    void Hide();
    bool Visible() const { return visible_; }
    int Update();
    const std::string& ClickedId() const { return clickedId_; }
    std::string InputValue(const std::string& id) const;
    bool HandleKey(const std::string& key);
    void SetNote(const std::string& note);
    void SetOnClick(std::function<void()> fn) { onClick_ = std::move(fn); }

private:
    struct Button {
        std::string id;
        bool primary = false;
    };
    static std::string Escape(const std::string& s);
    void QueueClick(int index);

    InputManager* input_ = nullptr;
    std::vector<Button> buttons_;
    std::string layout_ = "panel";
    std::string kicker_, titleHtml_, subtitle_, body_, note_;
    int focus_ = -1;
    int pending_ = -1;
    bool visible_ = false;
    std::string clickedId_;
    std::function<void()> onClick_;
};

} // namespace hb
