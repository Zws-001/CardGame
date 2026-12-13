#include "core/AdventureController.h"
#include "core/ShopSystem.h"
#include "core/AdventureRoom.h"
#include "core/GameplayData.h"
#include "core/GameplaySeed.h"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <tuple>

namespace {
const std::vector<std::string> eliteRelics{
    "recovery_patch", "field_kit", "spare_pouch", "shock_lining", "reserve_cell",
    "precision_badge", "reinforced_brace", "momentum_coil", "reserve_plating"
};

void sampleChoices(std::vector<std::string>& options, std::size_t maximum, std::mt19937& random) {
    const auto count = std::min(maximum, options.size());
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint64_t range = std::uint64_t{1} << 32;
        const auto remaining = options.size() - i;
        const auto limit = range - range % remaining;
        std::uint64_t sample;
        do { sample = random(); } while (sample >= limit);
        std::swap(options[i], options[i + sample % remaining]);
    }
    options.resize(count);
}

CardDefinition upgradeDefinition(CardDefinition card) {
    card.id += "+";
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
}

BattleConfig demoBattle(std::uint32_t seed, bool cooperative) {
    const auto& data = gameplayData();
    BattleConfig config{"demo", "relay-yard", seed, data.players, data.encounters.at("relay-yard"), data.cards};
    if (!cooperative) config.players.resize(1);
    return config;
}

bool AdventureController::startAdventure(const std::string& characterId) {
    if (characterId != "engineer" && characterId != "pathfinder") return false;
    auto nextSeed = fixedSeed_ ? *fixedSeed_ : newGameplaySeed();
    if (!fixedSeed_)
        while (nextSeed == seed_) nextSeed = newGameplaySeed();
    const auto setup = demoBattle(nextSeed, true);
    const auto& player = setup.players[characterId == "engineer" ? 0 : 1];
    auto map = generateMap(nextSeed);
    state_ = {characterId, "MAP", map.startNodeId, player.hp, player.maxHp, player.deck,
              player.relics, map.nodes.front().next};
    state_.potionCapacity = gameplayData().shop.capacity;
    shopRevision_ = 0;
    map_ = std::move(map);
    seed_ = nextSeed;
    ++run_;
    offeredRelics_.clear();
    shop_.clear();
    pendingGold_ = 0;
    return true;
}

