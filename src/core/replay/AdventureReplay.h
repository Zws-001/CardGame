#pragma once

#include "core/AdventureController.h"
#include <filesystem>

namespace cardgame::replay {
class AdventureReplay {
public:
    enum class Kind { Enter, CardReward, RelicReward, Skip, Rest, UpgradeCard, UpgradeRelic,
                      RemoveCard, Buy, LeaveShop, Play, EndTurn, Abort };
    struct Action {
        Kind kind;
        int index = 0; // Node ID, deck slot or shop slot.
        std::string id;
        std::vector<EntityId> targets;
        std::vector<CardInstanceId> discards;
    };

    AdventureReplay(std::uint32_t seed, std::string character);
    bool submit(Action action);
    const AdventureController& adventure() const { return adventure_; }
    const BattleEngine* battle() const { return battle_ ? &*battle_ : nullptr; }
    std::size_t actionCount() const { return entries_.size(); }
    void save(const std::filesystem::path&) const;
    static AdventureReplay loadAndVerify(const std::filesystem::path&);

private:
    struct Entry { Action action; std::uint64_t checkpoint; };
    static bool apply(AdventureController&, std::optional<BattleEngine>&, const Action&);
    static std::uint64_t checkpoint(const AdventureController&, const std::optional<BattleEngine>&);

    std::uint32_t seed_;
    std::string character_;
    AdventureController adventure_;
    std::optional<BattleEngine> battle_;
    std::vector<Entry> entries_;
    std::uint64_t initialCheckpoint_ = 0;
};
}
