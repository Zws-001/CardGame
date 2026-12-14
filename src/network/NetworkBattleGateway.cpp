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

std::string NetworkBattleGateway::usePotion(int round, std::size_t index, std::uint64_t expectedRevision, bool discard)
{
    if (round < 1) throw std::invalid_argument("Invalid turn number");
    return submit_(discard ? "DISCARD_POTION_REQ" : "USE_POTION_REQ",
        {{"round", round}, {"index", index}, {"expectedRevision", expectedRevision}});
}

std::string NetworkBattleGateway::requestSnapshot(std::uint64_t lastRevision,
                                                  std::uint64_t lastEventId)
{
    return submit_("SYNC_REQ", {{"lastRevision", lastRevision}, {"lastEventId", lastEventId}});
}


std::string NetworkBattleGateway::startChapter(std::uint64_t expectedRoomRevision)
{
    return submit_("START_CHAPTER_REQ", {{"expectedRoomRevision", expectedRoomRevision}});
}

std::string NetworkBattleGateway::selectChapterNode(int nodeId, std::uint64_t expectedRevision)
{
    return submit_("CHAPTER_SELECT_NODE_REQ", {{"nodeId", nodeId}, {"expectedRevision", expectedRevision}});
}

std::string NetworkBattleGateway::chapterAction(std::string action, std::uint64_t expectedRevision,
                                                std::string id, std::size_t index)
{
    return submit_("CHAPTER_ACTION_REQ", {{"action", std::move(action)}, {"expectedRevision", expectedRevision},
                                          {"id", std::move(id)}, {"index", index}});
}

std::string NetworkBattleGateway::requestChapterSnapshot()
{
    return submit_("CHAPTER_SYNC_REQ", nlohmann::json::object());
}
