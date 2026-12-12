#pragma once

#include "application/IBattleGateway.h"
#include <memory>

// Use this object on the UI thread. Pump once from the scene's update callback.
class LocalBattleGateway final : public IBattleGateway {
public:
    LocalBattleGateway(const BattleConfig&, PlayerId viewer);
    ~LocalBattleGateway() override;
    LocalBattleGateway(const LocalBattleGateway&) = delete;
    LocalBattleGateway& operator=(const LocalBattleGateway&) = delete;

    std::string playCard(const PlayCardCommand&) override;
    std::string endTurn(const EndTurnCommand&) override;
    std::string usePotion(const PotionCommand&) override;
    void requestSnapshot() override;
    void clearHandlers() override;
    void setResultHandler(ResultHandler) override;
    void setUpdateHandler(UpdateHandler) override;
    void setFinishHandler(FinishHandler) override;
    void pumpCallbacks();

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};
