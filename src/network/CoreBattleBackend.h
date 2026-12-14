#pragma once

#include "BattleBackend.h"
#include "core/BattleEngine.h"

class CoreBattleBackend final : public BattleBackend
{
public:
    BattleBackendResult start(const std::string& battleId, const std::string& encounterId,
                              const std::vector<RoomMemberSnapshot>& players) override;
    BattleBackendResult apply(PlayerId playerId, const BattleAction& action) override;
    BattleView view(PlayerId playerId) const override;
    BattleBackendResult abort(const std::string& reason) override;

private:
    void saveEvents(std::vector<BattleEvent> events);

    std::optional<BattleEngine> engine_;
    std::vector<BattleEvent> events_;
    std::uint64_t lastEventId_ = 0;
    std::string encounterId_;
};

