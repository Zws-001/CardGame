#pragma once

#include "core/replay/AdventureHistory.h"
#include <memory>
#include <nlohmann/json.hpp>

namespace frontend::ui::runtime {

struct ReplayPlayer {
    PlayerId id;
    std::string name, character;
};
struct ReplayEntry {
    std::string id, name, time, result;
    int floor;
    std::uint32_t seed;
    std::vector<ReplayPlayer> players;
    bool cooperative() const { return players.size() == 2; }
};
struct ReplayFrame {
    AdventureSnapshot state;
    std::optional<BattleSnapshot> battle;
    std::vector<BattleEvent> events;
    std::vector<std::string> cards, relics;
    std::vector<ShopItemView> shop;
    std::vector<ShopSelectionView> selections;
    std::string shopResolution;
};
struct ReplayStep {
    std::string caption;
    std::vector<ReplayFrame> views;
};
struct ReplayRoom {
    MapNode node;
    std::vector<ReplayStep> steps;
};
struct ReplayTimeline {
    ReplayEntry entry;
    std::vector<MapNode> nodes;
    std::vector<ReplayRoom> rooms;
};

struct ReplayCursor {
    std::shared_ptr<const ReplayTimeline> run;
    std::size_t room, step = 0, viewer = 0;
    const ReplayRoom& current() const { return run->rooms.at(room); }
    const ReplayStep& action() const { return current().steps.at(step); }
    const ReplayFrame& frame() const { return action().views.at(viewer); }
    bool done() const { return step + 1 == current().steps.size(); }
    bool advance();
    bool switchViewer();
};

std::vector<MapNode> chapterNodes(const nlohmann::json& chapter);
std::vector<ShopItemView> shopSlots(const nlohmann::json& shop);
std::vector<ShopSelectionView> shopSelections(const nlohmann::json& shop);
std::vector<ReplayEntry> listHistory();
void renameHistory(const ReplayEntry& entry, const std::string& name);
std::shared_ptr<const ReplayTimeline> loadHistory(const ReplayEntry& entry);

} // namespace frontend::ui::runtime
