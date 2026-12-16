#include "HostCommandDispatcher.h"

#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "JsonCodec.h"

namespace
{
using Json = nlohmann::json;
using Result = HostCommandDispatcher::DispatchResult;

Json envelope(const char* type, const std::string& requestId,
              const std::string& roomId, const std::string& battleId, Json payload)
{
    Json root = {{"v", ProtocolVersion}, {"type", type}, {"payload", std::move(payload)}};
    if (!requestId.empty()) {
        root["requestId"] = requestId;
    }
    if (!roomId.empty()) {
        root["roomId"] = roomId;
    }
    if (!battleId.empty()) {
        root["battleId"] = battleId;
    }
    return root;
}

Json resultPayload(const std::string& code, const std::string& message)
{
    return {{"ok", code == "OK"}, {"errorCode", code}, {"message", message}};
}

Result failure(const std::string& type, const std::string& id, const std::string& roomId,
               const std::string& battleId, const char* code, const char* message)
{
    if (type == "JOIN_REQ" && !id.empty()) {
        JoinResponseMessage response;
        response.requestId = id;
        response.errorCode = code;
        response.message = message;
        return {encodeJoinResponse(response)};
    }
    auto payload = resultPayload(code, message);
    if (id.empty()) {
        payload.erase("ok");
    }
    const char* reply = id.empty() ? "ERROR" : (type == "SYNC_REQ" ? "SYNC_RES" : "COMMAND_RES");
    return {envelope(reply, id, roomId, battleId, std::move(payload)).dump()};
}

std::string optionalString(const Json& root, const char* key)
{
    const auto field = root.find(key);
    return field != root.end() && field->is_string() ? field->get<std::string>() : std::string{};
}

std::uint64_t unsignedField(const Json& field)
{
    if (!field.is_number_integer() ||
        (!field.is_number_unsigned() && field.get<std::int64_t>() < 0)) {
        throw std::invalid_argument("Expected a nonnegative integer");
    }
    return field.get<std::uint64_t>();
}

std::uint32_t positiveId(const Json& field)
{
    const auto value = unsignedField(field);
    if (value == 0 || value > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("Integer is out of range");
    }
    return static_cast<std::uint32_t>(value);
}
}

HostCommandDispatcher::HostCommandDispatcher(RoomSession& room, BattleBackend* battle)
    : room_(room), battle_(battle)
{
}

HostCommandDispatcher::DispatchResult HostCommandDispatcher::dispatch(
    SessionId sessionId, const std::string& text)
{
    Json root;
    try {
        root = Json::parse(text);
    } catch (const Json::exception&) {
        return failure("", "", "", "", "INVALID_JSON", "Cannot parse message");
    }
    if (!root.is_object()) {
        return failure("", "", "", "", "INVALID_MESSAGE", "Expected a JSON object");
    }

    const auto type = optionalString(root, "type");
    const auto id = optionalString(root, "requestId");
    const auto roomId = optionalString(root, "roomId");
    const auto battleId = optionalString(root, "battleId");
    if (type.empty() || id.empty()) {
        return failure(type, id, roomId, battleId, "INVALID_MESSAGE", "Missing message type or request ID");
    }

    const auto version = root.find("v");
    if (version == root.end() || !version->is_number_integer()) {
        return failure(type, id, roomId, battleId, "INVALID_MESSAGE", "Invalid protocol version field");
    }
    if (*version != ProtocolVersion) {
        return failure(type, id, roomId, battleId, "VERSION_MISMATCH", "Unsupported protocol version");
    }
    const auto execute = [&]() -> DispatchResult {
        try {
            if (!root.at("payload").is_object()) {
                throw std::invalid_argument("Expected an object payload");
            }
            return process(sessionId == 0 ? std::nullopt : std::optional<SessionId>{sessionId},
                           root, text);
        } catch (const Json::exception&) {
            return failure(type, id, roomId, battleId, "INVALID_MESSAGE", "Invalid request fields");
        } catch (const std::invalid_argument&) {
            return failure(type, id, roomId, battleId, "INVALID_MESSAGE", "Invalid request fields");
        }
    };

    if (type == "PING" || type == "SYNC_REQ" || type == "CHAPTER_SYNC_REQ") {
        return execute();
    }

    Json fields = {{"type", type}};
    for (const char* key : {"roomId", "battleId", "payload"}) {
        const auto value = root.find(key);
        if (value != root.end()) {
            fields[key] = *value;
        }
    }
    auto fingerprint = fields.dump();
    auto& requests = requestsBySession_[sessionId];
    const auto previous = requests.find(id);
    if (previous != requests.end()) {
        if (previous->second.fingerprint == fingerprint) {
            return {previous->second.response};
        }
        return failure(type, id, roomId, battleId, "REQUEST_ID_CONFLICT", "Request ID was already used");
    }
    if (requests.size() >= MaxRequestsPerSession) {
        return failure(type, id, roomId, battleId, "INVALID_PARAMETER", "Session request limit reached");
    }
    auto result = execute();
    requests.emplace(id, CachedRequest{std::move(fingerprint), result.response});
    return result;
}

