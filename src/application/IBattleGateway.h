#pragma once

#include "common/CommandResponse.h"
#include <functional>

class IBattleGateway {
public:
    using ResultHandler = std::function<void(const CommandResponse&)>;
    using UpdateHandler = std::function<void(Revision, const BattleSnapshot&,
        const std::vector<BattleEvent>&, std::uint64_t lastEventId)>;
    using FinishHandler = std::function<void(const BattleSummary&)>;

    virtual std::string playCard(const PlayCardCommand&) = 0;
    virtual std::string endTurn(const EndTurnCommand&) = 0;
    // discard=true removes the item without applying it. The sender determines ownership.
    virtual std::string usePotion(const PotionCommand&) = 0;
    virtual void requestSnapshot() = 0;
    virtual void clearHandlers() = 0;
    virtual void setResultHandler(ResultHandler) = 0;
    virtual void setUpdateHandler(UpdateHandler) = 0;
    virtual void setFinishHandler(FinishHandler) = 0;
    virtual ~IBattleGateway() = default;
};
