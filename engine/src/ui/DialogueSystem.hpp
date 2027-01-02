#pragma once
#include <functional>
#include <string>
#include <vector>

namespace hb {

struct DialogueChoice {
    std::string text;
    int next = -1; // node index to open, or -1 to close
};

struct DialogueNode {
    std::string speaker;
    std::string text;
    std::vector<DialogueChoice> choices;
};

// Non-blocking conversation panel. The player keeps walking and looking around
// while it is open; nothing is done to pointer lock or movement keys.
//  - Choice lists: number keys 1..9 pick immediately, Up/Down + Enter/E confirms.
//  - Replies without choices and auto lines: E or Enter dismisses.
//  - OpenLine() shows a timed subtitle line (radio chatter, PA announcements).
class DialogueSystem {
public:
    void Init();
    void Shutdown();

    void SetNodes(std::vector<DialogueNode> nodes, int startIndex = 0);
    void OpenNode(int index);
    void OpenText(const std::string& speaker, const std::string& text,
                  const std::vector<DialogueChoice>& choices = std::vector<DialogueChoice>());
    void OpenLine(const std::string& speaker, const std::string& text, float seconds);
    void Close();

    void Update(float dt);
    bool HandleKey(const std::string& key);

    bool IsOpen() const { return mode_ != Closed; }
    bool IsAsking() const { return mode_ == Asking; }
    bool IsAuto() const { return mode_ == Auto; }
    int SelectedIndex() const { return selected_; }
    int ChoiceCount() const { return (int)choices_.size(); }
    int CurrentNode() const { return currentNode_; }
    const std::string& Speaker() const { return speaker_; }
    const std::string& Text() const { return text_; }

    void Select(int index);
    void Confirm();

    void SetOnSelect(std::function<void(int choiceIndex, const DialogueChoice&)> fn) { onSelect_ = std::move(fn); }
    void SetOnClose(std::function<void()> fn) { onClose_ = std::move(fn); }
    void SetOnOpen(std::function<void()> fn) { onOpen_ = std::move(fn); }
    void SetOnMove(std::function<void()> fn) { onMove_ = std::move(fn); }

private:
    enum Mode { Closed, Asking, Reply, Auto };

    std::vector<DialogueNode> nodes_;
    int startIndex_ = 0;
    int currentNode_ = -1;
    std::string speaker_;
    std::string text_;
    std::vector<DialogueChoice> choices_;
    int selected_ = 0;
    Mode mode_ = Closed;
    float autoTimer_ = 0.0f;
    std::function<void(int, const DialogueChoice&)> onSelect_;
    std::function<void()> onClose_;
    std::function<void()> onOpen_;
    std::function<void()> onMove_;
};

} // namespace hb
