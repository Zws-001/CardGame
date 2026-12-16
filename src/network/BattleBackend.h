#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "Protocol.h"

struct BattleAction
{
	enum class Kind { PlayCard, EndTurn };

	Kind kind = Kind::EndTurn;
	std::uint32_t round = 0;
	std::uint64_t expectedRevision = 0;
	std::string cardInstanceId;
	std::vector<std::uint32_t> targetIds;
	std::vector<std::string> discardChoices;
};

struct BattleBackendResult
{
	std::string errorCode = "OK";
	std::string message;
	std::uint64_t revision = 0;
	// Null until the battle is over. On completion, provide the BATTLE_END payload.
	nlohmann::json summary;
};

struct BattleView
{
	nlohmann::json snapshot;
	nlohmann::json events = nlohmann::json::array();
	std::uint64_t lastEventId = 0;
};

struct ChapterCommandResult {
    std::string errorCode = "OK";
    std::string battleId;
    std::string encounterId;
};

class BattleBackend
{
public:
	virtual ~BattleBackend() = default;

	// The backend owns the encounter catalog, validation, and all game rules.
	// Calls are serialized. Report rule failures as error codes without mutating
	// state. A new battle starts at revision 0 and an accepted action advances it once.
	virtual BattleBackendResult start(const std::string& battleId,
		const std::string& encounterId,
		const std::vector<RoomMemberSnapshot>& players) = 0;
	virtual BattleBackendResult apply(std::uint32_t playerId, const BattleAction& action) = 0;
    virtual BattleBackendResult applyPotion(std::uint32_t, const std::string&, int,
                                            std::uint64_t, std::size_t, bool) {
        return {"INVALID_PHASE", "Potions require a chapter battle"};
    }
	// Return a complete snapshot and the latest events filtered for this viewer.
	virtual BattleView view(std::uint32_t playerId) const = 0;
	virtual BattleBackendResult abort(const std::string& reason) = 0;
    virtual ChapterCommandResult chapterCommand(const std::string&, const std::string&,
        std::uint32_t, const nlohmann::json&, const std::vector<RoomMemberSnapshot>&) {
        return {"INVALID_PARAMETER"};
    }
    virtual nlohmann::json chapterView(std::uint32_t) const { return {}; }
    virtual bool abortChapter() { return false; }
};

