#include <limits>
#include <stdexcept>
#include"JsonCodec.h"
#include<nlohmann/json.hpp>
#include <utility>



PingMessage decodePing(const std::string& text) {
	const auto root = nlohmann::json::parse(text);

	if (!root.is_object()) {
		throw std::invalid_argument("PING message must be a JSON object");
	}

	const auto& type = root.at("type");
	if (!type.is_string() || type != "PING") {
		throw std::invalid_argument("type must be PING");
	}

	const auto& version = root.at("v");
	if (!version.is_number_integer() || version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const auto& requestId = root.at("requestId");
	if (!requestId.is_string()) {
		throw std::invalid_argument("requestId must be a string");
	}

	const auto& payload = root.at("payload");
	if (!payload.is_object()) {
		throw std::invalid_argument("payload must be a JSON object");
	}

	const auto& timestamp = payload.at("timestamp");
	if (!timestamp.is_number_integer()) {
		throw std::invalid_argument("payload.timestamp must be an integer");
	}


	const auto maxTimestamp =
		static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

	if (timestamp.is_number_unsigned() &&
		timestamp.get<std::uint64_t>() > maxTimestamp) {
		throw std::invalid_argument("payload.timestamp exceeds int64_t range");
	}

	return PingMessage{
		ProtocolVersion,
		requestId.get<std::string>(),
		timestamp.get<std::int64_t>()
	};

}

std::string incodePing(const PingMessage& message) {

	if (message.version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const nlohmann::json payload = {
		{"timestamp", message.timestamp}
	};

	const nlohmann::json root = {
		{"v", message.version},
		{"type", "PING"},
		{"requestId", message.requestId},
		{"payload", payload}
	};

	return root.dump();


}


JoinRequestMessage decodeJoinRequest(const std::string& text)
{
	const auto root = nlohmann::json::parse(text);

	if (!root.is_object()) {
		throw std::invalid_argument("JOIN_REQ must be a JSON object");
	}

	const auto& type = root.at("type");
	if (!type.is_string() || type != "JOIN_REQ") {
		throw std::invalid_argument("type must be JOIN_REQ");
	}

	const auto& version = root.at("v");
	if (!version.is_number_integer() || version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const auto& requestId = root.at("requestId");
	if (!requestId.is_string()) {
		throw std::invalid_argument("requestId must be a string");
	}

	const auto& payload = root.at("payload");
	if (!payload.is_object()) {
		throw std::invalid_argument("payload must be a JSON object");
	}

	const auto& nickname = payload.at("nickname");
	if (!nickname.is_string()) {
		throw std::invalid_argument("payload.nickname must be a string");
	}

	const auto& contentVersion = payload.at("contentVersion");
	if (!contentVersion.is_string()) {
		throw std::invalid_argument("payload.contentVersion must be a string");
	}

	return JoinRequestMessage{
		ProtocolVersion,
		requestId.get<std::string>(),
		nickname.get<std::string>(),
		contentVersion.get<std::string>()
	};
}

std::string encodeJoinRequest(const JoinRequestMessage& message)
{
	if (message.version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const nlohmann::json payload = {
		{"nickname", message.nickname},
		{"contentVersion", message.contentVersion}
	};

	const nlohmann::json root = {
		{"v", message.version},
		{"type", "JOIN_REQ"},
		{"requestId", message.requestId},
		{"payload", payload}
	};

	return root.dump();
}


namespace
{
	std::uint64_t readUnsignedField(const nlohmann::json& value, const char* field)
	{
		if (!value.is_number_integer()) {
			throw std::invalid_argument(std::string(field) + " must be an integer");
		}

		if (!value.is_number_unsigned() && value.get<std::int64_t>() < 0) {
			throw std::invalid_argument(std::string(field) + " must be non-negative");
		}

		return value.get<std::uint64_t>();
	}

	void validateJoinResponse(const JoinResponseMessage& response)
	{
		if (response.version != ProtocolVersion) {
			throw std::invalid_argument("v must be the supported protocol version");
		}

		const bool ok = response.accepted.has_value();
		if (response.errorCode.empty() || ok != (response.errorCode == "OK")) {
			throw std::invalid_argument("JOIN_RES outcome and errorCode disagree");
		}

		if (ok) {
			const auto& accepted = *response.accepted;
			if (accepted.roomId.empty() || accepted.playerId == 0 || accepted.hostId == 0) {
				throw std::invalid_argument("Successful JOIN_RES requires valid room and player IDs");
			}
		}
	}
}

JoinResponseMessage decodeJoinResponse(const std::string& text)
{
	const auto root = nlohmann::json::parse(text);

	if (!root.is_object()) {
		throw std::invalid_argument("JOIN_RES must be a JSON object");
	}

	const auto& type = root.at("type");
	if (!type.is_string() || type != "JOIN_RES") {
		throw std::invalid_argument("type must be JOIN_RES");
	}

	const auto& version = root.at("v");
	if (!version.is_number_integer() || version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const auto& payload = root.at("payload");
	if (!payload.is_object()) {
		throw std::invalid_argument("payload must be a JSON object");
	}

	JoinResponseMessage response;
	response.requestId = root.at("requestId").get<std::string>();
	response.errorCode = payload.at("errorCode").get<std::string>();
	response.message = payload.at("message").get<std::string>();

	const bool ok = payload.at("ok").get<bool>();

	if (ok) {
		const auto playerId =
			readUnsignedField(payload.at("playerId"), "payload.playerId");
		const auto hostId =
			readUnsignedField(payload.at("hostId"), "payload.hostId");

		const auto maxPlayerId = std::numeric_limits<std::uint32_t>::max();
		if (playerId > maxPlayerId || hostId > maxPlayerId) {
			throw std::invalid_argument("JOIN_RES player ID exceeds uint32_t range");
		}

		response.accepted = JoinAccepted{
			root.at("roomId").get<std::string>(),
			static_cast<std::uint32_t>(playerId),
			static_cast<std::uint32_t>(hostId),
			payload.at("roomName").get<std::string>(),
			readUnsignedField(payload.at("roomRevision"), "payload.roomRevision")
		};
	}

	validateJoinResponse(response);
	return response;
}

std::string encodeJoinResponse(const JoinResponseMessage& response)
{
	validateJoinResponse(response);

	nlohmann::json root = {
		{"v", response.version},
		{"type", "JOIN_RES"},
		{"requestId", response.requestId},
		{"payload", {
			{"ok", response.accepted.has_value()},
			{"errorCode", response.errorCode},
			{"message", response.message}
		}}
	};

	if (response.accepted) {
		const auto& accepted = *response.accepted;
		root["roomId"] = accepted.roomId;

		auto& payload = root["payload"];
		payload["playerId"] = accepted.playerId;
		payload["hostId"] = accepted.hostId;
		payload["roomName"] = accepted.roomName;
		payload["roomRevision"] = accepted.roomRevision;
	}

	return root.dump();
}


namespace
{
	constexpr std::pair<RoomPhase, const char*> RoomPhaseNames[] = {
		{RoomPhase::Lobby, "LOBBY"},
		{RoomPhase::InBattle, "IN_BATTLE"},
		{RoomPhase::Finished, "FINISHED"},
		{RoomPhase::Closed, "CLOSED"}
	};

	const char* encodeRoomPhase(RoomPhase phase)
	{
		for (const auto& entry : RoomPhaseNames) {
			if (entry.first == phase) {
				return entry.second;
			}
		}

		throw std::invalid_argument("Invalid room phase");
	}

	RoomPhase decodeRoomPhase(const std::string& name)
	{
		for (const auto& entry : RoomPhaseNames) {
			if (name == entry.second) {
				return entry.first;
			}
		}

		throw std::invalid_argument("Unknown room phase");
	}

	std::uint32_t readPositiveRoomField(const nlohmann::json& value, const char* field)
	{
		const auto number = readUnsignedField(value, field);
		if (number == 0 || number > std::numeric_limits<std::uint32_t>::max()) {
			throw std::invalid_argument(std::string(field) + " is out of range");
		}

		return static_cast<std::uint32_t>(number);
	}
}

std::string encodeRoomState(const RoomSnapshot& state)
{
	using Json = nlohmann::json;

	Json members = Json::array();
	for (const auto& member : state.members) {
		members.push_back({
			{"playerId", member.playerId},
			{"nickname", member.nickname},
			{"characterId", member.characterId ? Json(*member.characterId) : Json(nullptr)},
			{"ready", member.ready},
			{"connected", member.connected}
			});
	}

	const Json root = {
		{"v", ProtocolVersion},
		{"type", "ROOM_STATE"},
		{"roomId", state.roomId},
		{"payload", {
			{"roomRevision", state.roomRevision},
			{"roomName", state.roomName},
			{"hostId", state.hostId},
			{"phase", encodeRoomPhase(state.phase)},
			{"maxPlayers", state.maxPlayers},
			{"members", std::move(members)}
		}}
	};

	return root.dump();
}

RoomSnapshot decodeRoomState(const std::string& text)
{
	const auto root = nlohmann::json::parse(text);

	if (!root.is_object() || root.at("type") != "ROOM_STATE") {
		throw std::invalid_argument("Expected a ROOM_STATE object");
	}

	const auto& version = root.at("v");
	if (!version.is_number_integer() || version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const auto& payload = root.at("payload");
	if (!payload.is_object()) {
		throw std::invalid_argument("payload must be a JSON object");
	}

	RoomSnapshot state;
	state.roomId = root.at("roomId").get<std::string>();
	state.roomRevision = readUnsignedField(payload.at("roomRevision"), "roomRevision");
	state.roomName = payload.at("roomName").get<std::string>();
	state.hostId = readPositiveRoomField(payload.at("hostId"), "hostId");
	state.phase = decodeRoomPhase(payload.at("phase").get<std::string>());
	state.maxPlayers = readPositiveRoomField(payload.at("maxPlayers"), "maxPlayers");

	const auto& members = payload.at("members");
	if (!members.is_array() || members.size() > state.maxPlayers) {
		throw std::invalid_argument("Invalid ROOM_STATE members array");
	}

	for (const auto& item : members) {
		RoomMemberSnapshot member;
		member.playerId = readPositiveRoomField(item.at("playerId"), "playerId");
		member.nickname = item.at("nickname").get<std::string>();

		const auto& characterId = item.at("characterId");
		if (!characterId.is_null()) {
			member.characterId = characterId.get<std::string>();
		}

		member.ready = item.at("ready").get<bool>();
		member.connected = item.at("connected").get<bool>();
		state.members.push_back(std::move(member));
	}

	return state;
}


namespace
{
	nlohmann::json decodeLobbyRequest(const std::string& text, const char* type)
	{
		auto root = nlohmann::json::parse(text);
		if (!root.is_object() || root.at("type") != type) {
			throw std::invalid_argument("Unexpected lobby request type");
		}

		const auto& version = root.at("v");
		if (!version.is_number_integer() || version != ProtocolVersion) {
			throw std::invalid_argument("Unsupported protocol version");
		}

		if (!root.at("payload").is_object()) {
			throw std::invalid_argument("payload must be a JSON object");
		}

		return root;
	}

	std::string encodeLobbyRequest(int version,
		const char* type,
		const std::string& requestId,
		const std::string& roomId,
		nlohmann::json payload)
	{
		if (version != ProtocolVersion) {
			throw std::invalid_argument("Unsupported protocol version");
		}

		return nlohmann::json{
			{"v", version},
			{"type", type},
			{"requestId", requestId},
			{"roomId", roomId},
			{"payload", std::move(payload)}
		}.dump();
	}
}

SelectCharacterRequest decodeSelectCharacterRequest(const std::string& text)
{
	const auto root = decodeLobbyRequest(text, "SELECT_CHARACTER_REQ");

	return {
		ProtocolVersion,
		root.at("requestId").get<std::string>(),
		root.at("roomId").get<std::string>(),
		root.at("payload").at("characterId").get<std::string>()
	};
}

std::string encodeSelectCharacterRequest(const SelectCharacterRequest& request)
{
	return encodeLobbyRequest(
		request.version, "SELECT_CHARACTER_REQ", request.requestId,
		request.roomId, { {"characterId", request.characterId} });
}

ReadyRequest decodeReadyRequest(const std::string& text)
{
	const auto root = decodeLobbyRequest(text, "READY_REQ");

	return {
		ProtocolVersion,
		root.at("requestId").get<std::string>(),
		root.at("roomId").get<std::string>(),
		root.at("payload").at("ready").get<bool>()
	};
}

std::string encodeReadyRequest(const ReadyRequest& request)
{
	return encodeLobbyRequest(
		request.version, "READY_REQ", request.requestId,
		request.roomId, { {"ready", request.ready} });
}

std::string encodeRoomCommandResponse(const RoomCommandResponse& response)
{
	nlohmann::json root = {
		{"v", response.version},
		{"type", "COMMAND_RES"},
		{"requestId", response.requestId},
		{"payload", {
			{"ok", response.errorCode == "OK"},
			{"errorCode", response.errorCode},
			{"message", response.message}
		}}
	};

	if (!response.roomId.empty()) {
		root["roomId"] = response.roomId;
	}

	if (response.roomRevision) {
		root["payload"]["roomRevision"] = *response.roomRevision;
	}

	return root.dump();
}