#pragma once
#include "hummingbird.hpp"
#include <string>
#include <vector>

namespace addies {

struct Names {
    std::string player = "Jesse";
    std::string friendName = "Sam";
};

std::string FormatLine(const std::string& text, const Names& names);
std::string CharacterName(int charId, const Names& names);

// `talks` picks between opening variants. A choice with next = -2 ends the game.
std::vector<hb::DialogueNode> BuildClassmateDialogue(int charId, int talks, const Names& names, int& startIndex);
std::vector<hb::DialogueNode> BuildBusAddieDialogue(int talks, const Names& names, int& startIndex);
// place: 0 classroom, 1 bus, 2 slaughterhouse floor.
std::vector<hb::DialogueNode> BuildBarnabyDialogue(int place, int talks, const Names& names, int& startIndex);
std::vector<hb::DialogueNode> BuildAddieDialogue(const Names& names, int& startIndex);

} // namespace addies
