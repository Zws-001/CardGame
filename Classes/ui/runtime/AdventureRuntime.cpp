#include "ui/runtime/AdventureRuntime.h"

#include "application/LocalBattleGateway.h"
#include "core/replay/AdventureHistory.h"

#include <algorithm>

namespace frontend::ui::runtime {
using Kind = cardgame::replay::AdventureReplay::Kind;

namespace {

std::string coreCharacterId(const std::string& roomCharacterId) {
    return roomCharacterId == "silent" ? "pathfinder" : "engineer";
}

}  // namespace

AdventureRuntime& AdventureRuntime::instance() {
    static AdventureRuntime runtime;
    return runtime;
}

AdventureRuntime::~AdventureRuntime() {
    stopBattle();
}

bool AdventureRuntime::start(const std::string& roomCharacterId) {
    reset();
    if (!controller_.startAdventure(coreCharacterId(roomCharacterId))) {
        return false;
    }
    map_ = controller_.getMap();
    return true;
}

void AdventureRuntime::reset() {
    if (battleActive() && adventure().phase == "BATTLE") {
        actions_.push_back({Kind::Abort, 0, "QUIT"});
        saveHistory();
    }
    stopBattle();
    actions_.clear();
    saveFailed_ = false;
    controller_ = AdventureController{};
    map_ = {};
    battleSnapshot_ = {};
    revision_ = 0;
    summaryCommitted_ = false;
}

bool AdventureRuntime::active() const {
    return adventure().phase != "IDLE";
}

bool AdventureRuntime::record(bool accepted, Action action) {
    if (accepted) {
        actions_.push_back(std::move(action));
        if (controller_.isFinished()) saveHistory();
    }
    return accepted;
}

void AdventureRuntime::saveHistory() {
    // Rebuild only at settlement, so live combat has a single source of truth.
    try {
        cardgame::replay::AdventureReplay run(controller_.seed(), adventure().characterId);
        for (const auto& action : actions_)
            if (!run.submit(action)) throw std::runtime_error("Divergent solo history");
        const auto final = run.adventure().getSnapshot();
        const auto live = adventure();
        if (controller_.isFinished() &&
            (final.phase != live.phase || final.currentNodeId != live.currentNodeId ||
             final.hp != live.hp || final.gold != live.gold || final.masterDeck != live.masterDeck ||
             final.relicIds != live.relicIds || final.potionIds != live.potionIds))
            throw std::runtime_error("Solo history differs from the finished adventure");
        cardgame::replay::AdventureHistory("history/solo").saveCompleted(run);
    } catch (const std::exception&) {
        saveFailed_ = true;
    }
}

const AdventureController& AdventureRuntime::controller() const {
    return controller_;
}

AdventureSnapshot AdventureRuntime::adventure() const {
    return controller_.getSnapshot();
}

const MapDTO& AdventureRuntime::map() const {
    return map_;
}

const MapNode* AdventureRuntime::findNode(int nodeId) const {
    const auto& nodes = map().nodes;
    const auto found = std::find_if(
        nodes.begin(),
        nodes.end(),
        [nodeId](const MapNode& node) { return node.id == nodeId; });
    return found == nodes.end() ? nullptr : &*found;
}

bool AdventureRuntime::selectNode(int nodeId) {
    return record(controller_.selectMapNode(nodeId), {Kind::Enter, nodeId});
}

bool AdventureRuntime::beginBattle() {
    stopBattle();
    if (adventure().phase != "BATTLE") {
        return false;
    }

    const auto config = controller_.createBattleConfig();
    gateway_ = std::make_unique<LocalBattleGateway>(
        config,
        config.players.front().id);
    battleActive_ = true;
    summaryCommitted_ = false;

    gateway_->setUpdateHandler(
        [this]
        (Revision revision,
         const BattleSnapshot& snapshot,
         const std::vector<BattleEvent>& events,
         std::uint64_t lastEventId) {
            revision_ = revision;
            battleSnapshot_ = snapshot;
            if (updateHandler_) {
                updateHandler_(revision, snapshot, events, lastEventId);
            }
        });
    gateway_->setResultHandler(
        [this](const CommandResponse& response) {
            auto pending = pending_.extract(response.requestId);
            if (pending && response.success) actions_.push_back(std::move(pending.mapped()));
            if (resultHandler_) {
                resultHandler_(response);
            }
        });
    gateway_->setFinishHandler(
        [this](const BattleSummary& summary) {
            if (!summaryCommitted_) {
                summaryCommitted_ =
                    controller_.completeBattle(summary);
                if (summaryCommitted_ && controller_.isFinished()) saveHistory();
            }
            if (finishHandler_) {
                finishHandler_(summary);
            }
        });

    gateway_->requestSnapshot();
    gateway_->pumpCallbacks();
    return true;
}

bool AdventureRuntime::battleActive() const {
    return battleActive_ && gateway_ != nullptr;
}

const BattleSnapshot& AdventureRuntime::battleSnapshot() const {
    return battleSnapshot_;
}

Revision AdventureRuntime::revision() const {
    return revision_;
}

void AdventureRuntime::attachBattleUi(
    IBattleGateway::UpdateHandler update,
    IBattleGateway::ResultHandler result,
    IBattleGateway::FinishHandler finish) {
    updateHandler_ = std::move(update);
    resultHandler_ = std::move(result);
    finishHandler_ = std::move(finish);
}

void AdventureRuntime::detachBattleUi() {
    updateHandler_ = {};
    resultHandler_ = {};
    finishHandler_ = {};
}

void AdventureRuntime::pumpBattle() {
    if (gateway_) {
        gateway_->pumpCallbacks();
    }
}

std::string AdventureRuntime::playCard(
    const CardInstanceId& cardInstanceId,
    std::vector<EntityId> targetIds, std::vector<CardInstanceId> discards) {
    if (!gateway_) {
        return {};
    }
    const auto request = gateway_->playCard({
        battleSnapshot_.selfPlayerId,
        battleSnapshot_.round,
        cardInstanceId,
        targetIds,
        discards,
        revision_,
    });
    pending_[request] = {Kind::Play, 0, cardInstanceId, std::move(targetIds), std::move(discards)};
    return request;
}

std::string AdventureRuntime::endTurn() {
    if (!gateway_) {
        return {};
    }
    const auto request = gateway_->endTurn({
        battleSnapshot_.selfPlayerId,
        battleSnapshot_.round,
        revision_,
    });
    pending_[request] = {Kind::EndTurn};
    return request;
}

std::string AdventureRuntime::usePotion(std::size_t index, bool discard) {
    if (!gateway_) return {};
    const auto request = gateway_->usePotion({
        battleSnapshot_.selfPlayerId, battleSnapshot_.round, index, revision_, discard,
    });
    pending_[request] = {discard ? Kind::DiscardPotion : Kind::UsePotion, int(index)};
    return request;
}

void AdventureRuntime::stopBattle() {
    pending_.clear();
    detachBattleUi();
    if (gateway_) {
        gateway_->clearHandlers();
        gateway_.reset();
    }
    battleActive_ = false;
    battleSnapshot_ = {};
    revision_ = 0;
    summaryCommitted_ = false;
}

bool AdventureRuntime::chooseCardReward(
    const CardDefinitionId& cardId) {
    return record(controller_.chooseCardReward(cardId), {Kind::CardReward, 0, cardId});
}

bool AdventureRuntime::chooseRelicReward(const std::string& relicId) {
    return record(controller_.chooseRelicReward(relicId), {Kind::RelicReward, 0, relicId});
}

bool AdventureRuntime::skipReward() {
    return record(controller_.skipReward(), {Kind::Skip});
}

bool AdventureRuntime::rest() {
    return record(controller_.rest(), {Kind::Rest});
}

bool AdventureRuntime::upgradeCard(std::size_t slot) {
    return record(controller_.upgradeCard(slot), {Kind::UpgradeCard, int(slot)});
}

std::string AdventureRuntime::tryBuyShopItem(std::size_t slot) {
    const auto result = controller_.tryBuyShopItem(slot);
    record(result == "OK", {Kind::Buy, int(slot)});
    return result;
}

bool AdventureRuntime::leaveShop() {
    return record(controller_.leaveShop(), {Kind::LeaveShop});
}

bool AdventureRuntime::claimPotionReward() {
    return record(controller_.claimPotionReward() == "OK", {Kind::ClaimPotion});
}

bool AdventureRuntime::replacePotionReward(std::size_t slot) {
    return record(controller_.replacePotionReward(slot) == "OK", {Kind::ReplacePotion, int(slot)});
}

bool AdventureRuntime::skipPotionReward() {
    return record(controller_.skipPotionReward(), {Kind::SkipPotion});
}

}  // namespace frontend::ui::runtime
