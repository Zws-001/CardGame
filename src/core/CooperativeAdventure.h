#pragma once

#include "core/AdventureController.h"

#include <array>

struct CooperativeRoomAction {
    enum class Kind { ChooseCard, ChooseRelic, SkipReward, Rest, UpgradeCard,
                      UpgradeRelic, RemoveCard, BuyItem, LeaveShop };
    Kind kind;
    std::size_t index = 0;
    std::string id;
};

struct CooperativeAdventureView {
    Revision revision = 0;
    std::uint32_t seed = 0;
    AdventureSnapshot player;
    bool waitingForPartner = false;
    std::vector<CardDefinitionId> cardRewards;
    std::vector<std::string> relicRewards;
    std::vector<ShopItem> shop;
};

// Network serializes host commands. Core validates the phase and expected chapter
// revision again so stale room actions cannot commit even without a cached receipt.
class CooperativeAdventure {
public:
    struct Member { PlayerId id; std::string characterId, nickname; };

    CooperativeAdventure(std::string runId, std::uint32_t seed, Member host, Member guest);
    MapDTO map() const { return players_.front().getMap(); }
    std::optional<CooperativeAdventureView> view(PlayerId player) const;
    bool selectNode(PlayerId player, int nodeId, Revision expected);
    bool act(PlayerId player, const CooperativeRoomAction& action, Revision expected);
    std::optional<BattleConfig> battleConfig() const;
    bool completeBattle(const BattleSummary& summary);
    bool abort();

private:
    std::optional<std::size_t> memberIndex(PlayerId player) const;
    std::string battleId(int nodeId) const;

    std::string runId_;
    std::array<Member, 2> members_;
    std::array<AdventureController, 2> players_;
    Revision revision_ = 0;
    bool aborted_ = false;
};
