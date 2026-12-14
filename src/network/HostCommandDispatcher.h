#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "BattleBackend.h"
#include "RoomSession.h"

class HostCommandDispatcher
{
public:
    using SessionId = RoomSession::SessionId;

    struct Publication
    {
        // The empty recipient is the local host.
        std::optional<SessionId> recipient;
        std::string message;
    };

    struct DispatchResult
    {
        std::string response;
        bool roomChanged = false;
        std::vector<Publication> publications;
        bool closePeer = false;
    };

    explicit HostCommandDispatcher(RoomSession& room, BattleBackend* battle = nullptr);

    DispatchResult dispatch(SessionId sessionId, const std::string& text);
    DispatchResult dispatchLocal(const std::string& text);
    DispatchResult disconnect(SessionId sessionId);
    DispatchResult closeRoom();
    const std::string& activeBattleId() const { return battleId_; }
    bool handleDisconnect(SessionId sessionId);

private:
    struct CachedRequest
    {
        std::string fingerprint;
        std::string response;
    };

    using SessionRequests = std::unordered_map<std::string, CachedRequest>;
    static constexpr std::size_t MaxRequestsPerSession = 1024;

    DispatchResult process(std::optional<SessionId> sessionId, const nlohmann::json& root,
                           const std::string& text);
    DispatchResult abortBattle(const char* reason);
    void publishChapter(DispatchResult& result) const;
    void publishBattle(DispatchResult& result, const char* type, bool withEvents) const;
    void publishBattleTo(DispatchResult& result, std::uint32_t player,
        std::optional<SessionId> recipient, const char* type, bool withEvents) const;

    RoomSession& room_;
    BattleBackend* battle_;
    std::string encounterId_;
    std::string battleId_;
    std::uint64_t revision_ = 0;
    std::unordered_map<SessionId, SessionRequests> requestsBySession_;
};