HostCommandDispatcher::DispatchResult HostCommandDispatcher::dispatchLocal(const std::string& text)
{
    return dispatch(0, text);
}

HostCommandDispatcher::DispatchResult HostCommandDispatcher::process(
    std::optional<SessionId> sessionId, const Json& root, const std::string& text)
{
    const auto type = root.at("type").get<std::string>();
    const auto id = root.at("requestId").get<std::string>();
    const auto roomId = optionalString(root, "roomId");
    const auto battleId = optionalString(root, "battleId");
    const auto& payload = root.at("payload");
    const auto reject = [&](const char* code, const char* message) {
        return failure(type, id, roomId, battleId, code, message);
    };

    if (type == "PING") {
        const auto ping = decodePing(text);
        return {envelope("PONG", id, "", "", {{"timestamp", ping.timestamp}}).dump()};
    }

    if (type == "JOIN_REQ") {
        if (!sessionId) {
            return reject("ALREADY_JOINED", "The host already belongs to the room");
        }
        const auto response = room_.handleJoin(*sessionId, decodeJoinRequest(text));
        return {encodeJoinResponse(response), response.accepted.has_value()};
    }

    if (type == "SELECT_CHARACTER_REQ" || type == "READY_REQ") {
        const auto player = room_.playerId(sessionId);
        if (battle_ && player && battle_->chapterView(*player).is_object())
            return reject("INVALID_PARAMETER", "Character and readiness are locked during the chapter");
        const auto result = type == "SELECT_CHARACTER_REQ"
            ? room_.handleSelectCharacter(sessionId, decodeSelectCharacterRequest(text))
            : room_.handleReady(sessionId, decodeReadyRequest(text));
        return {encodeRoomCommandResponse(result.response), result.roomChanged};
    }

    const bool battleRequest = type == "START_BATTLE_REQ" || usesBattle(type);
    const bool chapterRequest = type == "START_CHAPTER_REQ" || type == "CHAPTER_SELECT_NODE_REQ" ||
        type == "CHAPTER_ACTION_REQ" || type == "CHAPTER_SYNC_REQ";
    if (!battleRequest && !chapterRequest && type != "LEAVE_REQ") {
        return reject("UNKNOWN_MESSAGE_TYPE", "Unsupported message type");
    }

    const auto room = room_.snapshot();
    if (roomId != room.roomId) {
        return reject("ROOM_NOT_FOUND", "Unknown room");
    }
    const auto actor = room_.playerId(sessionId);
    if (!actor) {
        return reject("UNAUTHORIZED", "Connection has not joined the room");
    }

    if (type == "LEAVE_REQ") {
        if (!sessionId) {
            return reject("INVALID_PARAMETER", "Close the host room through its local API");
        }
        auto result = abortBattle("PLAYER_LEFT");
        result.roomChanged = room_.handleDisconnect(*sessionId) || result.roomChanged;
        auto reply = resultPayload("OK", "");
        reply["roomRevision"] = room_.snapshot().roomRevision;
        result.response = envelope("COMMAND_RES", id, roomId, "", std::move(reply)).dump();
        result.closePeer = true;
        return result;
    }

    if (chapterRequest) {
        if (!battle_) return reject("INTERNAL_ERROR", "Battle backend is unavailable");
        if ((type == "START_CHAPTER_REQ" || type == "CHAPTER_SELECT_NODE_REQ") && sessionId)
            return reject("NOT_HOST", "Only the host can advance the chapter");
        if (type == "CHAPTER_SYNC_REQ") {
            auto view = battle_->chapterView(*actor);
            if (!view.is_object()) return reject("INVALID_PARAMETER", "No active chapter");
            const bool inBattle = room.phase == RoomPhase::InBattle && view.value("phase", std::string{}) == "BATTLE";
            if (inBattle) view["battleId"] = battleId_;
            auto body = resultPayload("OK", "");
            body["chapter"] = std::move(view);
            DispatchResult result{envelope("COMMAND_RES", id, roomId, "", std::move(body)).dump()};
            if (inBattle) publishBattleTo(result, *actor, sessionId, "BATTLE_START", false);
            return result;
        }
        if (type == "START_CHAPTER_REQ") {
            const auto eligibility = room_.canStart(id, roomId, unsignedField(payload.at("expectedRoomRevision")));
            if (eligibility.errorCode != "OK") return {encodeRoomCommandResponse(eligibility)};
        }
        const auto reply = battle_->chapterCommand(type, roomId + "-chapter", *actor, payload, room.members);
        auto body = resultPayload(reply.errorCode, reply.errorCode == "OK" ? "" : "Chapter command rejected");
        if (const auto view = battle_->chapterView(*actor); view.is_object()) body["chapterRevision"] = view.at("revision");
        DispatchResult result{envelope("COMMAND_RES", id, roomId, "", std::move(body)).dump()};
        if (reply.errorCode != "OK") return result;
        if (!reply.battleId.empty()) {
            battleId_ = reply.battleId;
            encounterId_ = reply.encounterId;
            revision_ = 0;
            room_.beginBattle();
            result.roomChanged = true;
        }
        publishChapter(result);
        if (result.roomChanged) publishBattle(result, "BATTLE_START", true);
        return result;
    }

    if (type == "START_BATTLE_REQ") {
        if (sessionId) {
            return reject("NOT_HOST", "Only the host can start a battle");
        }
        const auto encounterId = payload.at("encounterId").get<std::string>();
        const auto eligibility = room_.canStart(id, roomId, unsignedField(payload.at("expectedRoomRevision")));
        if (eligibility.errorCode != "OK") {
            return {encodeRoomCommandResponse(eligibility)};
        }
        if (!battle_) {
            return reject("INTERNAL_ERROR", "Battle backend is unavailable");
        }

        const auto newBattleId = roomId + "-battle-" + std::to_string(room.roomRevision);
        const auto reply = battle_->start(newBattleId, encounterId, room.members);
        auto body = resultPayload(reply.errorCode, reply.message);
        if (reply.errorCode != "OK") {
            return {envelope("COMMAND_RES", id, roomId, "", std::move(body)).dump()};
        }

        battleId_ = newBattleId;
        encounterId_ = encounterId;
        revision_ = reply.revision;
        room_.beginBattle();
        body["revision"] = revision_;
        DispatchResult result{envelope("COMMAND_RES", id, roomId, battleId_, std::move(body)).dump(), true};
        publishBattle(result, "BATTLE_START", true);
        return result;
    }

    if (!battle_ || battleId_.empty() || battleId != battleId_) {
        return reject("BATTLE_NOT_FOUND", "Unknown battle");
    }

    if (type == "SYNC_REQ") {
        unsignedField(payload.at("lastRevision"));
        unsignedField(payload.at("lastEventId"));
        const auto view = battle_->view(*actor);
        auto body = resultPayload("OK", "");
        body["revision"] = revision_;
        body["snapshot"] = view.snapshot;
        body["lastEventId"] = view.lastEventId;
        return {envelope("SYNC_RES", id, roomId, battleId_, std::move(body)).dump()};
    }

    if (room.phase != RoomPhase::InBattle) {
        return reject("BATTLE_FINISHED", "Battle is no longer active");
    }

    BattleAction action;
    action.round = positiveId(payload.at("round"));
    action.expectedRevision = unsignedField(payload.at("expectedRevision"));
    const bool potion = isBattlePotionRequest(type);
    std::size_t potionIndex = 0;
    if (potion) {
        // The authenticated connection owns the bag. No actor or target fields.
        const auto index = unsignedField(payload.at("index"));
        if (payload.size() != 3 || index > std::numeric_limits<std::size_t>::max() ||
            action.round > static_cast<std::uint32_t>(std::numeric_limits<int>::max())) {
            return reject("INVALID_MESSAGE", "Invalid potion request");
        }
        potionIndex = static_cast<std::size_t>(index);
    } else if (type == "PLAY_CARD_REQ") {
        action.kind = BattleAction::Kind::PlayCard;
        action.cardInstanceId = payload.at("cardInstanceId").get<std::string>();
        const auto& targets = payload.at("targetIds");
        if (!targets.is_array()) {
            throw std::invalid_argument("Expected target array");
        }
        for (const auto& target : targets) {
            action.targetIds.push_back(positiveId(target));
        }
        action.discardChoices = payload.at("discardChoices").get<std::vector<std::string>>();
    }

    if (action.expectedRevision != revision_) {
        auto body = resultPayload("STALE_STATE", "Battle revision has changed");
        body["revision"] = revision_;
        return {envelope("COMMAND_RES", id, roomId, battleId_, std::move(body)).dump()};
    }

    const auto reply = potion
        ? battle_->applyPotion(*actor, battleId_, static_cast<int>(action.round),
                               action.expectedRevision, potionIndex, type == "DISCARD_POTION_REQ")
        : battle_->apply(*actor, action);
    if (reply.errorCode == "OK") {
        revision_ = reply.revision;
    }
    auto body = resultPayload(reply.errorCode, reply.message);
    body["revision"] = revision_;
    DispatchResult result{envelope("COMMAND_RES", id, roomId, battleId_, std::move(body)).dump()};

    if (reply.errorCode == "OK") {
        publishBattle(result, "BATTLE_UPDATE", true);
        if (reply.summary.is_object()) {
            auto summary = reply.summary;
            summary["revision"] = revision_;
            const auto message = envelope("BATTLE_END", "", roomId, battleId_, std::move(summary)).dump();
            result.publications.push_back({std::nullopt, message});
            if (const auto guest = room_.guestSessionId()) {
                result.publications.push_back({guest, message});
            }
            room_.finishBattle();
            publishChapter(result);
            result.roomChanged = true;
        }
    }
    return result;
}

