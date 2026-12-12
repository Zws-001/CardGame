#pragma once

#include "core/BattleEngine.h"

#include <set>

struct GameplayData {
    std::string version;
    std::map<CardDefinitionId, CardDefinition> cards;
    std::set<CardDefinitionId> starterOnlyCards;
    std::vector<PlayerConfig> players;
    std::map<std::string, std::vector<EnemyConfig>> encounters;
};

const GameplayData& gameplayData();
