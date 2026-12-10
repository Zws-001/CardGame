#pragma once

#include <string>
#include <vector>

namespace frontend::ui::demo {

struct CharacterData {
    std::string id;
    std::string name;
    std::string hp;
    std::string mechanic;
    std::string description;
};

struct CardData {
    std::string instanceId;
    std::string name;
    std::string type;
    std::string description;
    int cost = 0;
    bool requiresTarget = false;
    bool playable = true;
};

struct RewardData {
    std::string name;
    std::string description;
};

struct RoomMemberData {
    std::string name;
    std::string character;
    bool ready = false;
    bool host = false;
};

const std::vector<CharacterData>& characters();
const CharacterData& characterById(const std::string& characterId);
const std::vector<CardData>& battleCardsForCharacter(
    const std::string& characterId);
const std::vector<RewardData>& rewards();
const std::vector<RoomMemberData>& roomMembers();

}  // namespace frontend::ui::demo
