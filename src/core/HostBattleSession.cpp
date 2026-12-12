#include "core/HostBattleSession.h"

#include <algorithm>
#include <tuple>
#include <type_traits>

namespace {
bool sameCommand(const HostBattleSession::Command& left, const HostBattleSession::Command& right) {
    return std::visit([&](const auto& command) {
        using Type = std::decay_t<decltype(command)>;
        const auto* other = std::get_if<Type>(&right);
        if (!other) return false;
        if (std::tie(command.playerId, command.round, command.expectedRevision) !=
            std::tie(other->playerId, other->round, other->expectedRevision)) return false;
        if constexpr (std::is_same_v<Type, PotionCommand>)
            return command.index==other->index && command.discard==other->discard;
        if constexpr (std::is_same_v<Type, PlayCardCommand>)
            return std::tie(command.cardInstanceId, command.targetIds, command.discardChoices) ==
                   std::tie(other->cardInstanceId, other->targetIds, other->discardChoices);
        return true;
    }, left);
}

bool withinCommandLimits(const HostBattleSession::Command& command) {
    const auto* play = std::get_if<PlayCardCommand>(&command);
    if (!play) return true;
    const auto validId = [](const std::string& id) { return !id.empty() && id.size() <= 128; };
    return validId(play->cardInstanceId) && play->targetIds.size() <= 1 &&
        play->discardChoices.size() <= 9 &&
        std::all_of(play->discardChoices.begin(), play->discardChoices.end(), validId);
}
}

HostBattleSession::HostBattleSession(BattleConfig config) {
    engine_.initialize(config);
    for (const auto& player : config.players) requests_.try_emplace(player.id);
}

HostBattleSession::Dispatch HostBattleSession::submit(
    PlayerId player, const std::string& requestId, Command command) {
    const auto error = [&](const char* code) -> Dispatch {
        return {{false, code, engine_.getRevision()}, {}};
    };
    const auto account = requests_.find(player);
    if (account == requests_.end()) return error("UNAUTHORIZED");
    if (requestId.empty() || requestId.size() > 128) return error("INVALID_PARAMETER");
    std::visit([player](auto& value) { value.playerId = player; }, command);
    auto& requests = account->second;
    const auto cached = requests.find(requestId);
    if (cached != requests.end()) {
        if (!sameCommand(cached->second.command, command)) return error("REQUEST_ID_CONFLICT");
        return {cached->second.reply, {}};
    }
    if (engine_.isFinished()) return error("BATTLE_FINISHED");
    if (!withinCommandLimits(command)) return error("INVALID_PARAMETER");
    if (requests.size() >= 4096) return error("REQUEST_LIMIT_EXCEEDED");

    // Build every recipient's projection before publishing the new authority.
    BattleEngine next = engine_;
    const auto result = std::visit([&](const auto& value) {
        using Type = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<Type, PlayCardCommand>) return next.playCard(value);
        else if constexpr (std::is_same_v<Type,PotionCommand>) return next.usePotion(value);
        else return next.endTurn(value);
    }, command);
    Dispatch dispatch{{result.success, result.errorCode, result.revision}, {}};
    if (result.success) {
        for (const auto& recipient : requests_) {
            dispatch.updates.push_back({recipient.first, result.revision, next.snapshotFor(recipient.first),
                                        BattleEngine::eventsFor(result.events, recipient.first)});
        }
    }
    requests.emplace(requestId, Cached{std::move(command), dispatch.reply});
    if (result.success) engine_ = std::move(next);
    return dispatch;
}

HostBattleSession::DepartureResult HostBattleSession::depart(PlayerId player, Departure reason) {
    if (!requests_.count(player) || engine_.isFinished()) return {};
    BattleEngine next = engine_;
    next.abortBattle(reason == Departure::Voluntary ? "PLAYER_LEFT" : "PLAYER_DISCONNECTED");
    DepartureResult result{next.summary(), {}};
    for (const auto& recipient : requests_) {
        if (recipient.first == player) continue;
        auto snapshot = next.snapshotFor(recipient.first);
        for (auto& view : snapshot.players) if (view.id == player) view.connected = false;
        result.updates.push_back({recipient.first, next.getRevision(), std::move(snapshot),
                                  BattleEngine::eventsFor(next.currentEvents(), recipient.first)});
    }
    engine_ = std::move(next);
    return result;
}
