#pragma once

#include "application/IBattleGateway.h"
#include "network/NetworkBattleGateway.h"

#include <deque>
#include <mutex>
#include <unordered_set>

// receive() may run on the network thread. All other methods belong to the UI thread.
class RemoteBattleGateway final : public IBattleGateway {
public:
    explicit RemoteBattleGateway(NetworkBattleGateway::Submit);
    std::string playCard(const PlayCardCommand&) override;
    std::string endTurn(const EndTurnCommand&) override;
    std::string usePotion(const PotionCommand&) override;
    void requestSnapshot() override;
    void clearHandlers() override;
    void setResultHandler(ResultHandler handler) override { result_ = std::move(handler); }
    void setUpdateHandler(UpdateHandler handler) override { update_ = std::move(handler); }
    void setFinishHandler(FinishHandler handler) override { finish_ = std::move(handler); }
    static BattleSnapshot decodeSnapshot(const nlohmann::json&);
    static BattleEvent decodeEvent(const nlohmann::json&, PlayerId viewer);
    void receive(nlohmann::json message);
    void pumpCallbacks();
    std::string activeBattleId() const { return finished_ ? std::string{} : battleId_; }
private:
    void deliver(const nlohmann::json&);
    // Both routes share one sender, including its request ID sequence.
    NetworkBattleGateway transport_;
    std::mutex mutex_;
    std::deque<nlohmann::json> inbox_;
    bool overflow_ = false, pumping_ = false, finished_ = false;
    std::uint64_t generation_ = 0, cursor_ = 0;
    Revision revision_ = 0;
    std::string battleId_;
    std::unordered_set<std::string> pending_;
    ResultHandler result_;
    UpdateHandler update_;
    FinishHandler finish_;
};
