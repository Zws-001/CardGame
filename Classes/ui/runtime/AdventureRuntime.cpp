#include "ui/runtime/AdventureRuntime.h"

#include "application/LocalBattleGateway.h"

#include <algorithm>

namespace frontend::ui::runtime {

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
    stopBattle();
    reset();
    if (!controller_.startAdventure(coreCharacterId(roomCharacterId))) {
        return false;
    }
    map_ = controller_.getMap();
    return true;
}

void AdventureRuntime::reset() {
    stopBattle();
    controller_ = AdventureController{};
    map_ = {};
    battleSnapshot_ = {};
    revision_ = 0;
    summaryCommitted_ = false;
}

bool AdventureRuntime::active() const {
    return adventure().phase != "IDLE";
}

AdventureController& AdventureRuntime::controller() {
    return controller_;
}

const AdventureController& AdventureRuntime::controller() const {
    return controller_;
}

const AdventureSnapshot& AdventureRuntime::adventure() const {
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
    return controller_.selectMapNode(nodeId);
}

bool AdventureRuntime::debugJumpToNode(int nodeId) {
    stopBattle();
    return controller_.debugJumpToNode(nodeId);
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
            if (resultHandler_) {
                resultHandler_(response);
            }
        });
    gateway_->setFinishHandler(
        [this](const BattleSummary& summary) {
            if (!summaryCommitted_) {
                summaryCommitted_ =
                    controller_.completeBattle(summary);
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
    std::vector<EntityId> targetIds) {
    if (!gateway_) {
        return {};
    }
    return gateway_->playCard({
        battleSnapshot_.selfPlayerId,
        battleSnapshot_.round,
        cardInstanceId,
        std::move(targetIds),
        {},
        revision_,
    });
}

std::string AdventureRuntime::endTurn() {
    if (!gateway_) {
        return {};
    }
    return gateway_->endTurn({
        battleSnapshot_.selfPlayerId,
        battleSnapshot_.round,
        revision_,
    });
}

std::string AdventureRuntime::usePotion(std::size_t index) {
    if (!gateway_) return {};
    return gateway_->usePotion({
        battleSnapshot_.selfPlayerId, battleSnapshot_.round, index, revision_, false,
    });
}

void AdventureRuntime::stopBattle() {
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
    return controller_.chooseCardReward(cardId);
}

bool AdventureRuntime::chooseRelicReward(const std::string& relicId) {
    return controller_.chooseRelicReward(relicId);
}

bool AdventureRuntime::skipReward() {
    return controller_.skipReward();
}

bool AdventureRuntime::rest() {
    return controller_.rest();
}

bool AdventureRuntime::claimTreasure() {
    return controller_.claimTreasure();
}

std::string AdventureRuntime::displayCharacterId() const {
    return adventure().characterId == "pathfinder" ? "silent" : "ironclad";
}

}  // namespace frontend::ui::runtime
