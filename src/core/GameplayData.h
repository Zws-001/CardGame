#pragma once

#include "core/BattleEngine.h"

#include <set>
#include <array>

struct ItemDefinition { std::string name, description, assetId; };
struct PotionDefinitionDTO : ItemDefinition {
    std::string potionId, effect;
    std::vector<std::string> keywordIds;
    int amount, turns;
};
struct ShopRules {
    using Ranges = std::array<std::array<int,2>,4>; // common, rare, relic, potion
    Ranges solo, duo, prices;
    int capacity, normalDrop, eliteDrop;
};

struct GameplayData {
    std::string version;
    ShopRules shop;
    std::map<std::string, PotionDefinitionDTO> potions;
    std::map<std::string, ItemDefinition> relics, keywords;
    std::vector<std::string> shopRelics;
    std::map<CardDefinitionId, CardDefinition> cards;
    std::set<CardDefinitionId> starterOnlyCards;
    std::vector<PlayerConfig> players;
    std::map<std::string, std::vector<EnemyConfig>> encounters;
};

const GameplayData& gameplayData();

const std::map<CardDefinitionId, CardDefinition>& cardCatalog();
bool hasCardUpgrade(const CardDefinitionId& id);
