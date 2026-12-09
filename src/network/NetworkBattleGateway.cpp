#include "NetworkBattleGateway.h"

#include <stdexcept>
#include <utility>

NetworkBattleGateway::NetworkBattleGateway(Submit submit)
    : submit_(std::move(submit))
{
    if (!submit_) {
        throw std::invalid_argument("The gateway requires a request sender");
    }
}

std::string NetworkBattleGateway::startBattle(std::string encounterId,
                                              std::uint64_t expectedRoomRevision)
{
    return submit_("START_BATTLE_REQ", {
        {"encounterId", std::move(encounterId)}, {"expectedRoomRevision", expectedRoomRevision}
    });
}

std::string NetworkBattleGateway::playCard(const BattleAction& action)
{
    return submit_("PLAY_CARD_REQ", {
        {"round", action.round}, {"cardInstanceId", action.cardInstanceId},
        {"targetIds", action.targetIds}, {"discardChoices", action.discardChoices},
        {"expectedRevision", action.expectedRevision}
    });
}

std::string NetworkBattleGateway::endTurn(std::uint32_t round, std::uint64_t expectedRevision)
{
    return submit_("END_TURN_REQ", {{"round", round}, {"expectedRevision", expectedRevision}});
}

std::string NetworkBattleGateway::requestSnapshot(std::uint64_t lastRevision,
                                                  std::uint64_t lastEventId)
{
    return submit_("SYNC_REQ", {{"lastRevision", lastRevision}, {"lastEventId", lastEventId}});
}

