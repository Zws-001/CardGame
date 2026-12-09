#include "RoomSession.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

namespace
{
	bool isValidNickname(const std::string& nickname)
	{
		constexpr std::size_t MaxCharacters = 20;
		std::size_t characterCount = 0;

		for (std::size_t offset = 0; offset < nickname.size();) {
			if (++characterCount > MaxCharacters) {
				return false;
			}

			const auto first = static_cast<unsigned char>(nickname[offset]);
			std::size_t byteCount;
			std::uint32_t codePoint;
			std::uint32_t minimum;

			if (first <= 0x7F) {
				byteCount = 1;
				codePoint = first;
				minimum = 0;
			}
			else if (first >= 0xC2 && first <= 0xDF) {
				byteCount = 2;
				codePoint = first & 0x1Fu;
				minimum = 0x80;
			}
			else if (first >= 0xE0 && first <= 0xEF) {
				byteCount = 3;
				codePoint = first & 0x0Fu;
				minimum = 0x800;
			}
			else if (first >= 0xF0 && first <= 0xF4) {
				byteCount = 4;
				codePoint = first & 0x07u;
				minimum = 0x10000;
			}
			else {
				return false;
			}

			if (byteCount > nickname.size() - offset) {
				return false;
			}

			for (std::size_t index = 1; index < byteCount; ++index) {
				const auto byte = static_cast<unsigned char>(nickname[offset + index]);
				if ((byte & 0xC0u) != 0x80u) {
					return false;
				}

				codePoint = (codePoint << 6) | (byte & 0x3Fu);
			}

			if (codePoint < minimum || codePoint > 0x10FFFF ||
				(codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
				return false;
			}

			offset += byteCount;
		}

		return characterCount != 0;
	}
}

RoomSession::RoomSession(std::string roomId,
	std::string roomName,
	std::string hostNickname,
	std::string contentVersion)
	: roomId_(std::move(roomId)),
	roomName_(std::move(roomName)),
	hostNickname_(std::move(hostNickname)),
	contentVersion_(std::move(contentVersion))
{
	if (roomId_.empty()) {
		throw std::invalid_argument("Room ID must not be empty");
	}
}

JoinResponseMessage RoomSession::handleJoin(
	SessionId sessionId, const JoinRequestMessage& request)
{
	const auto reject = [&request](const char* errorCode, const char* message) {
		JoinResponseMessage response;
		response.requestId = request.requestId;
		response.errorCode = errorCode;
		response.message = message;
		return response;
		};

	if (request.version != ProtocolVersion) {
		return reject("VERSION_MISMATCH", "Unsupported protocol version");
	}

	if (phase_ == RoomPhase::Closed) {
		return reject("ROOM_CLOSED", "Room is closed");
	}

    if (phase_ != RoomPhase::Lobby) {
        return reject("INVALID_PHASE", "Joining requires the lobby");
    }

	if (guest_ && guest_->sessionId == sessionId) {
		return reject("ALREADY_JOINED", "This connection is already in the room");
	}

	if (request.contentVersion != contentVersion_) {
		return reject("CONTENT_VERSION_MISMATCH", "Content version does not match");
	}

	if (!isValidNickname(request.nickname)) {
		return reject("INVALID_PARAMETER",
			"Nickname must contain 1 to 20 valid Unicode characters");
	}

	if (guest_) {
		return reject("ROOM_FULL", "Room is full");
	}

	if (nextPlayerId_ == 0) {
		return reject("INTERNAL_ERROR", "No player IDs available");
	}

	const auto playerId = nextPlayerId_;
	const auto newRevision = roomRevision_ + 1;

	JoinResponseMessage response;
	response.requestId = request.requestId;
	response.errorCode = "OK";
	response.accepted = JoinAccepted{
		roomId_,
		playerId,
		HostId,
		roomName_,
		newRevision
	};

	guest_.emplace(GuestMember{ sessionId, playerId, request.nickname });
	++nextPlayerId_;
	roomRevision_ = newRevision;

	return response;
}

bool RoomSession::handleDisconnect(SessionId sessionId)
{
	if (phase_ == RoomPhase::Closed || !guest_ || guest_->sessionId != sessionId) {
		return false;
	}

	guest_.reset();
	++roomRevision_;
	return true;
}

void RoomSession::close()
{
	if (phase_ == RoomPhase::Closed) {
		return;
	}

	phase_ = RoomPhase::Closed;
	guest_.reset();
	++roomRevision_;
}

RoomSnapshot RoomSession::snapshot() const
{
	RoomSnapshot state;
	state.roomId = roomId_;
	state.roomRevision = roomRevision_;
	state.roomName = roomName_;
	state.hostId = HostId;
	state.phase = phase_;

	if (phase_ == RoomPhase::Closed) {
		return state;
	}

	state.members.push_back(
		RoomMemberSnapshot{HostId, hostNickname_, hostSelection_.characterId, hostSelection_.ready, true});

	if (guest_) {
		state.members.push_back(
			RoomMemberSnapshot{
				guest_->playerId, guest_->nickname, guest_->selection.characterId, guest_->selection.ready, true
			});
	}

	return state;
}

std::optional<RoomSession::SessionId> RoomSession::guestSessionId() const
{
	if (!guest_) {
		return std::nullopt;
	}

	return guest_->sessionId;
}

RoomSession::Selection* RoomSession::findSelection(std::optional<SessionId> sessionId)
{
    if (!sessionId) {
        return &hostSelection_;
    }
    return guest_ && guest_->sessionId == *sessionId ? &guest_->selection : nullptr;
}

RoomCommandResponse RoomSession::validateLobbyRequest(
    int version, const std::string& requestId, const std::string& roomId) const
{
    RoomCommandResponse response;
    response.requestId = requestId;
    response.roomId = roomId;
    if (version != ProtocolVersion) {
        response.errorCode = "VERSION_MISMATCH";
        response.message = "Unsupported protocol version";
    } else if (roomId != roomId_) {
        response.errorCode = "ROOM_NOT_FOUND";
        response.message = "Unknown room";
    } else if (phase_ == RoomPhase::Closed) {
        response.errorCode = "ROOM_CLOSED";
        response.message = "Room is closed";
    } else if (phase_ != RoomPhase::Lobby) {
        response.errorCode = "INVALID_PHASE";
        response.message = "Command requires the lobby";
    } else {
        response.errorCode = "OK";
    }
    return response;
}

RoomSession::CommandResult RoomSession::handleSelectCharacter(
    std::optional<SessionId> sessionId, const SelectCharacterRequest& request)
{
    auto response = validateLobbyRequest(request.version, request.requestId, request.roomId);
    if (response.errorCode != "OK") {
        return {std::move(response)};
    }

    auto* selection = findSelection(sessionId);
    if (!selection) {
        response.errorCode = "UNAUTHORIZED";
        response.message = "Connection has not joined the room";
        return {std::move(response)};
    }
    if (request.characterId != "ironclad" && request.characterId != "silent") {
        response.errorCode = "INVALID_CHARACTER";
        response.message = "Unknown character ID";
        return {std::move(response)};
    }

    const bool changed = selection->characterId != request.characterId;
    if (changed) {
        selection->characterId = request.characterId;
        selection->ready = false;
        ++roomRevision_;
    }
    response.roomRevision = roomRevision_;
    return {std::move(response), changed};
}

RoomSession::CommandResult RoomSession::handleReady(
    std::optional<SessionId> sessionId, const ReadyRequest& request)
{
    auto response = validateLobbyRequest(request.version, request.requestId, request.roomId);
    if (response.errorCode != "OK") {
        return {std::move(response)};
    }

    auto* selection = findSelection(sessionId);
    if (!selection) {
        response.errorCode = "UNAUTHORIZED";
        response.message = "Connection has not joined the room";
        return {std::move(response)};
    }
    if (request.ready && !selection->characterId) {
        response.errorCode = "INVALID_PARAMETER";
        response.message = "Choose a character before getting ready";
        return {std::move(response)};
    }

    const bool changed = selection->ready != request.ready;
    if (changed) {
        selection->ready = request.ready;
        ++roomRevision_;
    }
    response.roomRevision = roomRevision_;
    return {std::move(response), changed};
}

std::optional<std::uint32_t> RoomSession::playerId(std::optional<SessionId> sessionId) const
{
    if (!sessionId) {
        return HostId;
    }
    if (guest_ && guest_->sessionId == *sessionId) {
        return guest_->playerId;
    }
    return std::nullopt;
}

RoomCommandResponse RoomSession::canStart(const std::string& requestId,
    const std::string& roomId, std::uint64_t expectedRevision) const
{
    auto response = validateLobbyRequest(ProtocolVersion, requestId, roomId);
    if (response.errorCode != "OK") {
        return response;
    }

    response.roomRevision = roomRevision_;
    if (expectedRevision != roomRevision_) {
        response.errorCode = "STALE_STATE";
        response.message = "Room revision has changed";
    } else if (!guest_ || !guest_->selection.ready || !hostSelection_.ready) {
        response.errorCode = "NOT_READY";
        response.message = "Both players must be ready";
    }
    return response;
}

void RoomSession::beginBattle()
{
    phase_ = RoomPhase::InBattle;
    ++roomRevision_;
}

void RoomSession::finishBattle()
{
    if (phase_ == RoomPhase::InBattle) {
        phase_ = RoomPhase::Finished;
        ++roomRevision_;
    }
}
