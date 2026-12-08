#pragma once

#include "core/HostBattleSession.h"

// The room layer supplies authenticated bindings and calls all methods from
// the same host queue. Construct a fresh instance for every battle.
class HostBattleDispatch {
public:
    HostBattleDispatch(const BattleConfig& config, std::map<std::string, PlayerId> connections)
        : battleId_(config.battleId), battle_(config), connections_(std::move(connections)) {}

    HostBattleSession::Dispatch submit(const std::string& sessionId, const std::string& battleId,
                                      const std::string& requestId, HostBattleSession::Command command) {
        const auto connection = connections_.find(sessionId);
        if (connection == connections_.end()) return reject("UNAUTHORIZED");
        if (battleId != battleId_) return reject("BATTLE_NOT_FOUND");
        return battle_.submit(connection->second, requestId, std::move(command));
    }

    HostBattleSession::DepartureResult onLeave(const std::string& sessionId, const std::string& battleId) {
        return depart(sessionId, battleId, HostBattleSession::Departure::Voluntary);
    }

    // Capture the battle ID when the disconnect is queued, not when it runs.
    HostBattleSession::DepartureResult onDisconnected(const std::string& sessionId, const std::string& battleId) {
        return depart(sessionId, battleId, HostBattleSession::Departure::Disconnected);
    }

private:
    HostBattleSession::Dispatch reject(const char* error) const {
        return {{false, error, battle_.engine().getRevision()}, {}};
    }

    HostBattleSession::DepartureResult depart(const std::string& sessionId, const std::string& battleId,
                                              HostBattleSession::Departure reason) {
        if (battleId != battleId_) return {};
        const auto connection = connections_.find(sessionId);
        if (connection == connections_.end()) return {};
        auto result = battle_.depart(connection->second, reason);
        connections_.erase(connection);
        return result;
    }

    std::string battleId_;
    HostBattleSession battle_;
    std::map<std::string, PlayerId> connections_;
};
