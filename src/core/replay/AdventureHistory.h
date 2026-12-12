#pragma once

#include "core/replay/AdventureReplay.h"

namespace cardgame::replay {
struct AdventureHistoryEntry {
    std::string id, name, finishedAt, characterId, result;
    int floor = 0, nodeId = 0;
    std::string encounterId;
    std::uint32_t seed = 0;
};

class AdventureHistory {
public:
    explicit AdventureHistory(std::filesystem::path directory) : directory_(std::move(directory)) {}
    AdventureHistoryEntry saveCompleted(const AdventureReplay&) const;
    std::vector<AdventureHistoryEntry> list() const;
    AdventureHistoryEntry rename(const std::string& id, const std::string& name) const;
    AdventureReplay open(const std::string& id) const;
    AdventurePlayback play(const std::string& id) const { return AdventurePlayback(open(id)); }
private:
    std::filesystem::path entryDirectory(const std::string& id) const;
    std::filesystem::path directory_;
};
}
