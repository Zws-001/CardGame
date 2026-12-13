#include "NetworkClient.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "JsonCodec.h"

using namespace std::chrono_literals;

namespace
{
using Json = nlohmann::json;

std::uint64_t readCounter(const Json& value)
{
    if (!value.is_number_integer() ||
        (!value.is_number_unsigned() && value.get<std::int64_t>() < 0)) {
        throw std::invalid_argument("Expected an unsigned wire counter");
    }
    return value.get<std::uint64_t>();
}

bool usesBattle(const std::string& type)
{
    return type == "PLAY_CARD_REQ" || type == "END_TURN_REQ" || type == "SYNC_REQ" ||
        type == "USE_POTION_REQ" || type == "DISCARD_POTION_REQ";
}
}

NetworkClient::NetworkClient(asio::io_context& io, MessageHandler onMessage)
    : io_(io), onMessage_(std::move(onMessage)), timer_(io)
{
}

NetworkClient::~NetworkClient()
{
    if (transport_) {
        transport_->disconnect();
    }
}

std::string NetworkClient::nextRequestId()
{
    return "client-" + std::to_string(nextId_.fetch_add(1, std::memory_order_relaxed));
}

std::string NetworkClient::join(Endpoint endpoint, std::string nickname, std::string contentVersion)
{
    const auto id = nextRequestId();
    const auto self = shared_from_this();
    asio::post(io_, [self, endpoint, id, nickname = std::move(nickname),
                     contentVersion = std::move(contentVersion)]() mutable {
        if (self->state_ != State::Idle) {
            self->emitError(id, "ALREADY_JOINED", "A connection is already open or pending");
            return;
        }

        self->join_ = JoinRequestMessage{
            ProtocolVersion, id, std::move(nickname), std::move(contentVersion)
        };
        self->state_ = State::Connecting;
        self->connectDeadline_ = Clock::now() + 5s;
        self->attachTransport();
        self->transport_->connect(endpoint);
        self->tick();
    });
    return id;
}

void NetworkClient::attachTransport()
{
    const auto weak = weak_from_this();
    const auto generation = ++generation_;
    transport_ = std::make_shared<Client>(
        io_,
        [weak, generation](asio::error_code error) {
            const auto self = weak.lock();
            if (!self || self->generation_ != generation || self->state_ != State::Connecting) {
                return;
            }
            if (error) {
                self->reset(error.message());
                return;
            }

            self->state_ = State::Connected;
            self->lastReceived_ = Clock::now();
            self->nextPing_ = self->lastReceived_ + 5s;
            const auto& join = *self->join_;
            self->sendRequest(join.requestId, "JOIN_REQ",
                              {{"nickname", join.nickname}, {"contentVersion", join.contentVersion}});
        },
        [weak, generation](std::string text) {
            if (const auto self = weak.lock(); self && self->generation_ == generation) {
                try {
                    self->receive(text);
                } catch (const Json::exception&) {
                    self->emitError("", "INVALID_MESSAGE", "Invalid response fields");
                } catch (const std::invalid_argument&) {
                    self->emitError("", "INVALID_MESSAGE", "Invalid response fields");
                }
            }
        },
        [weak, generation](asio::error_code error) {
            if (const auto self = weak.lock(); self && self->generation_ == generation) {
                self->reset(error.message());
            }
        });
}

std::string NetworkClient::selectCharacter(std::string characterId)
{
    return submit("SELECT_CHARACTER_REQ", {{"characterId", std::move(characterId)}});
}

std::string NetworkClient::ready(bool value)
{
    return submit("READY_REQ", {{"ready", value}});
}

std::string NetworkClient::leave()
{
    return submit("LEAVE_REQ");
}

std::string NetworkClient::submit(std::string type, Json payload)
{
    const auto id = nextRequestId();
    const auto self = shared_from_this();
    asio::post(io_, [self, id, type = std::move(type), payload = std::move(payload)]() mutable {
        if (self->state_ != State::Connected || self->roomId_.empty()) {
            self->emitError(id, "DISCONNECTED", "Join a room before sending a command");
            return;
        }
        if (!payload.is_object() || (usesBattle(type) && self->battleId_.empty())) {
            self->emitError(id, "INVALID_PARAMETER", "Command payload or battle is unavailable");
            return;
        }
        self->sendRequest(id, type, std::move(payload));
    });
    return id;
}