MapDTO AdventureController::generateMap(std::uint32_t seed) {
    std::seed_seq domain{seed, 0x4d415034U};
    std::mt19937 random(domain);
    MapDTO map{1, {{1, "START", {}, "", 0, 2}}};
    std::vector<std::vector<std::size_t>> floors{{0}};
    for (int floor = 1; floor < FinalFloor; ++floor) {
        std::vector<int> columns{0, 2, 4};
        if (random() & 1U) columns.insert(columns.begin() + 1, 1);
        if (random() & 1U) columns.insert(columns.end() - 1, 3);
        floors.emplace_back();
        for (const int column : columns) {
            floors.back().push_back(map.nodes.size());
            map.nodes.push_back({floor * 10 + column, "", {}, "", floor, column});
        }
    }
    floors.push_back({map.nodes.size()});
    map.nodes.push_back({FinalFloor * 10, "BOSS", {}, "signal-tower", FinalFloor, 2});

    const auto nearest = [&](std::size_t node, const std::vector<std::size_t>& candidates) {
        const int column = map.nodes[node].column;
        return *std::min_element(candidates.begin(), candidates.end(), [&](auto a, auto b) {
            return std::abs(map.nodes[a].column - column) < std::abs(map.nodes[b].column - column);
        });
    };
    const auto link = [&](std::size_t from, std::size_t to) {
        auto& edges = map.nodes[from].next;
        const int id = map.nodes[to].id;
        if (std::find(edges.begin(), edges.end(), id) == edges.end()) edges.push_back(id);
    };
    for (std::size_t floor = 0; floor + 1 < floors.size(); ++floor) {
        const auto& from = floors[floor];
        const auto& to = floors[floor + 1];
        for (auto node : from) link(node, nearest(node, to));
        for (auto node : to) link(nearest(node, from), node);
        for (auto source : from) {
            for (auto target : to) {
                const int distance = std::abs(map.nodes[source].column - map.nodes[target].column);
                if (distance <= 2 && (random() & 3U) == 0) link(source, target);
            }
            std::sort(map.nodes[source].next.begin(), map.nodes[source].next.end());
        }
    }
    std::map<int, std::size_t> indexById;
    for (std::size_t i = 0; i < map.nodes.size(); ++i) indexById.emplace(map.nodes[i].id, i);
    std::vector<std::vector<std::size_t>> parents(map.nodes.size());
    for (std::size_t i = 0; i < map.nodes.size(); ++i)
        for (int target : map.nodes[i].next) parents[indexById.at(target)].push_back(i);
    enum class Placement { Open, PairedElite, ExtraElite, Rest };
    // The start is a routing node, so count only enterable rooms.
    const auto budget = (map.nodes.size() - 1) * 2 / 3;
    const unsigned requestedShops = 3 + random() % 3;
    std::vector<Placement> best;
    std::tuple<int, int, int, int, int> bestScore;
    for (int attempt = 0; attempt < 160; ++attempt) {
        std::vector<Placement> rooms(map.nodes.size(), Placement::Open);
        std::vector<bool> uncovered(map.nodes.size(), false);
        uncovered.front() = true;
        int fullEliteFloors = 0, eliteFloors = 0, elites = 0, fullRestFloors = 0;
        for (std::size_t floor = 0; floor < floors.size(); ++floor) {
            int onFloor = 0, rests = 0;
            for (auto index : floors[floor]) {
                if (rooms[index] == Placement::Rest) ++rests;
                if (!uncovered[index]) continue;
                // The first attempt is a valid fallback. Further attempts
                // close different uncovered branches on different floors.
                const bool proposeElite = attempt == 0 ? floor == 6 :
                    (floor == 8 || (floor >= 2 && floor <= 7 && random() % 100 < 34));
                if (proposeElite && rooms[index] == Placement::Open) {
                    rooms[index] = Placement::PairedElite;
                    ++onFloor;
                    for (int target : map.nodes[index].next)
                        rooms[indexById.at(target)] = Placement::Rest;
                } else {
                    for (int target : map.nodes[index].next) uncovered[indexById.at(target)] = true;
                }
            }
            elites += onFloor;
            eliteFloors += onFloor > 0;
            fullEliteFloors += onFloor == static_cast<int>(floors[floor].size());
            fullRestFloors += rests == static_cast<int>(floors[floor].size());
        }
        if (uncovered.back()) continue;
        for (auto index : floors[FinalFloor - 1]) rooms[index] = Placement::Rest;
        const auto used = std::count_if(rooms.begin(), rooms.end(), [](Placement room) {
            return room != Placement::Open;
        });
        if (used > static_cast<std::ptrdiff_t>(budget - requestedShops)) continue;
        int consecutiveRests = 0;
        for (std::size_t i = 0; i < rooms.size(); ++i)
            if (rooms[i] == Placement::Rest)
                for (auto parent : parents[i]) if (rooms[parent] == Placement::Rest) ++consecutiveRests;
        const auto score = std::make_tuple(fullEliteFloors, eliteFloors < 2 ? 1 : 0,
                                          consecutiveRests, fullRestFloors, elites);
        if (best.empty() || score < bestScore) {
            best = std::move(rooms);
            bestScore = score;
        }
    }
    auto available = budget - static_cast<std::size_t>(std::count_if(best.begin(), best.end(),
        [](Placement room) { return room != Placement::Open; }));
    const auto addExtras = [&](Placement type, unsigned requested) {
        for (unsigned placed = 0; placed < requested && available > requestedShops; ++placed) {
            std::vector<std::size_t> candidates;
            int bestChoiceCount = -1;
            for (int floor = 2; floor <= 11; ++floor) {
                for (auto index : floors[floor]) {
                    if (best[index] != Placement::Open) continue;
                    if (type == Placement::Rest &&
                        (std::any_of(parents[index].begin(), parents[index].end(),
                            [&](auto parent) { return best[parent] == Placement::Rest; }) ||
                         std::any_of(map.nodes[index].next.begin(), map.nodes[index].next.end(),
                            [&](int target) { return best[indexById.at(target)] == Placement::Rest; }))) continue;
                    if (type == Placement::ExtraElite) {
                        const auto open = std::count_if(floors[floor].begin(), floors[floor].end(),
                            [&](auto room) { return best[room] == Placement::Open; });
                        if (open < 2 || std::all_of(map.nodes[index].next.begin(), map.nodes[index].next.end(),
                            [&](int id) { return best[indexById.at(id)] == Placement::Rest; })) continue;
                    }
                    // Prefer a room the player can choose alongside a normal fight.
                    int choiceCount = 0;
                    for (auto parent : parents[index]) {
                        for (int sibling : map.nodes[parent].next) {
                            if (sibling != map.nodes[index].id && best[indexById.at(sibling)] == Placement::Open) {
                                ++choiceCount;
                                break;
                            }
                        }
                    }
                    if (choiceCount > bestChoiceCount) {
                        bestChoiceCount = choiceCount;
                        candidates.clear();
                    }
                    if (choiceCount == bestChoiceCount) candidates.push_back(index);
                }
            }
            if (candidates.empty()) break;
            best[candidates[random() % candidates.size()]] = type;
            --available;
        }
    };
    addExtras(Placement::Rest, 3 + (random() & 1U));
    addExtras(Placement::ExtraElite, 2 + (random() & 1U));
    const char* encounters[] = {"relay-yard", "drone-yard", "scrap-crossing"};
    for (std::size_t i = 0; i < map.nodes.size(); ++i) {
        auto& node = map.nodes[i];
        if (!node.type.empty()) continue;
        if (best[i] == Placement::PairedElite || best[i] == Placement::ExtraElite) {
            node.type = "ELITE";
            node.pairedElite = best[i] == Placement::PairedElite;
            node.encounterId = node.floor >= 7 ? "vault-warden" : "furnace-sentinel";
        } else if (best[i] == Placement::Rest) {
            node.type = "REST";
        } else {
            node.type = "BATTLE";
            const auto first = random() % 3;
            auto bestEncounter = std::make_tuple(1000, 1000);
            for (unsigned offset = 0; offset < 3; ++offset) {
                const auto* encounter = encounters[(first + offset) % 3];
                int repeats = 0, sameChoices = 0;
                for (auto parent : parents[i]) {
                    if (map.nodes[parent].encounterId == encounter) ++repeats;
                    for (int sibling : map.nodes[parent].next)
                        if (map.nodes[indexById.at(sibling)].encounterId == encounter) ++sameChoices;
                }
                const auto score = std::make_tuple(repeats, sameChoices);
                if (score < bestEncounter) {
                    bestEncounter = score;
                    node.encounterId = encounter;
                }
            }
        }
    }
    std::vector<std::size_t> shops;
    for (std::size_t i = 0; i < map.nodes.size(); ++i) {
        const auto& node = map.nodes[i];
        if (node.type == "BATTLE" && node.floor >= 5) shops.push_back(i);
    }
    const auto shopCount = std::min({static_cast<std::size_t>(requestedShops), available, shops.size()});
    for (std::size_t i = 0; i < shopCount; ++i) {
        const auto selected = i + random() % (shops.size() - i);
        std::swap(shops[i], shops[selected]);
        auto& merchant = map.nodes[shops[i]];
        merchant.type = "SHOP";
        merchant.encounterId.clear();
    }
    return map;
}

