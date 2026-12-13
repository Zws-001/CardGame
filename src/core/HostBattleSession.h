#pragma once

#include "core/BattleEngine.h"
#include <optional>
#include <variant>

// Owned and called serially by the host. The transport supplies authenticated
// player identities and sends each update only to its addressed recipient.
class HostBattleSession {
public:
    using Command = std::variant<PlayCardCommand, EndTurnCommand, PotionCommand>;
    struct Reply {
        bool success;
        std::string errorCode;
        Revision revision;
    };
    struct OutboundUpdate {
        PlayerId recipient;
        Revision revision;
        BattleSnapshot snapshot;
        std::vector<BattleEvent> events;
    };
    struct Dispatch {
        Reply reply;
        std::vector<OutboundUpdate> updates;
    };
    enum class Departure { Voluntary, Disconnected };
    struct DepartureResult {
        std::optional<BattleSummary> terminal;
        std::vector<OutboundUpdate> updates;
    };

    explicit HostBattleSession(BattleConfig config);
    Dispatch submit(PlayerId authenticatedPlayer, const std::string& requestId, Command command);
    DepartureResult depart(PlayerId authenticatedPlayer, Departure reason);
    const BattleEngine& engine() const { return engine_; }

private:
    struct Cached { Command command; Reply reply; };
    BattleEngine engine_;
    std::map<PlayerId, std::map<std::string, Cached>> requests_;
};
