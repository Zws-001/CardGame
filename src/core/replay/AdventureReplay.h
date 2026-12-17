#pragma once

#include "core/AdventureController.h"
#include <filesystem>

namespace cardgame::replay {
class AdventurePlayback;
class AdventureReplay {
public:
    enum class Kind { Enter, CardReward, RelicReward, Skip, Rest, UpgradeCard, UpgradeRelic,
                      RemoveCard, Buy, LeaveShop, Play, EndTurn, Abort, ClaimPotion, SkipPotion, UsePotion, DiscardPotion, ReplacePotion };
    struct Action {
        Kind kind;
        int index = 0; // Node ID, deck slot or shop slot.
        std::string id;
        std::vector<EntityId> targets;
        std::vector<CardInstanceId> discards;
    };

    AdventureReplay(std::uint32_t seed, std::string character);
    explicit AdventureReplay(std::string character);
    std::uint32_t seed() const { return seed_; }
    bool submit(Action action);
    const AdventureController& adventure() const { return adventure_; }
    const BattleEngine* battle() const { return battle_ ? &*battle_ : nullptr; }
    const std::vector<BattleEvent>& lastEvents() const { return lastEvents_; }
    std::size_t actionCount() const { return entries_.size(); }
    void save(const std::filesystem::path&) const;
    static AdventureReplay loadAndVerify(const std::filesystem::path&);

private:
    friend class AdventurePlayback;
    struct Entry { Action action; std::uint64_t checkpoint; };
    static bool apply(AdventureController&, std::optional<BattleEngine>&, const Action&, std::vector<BattleEvent>&);
    static std::uint64_t checkpoint(const AdventureController&, const std::optional<BattleEngine>&);

    std::uint32_t seed_;
    std::string character_;
    AdventureController adventure_;
    std::optional<BattleEngine> battle_;
    std::vector<Entry> entries_;
    std::vector<BattleEvent> lastEvents_;
    std::uint64_t initialCheckpoint_ = 0;
};

class AdventurePlayback {
public:
    explicit AdventurePlayback(AdventureReplay recording);
    bool step();
    const AdventureReplay::Action& nextAction() const { return recording_.entries_.at(position()).action; }
    const AdventureReplay& current() const { return current_; }
    std::size_t position() const { return current_.actionCount(); }
    std::size_t size() const { return recording_.actionCount(); }
private:
    AdventureReplay recording_, current_;
};
}