bool AdventureController::selectMapNode(int id) {
    if (state_.phase != "MAP" || std::find(state_.availableNodeIds.begin(),
        state_.availableNodeIds.end(), id) == state_.availableNodeIds.end()) return false;
    const auto node = std::find_if(map_.nodes.begin(), map_.nodes.end(),
                                  [&](const MapNode& item) { return item.id == id; });
    if (node == map_.nodes.end()) return false;
    std::string nextPhase = cardgame::detail::roomFor(node->type).entryPhase();
    if (nextPhase == "SHOP" && !cooperative_) shop_ = ShopSystem::generate(seed_,id,state_);
    state_.currentNodeId = id;
    state_.availableNodeIds.clear();
    state_.phase = std::move(nextPhase);
    return true;
}

bool AdventureController::debugJumpToNode(int id) {
    const auto node = std::find_if(
        map_.nodes.begin(),
        map_.nodes.end(),
        [id](const MapNode& item) { return item.id == id; });
    if (node == map_.nodes.end()) {
        return false;
    }
    std::string nextPhase =
        cardgame::detail::roomFor(node->type).entryPhase();
    if (nextPhase == "SHOP" && !cooperative_) {
        shop_ = ShopSystem::generate(seed_, id, state_);
    }
    state_.currentNodeId = id;
    state_.availableNodeIds.clear();
    state_.phase = std::move(nextPhase);
    pendingGold_ = 0;
    state_.potionReward.clear();
    offeredRelics_.clear();
    return true;
}

std::string AdventureController::battleId() const {
    return "adventure-" + std::to_string(run_) + "-" + std::to_string(state_.currentNodeId);
}

const MapNode& AdventureController::currentNode() const {
    const auto node = std::find_if(map_.nodes.begin(), map_.nodes.end(),
        [&](const MapNode& item) { return item.id == state_.currentNodeId; });
    if (node == map_.nodes.end()) throw std::logic_error("Current map node not found");
    return *node;
}

