#include "core/replay/CooperativeHistory.h"
#include "core/NetworkBattleBackend.h"
#include "core/GameplayData.h"
#include "core/GameplaySeed.h"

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

Json read(const fs::path& file, std::uintmax_t limit) {
    if (fs::file_size(file) > limit) throw std::runtime_error("Replay file too large");
    std::ifstream in(file, std::ios::binary);
    return Json::parse(in);
}

void write(const fs::path& file, const Json& value) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << value.dump();
    out.close();
    if (!out) throw std::runtime_error("Could not save cooperative replay");
}
}

fs::path CooperativeHistory::entry(const std::string& id) const {
    if (id.empty() || id.size() > 64 || id.find_first_not_of("0123456789-") != std::string::npos)
        throw std::invalid_argument("Invalid cooperative history ID");
    return directory_ / id;
}

std::string CooperativeHistory::save(const Json& recording, const Json& finalChapter) const {
    const auto now = std::chrono::system_clock::now();
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    auto id = std::to_string(millis) + "-" + std::to_string(newGameplaySeed());
    const auto rawTime = std::chrono::system_clock::to_time_t(now);
    std::tm calendar{};
#ifdef _WIN32
    if (gmtime_s(&calendar, &rawTime) != 0) throw std::runtime_error("Invalid replay date");
#else
    if (!gmtime_r(&rawTime, &calendar)) throw std::runtime_error("Invalid replay date");
#endif
    std::ostringstream time;
    time << std::put_time(&calendar, "%Y-%m-%d %H:%M:%S UTC");
    int floor = 0;
    for (const auto& node : finalChapter.at("map").at("nodes"))
        if (node.at("id") == finalChapter.at("currentNodeId")) floor = node.at("floor");
    fs::create_directories(directory_);
    const auto pending = directory_ / (id + ".pending");
    if (!fs::create_directory(pending)) throw std::runtime_error("Replay already exists");
    try {
        write(pending / "run.json", recording);
        write(pending / "entry.json", {{"id", id}, {"name", time.str()}, {"finishedAt", time.str()},
            {"finishedAtMs", millis}, {"players", recording.at("players")}, {"seed", recording.at("seed")},
            {"result", finalChapter.at("phase")}, {"floor", floor}, {"nodeId", finalChapter.at("currentNodeId")},
            {"actions", recording.at("actions").size()}});
        fs::rename(pending, entry(id));
    } catch (...) {
        std::error_code ignored;
        fs::remove(pending / "run.json", ignored);
        fs::remove(pending / "entry.json", ignored);
        fs::remove(pending, ignored);
        throw;
    }
    return id;
}

std::vector<Json> CooperativeHistory::list() const {
    std::vector<Json> entries;
    if (!fs::exists(directory_)) return entries;
    for (const auto& path : fs::directory_iterator(directory_)) {
        if (!path.is_directory() || path.path().has_extension()) continue;
        try {
            const auto id = path.path().filename().string();
            auto metadata = read(entry(id) / "entry.json", 16384);
            if (metadata.at("id") == id && metadata.at("finishedAtMs").is_number_integer())
                entries.push_back(std::move(metadata));
        } catch (const std::exception&) {
            // Ignore partial or unreadable entries without hiding other runs.
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Json& a, const Json& b) {
        if (a["finishedAtMs"] != b["finishedAtMs"]) return a["finishedAtMs"] > b["finishedAtMs"];
        return a["id"] > b["id"];
    });
    return entries;
}

void CooperativeHistory::rename(const std::string& id, const std::string& name) const {
    if (name.size() > 128 || name.find_first_not_of(' ') == std::string::npos ||
        std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; }))
        throw std::invalid_argument("Invalid replay name");
    const auto directory = entry(id);
    auto metadata = read(directory / "entry.json", 16384);
    if (metadata.at("id") != id) throw std::runtime_error("Cooperative history ID mismatch");
    metadata["name"] = name;
    const auto pending = directory / "entry.pending";
    try {
        write(pending, metadata);
        fs::rename(pending, directory / "entry.json");
    } catch (...) {
        std::error_code ignored;
        fs::remove(pending, ignored);
        throw;
    }
}