void HostCommandDispatcher::publishChapter(DispatchResult& result) const
{
    if (!battle_) return;
    const auto room = room_.snapshot();
    for (const auto& member : room.members) {
        auto view = battle_->chapterView(member.playerId);
        if (!view.is_object()) continue;
        if (room.phase == RoomPhase::InBattle && view.value("phase", std::string{}) == "BATTLE")
            view["battleId"] = battleId_;
        const auto recipient = member.playerId == room.hostId ? std::nullopt : room_.guestSessionId();
        result.publications.push_back({recipient, envelope("CHAPTER_STATE", "", room.roomId, "", std::move(view)).dump()});
    }
}

void HostCommandDispatcher::publishBattle(DispatchResult& result, const char* type,
                                           bool withEvents) const
{
    const auto room = room_.snapshot();
    for (const auto& member : room.members) {
        const auto recipient = member.playerId == room.hostId ? std::nullopt : room_.guestSessionId();
        publishBattleTo(result, member.playerId, recipient, type, withEvents);
    }
}

void HostCommandDispatcher::publishBattleTo(DispatchResult& result, std::uint32_t player,
    std::optional<SessionId> recipient, const char* type, bool withEvents) const
{
    const auto view = battle_->view(player);
    Json body = {
        {"revision", revision_}, {"snapshot", view.snapshot},
        {"events", withEvents ? view.events : Json::array()}, {"lastEventId", view.lastEventId}
    };
    if (std::string_view(type) == "BATTLE_START") body["encounterId"] = encounterId_;
    result.publications.push_back({recipient, envelope(type, "", room_.snapshot().roomId, battleId_, std::move(body)).dump()});
}

