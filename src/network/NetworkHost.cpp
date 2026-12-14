#include "NetworkHost.h"

#include <stdexcept>
#include <utility>

#include "JsonCodec.h"

#ifdef CARDGAME_NETWORK_WITH_CORE
#include "CoreBattleBackend.h"
#include "core/GameplayData.h"
#endif

using namespace std::chrono_literals;

NetworkHost::NetworkHost(asio::io_context& io, RoomSession room,
                         LocalMessageHandler onLocalMessage, std::shared_ptr<BattleBackend> battle)
    : io_(io), room_(std::move(room)), battle_(std::move(battle)),
      dispatcher_(room_, battle_.get()), onLocalMessage_(std::move(onLocalMessage)), idleTimer_(io)
{
}

#ifdef CARDGAME_NETWORK_WITH_CORE
std::shared_ptr<NetworkHost> NetworkHost::createWithCore(asio::io_context& io,
    std::string roomId, std::string roomName, std::string hostNickname,
    LocalMessageHandler onLocalMessage)
{
    RoomSession room(std::move(roomId), std::move(roomName), std::move(hostNickname),
        gameplayData().version);
    return std::make_shared<NetworkHost>(io, std::move(room), std::move(onLocalMessage),
        std::make_shared<CoreBattleBackend>());
}
#endif

NetworkHost::~NetworkHost()
{
    if (server_ && !stopping_) {
        server_->stop();
    }
}

NetworkHost::Endpoint NetworkHost::listen(const Endpoint& endpoint)
{
    if (server_ || stopping_) {
        throw std::logic_error("Host can only listen once");
    }

    const auto weak = weak_from_this();
    if (weak.expired()) {
        throw std::logic_error("Create NetworkHost with std::make_shared");
    }
    auto server = std::make_shared<HostServer>(
        io_,
        [weak](SessionId id) {
            if (auto self = weak.lock()) {
                self->activity_.emplace(id, Clock::now());
            }
        },
        [weak](SessionId id, std::string text) {
            if (auto self = weak.lock()) {
                self->receive(id, text);
            }
        },
        [weak](SessionId id, asio::error_code) {
            if (auto self = weak.lock()) {
                self->activity_.erase(id);
                self->publish(self->dispatcher_.disconnect(id), std::nullopt);
            }
        });

    const auto bound = server->listen(endpoint);
    server_ = std::move(server);
    scheduleIdleCheck();
    asio::post(io_, [weak] {
        if (const auto self = weak.lock(); self && !self->stopping_) {
            self->publishRoomState();
        }
    });
    return bound;
}

void NetworkHost::submitLocal(std::string message)
{
    const auto self = shared_from_this();
    asio::post(io_, [self, message = std::move(message)] {
        if (self->server_ && !self->stopping_) {
            self->publish(self->dispatcher_.dispatchLocal(message), std::nullopt);
        }
    });
}

std::string NetworkHost::request(std::string type, nlohmann::json payload)
{
    const auto id = "host-" + std::to_string(nextLocalId_.fetch_add(1, std::memory_order_relaxed));
    const auto self = shared_from_this();
    asio::post(io_, [self, id, type = std::move(type), payload = std::move(payload)]() mutable {
        try {
            nlohmann::json root = {
                {"v", ProtocolVersion}, {"requestId", id}, {"type", type},
                {"roomId", self->room_.snapshot().roomId}, {"payload", std::move(payload)}
            };
            if (type == "PLAY_CARD_REQ" || type == "END_TURN_REQ" || type == "SYNC_REQ" ||
                type == "USE_POTION_REQ" || type == "DISCARD_POTION_REQ") {
                root["battleId"] = self->dispatcher_.activeBattleId();
            }
            if (self->server_ && !self->stopping_) {
                self->publish(self->dispatcher_.dispatchLocal(root.dump()), std::nullopt);
                return;
            }
        } catch (const nlohmann::json::exception&) {
            if (self->onLocalMessage_) {
                self->onLocalMessage_(nlohmann::json{{"v", ProtocolVersion}, {"type", "LOCAL_ERROR"},
                    {"requestId", id}, {"payload", {{"errorCode", "INVALID_PARAMETER"},
                    {"message", "Invalid local request"}}}}.dump());
            }
            return;
        }
        if (self->onLocalMessage_) {
            self->onLocalMessage_(nlohmann::json{{"v", ProtocolVersion}, {"type", "LOCAL_ERROR"},
                {"requestId", id}, {"payload", {{"errorCode", "ROOM_CLOSED"},
                {"message", "Host room is not listening"}}}}.dump());
        }
    });
    return id;
}

