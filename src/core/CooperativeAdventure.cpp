#include "core/CooperativeAdventure.h"
#include "core/TransactionProbe.h"

#include <algorithm>
#include "core/ShopSystem.h"
#include <stdexcept>
#include <utility>

CooperativeAdventure::CooperativeAdventure(std::string runId, std::uint32_t seed, Member host, Member guest)
    : runId_(std::move(runId)), members_{std::move(host), std::move(guest)},
      players_{AdventureController(seed), AdventureController(seed)} {
    if (runId_.empty() || !members_[0].id || !members_[1].id || members_[0].id == members_[1].id ||
        !players_[0].startAdventure(members_[0].characterId) ||
        !players_[1].startAdventure(members_[1].characterId))
        throw std::invalid_argument("Invalid cooperative adventure setup");
    for (std::size_t i=0;i<2;++i) {
        players_[i].rewardOwner_=members_[i].id;
        players_[i].cooperative_=true;
    }
}

std::optional<std::size_t> CooperativeAdventure::memberIndex(PlayerId player) const {
    for (std::size_t i = 0; i < members_.size(); ++i)
        if (members_[i].id == player) return i;
    return std::nullopt;
}

std::string CooperativeAdventure::battleId(int nodeId) const {
    return runId_ + '-' + std::to_string(nodeId);
}

std::optional<CooperativeAdventureView> CooperativeAdventure::view(PlayerId player) const {
    const auto index = memberIndex(player);
    if (!index) return std::nullopt;
    const auto& own = players_[*index];
    CooperativeAdventureView result{revision_, own.seed(), own.getSnapshot()};
    if (aborted_) {
        result.player.phase = "ABORTED";
        result.player.availableNodeIds.clear();
        return result;
    }
    result.waitingForPartner = result.player.phase == "MAP" &&
                              players_[1 - *index].state_.phase != "MAP";
    if (result.waitingForPartner) result.player.availableNodeIds.clear();
    result.cardRewards = own.getReward().choices;
    result.relicRewards = own.getRelicReward();
    if (!sharedShop_.empty()) {
        result.shop=sharedShop_;
        auto& shop=result.shopView;
        shop=ShopSystem::view(result.player,sharedShop_,battleId(result.player.currentNodeId),revision_);
        shop.selections.assign(choices_.begin(),choices_.end());
        shop.lastResolution=resolution_;
        shop.waitingForPartner=choices_[*index].choice!="NONE" && choices_[1-*index].choice=="NONE";
    }
    return result;
}

bool CooperativeAdventure::selectNode(PlayerId player, int nodeId, Revision expected) {
    if (aborted_ || player != members_[0].id || expected != revision_) return false;
    // Both players must accept the same move before either leaves the room.
    auto next = players_;
    if (!next[0].selectMapNode(nodeId) || !next[1].selectMapNode(nodeId)) return false;
    transaction_probe::checkpoint();
    if (next[0].state_.phase=="SHOP") {
        auto inventory=ShopSystem::generate(next[0].seed(),nodeId,next[0].state_,&next[1].state_);
        std::array<ShopSelectionView,2> choices{{{members_[0].id},{members_[1].id}}};
        sharedShop_=std::move(inventory);
        choices_=std::move(choices);
        resolution_.clear();
    }
    players_ = std::move(next);
    ++revision_;
    return true;
}

std::string CooperativeRoomAction::applyPersonal(AdventureController& player) const {
    bool accepted = false;
    switch (kind) {
    case Kind::ChooseCard: accepted = player.chooseCardReward(id); break;
    case Kind::ChooseRelic: accepted = player.chooseRelicReward(id); break;
    case Kind::SkipReward: accepted = player.skipReward(); break;
    case Kind::Rest: accepted = player.rest(); break;
    case Kind::UpgradeCard: accepted = player.upgradeCard(index); break;
    case Kind::UpgradeRelic: accepted = player.upgradeRelic(id); break;
    case Kind::RemoveCard: accepted = player.removeCard(index); break;
    case Kind::ClaimPotion: return player.claimPotionReward();
    case Kind::ReplacePotion: return player.replacePotionReward(index);
    case Kind::SkipPotion: accepted = player.skipPotionReward(); break;
    case Kind::DiscardPotion: accepted = player.discardPotion(index); break;
    default: return "INVALID_PARAMETER";
    }
    return accepted ? "OK" : "INVALID_PARAMETER";
}

bool CooperativeAdventure::act(PlayerId player, const CooperativeRoomAction& action, Revision expected) {
    return tryAct(player,action,expected)=="OK";
}

std::string CooperativeAdventure::tryAct(PlayerId player, const CooperativeRoomAction& action, Revision expected) {
    const auto index=memberIndex(player);
    if (!index || aborted_) return "INVALID_PARAMETER";
    if (expected!=revision_) return "STALE_STATE";
    if (action.isShop()) {
        transaction_probe::checkpoint();
        auto staged=*this;
        auto code=staged.shopAction(*index,action);
        if (code=="OK") {
            transaction_probe::checkpoint();
            ++staged.revision_;
            *this=std::move(staged);
        }
        return code;
    }
    auto next=players_[*index];
    const auto code = action.applyPersonal(next);
    if (code != "OK") return code;
    players_[*index]=std::move(next);
    resolution_.clear();
    ++revision_;
    return "OK";
}