BattleConfig AdventureController::createBattleConfig() const {
    if (state_.phase != "BATTLE") throw std::logic_error("No current adventure battle");
    auto config = demoBattle(seed_ + static_cast<std::uint32_t>(state_.currentNodeId), false);
    config.battleId = battleId();
    config.encounterId = currentNode().encounterId;
    auto& player = config.players.front();
    player = gameplayData().players[state_.characterId == "engineer" ? 0 : 1];
    player.id = 1;
    player.hp = state_.hp;
    player.maxHp = state_.maxHp;
    player.deck = state_.masterDeck;
    player.relics = state_.relicIds;
    player.potionIds = state_.potionIds;
    for (const auto& id : player.deck) {
        if (!id.empty() && id.back() == '+') {
            const auto base = id.substr(0, id.size() - 1);
            config.cards.try_emplace(id, upgradeDefinition(config.cards.at(base)));
        }
    }
    config.enemies = gameplayData().encounters.at(config.encounterId);
    return config;
}

bool AdventureController::completeBattle(const BattleSummary& summary) {
    if (state_.phase != "BATTLE" || summary.battleId != battleId() ||
        summary.players.size() != 1 || summary.players.front().id != 1 ||
        summary.players.front().finalHp < 0 || summary.players.front().finalHp > state_.maxHp)
        return false;
    // Combat may consume items but cannot invent, duplicate or reorder them.
    auto remaining = summary.players.front().potionIds;
    auto cursor = state_.potionIds.begin();
    for (const auto& id : remaining) {
        cursor = std::find(cursor,state_.potionIds.end(),id);
        if (cursor == state_.potionIds.end()) return false;
        ++cursor;
    }
    switch (summary.result) {
    case BattlePhase::Victory: {
        if (!summary.players.front().finalHp) return false;
        const auto reward = cardgame::detail::roomFor(currentNode().type).onVictory();
        if (std::string_view(reward.nextPhase) == "RELIC_REWARD") {
            std::vector<std::string> options;
            for (const auto& id : eliteRelics)
                if (std::find(state_.relicIds.begin(), state_.relicIds.end(), id) == state_.relicIds.end() &&
                    std::find(state_.relicIds.begin(), state_.relicIds.end(), id + "+") == state_.relicIds.end())
                    options.push_back(id);
            std::mt19937 rewardRandom(seed_ + static_cast<std::uint32_t>(state_.currentNodeId));
            sampleChoices(options, 3, rewardRandom);
            offeredRelics_ = std::move(options);
        }
        if (std::string_view(reward.nextPhase) != "VICTORY") {
            const auto& data = gameplayData();
            const auto chance = std::string_view(reward.nextPhase)=="RELIC_REWARD" ?
                data.shop.eliteDrop : data.shop.normalDrop;
            std::seed_seq domain{seed_, static_cast<std::uint32_t>(state_.currentNodeId), rewardOwner_, 0x504f544eU};
            std::mt19937 rng(domain);
            if (int(rng()%100)<chance)
                state_.potionReward=std::next(data.potions.begin(),rng()%data.potions.size())->first; // One roll per victory.
        }
        state_.phase = reward.nextPhase;
        pendingGold_ = reward.gold;
        break;
    }
    case BattlePhase::Defeat:
        if (summary.players.front().finalHp) return false;
        state_.phase = "DEFEAT";
        break;
    case BattlePhase::Aborted:
        state_.phase = "ABORTED";
        break;
    default: return false;
    }
    state_.potionIds=std::move(remaining);
    state_.hp = summary.players.front().finalHp;
    return true;
}

RewardDTO AdventureController::getReward() const {
    if (state_.phase != "REWARD") return {};
    const auto& definitions = gameplayData().cards;
    RewardDTO reward;
    for (const auto& [id, definition] : definitions) {
        if (!id.empty() && id.back() != '+' && definition.type != CardType::Status &&
            definition.type != CardType::Curse && !gameplayData().starterOnlyCards.count(id))
            reward.choices.push_back(id);
    }
    // A reward roll has a separate random stream from combat and shops.
    std::seed_seq domain{seed_, static_cast<std::uint32_t>(state_.currentNodeId), 0x43415244U};
    std::mt19937 random(domain);
    sampleChoices(reward.choices, 3, random);
    return reward;
}

bool AdventureController::claimGoldReward() {
    if ((state_.phase != "REWARD" &&
         state_.phase != "RELIC_REWARD" &&
         state_.phase != "POTION_REWARD") ||
        pendingGold_ <= 0) {
        return false;
    }
    state_.gold += pendingGold_;
    pendingGold_ = 0;
    return true;
}

