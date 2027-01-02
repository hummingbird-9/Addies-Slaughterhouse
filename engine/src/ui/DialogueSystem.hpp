// HummingbirdSRC - arrow-key dialogue controller
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace hb {

class InputManager;

struct DialogueChoice {
    std::string text;
    int next = -1; // node index to open, or -1 to close the dialogue
};

struct DialogueNode {
    std::string speaker;
    std::string text;
    std::vector<DialogueChoice> choices;
};

// Keyboard/pointer-lock behaviour:
//  - OpenText() exits pointer lock and disables gameplay input.
//  - ArrowUp / ArrowDown (and W / S) move the selection and toggle the
//    `.active` + `.selected` CSS classes on the choice buttons.
//  - Enter confirms the selected choice (or closes a reply with no choices).
//  - Close() re-enables input and requests pointer lock again.
// Choice buttons are also clickable while the pointer is free.
class DialogueSystem {
public:
    void Init(InputManager* input = nullptr);
    void Shutdown();

    void SetNodes(std::vector<DialogueNode> nodes, int startIndex = 0);
    void OpenNode(int index);
    void OpenText(const std::string& speaker, const std::string& text,
                  const std::vector<DialogueChoice>& choices = std::vector<DialogueChoice>(),
                  bool allowCloseOnEnter = true);
    void Close();

    // Called from the InputManager key interceptor on every keydown.
    bool HandleKey(const std::string& key);
    // Picks up clicks on DOM choice buttons; call once per frame.
    void Update();

    bool IsOpen() const { return open_; }
    int SelectedIndex() const { return selected_; }
    int CurrentNode() const { return currentNode_; }
    const std::vector<DialogueChoice>& Choices() const { return choices_; }

    void Select(int index);
    void Confirm();

    void SetOnSelect(std::function<void(int choiceIndex, const DialogueChoice&)> fn) { onSelect_ = std::move(fn); }
    void SetOnClose(std::function<void()> fn) { onClose_ = std::move(fn); }
    void SetOnOpen(std::function<void()> fn) { onOpen_ = std::move(fn); }
    void SetOnMove(std::function<void()> fn) { onMove_ = std::move(fn); }

private:
    InputManager* input_ = nullptr;
    std::vector<DialogueNode> nodes_;
    int startIndex_ = 0;
    int currentNode_ = -1;
    std::string speaker_;
    std::string text_;
    std::vector<DialogueChoice> choices_;
    int selected_ = 0;
    bool open_ = false;
    bool allowEnterClose_ = true;
    std::function<void(int, const DialogueChoice&)> onSelect_;
    std::function<void()> onClose_;
    std::function<void()> onOpen_;
    std::function<void()> onMove_;
};

} // namespace hb