void NetworkClient::sendRequest(const std::string& id, const std::string& type, Json payload)
{
    Json root = {{"v", ProtocolVersion}, {"type", type}, {"requestId", id},
                 {"payload", std::move(payload)}};
    if (type != "JOIN_REQ" && type != "PING") {
        root["roomId"] = roomId_;
    }
    if (usesBattle(type)) {
        root["battleId"] = battleId_;
    }

    std::string text;
    try {
        text = root.dump();
    } catch (const Json::exception&) {
        emitError(id, "INVALID_PARAMETER", "Request text is not valid UTF-8");
        if (type == "JOIN_REQ") {
            reset("");
        }
        return;
    }
    if (text.size() > MaxFramePayloadSize || pending_.size() >= 64) {
        emitError(id, "INVALID_PARAMETER", "Request size or pending request limit exceeded");
        if (type == "JOIN_REQ") {
            reset("");
        }
        return;
    }

    if (type != "PING") {
        pending_.emplace(id, Pending{type, Clock::now() + 10s});
    }
    transport_->send(std::move(text));
}

void NetworkClient::receive(const std::string& text)
{
    auto root = Json::parse(text);
    if (!root.is_object() || !root.at("v").is_number_integer() ||
        root.at("v") != ProtocolVersion || !root.at("payload").is_object()) {
        throw std::invalid_argument("Invalid reply envelope");
    }

    const auto type = root.at("type").get<std::string>();
    const auto id = root.value("requestId", std::string{});
    const auto room = root.value("roomId", std::string{});
    const auto battle = root.value("battleId", std::string{});
    auto& payload = root.at("payload");

    if (type == "PONG") {
        if (id == pingId_) {
            lastReceived_ = Clock::now();
            pingId_.clear();
        }
        return;
    }

    if (type == "ERROR") {
        lastReceived_ = Clock::now();
        if (onMessage_) {
            onMessage_(std::move(root));
        }
        return;
    }

    const auto waiting = pending_.find(id);
    const bool matched = waiting != pending_.end();
    std::string requestType;
    bool closeAfterMessage = false;
    bool requestSync = false;
    if (type == "JOIN_RES") {
        if (!matched || waiting->second.type != "JOIN_REQ") {
            return;
        }
        const auto response = decodeJoinResponse(text);
        if (response.accepted) {
            roomId_ = response.accepted->roomId;
        } else {
            closeAfterMessage = true;
        }
        join_.reset();
        pending_.erase(waiting);
    } else {
        if (room != roomId_ || roomId_.empty()) {
            return;
        }

        if (type == "ROOM_STATE") {
            const auto state = decodeRoomState(text);
            if (roomRevision_ && state.roomRevision <= *roomRevision_) {
                return;
            }
            roomRevision_ = state.roomRevision;
        } else if (type == "ROOM_CLOSED") {
            closeAfterMessage = true;
        } else if (type == "COMMAND_RES" || type == "SYNC_RES") {
            if (!matched || (type == "SYNC_RES") != (waiting->second.type == "SYNC_REQ") ||
                waiting->second.type == "JOIN_REQ") {
                return;
            }
            requestType = waiting->second.type;
            if (usesBattle(requestType) && battle != battleId_) {
                return;
            }
            const auto ok = payload.at("ok").get<bool>();
            if (type == "SYNC_RES" && ok) {
                const auto synced = readCounter(payload.at("revision"));
                const auto events = readCounter(payload.at("lastEventId"));
                if (synced < revision_ || !payload.at("snapshot").is_object()) {
                    pending_.erase(waiting);
                    return;
                }
                revision_ = synced;
                lastEventId_ = std::max(lastEventId_, events);
            }
            pending_.erase(waiting);
            closeAfterMessage = requestType == "LEAVE_REQ" && ok;
            requestSync = type == "COMMAND_RES" && usesBattle(requestType) &&
                payload.at("errorCode") == "STALE_STATE";
        } else if (type == "CHAPTER_STATE") {
            readCounter(payload.at("revision"));
            if (!payload.at("map").is_object() || !payload.at("phase").is_string())
                throw std::invalid_argument("Invalid chapter snapshot");
        } else if (type == "BATTLE_START" || type == "BATTLE_UPDATE") {
            const bool start = type == "BATTLE_START";
            if (battle.empty() || (start ? battle == battleId_ : battle != battleId_ || battleEnded_)) {
                return;
            }
            const auto nextRevision = readCounter(payload.at("revision"));
            if (!start && nextRevision <= revision_) {
                return;
            }
            if (!payload.at("snapshot").is_object() || !payload.at("events").is_array()) {
                throw std::invalid_argument("Invalid battle snapshot or events");
            }
            auto cursor = start ? std::uint64_t{0} : lastEventId_;
            auto events = Json::array();
            for (const auto& event : payload.at("events")) {
                const auto eventId = readCounter(event.at("eventId"));
                if (eventId > cursor) {
                    events.push_back(event);
                    cursor = eventId;
                }
            }
            const auto last = readCounter(payload.at("lastEventId"));
            payload["events"] = std::move(events);
            battleId_ = battle;
            battleEnded_ = false;
            revision_ = nextRevision;
            lastEventId_ = std::max(cursor, last);
        } else if (type == "BATTLE_END") {
            if (battle.empty() || battle != battleId_ || battleEnded_ ||
                readCounter(payload.at("revision")) < revision_) {
                return;
            }
            battleEnded_ = true;
        } else {
            return;
        }
    }

    lastReceived_ = Clock::now();
    if (onMessage_) {
        onMessage_(std::move(root));
    }

    if (closeAfterMessage) {
        reset("");
    } else if (requestSync) {
        const auto pendingSync = std::any_of(pending_.begin(), pending_.end(), [](const auto& entry) {
            return entry.second.type == "SYNC_REQ";
        });
        if (!pendingSync) {
            sendRequest(nextRequestId(), "SYNC_REQ", {{"lastRevision", revision_}, {"lastEventId", lastEventId_}});
        }
    }
}

