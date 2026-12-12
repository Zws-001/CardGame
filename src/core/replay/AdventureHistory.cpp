#include "core/replay/AdventureHistory.h"
#include "core/GameplaySeed.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace cardgame::replay {
namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;

std::string formatTime(std::chrono::system_clock::time_point time, const char* format) {
    const auto seconds = std::chrono::system_clock::to_time_t(time + std::chrono::hours(8));
    std::tm calendar{};
#ifdef _WIN32
    if (gmtime_s(&calendar, &seconds) != 0) throw std::runtime_error("Cannot format replay time");
#else
    if (!gmtime_r(&seconds, &calendar)) throw std::runtime_error("Cannot format replay time");
#endif
    std::ostringstream out;
    out << std::put_time(&calendar, format);
    return out.str();
}

bool validId(const std::string& id) {
    return !id.empty() && id.size() <= 64 &&
        std::all_of(id.begin(), id.end(), [](char c) { return (c >= '0' && c <= '9') || c == '-'; });
}

AdventureHistoryEntry readMetadata(const fs::path& path) {
    if (fs::file_size(path) > 4096) throw std::runtime_error("Replay metadata too large");
    std::ifstream in(path, std::ios::binary);
    const auto j = Json::parse(in);
    return {j.at("id"), j.at("name"), j.at("finishedAt"), j.at("characterId"), j.at("result"),
            j.at("floor"), j.at("nodeId"), j.at("encounterId"), j.at("seed")};
}

void writeMetadata(const fs::path& path, const AdventureHistoryEntry& e) {
    const Json json{{"id", e.id}, {"name", e.name}, {"finishedAt", e.finishedAt},
        {"characterId", e.characterId}, {"result", e.result}, {"floor", e.floor},
        {"nodeId", e.nodeId}, {"encounterId", e.encounterId}, {"seed", e.seed}};
    std::ofstream out(path, std::ios::binary);
    out << json.dump(2) << '\n';
    out.close();
    if (!out) throw std::runtime_error("Could not save replay metadata");
}
}

std::filesystem::path AdventureHistory::entryDirectory(const std::string& id) const {
    if (!validId(id)) throw std::invalid_argument("Invalid replay record ID");
    return directory_ / id;
}

AdventureHistoryEntry AdventureHistory::saveCompleted(const AdventureReplay& replay) const {
    const auto snapshot = replay.adventure().getSnapshot();
    if (!replay.adventure().isFinished()) throw std::invalid_argument("Adventure is still running");
    const auto now = std::chrono::system_clock::now();
    const auto stamp = formatTime(now, "%Y-%m-%d %H:%M:%S");
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    AdventureHistoryEntry entry{std::to_string(millis) + "-" + std::to_string(newGameplaySeed()),
        stamp, formatTime(now, "%Y-%m-%dT%H:%M:%S+08:00"), snapshot.characterId, snapshot.phase,
        0, snapshot.currentNodeId, {}, replay.seed()};
    for (const auto& node : replay.adventure().getMap().nodes) {
        if (node.id == snapshot.currentNodeId) {
            entry.floor = node.floor;
            entry.encounterId = node.encounterId;
            break;
        }
    }
    fs::create_directories(directory_);
    const auto destination = entryDirectory(entry.id);
    const auto temporary = directory_ / (entry.id + ".pending");
    if (fs::exists(destination) || !fs::create_directory(temporary))
        throw std::runtime_error("Replay record already exists");
    try {
        replay.save(temporary / "run.replay");
        writeMetadata(temporary / "entry.json", entry);
        fs::rename(temporary, destination);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temporary / "run.replay", ignored);
        fs::remove(temporary / "entry.json", ignored);
        fs::remove(temporary, ignored);
        throw;
    }
    return entry;
}

std::vector<AdventureHistoryEntry> AdventureHistory::list() const {
    std::vector<AdventureHistoryEntry> results;
    if (!fs::exists(directory_)) return results;
    for (const auto& directory : fs::directory_iterator(directory_)) {
        const auto id = directory.path().filename().string();
        if (!validId(id) || !directory.is_directory() || !fs::is_regular_file(directory.path() / "run.replay"))
            continue;
        try {
            auto entry = readMetadata(directory.path() / "entry.json");
            if (entry.id == id) results.push_back(std::move(entry));
        } catch (const std::exception&) {
            // An incomplete or unreadable entry should not hide other runs.
        }
    }
    std::sort(results.begin(), results.end(), [](const auto& left, const auto& right) {
        return left.finishedAt != right.finishedAt ? left.finishedAt > right.finishedAt : left.id > right.id;
    });
    return results;
}

AdventureHistoryEntry AdventureHistory::rename(const std::string& id, const std::string& name) const {
    if (name.size() > 128 || name.find_first_not_of(" \t") == std::string::npos ||
        std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; }))
        throw std::invalid_argument("Invalid replay display name");
    const auto directory = entryDirectory(id);
    const auto target = directory / "entry.json";
    auto entry = readMetadata(target);
    if (entry.id != id) throw std::runtime_error("Replay record ID mismatch");
    entry.name = name;
    const auto temporary = directory / "entry.pending";
    try {
        writeMetadata(temporary, entry);
        fs::rename(temporary, target);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        throw;
    }
    return entry;
}

AdventureReplay AdventureHistory::open(const std::string& id) const {
    return AdventureReplay::loadAndVerify(entryDirectory(id) / "run.replay");
}
}
