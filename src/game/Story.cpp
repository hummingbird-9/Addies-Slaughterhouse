#include "Story.hpp"
#include "Rig.hpp"

namespace addies {

using hb::DialogueChoice;
using hb::DialogueNode;

namespace {

std::string Replace(std::string s, const char* key, const std::string& value) {
    size_t pos = 0;
    size_t klen = 0;
    while (key[klen]) ++klen;
    while ((pos = s.find(key, pos)) != std::string::npos) {
        s.replace(pos, klen, value);
        pos += value.size();
    }
    return s;
}

const char* const kOpenings[CHAR_COUNT][3] = {
    // Addie (only used on the bus; the floor uses her own tree).
    {"Hey {name}. I can smell your fear. It smells like fruit snacks. Don't sit near the windows. The glass is... hungry.",
     "If Mr. Barnaby asks, we never spoke. Also your shoelace is untied. That's not a threat. ...Yet.", nullptr},
    // Mr. Barnaby (generic fallback).
    {"Questions during the tour, {name}. This is a learning environment, not a playground.", nullptr, nullptr},
    // Sam
    {"You good, {name}? You keep staring at the back of the bus like it owes you money. If there's a spider, I'm holding your hand. That's just survival.",
     "Real talk. My mom said if I come home smelling like a slaughterhouse, I'm sleeping in the yard. So today I either smell like soap or I live outside.",
     nullptr},
    // Maya
    {"I don't like how quiet it is, {name}. My fight-or-flight chose 'lie down and cry', and honestly? Solid plan.",
     "Something moved by the fence. It waved at me. Why did it wave? We don't even know it like that!", nullptr},
    // Diego
    {"Okay, real question: why is a field trip to a slaughterhouse allowed? I asked the school board and they mailed me a coupon for beef jerky.",
     "I looked this place up. Top review just says 'RUN.' Four stars.", nullptr},
    // Rosa
    {"Do you think they have Wi-Fi out there? I need to post about this dirt. This dirt is SO postable.",
     "Wait, are we allowed to touch the cows? Where even are the cows? Is this a farm or a really big shed?", nullptr},
    // Eli
    {"Bro, every cow out there is staring at our bus. Blink twice if you need help, cows.",
     "This bus smells like pennies and old rain. I'm going to be so normal about it.", nullptr},
    // June
    {"If Mr. Barnaby starts a tour, I'm asking where the gift shop is. I want a keychain of his mustache.",
     "I think Addie's staring at us. She's doing that thing where she doesn't blink. Like a snake. Or a teacher.", nullptr},
    // Otis
    {"I'm gonna ask Addie if they have vegan options. For science.",
     "Whoever sits by the window is the main character. I don't make the rules.", nullptr},
    // Jerbadyuh
    {"Bro, one sec, I'm cooking in the group chat.", "Relax, it's for school. I'm googling 'how to survive a field trip'.",
     "They can't throw me out. My dad knows a guy who knows the bus driver."},
};

const char* const kReplies[4][3] = {
    // curious
    {"Okay, that was terrible. I'm writing it in my notes under 'evidence for human extinction'.",
     "Fascinating. My theory was 'normal field trip', but your vibe says 'cursed field trip'. New theory: run.",
     "Alright, I'm kinda hyped now. History, tetanus, AND questionable amounts of energy!"},
    // scared
    {"That was the worst joke I've ever heard. Tell it again. It's the only thing keeping me from screaming.",
     "You see it too? I thought I was losing it. Wait, I AM losing it. Cool. Cool cool cool.",
     "Please don't yell. My heart is a small bird and it wants to go home."},
    // clown
    {"Ha! That was so bad it looped back around to funny. I'm stealing it.",
     "Bro, you can't just say that on a bus with one door.", "LET'S GOOO! Finally, someone with vision! Mr. Barnaby, are you seeing this?!"},
    // oblivious
    {"Wait, was that a joke? Say it slower, I was looking at my phone.",
     "Is that a reference? It sounds like a meme. I'm gonna nod like I get it.", "Sure! Hype! I'm hyped! What are we hyped about? Is it the cows?"},
};

} // namespace

std::string FormatLine(const std::string& text, const Names& names) {
    std::string out = Replace(text, "{name}", names.player);
    out = Replace(out, "{friend}", names.friendName);
    return out;
}

std::string CharacterName(int charId, const Names& names) {
    if (charId == CHAR_SAM) return names.friendName;
    return CharDef(charId).name;
}

std::vector<DialogueNode> BuildClassmateDialogue(int charId, int talks, const Names& names, int& startIndex) {
    if (charId < 0 || charId >= CHAR_COUNT) charId = CHAR_OTIS;
    std::string who = CharacterName(charId, names);
    std::string line0;
    const char* const* table = kOpenings[charId];
    for (int i = 0; i < 3; ++i) {
        if (!table[i]) break;
        if (i == talks % 3) line0 = table[i];
    }
    if (line0.empty()) line0 = table[0];

    std::vector<DialogueNode> nodes(4);
    nodes[0].speaker = who;
    nodes[0].text = FormatLine(line0, names);
    nodes[0].choices = {
        {"Drop a dad joke.", 1},
        {"Lean in. Whisper cursed lore.", 2},
        {"Scream 'LET'S GO!!!'", 3},
    };
    int p = CharDef(charId).personality;
    if (p < 0 || p > 3) p = 3;
    const char* const* replies = kReplies[p];
    nodes[1].speaker = who;
    nodes[1].text = FormatLine(replies[0], names);
    nodes[2].speaker = who;
    nodes[2].text = FormatLine(replies[1], names);
    nodes[3].speaker = who;
    nodes[3].text = FormatLine(replies[2], names);
    startIndex = 0;
    return nodes;
}

std::vector<DialogueNode> BuildBusAddieDialogue(int talks, const Names& names, int& startIndex) {
    std::string who = "ADDIE";
    const char* const* table = kOpenings[CHAR_ADDIE];
    int variant = talks % 2;
    if (!table[variant]) variant = 0;
    std::vector<DialogueNode> nodes(4);
    nodes[0].speaker = who;
    nodes[0].text = FormatLine(table[variant], names);
    nodes[0].choices = {
        {"Drop a dad joke.", 1},
        {"Lean in. Whisper cursed lore.", 2},
        {"Scream 'LET'S GO!!!'", 3},
    };
    const char* const* replies = kReplies[3];
    nodes[1].speaker = who;
    nodes[1].text = FormatLine(replies[0], names);
    nodes[2].speaker = who;
    nodes[2].text = FormatLine(replies[1], names);
    nodes[3].speaker = who;
    nodes[3].text = FormatLine(replies[2], names);
    startIndex = 0;
    return nodes;
}

std::vector<DialogueNode> BuildBarnabyDialogue(int place, int talks, const Names& names, int& startIndex) {
    startIndex = 0;
    std::string who = "MR. BARNABY";
    std::vector<DialogueNode> nodes(3);
    nodes[0].speaker = who;
    nodes[1].speaker = who;
    nodes[2].speaker = who;
    if (place == 0) {
        if (talks % 2 == 0) {
            nodes[0].text = FormatLine("Yes, {name}? Make it quick, we're behind schedule. And no, I will not do a dance.", names);
            nodes[0].choices = {{"What's the dress code for a slaughterhouse?", 1},
                                {"Is it true they have a gift shop?", 2},
                                {"Nothing. Carry on.", -1}};
            nodes[1].text = "Closed-toe shoes and a positive attitude! The blood washes out of khakis. Probably. Next question!";
            nodes[2].text = "They have a MEAT SHOP, {name}. Same thing! Buy local, support the community!";
        } else {
            nodes[0].text = FormatLine("Back in your seat, {name}. Bus 14 leaves in five minutes and I am not writing another incident report today.", names);
            nodes[0].choices = {{"What happened on the last field trip?", 1},
                                {"Do we need a permission slip?", 2},
                                {"Okay.", -1}};
            nodes[1].text = "A student asked what the big red machine was. I said 'job opportunity'. His mother disagreed with my teaching style.";
            nodes[2].text = "I have the slips. I have the buddy list. I have a system. Nobody gets lost at the meat plant. Nobody!";
        }
    } else if (place == 1) {
        if (talks % 2 == 0) {
            nodes[0].text = FormatLine("Eyes on the road, {name}! I'm driving!", names);
            nodes[0].choices = {{"You're not touching the wheel.", 1},
                                {"How long till we're there?", 2},
                                {"Sorry.", -1}};
            nodes[1].text = "I'm driving with my MIND. Bus 14 and I have an understanding. Ask her yourself.";
            nodes[2].text = "Forty-five minutes of educational fun! Or twelve, if the fog stays this thick and I take the shortcut.";
        } else {
            nodes[0].text = "Head in the game, {name}. Field trips are a sport. I'm the coach, the referee, and the guy who yells at the ref.";
            nodes[0].choices = {{"Any rules for the slaughterhouse?", 1}, {"Who's driving, really?", 2}, {"Got it.", -1}};
            nodes[1].text = "Rule one: stay with your buddy. Rule two: don't lick anything. Rule three: HAVE FUN!";
            nodes[2].text = "The bus drives itself, {name}. I provide the direction. And the charisma.";
        }
    } else {
        nodes[0].text = FormatLine("Stay with the group, {name}! Buddy system! If you get separated, listen for the screaming. That's how you find us.", names);
        nodes[0].choices = {{"Why is Addie staring at me?", 1}, {"Is the tour almost over?", 2}, {"Yes, sir.", -1}};
        nodes[1].text = "She does that. It means you're on her list. It's a fun list! Probably for door prizes!";
        nodes[2].text = "The tour ends with the grand finale! We're doing the concourse, the walk-in freezer, and the silent auction!";
    }
    nodes[1].choices.clear();
    nodes[2].choices.clear();
    return nodes;
}

std::vector<DialogueNode> BuildAddieDialogue(const Names& /*names*/, int& startIndex) {
    startIndex = 0;
    std::string who = "ADDIE";
    std::vector<DialogueNode> nodes(8);
    for (auto& n : nodes) n.speaker = who;

    nodes[0].text = "Oh! The field trip. Welcome to Addie's Slaughterhouse, sugar. Mind the hooks. They get... excited.";
    nodes[0].choices = {{"Who are you?", 1},
                        {"What is this place?", 2},
                        {"What's on the hooks?", 3},
                        {"Where's Jerbadyuh?", 4},
                        {"What's for dinner?", 5},
                        {"Just passing through.", 6}};

    nodes[1].text = "Addie. I run the floor, the saws, and the books. Twenty years, not one missed order.";
    nodes[1].choices = {{"What is this place?", 2}, {"What's on the hooks?", 3}, {"What's for dinner?", 5}, {"Back.", 0}};

    nodes[2].text = "Prime cuts, fresh every day. The health inspector loves us. He has never once looked in the freezer.";
    nodes[2].choices = {{"Who are you?", 1}, {"What's on the hooks?", 3}, {"What's in the freezer?", 7}, {"Back.", 0}};

    nodes[3].text = "Today's special. Don't ask what it was. Ask what it's going to be: dinner.";
    nodes[3].choices = {{"Who are you?", 1}, {"What is this place?", 2}, {"What's for dinner?", 5}, {"Back.", 0}};

    nodes[4].text = "The loud one? Mr. Barnaby says he's 'fresh air now'. I say he's compost. Different departments.";
    nodes[4].choices = {{"What is this place?", 2}, {"What's for dinner?", 5}, {"Back.", 0}};

    nodes[5].text = "What's for dinner? You are, sugar. Kidding. ...Mostly. Run along now.";
    nodes[5].choices = {{"RUN.", -2}, {"Laugh it off.", 6}, {"Ask about the freezer.", 7}};

    nodes[6].text = "Door's behind you. Bring a cooler next time. Tell Mr. Barnaby the meat is fresh.";
    nodes[6].choices.clear();

    nodes[7].text = "The freezer is where the school board sends field trips that ask too many questions. It's very cold. Very quiet.";
    nodes[7].choices = {{"RUN.", -2}, {"Back away slowly.", 0}};
    return nodes;
}

} // namespace addies