void NetworkClient::emitError(const std::string& id, const char* code, const std::string& message)
{
    if (onMessage_) {
        auto error = Json{{"v", ProtocolVersion}, {"type", "LOCAL_ERROR"},
                          {"payload", {{"ok", false}, {"errorCode", code}, {"message", message}}}};
        if (!id.empty()) {
            error["requestId"] = id;
        }
        onMessage_(std::move(error));
    }
}

void NetworkClient::disconnect()
{
    const auto self = shared_from_this();
    asio::post(io_, [self] {
        self->reset("");
    });
}

void NetworkClient::reset(const std::string& reason)
{
    if (state_ == State::Idle) {
        return;
    }

    state_ = State::Idle;
    ++generation_;
    timer_.cancel();
    auto transport = std::move(transport_);
    if (transport) {
        transport->disconnect();
    }

    if (join_ && pending_.count(join_->requestId) == 0 && !reason.empty()) {
        emitError(join_->requestId, "DISCONNECTED", reason);
    }
    for (const auto& request : pending_) {
        emitError(request.first, "DISCONNECTED", reason.empty() ? "Connection closed" : reason);
    }
    if (!roomId_.empty() && !reason.empty()) {
        emitError("", "DISCONNECTED", reason);
    }
    join_.reset();
    pending_.clear();
    pingId_.clear();
    roomId_.clear();
    roomRevision_.reset();
    battleId_.clear();
    revision_ = 0;
    lastEventId_ = 0;
    battleEnded_ = false;
}

void NetworkClient::tick()
{
    timer_.expires_after(1s);
    timer_.async_wait([weak = weak_from_this()](const asio::error_code& error) {
        const auto self = weak.lock();
        if (!self || error || self->state_ == State::Idle) {
            return;
        }

        const auto now = Clock::now();
        if (self->state_ == State::Connecting && now >= self->connectDeadline_) {
            if (self->join_) {
                self->emitError(self->join_->requestId, "REQUEST_TIMEOUT", "Connection timed out");
                self->join_.reset();
            }
            self->reset("");
            return;
        }

        if (self->state_ == State::Connected) {
            for (auto request = self->pending_.begin(); request != self->pending_.end();) {
                if (now < request->second.deadline) {
                    ++request;
                    continue;
                }
                const auto id = request->first;
                const bool joining = request->second.type == "JOIN_REQ";
                request = self->pending_.erase(request);
                self->emitError(id, "REQUEST_TIMEOUT", "Request timed out");
                if (joining) {
                    self->join_.reset();
                    self->reset("");
                    return;
                }
            }

            if (now - self->lastReceived_ >= 15s) {
                self->reset("No response from the host");
                return;
            }

            if (now >= self->nextPing_) {
                using namespace std::chrono;
                const auto ms = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
                self->pingId_ = self->nextRequestId();
                self->nextPing_ = now + 5s;
                self->sendRequest(self->pingId_, "PING", {{"timestamp", ms}});
            }
        }

        self->tick();
    });
}

