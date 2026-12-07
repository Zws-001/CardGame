#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "Protocol.h"

class RoomSession
{
public:
	using SessionId = std::uint64_t;

	RoomSession(std::string roomId,
		std::string roomName,
		std::string hostNickname,
		std::string contentVersion);

	// 处理一个已解码的进房请求，返回对应的 JOIN_RES。
	JoinResponseMessage handleJoin(SessionId sessionId,
		const JoinRequestMessage& request);

	// 移除已断开的大厅客人。房间状态有变化时返回 true。
	bool handleDisconnect(SessionId sessionId);

	// 将房间标记为关闭。
	void close();

    std::optional<std::uint32_t> playerId(std::optional<SessionId> sessionId) const;
    RoomCommandResponse canStart(const std::string& requestId, const std::string& roomId,
                                 std::uint64_t expectedRevision) const;
    void beginBattle();
    void finishBattle();

	RoomSnapshot snapshot() const;
	std::optional<SessionId> guestSessionId() const;

	struct CommandResult
	{
		RoomCommandResponse response;
		bool roomChanged = false;
	};

	CommandResult handleSelectCharacter(
		std::optional<SessionId> sessionId,
		const SelectCharacterRequest& request);

	CommandResult handleReady(
		std::optional<SessionId> sessionId,
		const ReadyRequest& request);

private:
    struct Selection
    {
        std::optional<std::string> characterId;
        bool ready = false;
    };

    Selection* findSelection(std::optional<SessionId> sessionId);
    RoomCommandResponse validateLobbyRequest(int version, const std::string& requestId,
                                             const std::string& roomId) const;

    Selection hostSelection_;

	struct GuestMember
	{
		SessionId sessionId;
		std::uint32_t playerId;
		std::string nickname;
        Selection selection{};
	};

	static constexpr std::uint32_t HostId = 1;

	std::string roomId_;
	std::string roomName_;
	std::string hostNickname_;
	std::string contentVersion_;

	RoomPhase phase_ = RoomPhase::Lobby;
	std::uint64_t roomRevision_ = 1;
	std::optional<GuestMember> guest_;
	std::uint32_t nextPlayerId_ = 2;
};
