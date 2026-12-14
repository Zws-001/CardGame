#include "core/replay/AdventureReplay.h"
#include "core/GameplayData.h"
#include "core/GameplaySeed.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace cardgame::replay {
namespace {
constexpr std::size_t MaxActions = 20000;
bool validText(const std::string& value) {
    return value.size() <= 128 && value.find_first_of("\r\n") == std::string::npos;
}
}

AdventureReplay::AdventureReplay(std::uint32_t seed, std::string character)
    : seed_(seed), character_(std::move(character)), adventure_(seed) {
    if (!adventure_.startAdventure(character_)) throw std::invalid_argument("Unknown adventure character");
    initialCheckpoint_ = checkpoint(adventure_, battle_);
}

AdventureReplay::AdventureReplay(std::string character)
    : AdventureReplay(newGameplaySeed(), std::move(character)) {}

bool AdventureReplay::submit(Action action) {
    if (entries_.size() >= MaxActions || action.index < 0 || !validText(action.id) ||
        action.targets.size() > 1 || action.discards.size() > 9 ||
        !std::all_of(action.discards.begin(), action.discards.end(), validText)) return false;
    auto nextAdventure = adventure_;
    auto nextBattle = battle_;
    std::vector<BattleEvent> events;
    if (!apply(nextAdventure, nextBattle, action, events)) return false;
    entries_.push_back({std::move(action), checkpoint(nextAdventure, nextBattle)});
    adventure_ = std::move(nextAdventure);
    battle_ = std::move(nextBattle);
    lastEvents_ = std::move(events);
    return true;
}

bool AdventureReplay::apply(AdventureController& adventure, std::optional<BattleEngine>& battle,
                            const Action& action, std::vector<BattleEvent>& events) {
    switch (action.kind) {
    case Kind::ClaimPotion: return adventure.claimPotionReward()=="OK";
    case Kind::ReplacePotion: return adventure.replacePotionReward(action.index)=="OK";
    case Kind::SkipPotion: return adventure.skipPotionReward();
    case Kind::DiscardPotion:
        if (adventure.getSnapshot().phase!="BATTLE") return adventure.discardPotion(action.index);
        [[fallthrough]];
    case Kind::UsePotion:
        if (!action.targets.empty() || !action.discards.empty()) return false;
        break;
    case Kind::Enter:
        if (!adventure.selectMapNode(action.index)) return false;
        if (adventure.getSnapshot().phase == "BATTLE") {
            battle.emplace();
            battle->initialize(adventure.createBattleConfig());
            events = battle->currentEvents();
        }
        return true;
    case Kind::CardReward: return adventure.chooseCardReward(action.id);
    case Kind::RelicReward: return adventure.chooseRelicReward(action.id);
    case Kind::Skip: return adventure.skipReward();
    case Kind::Rest: return adventure.rest();
    case Kind::UpgradeCard: return adventure.upgradeCard(action.index);
    case Kind::UpgradeRelic: return adventure.upgradeRelic(action.id);
    case Kind::RemoveCard: return adventure.removeCard(action.index);
    case Kind::Buy: return adventure.buyShopItem(action.index);
    case Kind::LeaveShop: return adventure.leaveShop();
    case Kind::Play:
    case Kind::EndTurn:
    case Kind::Abort:
        break;
    default: return false;
    }
    if (!battle || battle->isFinished()) return false;
    const int round = battle->snapshotFor(1).round;
    const auto revision = battle->getRevision();
    if (action.kind == Kind::Abort) {
        battle->abortBattle(action.id);
        events = battle->currentEvents();
    } else {
        auto result = (action.kind==Kind::UsePotion || action.kind==Kind::DiscardPotion)
            ? battle->usePotion({1,round,std::size_t(action.index),revision,action.kind==Kind::DiscardPotion})
            : action.kind == Kind::Play
            ? battle->playCard({1, round, action.id, action.targets, action.discards, revision})
            : battle->endTurn({1, round, revision});
        if (!result.success) return false;
        events = std::move(result.events);
    }
    return !battle->isFinished() || adventure.completeBattle(battle->summary());
}

