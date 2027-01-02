// Addie's Slaughterhouse - dialogue script
#pragma once
#include "hummingbird.hpp"
#include <vector>

namespace addies {

enum StoryNode : int {
    NodeStart = 0,
    NodeWho = 1,
    NodePlace = 2,
    NodeHooks = 3,
    NodeRules = 4,
    NodeBye = 5
};

inline std::vector<hb::DialogueNode> BuildStory() {
    using hb::DialogueChoice;
    using hb::DialogueNode;
    const char* speaker = "ADDIE";
    std::vector<DialogueNode> nodes(6);

    nodes[NodeStart].speaker = speaker;
    nodes[NodeStart].text = "Oh! A visitor. Welcome to Addie's Slaughterhouse. Mind the hooks, sugar.";
    nodes[NodeStart].choices = {
        {"Who are you?", NodeWho},
        {"What is this place?", NodePlace},
        {"What's on the hooks?", NodeHooks},
        {"Just passing through.", NodeBye},
    };

    nodes[NodeWho].speaker = speaker;
    nodes[NodeWho].text = "Addie. I run the floor, the saws, and the books. Twenty years, not one missed order.";
    nodes[NodeWho].choices = {
        {"What is this place?", NodePlace},
        {"What's on the hooks?", NodeHooks},
        {"Anything I should know?", NodeRules},
        {"I'll leave you to it.", NodeBye},
    };

    nodes[NodePlace].speaker = speaker;
    nodes[NodePlace].text =
        "Prime cuts, fresh every night. The health inspector loves us. He has never once looked in the freezer.";
    nodes[NodePlace].choices = {
        {"Who are you?", NodeWho},
        {"What's on the hooks?", NodeHooks},
        {"Anything I should know?", NodeRules},
        {"I'll leave you to it.", NodeBye},
    };

    nodes[NodeHooks].speaker = speaker;
    nodes[NodeHooks].text = "Tonight's special. Don't ask what it was. Ask what it's going to be: dinner.";
    nodes[NodeHooks].choices = {
        {"Who are you?", NodeWho},
        {"What is this place?", NodePlace},
        {"Anything I should know?", NodeRules},
        {"I'll leave you to it.", NodeBye},
    };

    nodes[NodeRules].speaker = speaker;
    nodes[NodeRules].text =
        "Rule one: don't touch the tables. Rule two: don't count the hooks. Rule three: if the lamp flickers, step back.";
    nodes[NodeRules].choices = {
        {"Who are you?", NodeWho},
        {"What is this place?", NodePlace},
        {"What's on the hooks?", NodeHooks},
        {"Noted. I'll leave you to it.", NodeBye},
    };

    nodes[NodeBye].speaker = speaker;
    nodes[NodeBye].text = "Door's behind you. Bring a cooler next time.";
    nodes[NodeBye].choices = {};

    return nodes;
}

} // namespace addies
