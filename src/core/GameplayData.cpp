#include "core/GameplayData.h"

#include <fstream>
#include <algorithm>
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

CardDefinition upgradeDefinition(CardDefinition card) {
    card.id += "+";
    card.name += "+";
    for (auto& effect : card.effects) {
        switch (effect.type) {
        case EffectType::Damage: effect.amount += 2; break;
        case EffectType::Block: effect.amount += 2; break;
        case EffectType::Draw:
        case EffectType::Poison:
        case EffectType::Strength: ++effect.amount; break;
        default: break;
        }
    }
    return card;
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
    const auto& rules = root.at("shop");
    auto integer = [](const Json& v, int lo, int hi) {
        if (!v.is_number_integer() || v < lo || v > hi) throw std::invalid_argument("Invalid shop value");
        return v.get<int>();
    };
    auto ranges = [&](const Json& src, ShopRules::Ranges& target, int limit) {
        if (!src.is_array() || src.size()!=4) throw std::invalid_argument("Invalid shop categories");
        for (size_t i=0;i<4;++i) {
            const auto& pair = src.at(i);
            if (!pair.is_array() || pair.size()!=2) throw std::invalid_argument("Invalid shop range");
            target[i][0] = integer(pair.at(0),1,limit);
            target[i][1] = integer(pair.at(1),target[i][0],limit);
        }
    };
    ranges(rules.at("solo"),result.shop.solo,32);
    ranges(rules.at("duo"),result.shop.duo,32);
    ranges(rules.at("prices"),result.shop.prices,10000);
    result.shop.capacity = integer(rules.at("capacity"),1,16);
    result.shop.normalDrop = integer(rules.at("normalDrop"),0,100);
    result.shop.eliteDrop = integer(rules.at("eliteDrop"),0,100);
    for (const auto& k : root.at("keywords"))
        if (!result.keywords.emplace(k.at("id").get<std::string>(),ItemDefinition{k.at("name"),k.at("description"),""}).second)
            throw std::invalid_argument("Duplicate keyword");
    auto keywords = [&](const Json& item) {
        auto ids = item.at("keywordIds").get<std::vector<std::string>>();
        for (const auto& id : ids) if (!result.keywords.count(id)) throw std::invalid_argument("Invalid keyword");
        return ids;
    };
    for (const auto& r : root.at("relics")) {
        auto id = r.at("id").get<std::string>();
        if (id.empty() || !result.relics.emplace(id,ItemDefinition{r.at("name"),r.at("description"),r.at("assetId")}).second)
            throw std::invalid_argument("Duplicate or empty relic");
        if (r.at("shop").get<bool>()) result.shopRelics.push_back(id);
    }
    const std::set<std::string> effects{"Heal","Block","Strength","Dexterity","Energy","Draw","Cleanse","Regen"};
    for (const auto& p : root.at("potions")) {
        PotionDefinitionDTO def{{p.at("name"),p.at("description"),p.at("assetId")},p.at("potionId"),
            p.at("effect"),keywords(p),integer(p.at("amount"),1,100),integer(p.at("turns"),1,20)};
        if (def.potionId.empty() || !effects.count(def.effect) || !result.potions.emplace(def.potionId,def).second)
            throw std::invalid_argument("Invalid potion");
    }
    if (result.potions.empty()) throw std::invalid_argument("Empty potion pool");
    for (const auto& entry : root.at("cards")) {
        CardDefinition def{};
        def.id = entry.at("id").get<std::string>();
        def.name = entry.at("name").get<std::string>();
        def.characterId = entry.at("characterId").get<std::string>();
        def.rarity = entry.at("rarity").get<std::string>();
        def.description = entry.at("description").get<std::string>();
        def.assetId = entry.at("assetId").get<std::string>();
        def.keywordIds = keywords(entry);
        if ((def.characterId!="engineer" && def.characterId!="pathfinder" && def.characterId!="common") ||
            (def.rarity!="RARE" && def.rarity!="COMMON") || def.description.empty() || def.assetId.empty())
            throw std::invalid_argument("Invalid shop card definition");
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
                entry.at("phaseAttacks").get<std::vector<int>>(),
                entry.value("defendAt", -1), entry.value("doubleHitAt", -1),
                entry.value("strengthenAt", -1), entry.value("weakenAt", -1)});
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

const std::map<CardDefinitionId, CardDefinition>& cardCatalog() {
    static const auto catalog = [] {
        auto cards = gameplayData().cards;
        for (const auto& [id, base] : gameplayData().cards) {
            if (id.back() != '+') cards.try_emplace(id + "+", upgradeDefinition(base));
        }
        return cards;
    }();
    return catalog;
}

bool hasCardUpgrade(const CardDefinitionId& id) {
    const auto& cards = cardCatalog();
    const auto base = cards.find(id);
    const auto next = cards.find(id + "+");
    if (base == cards.end() || next == cards.end() || id.back() == '+') return false;
    const auto& a = base->second;
    const auto& b = next->second;
    return a.cost != b.cost || a.type != b.type || a.target != b.target ||
        a.destination != b.destination || !std::equal(a.effects.begin(), a.effects.end(),
            b.effects.begin(), b.effects.end(), [](const Effect& x, const Effect& y) {
                return x.type == y.type && x.amount == y.amount && x.hitCount == y.hitCount;
            });
}
