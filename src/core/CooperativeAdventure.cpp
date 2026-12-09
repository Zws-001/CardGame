#include "core/CooperativeAdventure.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

CooperativeAdventure::CooperativeAdventure(std::string runId, std::uint32_t seed, Member host, Member guest)
    : runId_(std::move(runId)), members_{std::move(host), std::move(guest)},
      players_{AdventureController(seed), AdventureController(seed)} {
    if (runId_.empty() || !members_[0].id || !members_[1].id || members_[0].id == members_[1].id ||
        !players_[0].startAdventure(members_[0].characterId) ||
        !players_[1].startAdventure(members_[1].characterId))
        throw std::invalid_argument("Invalid cooperative adventure setup");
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
                              players_[1 - *index].getSnapshot().phase != "MAP";
    if (result.waitingForPartner) result.player.availableNodeIds.clear();
    result.cardRewards = own.getReward().choices;
    result.relicRewards = own.getRelicReward();
    result.shop = own.getShop();
    return result;
}

bool CooperativeAdventure::selectNode(PlayerId player, int nodeId, Revision expected) {
    if (aborted_ || player != members_[0].id || expected != revision_) return false;
    // Both players must accept the same move before either leaves the room.
    auto next = players_;
    if (!next[0].selectMapNode(nodeId) || !next[1].selectMapNode(nodeId)) return false;
    players_ = std::move(next);
    ++revision_;
    return true;
}

bool CooperativeAdventure::act(PlayerId player, const CooperativeRoomAction& action, Revision expected) {
    const auto index = memberIndex(player);
    if (aborted_ || !index || expected != revision_) return false;
    // The copied progress includes both the wallet and the personal shop inventory.
    auto next = players_[*index];
    bool accepted = false;
    using Kind = CooperativeRoomAction::Kind;
    switch (action.kind) {
    case Kind::ChooseCard: accepted = next.chooseCardReward(action.id); break;
    case Kind::ChooseRelic: accepted = next.chooseRelicReward(action.id); break;
    case Kind::SkipReward: accepted = next.skipReward(); break;
    case Kind::Rest: accepted = next.rest(); break;
    case Kind::UpgradeCard: accepted = next.upgradeCard(action.index); break;
    case Kind::UpgradeRelic: accepted = next.upgradeRelic(action.id); break;
    case Kind::RemoveCard: accepted = next.removeCard(action.index); break;
    case Kind::BuyItem: accepted = next.buyShopItem(action.index); break;
    case Kind::LeaveShop: accepted = next.leaveShop(); break;
    }
    if (!accepted) return false;
    players_[*index] = std::move(next);
    ++revision_;
    return true;
}

std::optional<BattleConfig> CooperativeAdventure::battleConfig() const {
    const auto host = players_[0].getSnapshot();
    const auto guest = players_[1].getSnapshot();
    if (aborted_ || host.phase != "BATTLE" || guest.phase != "BATTLE" ||
        host.currentNodeId != guest.currentNodeId) return std::nullopt;
    auto config = players_[0].createBattleConfig();
    auto partner = players_[1].createBattleConfig();
    config.battleId = battleId(host.currentNodeId);
    config.cards.merge(partner.cards);
    config.players.push_back(std::move(partner.players.front()));
    for (std::size_t i = 0; i < members_.size(); ++i) {
        config.players[i].id = members_[i].id;
        config.players[i].nickname = members_[i].nickname;
    }
    return config;
}

bool CooperativeAdventure::completeBattle(const BattleSummary& summary) {
    const auto host = players_[0].getSnapshot();
    const auto guest = players_[1].getSnapshot();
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
        individual.battleId = next[i].createBattleConfig().battleId;
        individual.players = {*row};
        individual.players.front().id = 1;
        if (summary.result == BattlePhase::Victory && !individual.players.front().finalHp)
            individual.players.front().finalHp = 1;
        if (!next[i].completeBattle(individual)) return false;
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
