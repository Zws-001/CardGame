#include "core/GameplayData.h"

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {
using Json = nlohmann::json;
template<class Enum>
Enum readEnum(const Json& value, std::initializer_list<const char*> names) {
    const auto name = value.get<std::string>();
    int index = 0;
    for (const auto* candidate : names) {
        if (name == candidate) return static_cast<Enum>(index);
        ++index;
    }
    throw std::invalid_argument("Unknown gameplay value: " + name);
}

GameplayData load() {
    const char* candidates[] = {
        "data/cardgame.json",
        "Resources/data/cardgame.json",
        "../data/cardgame.json",
    };
    std::ifstream input;
    for (const char* path : candidates) {
        input.open(path);
        if (input) break;
        input.clear();
    }
    if (!input) {
        throw std::runtime_error(
            "Could not open data/cardgame.json from the working directory");
    }
    const auto root = Json::parse(input);
    GameplayData result;
    result.version = root.at("version").get<std::string>();
    if (result.version.empty()) throw std::invalid_argument("Missing gameplay data version");
    for (const auto& entry : root.at("cards")) {
        CardDefinition def{};
        def.id = entry.at("id").get<std::string>();
        def.name = entry.at("name").get<std::string>();
        def.type = readEnum<CardType>(entry.at("type"), {"Attack","Skill","Power","Status","Curse"});
        def.target = readEnum<TargetType>(entry.at("target"),
            {"Self","SingleEnemy","AllEnemies","SingleAlly","AllAllies","None"});
        def.destination = readEnum<Destination>(entry.at("destination"), {"Discard","Exhaust","Power"});
        def.cost = entry.at("cost").get<int>();
        for (const auto& effect : entry.at("effects")) {
            def.effects.push_back({readEnum<EffectType>(effect.at("type"),
                {"Damage","Block","Draw","Poison","Strength","Weak","Vulnerable","Discard","Dexterity",
                 "Metallicize","Barricade","NoxiousFumes","MultiplyPoison","DoubleBlock","BlockDamage","ConditionalDamage"}),
                effect.at("amount").get<int>(), effect.value("hitCount", 1)});
        }
        const auto id = def.id;
        if (entry.value("starterOnly", false)) result.starterOnlyCards.insert(id);
        if (id.empty() || !result.cards.emplace(id, std::move(def)).second)
            throw std::invalid_argument("Empty or repeated card ID: " + id);
    }
    for (const auto& entry : root.at("players")) {
        result.players.push_back({
            entry.at("playerId").get<PlayerId>(), entry.at("characterId").get<std::string>(),
            entry.at("hp").get<int>(), entry.at("maxHp").get<int>(), entry.at("energy").get<int>(),
            entry.at("draw").get<int>(), entry.at("deck").get<std::vector<CardDefinitionId>>(),
            entry.at("relics").get<std::vector<std::string>>(), entry.at("nickname").get<std::string>()});
    }
    for (const auto& [id, enemies] : root.at("encounters").items()) {
        auto& encounter = result.encounters[id];
        for (const auto& entry : enemies) {
            const auto entity = entry.at("id").get<EntityId>();
            encounter.push_back({entity, entry.at("hp").get<int>(), entry.at("attacks").get<std::vector<int>>(),
                id + "-" + std::to_string(entity), entry.at("name").get<std::string>(),
                entry.at("phaseThreshold").get<int>(), entry.at("phaseBlock").get<int>(),
                entry.at("phaseAttacks").get<std::vector<int>>()});
        }
    }
    if (result.players.size() != 2 || result.players[0].characterId != "engineer" ||
        result.players[1].characterId != "pathfinder")
        throw std::invalid_argument("Expected engineer and pathfinder gameplay definitions");
    for (const auto* id : {"relay-yard","drone-yard","scrap-crossing","furnace-sentinel","vault-warden","signal-tower"})
        if (result.encounters.at(id).empty()) throw std::invalid_argument("Empty encounter");
    // Reuse the Core's card, player and encounter checks even for reward-only cards.
    auto validation = BattleConfig{"validation", "relay-yard", 0, result.players,
        result.encounters.at("relay-yard"), result.cards};
    validation.players.front().deck.clear();
    for (const auto& [id, def] : result.cards) validation.players.front().deck.push_back(id);
    BattleEngine engine;
    engine.initialize(validation);
    for (const auto& [id, enemies] : result.encounters) {
        validation.encounterId = id;
        validation.enemies = enemies;
        validation.players = result.players;
        engine.initialize(validation);
    }
    return result;
}
}

const GameplayData& gameplayData() {
    static const GameplayData data = load();
    return data;
}