bool AdventureController::chooseCardReward(const CardDefinitionId& id) {
    const auto reward = getReward();
    if (std::find(reward.choices.begin(), reward.choices.end(), id) == reward.choices.end()) return false;
    state_.masterDeck.push_back(id);
    advance();
    return true;
}

bool AdventureController::skipReward() {
    if (state_.phase != "REWARD" && state_.phase != "RELIC_REWARD") return false;
    offeredRelics_.clear();
    advance();
    return true;
}

bool AdventureController::rest() {
    if (state_.phase != "REST") return false;
    state_.hp += std::min(state_.maxHp * 3 / 10, state_.maxHp - state_.hp);
    advance();
    return true;
}

std::vector<std::string> AdventureController::getRelicReward() const {
    return offeredRelics_;
}

bool AdventureController::chooseRelicReward(const std::string& id) {
    if (state_.phase != "RELIC_REWARD" ||
        std::find(offeredRelics_.begin(), offeredRelics_.end(), id) == offeredRelics_.end()) return false;
    state_.relicIds.push_back(id);
    offeredRelics_.clear();
    advance();
    return true;
}

bool AdventureController::upgradeCard(std::size_t deckIndex) {
    if (state_.phase != "REST" || deckIndex >= state_.masterDeck.size()) return false;
    auto& id = state_.masterDeck[deckIndex];
    if (id.empty() || id.back() == '+') return false;
    id += '+';
    advance();
    return true;
}

bool AdventureController::removeCard(std::size_t deckIndex) {
    if (state_.phase != "REST" || state_.masterDeck.size() <= 1 ||
        deckIndex >= state_.masterDeck.size()) return false;
    auto& deck = state_.masterDeck;
    deck.erase(deck.begin() + static_cast<std::ptrdiff_t>(deckIndex));
    advance();
    return true;
}

std::vector<ShopItem> AdventureController::getShop() const {
    return state_.phase=="SHOP" ? shop_ : std::vector<ShopItem>{};
}

ShopView AdventureController::getShopView() const {
    if (state_.phase!="SHOP") return {};
    return ShopSystem::view(state_,shop_,battleId(),shopRevision_);
}

std::string AdventureController::tryBuyShopItem(std::size_t index) {
    auto state = state_;
    auto stock = shop_;
    auto error=ShopSystem::buy(state,stock,index);
    if (!error.empty()) return error;
    state_=std::move(state);
    shop_=std::move(stock);
    ++shopRevision_;
    return "OK";
}

bool AdventureController::buyShopItem(std::size_t index) {
    return tryBuyShopItem(index)=="OK";
}

std::string AdventureController::claimPotionReward() {
    if (state_.potionReward.empty()) return "NO_POTION_REWARD";
    if (state_.potionIds.size()>=std::size_t(state_.potionCapacity)) return "POTION_SLOTS_FULL";
    auto next=*this;
    next.state_.potionIds.push_back(state_.potionReward);
    next.skipPotionReward();
    *this=std::move(next);
    return "OK";
}

bool AdventureController::skipPotionReward() {
    if (state_.potionReward.empty()) return false;
    if (state_.phase=="POTION_REWARD") advance();
    state_.potionReward.clear();
    return true;
}

bool AdventureController::discardPotion(std::size_t slot) {
    if (state_.phase=="BATTLE" || isFinished() || slot>=state_.potionIds.size()) return false;
    state_.potionIds.erase(state_.potionIds.begin()+slot);
    if (state_.phase=="SHOP") ++shopRevision_;
    return true;
}

bool AdventureController::leaveShop() {
    if (state_.phase != "SHOP") return false;
    advance();
    shop_.clear();
    return true;
}

bool AdventureController::upgradeRelic(const std::string& id) {
    if (state_.phase != "REST" ||
        std::find(eliteRelics.begin(), eliteRelics.end(), id) == eliteRelics.end()) return false;
    const auto relic = std::find(state_.relicIds.begin(), state_.relicIds.end(), id);
    if (relic == state_.relicIds.end()) return false;
    *relic += '+';
    advance();
    return true;
}

bool AdventureController::claimTreasure() {
    if (state_.phase != "TREASURE") return false;
    state_.relicIds.push_back("recovery_patch");
    advance();
    return true;
}

void AdventureController::advance() {
    if ((state_.phase=="REWARD" || state_.phase=="RELIC_REWARD") && !state_.potionReward.empty()) {
        state_.phase="POTION_REWARD";
        return;
    }
    state_.availableNodeIds = currentNode().next;
    state_.phase = "MAP";
    pendingGold_ = 0;
}

bool AdventureController::isFinished() const {
    return state_.phase == "VICTORY" || state_.phase == "DEFEAT" || state_.phase == "ABORTED";
}
