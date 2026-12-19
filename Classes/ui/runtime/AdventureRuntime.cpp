#include "ui/runtime/AdventureRuntime.h"

#include "application/LocalBattleGateway.h"
#include "core/CooperativeAdventure.h"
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
    bindBattle(*gateway_, &actions_, [this](const BattleSummary& summary) {
        if (summaryCommitted_) return;
        summaryCommitted_ = controller_.completeBattle(summary);
        if (summaryCommitted_ && controller_.isFinished()) saveHistory();
    });
    gateway_->requestSnapshot();
    gateway_->pumpCallbacks();
    return true;
}

bool AdventureRuntime::battleActive() const {
    return gateway_ != nullptr;
}

void AdventureRuntime::pumpBattle() {
    if (gateway_) {
        gateway_->pumpCallbacks();
    }
}

void AdventureRuntime::stopBattle() {
    resetBattle();
    if (gateway_) gateway_->clearHandlers();
    gateway_.reset();
    summaryCommitted_ = false;
}

std::string AdventureRuntime::act(const CooperativeRoomAction& action) {
    using Room = CooperativeRoomAction::Kind;
    // Only actions with a solo replay equivalent may mutate the run.
    static const std::map<Room, Kind> historyKinds{
        {Room::ChooseCard, Kind::CardReward}, {Room::ChooseRelic, Kind::RelicReward},
        {Room::SkipReward, Kind::Skip}, {Room::Rest, Kind::Rest}, {Room::UpgradeCard, Kind::UpgradeCard},
        {Room::BuyItem, Kind::Buy}, {Room::LeaveShop, Kind::LeaveShop},
        {Room::ClaimPotion, Kind::ClaimPotion}, {Room::ReplacePotion, Kind::ReplacePotion},
        {Room::SkipPotion, Kind::SkipPotion}
    };
    const auto event = historyKinds.find(action.kind);
    if (event == historyKinds.end()) return "INVALID_PARAMETER";
    std::string code;
    if (action.kind == Room::BuyItem) code = controller_.tryBuyShopItem(action.index);
    else if (action.kind == Room::LeaveShop) code = controller_.leaveShop() ? "OK" : "INVALID_PARAMETER";
    else code = action.applyPersonal(controller_);
    record(code == "OK", {event->second, static_cast<int>(action.index), action.id});
    return code;
}

}  // namespace frontend::ui::runtime