void CooperativeHistory::play(const std::string& id, std::uint32_t viewer, const Observer& observer) const {
    if (!observer) return playSteps(id, viewer, {});
    playSteps(id, viewer, [&](const Json& chapter, const Json& battle, const Json& events, const Json&) {
        observer(chapter, battle, events);
    });
}

void CooperativeHistory::playSteps(const std::string& id, std::uint32_t viewer, const StepObserver& observer) const {
    const auto data = read(entry(id) / "run.json", 8 * 1024 * 1024);
    if (data.at("format") != 1 || data.at("mapVersion") != AdventureController::MapVersion ||
        data.at("rulesVersion") != BattleEngine::CooperativeRulesVersion || data.at("dataVersion") != gameplayData().version)
        throw std::runtime_error("Cooperative replay version mismatch");
    const auto& steps = data.at("actions");
    if (!steps.is_array() || steps.size() > 4096) throw std::runtime_error("Invalid cooperative action list");

    std::vector<RoomMemberSnapshot> members;
    for (const auto& member : data.at("players"))
        members.push_back({member.at("id"), member.at("name"), member.at("character").get<std::string>(), true, true});
    if (members.size() != 2 || std::none_of(members.begin(), members.end(),
            [&](const auto& m) { return m.playerId == viewer; }))
        throw std::runtime_error("Invalid cooperative playback viewer");

    const auto runId = data.at("runId").get<std::string>();
    const auto replay = [&](const StepObserver& show) {
        NetworkBattleBackend game(data.at("seed").get<std::uint32_t>());
        if (game.chapterCommand("START_CHAPTER_REQ", runId, members.front().playerId, Json::object(), members).errorCode != "OK")
            throw std::runtime_error("Cooperative replay cannot start");
        if (show) show(game.chapterView(viewer), {}, {}, {});
        for (const auto& step : steps) {
            const auto type = step.at("type").get<std::string>();
            bool battleFrame = false;
            if (type=="POTION") {
                if (game.applyPotion(step.at("actor"),step.at("battleId"),step.at("round"),
                        step.at("revision"),step.at("index"),step.at("discard")).errorCode!="OK")
                    throw std::runtime_error("Cooperative potion replay diverged");
                battleFrame=true;
            } else if (type == "BATTLE") {
                const BattleAction action{step.at("play").get<bool>() ? BattleAction::Kind::PlayCard : BattleAction::Kind::EndTurn,
                    step.at("round"), step.at("revision"), step.at("card"), step.at("targets"), step.at("discards")};
                if (game.apply(step.at("actor"), action).errorCode != "OK")
                    throw std::runtime_error("Cooperative battle replay diverged");
                battleFrame = true;
            } else if (type == "ABORT") {
                const auto reason = step.at("battleReason").get<std::string>();
                if (!reason.empty()) {
                    game.abort(reason);
                    battleFrame = true;
                }
                if (!game.abortChapter()) throw std::runtime_error("Cooperative abort replay diverged");
            } else if (type == "CHAPTER_SELECT_NODE_REQ" || type == "CHAPTER_ACTION_REQ") {
                const auto result = game.chapterCommand(type, runId, step.at("actor"), step.at("payload"), members);
                if (result.errorCode != "OK") throw std::runtime_error("Cooperative room replay diverged");
                battleFrame = !result.battleId.empty();
            } else {
                throw std::runtime_error("Unknown cooperative replay action");
            }
            if (show) {
                const auto battle = battleFrame ? game.view(viewer) : BattleView{};
                show(game.chapterView(viewer), battle.snapshot, battle.events, step);
            }
        }
        auto final = Json::array();
        for (const auto& m : members) final.push_back(game.chapterView(m.playerId));
        if (final != data.at("final")) throw std::runtime_error("Cooperative replay final state differs");
    };
    replay({});
    if (observer) replay(observer);
}
}