HostCommandDispatcher::DispatchResult HostCommandDispatcher::abortBattle(const char* reason)
{
    DispatchResult result;
    const auto room = room_.snapshot();
    if (!battle_ || room.phase != RoomPhase::InBattle) {
        if (battle_ && battle_->abortChapter()) publishChapter(result);
        return result;
    }

    const auto aborted = battle_->abort(reason);
    revision_ = aborted.revision;
    publishBattle(result, "BATTLE_UPDATE", true);
    auto summary = aborted.summary.is_object() ? aborted.summary : Json::object();
    summary["result"] = "ABORTED";
    summary["reason"] = reason;
    summary["revision"] = revision_;
    const auto message = envelope("BATTLE_END", "", room.roomId, battleId_, std::move(summary)).dump();
    result.publications.push_back({std::nullopt, message});
    if (const auto guest = room_.guestSessionId()) {
        result.publications.push_back({guest, message});
    }
    room_.finishBattle();
    if (battle_->abortChapter()) publishChapter(result);
    result.roomChanged = true;
    return result;
}

HostCommandDispatcher::DispatchResult HostCommandDispatcher::disconnect(SessionId sessionId)
{
    requestsBySession_.erase(sessionId);
    if (room_.guestSessionId() != sessionId) {
        return {};
    }
    auto result = abortBattle("PLAYER_DISCONNECTED");
    result.roomChanged = room_.handleDisconnect(sessionId) || result.roomChanged;
    return result;
}

HostCommandDispatcher::DispatchResult HostCommandDispatcher::closeRoom()
{
    const auto room = room_.snapshot();
    if (room.phase == RoomPhase::Closed) {
        return {};
    }

    auto result = abortBattle("HOST_CLOSED");
    const auto message = envelope("ROOM_CLOSED", "", room.roomId, "",
        {{"reason", "HOST_LEFT"}, {"message", "Host closed the room"}}).dump();
    result.publications.push_back({std::nullopt, message});
    if (const auto guest = room_.guestSessionId()) {
        result.publications.push_back({guest, message});
    }
    room_.close();
    result.roomChanged = true;
    return result;
}

bool HostCommandDispatcher::handleDisconnect(SessionId sessionId)
{
    return disconnect(sessionId).roomChanged;
}

