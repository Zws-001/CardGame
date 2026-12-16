#pragma once

#include <memory>
#include <string>
#include <vector>

#include "application/IBattleGateway.h"
#include "core/AdventureController.h"

class LocalBattleGateway;

namespace frontend::ui::runtime {

class AdventureRuntime {
public:
    static AdventureRuntime& instance();

    bool start(const std::string& roomCharacterId);
    void reset();
    bool active() const;

    AdventureController& controller();
    const AdventureController& controller() const;
    AdventureSnapshot adventure() const;
    const MapDTO& map() const;
    const MapNode* findNode(int nodeId) const;

    bool selectNode(int nodeId);
    bool beginBattle();
    bool battleActive() const;
    const BattleSnapshot& battleSnapshot() const;
    Revision revision() const;

    void attachBattleUi(
        IBattleGateway::UpdateHandler update,
        IBattleGateway::ResultHandler result,
        IBattleGateway::FinishHandler finish);
    void detachBattleUi();
    void pumpBattle();
    std::string playCard(
        const CardInstanceId& cardInstanceId,
        std::vector<EntityId> targetIds,
        std::vector<CardInstanceId> discards = {});
    std::string endTurn();
    std::string usePotion(std::size_t index, bool discard = false);
    void stopBattle();

    bool chooseCardReward(const CardDefinitionId& cardId);
    bool chooseRelicReward(const std::string& relicId);
    bool skipReward();
    bool rest();
    bool claimTreasure();

    std::string displayCharacterId() const;

private:
    AdventureRuntime() = default;
    ~AdventureRuntime();

    AdventureController controller_;
    MapDTO map_{};
    std::unique_ptr<LocalBattleGateway> gateway_;
    BattleSnapshot battleSnapshot_{};
    Revision revision_ = 0;
    bool battleActive_ = false;
    bool summaryCommitted_ = false;
    IBattleGateway::UpdateHandler updateHandler_;
    IBattleGateway::ResultHandler resultHandler_;
    IBattleGateway::FinishHandler finishHandler_;
};

}  // namespace frontend::ui::runtime