std::uint64_t AdventureReplay::checkpoint(const AdventureController& adventure,
                                          const std::optional<BattleEngine>& battle) {
    std::ostringstream state;
    state.imbue(std::locale::classic());
    const auto view = adventure.getSnapshot();
    state << std::quoted(view.characterId) << ' ' << std::quoted(view.phase) << ' '
          << view.currentNodeId << ' ' << view.hp << ' ' << view.maxHp << ' ' << view.gold;
    state << " potion " << std::quoted(view.potionReward) << ' ' << view.potionCapacity;
    for (int id : view.availableNodeIds) state << ' ' << id;
    const auto cardRewards = adventure.getReward().choices;
    const auto relicRewards = adventure.getRelicReward();
    for (const auto* list : {&view.masterDeck, &view.relicIds, &view.potionIds, &cardRewards, &relicRewards}) {
        state << " | " << list->size();
        for (const auto& value : *list) state << ' ' << std::quoted(value);
    }
    for (const auto& item : adventure.getShop())
        state << ' ' << std::quoted(item.id) << ' ' << item.type << ' ' << item.price << ' ' << item.sold;
    for (const auto& node : adventure.getMap().nodes) {
        state << " | " << node.id << ' ' << node.type << ' ' << std::quoted(node.encounterId)
              << ' ' << node.floor << ' ' << node.column << ' ' << node.pairedElite;
        for (int to : node.next) state << ' ' << to;
    }
    if (battle) state << " | battle " << battle->stateDigest();
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : state.str()) hash = (hash ^ byte) * 1099511628211ULL;
    return hash;
}

void AdventureReplay::save(const std::filesystem::path& file) const {
    std::ofstream out(file, std::ios::binary);
    out.imbue(std::locale::classic());
    out << "CARDGAME_RUN 1 " << AdventureController::MapVersion << ' ' << BattleEngine::RulesVersion
        << ' ' << gameplayData().version << ' ' << seed_ << ' ' << std::quoted(character_) << ' '
        << initialCheckpoint_ << ' ' << entries_.size() << '\n';
    for (const auto& entry : entries_) {
        const auto& action = entry.action;
        out << static_cast<int>(action.kind) << ' ' << action.index << ' ' << std::quoted(action.id)
            << ' ' << action.targets.size();
        for (auto target : action.targets) out << ' ' << target;
        out << ' ' << action.discards.size();
        for (const auto& card : action.discards) out << ' ' << std::quoted(card);
        out << ' ' << entry.checkpoint << '\n';
    }
    out.close();
    if (!out) throw std::runtime_error("Could not save adventure replay");
}

AdventureReplay AdventureReplay::loadAndVerify(const std::filesystem::path& file) {
    if (std::filesystem::file_size(file) > 32 * 1024 * 1024)
        throw std::runtime_error("Replay file too large");
    std::ifstream in(file, std::ios::binary);
    in.imbue(std::locale::classic());
    std::string magic, mapVersion, rulesVersion, contentVersion, character;
    int format;
    std::uint32_t seed;
    std::uint64_t initial;
    std::size_t count;
    if (!(in >> magic >> format >> mapVersion >> rulesVersion >> contentVersion >> seed >>
          std::quoted(character) >> initial >> count) || magic != "CARDGAME_RUN" || format != 1 ||
        mapVersion != AdventureController::MapVersion || rulesVersion != BattleEngine::RulesVersion ||
        contentVersion != gameplayData().version || count > MaxActions)
        throw std::runtime_error("Unsupported or invalid adventure replay");
    AdventureReplay replay(seed, std::move(character));
    if (replay.initialCheckpoint_ != initial) throw std::runtime_error("Replay initial state differs");
    for (std::size_t i = 0; i < count; ++i) {
        const auto failure = [&] {
            return std::runtime_error("Invalid or divergent replay action " + std::to_string(i + 1));
        };
        Action action{};
        int kind;
        std::size_t size;
        std::uint64_t expected;
        if (!(in >> kind >> action.index >> std::quoted(action.id) >> size) ||
            kind < 0 || kind > static_cast<int>(Kind::ReplacePotion) || size > 1) throw failure();
        action.kind = static_cast<Kind>(kind);
        action.targets.resize(size);
        for (auto& target : action.targets) if (!(in >> target)) throw failure();
        if (!(in >> size) || size > 9) throw failure();
        action.discards.resize(size);
        for (auto& card : action.discards) if (!(in >> std::quoted(card))) throw failure();
        if (!(in >> expected) || !replay.submit(std::move(action)) ||
            replay.entries_.back().checkpoint != expected) throw failure();
    }
    in >> std::ws;
    if (!in.eof()) throw std::runtime_error("Unexpected data after replay actions");
    return replay;
}

AdventurePlayback::AdventurePlayback(AdventureReplay recording)
    : recording_(std::move(recording)), current_(recording_.seed_, recording_.character_) {}

bool AdventurePlayback::step() {
    if (position() == size()) return false;
    const auto& next = recording_.entries_[position()];
    if (!current_.submit(next.action) || current_.entries_.back().checkpoint != next.checkpoint)
        throw std::runtime_error("Replay diverged at step " + std::to_string(position() + 1));
    return true;
}
}