void NetworkHost::stop()
{
    const auto self = shared_from_this();
    asio::post(io_, [self] {
        if (self->stopping_) {
            return;
        }

        self->stopping_ = true;
        self->idleTimer_.cancel();
        if (self->server_) {
            self->publish(self->dispatcher_.closeRoom(), std::nullopt);
            self->server_->stop();
        }
    });
}

void NetworkHost::receive(SessionId id, const std::string& text)
{
    const auto peer = activity_.find(id);
    if (stopping_ || peer == activity_.end()) {
        return;
    }

    auto result = dispatcher_.dispatch(id, text);
    const auto response = nlohmann::json::parse(result.response);
    const auto code = response.at("payload").value("errorCode", std::string{});
    if (code != "INVALID_JSON" && code != "INVALID_MESSAGE" &&
        code != "VERSION_MISMATCH" && code != "UNKNOWN_MESSAGE_TYPE") {
        peer->second = Clock::now();
    }
    publish(std::move(result), id);
}

void NetworkHost::publish(HostCommandDispatcher::DispatchResult result,
                           std::optional<SessionId> requester)
{
    if (!result.response.empty()) {
        if (requester) {
            send(*requester, std::move(result.response));
        } else if (onLocalMessage_) {
            onLocalMessage_(std::move(result.response));
        }
    }

    // Start delivers the new room state before BATTLE_START. Completion and
    // shutdown deliver the final battle messages before the final room state.
    const bool starting = result.roomChanged && room_.snapshot().phase == RoomPhase::InBattle;
    if (starting) {
        publishRoomState();
    }
    for (auto& publication : result.publications) {
        if (publication.recipient) {
            send(*publication.recipient, std::move(publication.message));
        } else if (onLocalMessage_) {
            onLocalMessage_(std::move(publication.message));
        }
    }
    if (result.roomChanged && !starting) {
        publishRoomState();
    }
    if (result.closePeer && requester) {
        activity_.erase(*requester);
        server_->closePeer(*requester, true);
    }
}

void NetworkHost::send(SessionId id, std::string message)
{
    if (message.size() > MaxFramePayloadSize) {
        activity_.erase(id);
        server_->closePeer(id, false);
        return;
    }

    server_->sendTo(id, std::move(message));
}

void NetworkHost::publishRoomState()
{
    auto message = encodeRoomState(room_.snapshot());
    if (const auto guest = room_.guestSessionId()) {
        send(*guest, message);
    }
    if (onLocalMessage_) {
        onLocalMessage_(std::move(message));
    }
}

void NetworkHost::scheduleIdleCheck()
{
    idleTimer_.expires_after(1s);
    idleTimer_.async_wait([weak = weak_from_this()](const asio::error_code& error) {
        const auto self = weak.lock();
        if (error || !self || self->stopping_) {
            return;
        }

        const auto now = Clock::now();
        for (auto peer = self->activity_.begin(); peer != self->activity_.end();) {
            if (now - peer->second >= 15s) {
                self->server_->closePeer(peer->first, false);
                peer = self->activity_.erase(peer);
            } else {
                ++peer;
            }
        }

        self->scheduleIdleCheck();
    });
}

