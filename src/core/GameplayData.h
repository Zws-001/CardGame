#pragma once

#include "core/BattleEngine.h"

struct GameplayData {
    std::string version;
    std::map<CardDefinitionId, CardDefinition> cards;
    std::vector<PlayerConfig> players;
    std::map<std::string, std::vector<EnemyConfig>> encounters;
};

const GameplayData& gameplayData();
