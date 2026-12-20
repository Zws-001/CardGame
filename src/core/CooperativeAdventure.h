#pragma once

#include "core/AdventureController.h"

#include <array>

struct CooperativeRoomAction {
    enum class Kind { ChooseCard, ChooseRelic, SkipReward, Rest, UpgradeCard,
                      UpgradeRelic, RemoveCard, BuyItem, SubmitPurchase, LeaveShop, ClearSelection, SkipPurchase,
                      ClaimPotion, SkipPotion, DiscardPotion, ReplacePotion };
    Kind kind;
    std::size_t index = 0;
    std::string id;
    // Shared player decisions. The two modes settle shop purchases differently.
    std::string applyPersonal(AdventureController& player) const;
    bool isShop() const {
        return kind == Kind::BuyItem || kind == Kind::SubmitPurchase || kind == Kind::LeaveShop ||
               kind == Kind::ClearSelection || kind == Kind::SkipPurchase;
    }
};

struct CooperativeAdventureView {
    Revision revision = 0;
    std::uint32_t seed = 0;
    AdventureSnapshot player;
    bool waitingForPartner = false;
    std::vector<CardDefinitionId> cardRewards;
    std::vector<std::string> relicRewards;
    std::vector<ShopItem> shop;
    ShopView shopView;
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
    std::string tryAct(PlayerId, const CooperativeRoomAction&, Revision expected);
    bool act(PlayerId player, const CooperativeRoomAction& action, Revision expected);
    std::optional<BattleConfig> battleConfig() const;
    bool completeBattle(const BattleSummary& summary);
    bool abort();

private:
    std::optional<std::size_t> memberIndex(PlayerId player) const;
    std::string battleId(int nodeId) const;

    std::string shopAction(std::size_t, const CooperativeRoomAction&);
    std::vector<ShopItem> sharedShop_;
    std::array<ShopSelectionView,2> choices_{};
    std::string resolution_;
    std::string runId_;
    std::array<Member, 2> members_;
    std::array<AdventureController, 2> players_;
    Revision revision_ = 0;
    bool aborted_ = false;
};
