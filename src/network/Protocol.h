#pragma once
#include<string>
#include<cstdint>
#include <optional>
#include <vector>

inline const int ProtocolVersion = 1;

inline bool isBattlePotionRequest(const std::string& type)
{
    return type == "USE_POTION_REQ" || type == "DISCARD_POTION_REQ";
}

inline bool usesBattle(const std::string& type)
{
    return type == "PLAY_CARD_REQ" || type == "END_TURN_REQ" ||
           type == "SYNC_REQ" || isBattlePotionRequest(type);
}


struct PingMessage
{

	int version = ProtocolVersion;
	std::string requestId;
	std::int64_t timestamp = 0;

};


struct JoinRequestMessage
{
	int version = ProtocolVersion;
	std::string requestId;
	std::string nickname;
	std::string contentVersion;
};



struct JoinAccepted
{
	std::string roomId;
	std::uint32_t playerId = 0;
	std::uint32_t hostId = 0;
	std::string roomName;
	std::uint64_t roomRevision = 0;
};

struct JoinResponseMessage
{
	int version = ProtocolVersion;
	std::string requestId;
	std::string errorCode;
	std::string message;
	std::optional<JoinAccepted> accepted;
};

enum class RoomPhase
{
	Lobby,
	InBattle,
	Finished,
	Closed
};

struct RoomMemberSnapshot
{
	std::uint32_t playerId = 0;
	std::string nickname;
	std::optional<std::string> characterId;
	bool ready = false;
	bool connected = true;
};

struct RoomSnapshot
{
	std::string roomId;
	std::uint64_t roomRevision = 0;
	std::string roomName;
	std::uint32_t hostId = 0;
	RoomPhase phase = RoomPhase::Lobby;
	std::uint32_t maxPlayers = 2;
	std::vector<RoomMemberSnapshot> members;
};


struct SelectCharacterRequest
{
	int version = ProtocolVersion;
	std::string requestId;
	std::string roomId;
	std::string characterId;
};

struct ReadyRequest
{
	int version = ProtocolVersion;
	std::string requestId;
	std::string roomId;
	bool ready = false;
};

struct RoomCommandResponse
{
	int version = ProtocolVersion;
	std::string requestId;
	std::string roomId;
	std::string errorCode;
	std::string message;
	std::optional<std::uint64_t> roomRevision;
};
