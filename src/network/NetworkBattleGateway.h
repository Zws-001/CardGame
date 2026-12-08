#pragma once

#include <functional>
#include <string>

#include "BattleBackend.h"

// Binds the same battle operations to a host or guest request sender.
class NetworkBattleGateway
{
public:
    using Submit = std::function<std::string(std::string, nlohmann::json)>;

    explicit NetworkBattleGateway(Submit submit);
    std::string startBattle(std::string encounterId, std::uint64_t expectedRoomRevision);
    std::string playCard(const BattleAction& action);
    std::string endTurn(std::uint32_t round, std::uint64_t expectedRevision);
    std::string requestSnapshot(std::uint64_t lastRevision, std::uint64_t lastEventId);

private:
    Submit submit_;
};