// Mutates only the staged chapter. A resolved conflict is a published state change.
std::string CooperativeAdventure::shopAction(std::size_t i, const CooperativeRoomAction& action) {
    using Kind=CooperativeRoomAction::Kind;
    auto& buyer=players_[i];
    if (buyer.state_.phase!="SHOP") return "SHOP_NOT_ACTIVE";
    if (!action.id.empty() && action.id!=battleId(buyer.state_.currentNodeId)) return "STALE_STATE";
    auto& mine=choices_[i];
    resolution_.clear();
    if (action.kind == Kind::SubmitPurchase) {
        if (action.id.empty()) return "INVALID_SHOP_SLOT";
        if (mine.choice != "NONE") return "SHOP_SELECTION_ALREADY_SET";
        const auto error = ShopSystem::buy(buyer.state_, sharedShop_, action.index);
        if (!error.empty()) return error;
        resolution_ = "PURCHASED";
        return "OK";
    }
    // Earlier recordings resolve two selections together.
    if (action.kind==Kind::LeaveShop) {
        if (!buyer.leaveShop()) return "SHOP_NOT_ACTIVE";
        mine={members_[i].id,"LEFT"};
    } else if (action.kind==Kind::ClearSelection) {
        if (mine.choice=="NONE") return "NO_SHOP_SELECTION";
        mine={members_[i].id};
        return "OK";
    } else {
        if (mine.choice!="NONE") return "SHOP_SELECTION_ALREADY_SET";
        if (action.kind==Kind::SkipPurchase) {
            if (choices_[1-i].choice=="LEFT") return "PARTNER_LEFT";
            mine.choice="SKIP";
        } else {
            auto error=ShopSystem::check(buyer.state_,sharedShop_,action.index);
            // Reject malformed slots without disturbing another player's selection.
            // A valid second slot that fails affordability/capacity ends the pair.
            if (!error.empty() && (choices_[1-i].choice!="BUY" ||
                error=="INVALID_SHOP_SLOT" || error=="SHOP_ITEM_SOLD")) return error;
            mine={members_[i].id,"BUY",int(action.index)};
        }
    }
    if (choices_[1-i].choice=="NONE") return "OK";
    if (mine.choice=="LEFT" && choices_[1-i].choice=="LEFT") {
        sharedShop_.clear();
        return "OK";
    }
    if (mine.slotIndex>=0 && mine.slotIndex==choices_[1-i].slotIndex) {
        resolution_="SAME_SHOP_ITEM";
    } else {
        auto inventory=sharedShop_;
        std::array<AdventureSnapshot,2> buyers{players_[0].state_,players_[1].state_};
        resolution_="SKIPPED";
        for (std::size_t j=0;j<2;++j) if (choices_[j].choice=="BUY") {
            if (!ShopSystem::buy(buyers[j],inventory,choices_[j].slotIndex).empty()) {
                resolution_="SHOP_TRANSACTION_REJECTED";
                break;
            }
            transaction_probe::checkpoint();
            resolution_="PURCHASED";
        }
        if (resolution_=="PURCHASED") {
            for (std::size_t j=0;j<2;++j) players_[j].state_=std::move(buyers[j]);
            sharedShop_=std::move(inventory);
        }
    }
    for (auto& choice:choices_) if (choice.choice!="LEFT") choice={choice.playerId};
    return "OK";
}

std::optional<BattleConfig> CooperativeAdventure::battleConfig() const {
    const auto& host = players_[0].state_;
    const auto& guest = players_[1].state_;
    if (aborted_ || host.phase != "BATTLE" || guest.phase != "BATTLE" ||
        host.currentNodeId != guest.currentNodeId) return std::nullopt;
    auto config = players_[0].createBattleConfig();
    config.battleId = battleId(host.currentNodeId);
    players_[1].appendBattlePlayer(config);
    for (std::size_t i = 0; i < members_.size(); ++i) {
        config.players[i].id = members_[i].id;
        config.players[i].nickname = members_[i].nickname;
    }
    return config;
}

bool CooperativeAdventure::completeBattle(const BattleSummary& summary) {
    const auto& host = players_[0].state_;
    const auto& guest = players_[1].state_;
    if (aborted_ || host.phase != "BATTLE" || guest.phase != "BATTLE" ||
        summary.battleId != battleId(host.currentNodeId) || summary.players.size() != members_.size())
        return false;
    if (summary.result == BattlePhase::Victory &&
        std::none_of(summary.players.begin(), summary.players.end(), [](const auto& p) { return p.finalHp > 0; }))
        return false;

    // Prepare both outcomes before publishing rewards or changing either HP total.
    auto next = players_;
    for (std::size_t i = 0; i < members_.size(); ++i) {
        const auto row = std::find_if(summary.players.begin(), summary.players.end(),
            [&](const auto& player) { return player.id == members_[i].id; });
        if (row == summary.players.end() || row->finalHp < 0) return false;
        BattleSummary individual = summary;
        individual.battleId = next[i].battleId();
        individual.players = {*row};
        individual.players.front().id = 1;
        if (summary.result == BattlePhase::Victory && !individual.players.front().finalHp)
            individual.players.front().finalHp = 1;
        if (!next[i].completeBattle(individual)) return false;
        transaction_probe::checkpoint();
    }
    players_ = std::move(next);
    ++revision_;
    return true;
}

bool CooperativeAdventure::abort() {
    if (aborted_ || players_[0].isFinished() || players_[1].isFinished()) return false;
    aborted_ = true;
    ++revision_;
    return true;
}
