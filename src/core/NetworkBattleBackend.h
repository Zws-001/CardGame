#pragma once

#include "core/BattleEngine.h"
#include "core/CooperativeAdventure.h"
#include "network/BattleBackend.h"
#include "core/replay/CooperativeHistory.h"

class NetworkBattleBackend final : public BattleBackend {
public:
    static const char* actionName(CooperativeRoomAction::Kind kind);
    NetworkBattleBackend() : historyDirectory_("history/cooperative") {}
    explicit NetworkBattleBackend(std::uint32_t seed) : fixedSeed_(seed) {}
    NetworkBattleBackend(std::uint32_t seed, std::filesystem::path directory)
        : historyDirectory_(std::move(directory)), fixedSeed_(seed) {}
    const std::string& savedChapterId() const { return savedChapterId_; }
    bool saveChapterHistory() noexcept;
    std::optional<std::uint32_t> lastBattleSeed() const { return lastSeed_; }
    BattleBackendResult start(const std::string&, const std::string&,
                              const std::vector<RoomMemberSnapshot>&) override;
    BattleBackendResult apply(std::uint32_t, const BattleAction&) override;
    BattleBackendResult applyPotion(PlayerId actor, const std::string& battleId, int round,
                                    Revision expected, std::size_t index, bool discard) override;
    BattleView view(std::uint32_t) const override;
    BattleBackendResult abort(const std::string&) override;
    ChapterCommandResult chapterCommand(const std::string&, const std::string&, std::uint32_t,
        const nlohmann::json&, const std::vector<RoomMemberSnapshot>&) override;
    nlohmann::json chapterView(std::uint32_t) const override;
    bool abortChapter() override;
private:
    BattleBackendResult initialize(const BattleConfig&);
    std::optional<CooperativeAdventure> chapter_;
    std::filesystem::path historyDirectory_;
    nlohmann::json recording_;
    std::string savedChapterId_;
    std::uint32_t hostPlayer_ = 0;
    static BattleBackendResult resultFor(const BattleEngine&, std::string code = "OK", std::string message = {});
    std::optional<std::uint32_t> fixedSeed_, lastSeed_;
    BattleEngine engine_;
    std::vector<BattleEvent> events_;
    std::uint64_t lastEventId_ = 0;
};
