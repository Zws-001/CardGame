#include "ui/runtime/ReplayTimeline.h"

#include "application/RemoteBattleGateway.h"
#include "core/GameplayData.h"
#include "core/replay/CooperativeHistory.h"
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace frontend::ui::runtime {
using Json = nlohmann::json;

std::vector<MapNode> chapterNodes(const Json& chapter) {
    std::vector<MapNode> nodes;
    for (const auto& n : chapter.at("map").at("nodes"))
        nodes.push_back({n.at("id"), n.at("type"), n.at("next").get<std::vector<int>>(), {},
                         n.at("floor"), n.at("column")});
    return nodes;
}

std::vector<ShopItemView> shopSlots(const Json& shop) {
    std::vector<ShopItemView> slots;
    for (const auto& s : shop.at("slots"))
        slots.push_back({s.at("slotIndex"), s.at("type"), s.at("itemId"), s.at("price"),
                         s.at("sold"), s.at("available"), s.at("disabledReason")});
    return slots;
}

std::vector<ShopSelectionView> shopSelections(const Json& shop) {
    std::vector<ShopSelectionView> selections;
    for (const auto& s : shop.at("selections"))
        selections.push_back({s.at("playerId"), s.at("choice"), s.at("slotIndex")});
    return selections;
}

namespace {
using namespace cardgame::replay;
using Kind = AdventureReplay::Kind;
const AdventureHistory solo("history/solo");
const CooperativeHistory coop("history/cooperative");

std::string localStamp(std::int64_t ms) {
    // AdventureHistory uses UTC+8 for its display names.
    const std::time_t seconds = ms / 1000 + 8 * 3600;
    std::tm date{};
#ifdef _WIN32
    if (gmtime_s(&date, &seconds)) throw std::invalid_argument("Invalid date");
#else
    if (!gmtime_r(&seconds, &date)) throw std::invalid_argument("Invalid date");
#endif
    std::ostringstream text;
    text << std::put_time(&date, "%Y-%m-%d %H:%M:%S");
    return text.str();
}

std::string itemName(const std::string& id) {
    if (auto c = cardCatalog().find(id); c != cardCatalog().end()) return c->second.name;
    const auto& data = gameplayData();
    if (auto p = data.potions.find(id); p != data.potions.end()) return p->second.name;
    if (auto r = data.relics.find(id); r != data.relics.end()) return r->second.name;
    return id;
}

std::string describe(const ReplayFrame& before, const AdventureReplay::Action& a) {
    const auto slot = static_cast<std::size_t>(a.index);
    const auto& state = before.state;
    auto handName = [&](const std::string& id) {
        if (before.battle) for (const auto& card : before.battle->selfHand)
            if (card.instanceId == id) return itemName(card.definitionId);
        return id;
    };
    switch (a.kind) {
    case Kind::Enter: return "进入关卡";
    case Kind::Play: {
        auto text = "打出 " + handName(a.id);
        for (auto target : a.targets) if (before.battle)
            for (const auto& enemy : before.battle->enemies)
                if (enemy.id == target) text += " → " + enemy.name;
        for (const auto& discard : a.discards) text += " · 弃掉 " + handName(discard);
        return text;
    }
    case Kind::EndTurn: return "结束回合";
    case Kind::Abort: return "中止冒险";
    case Kind::Skip: return "跳过奖励";
    case Kind::SkipPotion: return "跳过药水";
    case Kind::Rest: return "休息";
    case Kind::CardReward:
    case Kind::RelicReward: return "领取 " + itemName(a.id);
    case Kind::UpgradeRelic: return "升级 " + itemName(a.id);
    case Kind::UpgradeCard:
    case Kind::RemoveCard:
        return std::string(a.kind == Kind::UpgradeCard ? "锻造 " : "移除 ") + itemName(state.masterDeck.at(slot));
    case Kind::Buy: return "购买 " + itemName(before.shop.at(slot).itemId);
    case Kind::LeaveShop: return "离开商店";
    case Kind::ClaimPotion: return "领取 " + itemName(state.potionReward);
    case Kind::ReplacePotion: return "将 " + itemName(state.potionIds.at(slot)) + " 换为 " + itemName(state.potionReward);
    case Kind::UsePotion:
    case Kind::DiscardPotion: {
        const auto& bag = state.phase == "BATTLE" && before.battle ? before.battle->selfPotions : state.potionIds;
        return std::string(a.kind == Kind::UsePotion ? "使用 " : "丢弃 ") + itemName(bag.at(slot));
    }
    }
    throw std::runtime_error("Unknown action");
}

std::string describeCoop(const ReplayFrame& before, const Json& action) {
    const auto type = action.at("type").get<std::string>();
    if (type == "BATTLE")
        return describe(before, {action.at("play").get<bool>() ? Kind::Play : Kind::EndTurn, 0, action.at("card"),
                                 action.at("targets").get<std::vector<EntityId>>(),
                                 action.at("discards").get<std::vector<CardInstanceId>>()});
    if (type == "POTION")
        return describe(before, {action.at("discard").get<bool>() ? Kind::DiscardPotion : Kind::UsePotion, action.at("index")});
    const auto& payload = action.at("payload");
    const auto code = payload.at("action").get<std::string>();
    const int slot = payload.value("index", 0);
    if (code == "CLEAR_SHOP_SELECTION") return "撤销选择";
    if (code == "SKIP_SHOP_PURCHASE") return "本轮不购买";
    if (code == "SUBMIT_SHOP_PURCHASE") return "购买 " + itemName(before.shop.at(slot).itemId);
    if (code == "SELECT_SHOP_ITEM" || code == "BUY_ITEM") return "选择 " + itemName(before.shop.at(slot).itemId);
    static const std::map<std::string, Kind> kinds{
        {"CHOOSE_CARD", Kind::CardReward}, {"CHOOSE_RELIC", Kind::RelicReward}, {"SKIP_REWARD", Kind::Skip},
        {"REST", Kind::Rest}, {"UPGRADE_CARD", Kind::UpgradeCard}, {"UPGRADE_RELIC", Kind::UpgradeRelic},
        {"REMOVE_CARD", Kind::RemoveCard}, {"CLAIM_POTION_REWARD", Kind::ClaimPotion},
        {"SKIP_POTION_REWARD", Kind::SkipPotion}, {"DISCARD_POTION", Kind::DiscardPotion},
        {"REPLACE_POTION_REWARD", Kind::ReplacePotion}, {"LEAVE_SHOP", Kind::LeaveShop}};
    return describe(before, {kinds.at(code), slot, payload.value("id", std::string{})});
}

ReplayRoom& enter(ReplayTimeline& run, int id) {
    for (const auto& node : run.nodes) if (node.id == id) {
        run.rooms.push_back({node, {}});
        return run.rooms.back();
    }
    throw std::runtime_error("Unknown room");
}

void loadSolo(ReplayTimeline& run) {
    auto playback = solo.play(run.entry.id);
    const auto& game = playback.current();
    const auto& chapter = game.adventure();
    run.nodes = chapter.getMap().nodes;
    while (playback.position() < playback.size()) {
        const auto& action = playback.nextAction();
        if (action.kind == Kind::Enter) enter(run, action.index);
        if (run.rooms.empty()) throw std::runtime_error("Missing room selection");
        auto& steps = run.rooms.back().steps;
        auto text = steps.empty() ? "进入关卡" : describe(steps.back().views.front(), action);
        const bool wasBattle = !steps.empty() && steps.back().views.front().state.phase == "BATTLE";
        playback.step();
        steps.push_back({std::move(text), {}});
        auto& frame = steps.back().views.emplace_back();
        frame.state = chapter.getSnapshot();
        if (game.battle() && (wasBattle || frame.state.phase == "BATTLE")) {
            frame.battle = game.battle()->snapshotFor(1);
            frame.events = game.lastEvents();
        }
        if (frame.state.phase == "SHOP") frame.shop = chapter.getShopView().slots;
        frame.cards = chapter.getReward().choices;
        frame.relics = chapter.getRelicReward();
    }
}

ReplayFrame decodeFrame(const Json& chapter, const Json& battle, const Json& events) {
    ReplayFrame frame;
    auto& state = frame.state;
    state.characterId = chapter.at("characterId");
    state.phase = chapter.at("phase");
    state.currentNodeId = chapter.at("currentNodeId");
    state.hp = chapter.at("hp");
    state.maxHp = chapter.at("maxHp");
    state.gold = chapter.at("gold");
    chapter.at("masterDeck").get_to(state.masterDeck);
    chapter.at("relicIds").get_to(state.relicIds);
    chapter.at("potionIds").get_to(state.potionIds);
    state.potionCapacity = chapter.at("potionCapacity");
    state.potionReward = chapter.at("potionReward").at("potionId");
    chapter.at("cardRewards").get_to(frame.cards);
    chapter.at("relicRewards").get_to(frame.relics);
    if (state.phase == "SHOP") {
        const auto& shop = chapter.at("shopView");
        frame.shopResolution = shop.at("lastResolution");
        frame.shop = shopSlots(shop);
        frame.selections = shopSelections(shop);
    }
    if (!battle.empty()) {
        frame.battle = RemoteBattleGateway::decodeSnapshot(battle);
        for (const auto& event : events)
            frame.events.push_back(RemoteBattleGateway::decodeEvent(event, frame.battle->selfPlayerId));
    }
    return frame;
}

void loadCoop(ReplayTimeline& run) {
    for (std::size_t v = 0; v < run.entry.players.size(); ++v) {
        const auto& viewer = run.entry.players[v];
        std::size_t room = 0, index = 0;
        coop.playSteps(run.entry.id, viewer.id, [&](const Json& chapter, const Json& battle,
                                                     const Json& events, const Json& action) {
            if (action.empty()) {
                if (!v) run.nodes = chapterNodes(chapter);
                return;
            }
            const auto type = action.at("type").get<std::string>();
            if (type == "CHAPTER_SELECT_NODE_REQ") {
                if (!v) enter(run, action.at("payload").at("nodeId"));
                ++room;
                index = 0;
            }
            if (!room) return; // Aborted on the initial map.
            auto& steps = run.rooms.at(room - 1).steps;
            if (!v) steps.emplace_back();
            auto& step = steps.at(index);
            if (!index) step.caption = "进入关卡";
            else if (type == "ABORT") step.caption = "中止冒险";
            else if (action.at("actor") == viewer.id)
                step.caption = (v ? "队友" : "房主") + std::string(" · ") +
                               describeCoop(steps.at(index - 1).views.at(v), action);
            step.views.push_back(decodeFrame(chapter, battle, events));
            ++index;
        });
    }
}
} // namespace

std::vector<ReplayEntry> listHistory() {
    std::vector<ReplayEntry> entries;
    for (const auto& s : solo.list()) {
        auto time = s.finishedAt.substr(0, 19);
        if (time.size() == 19) time[10] = ' ';
        entries.push_back({s.id, s.name, time, s.result, s.floor + 1, s.seed, {{1, "", s.characterId}}});
    }
    for (const auto& c : coop.list()) {
        try {
            const auto time = localStamp(c.at("finishedAtMs"));
            const std::string name = c.at("name") == c.at("finishedAt") ? time : c.at("name").get<std::string>();
            ReplayEntry entry{c.at("id"), name, time, c.at("result"), c.at("floor").get<int>() + 1, c.at("seed"), {}};
            for (const auto& p : c.at("players"))
                entry.players.push_back({p.at("id"), p.at("name"), p.at("character")});
            if (entry.cooperative()) entries.push_back(std::move(entry));
        } catch (const Json::exception&) {
            // A partial entry must not hide the other recordings.
        } catch (const std::invalid_argument&) {
            // Ignore invalid timestamps.
        }
    }
    std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
        return a.time == b.time ? a.id > b.id : a.time > b.time;
    });
    return entries;
}

void renameHistory(const ReplayEntry& entry, const std::string& name) {
    if (entry.cooperative()) coop.rename(entry.id, name);
    else solo.rename(entry.id, name);
}

std::shared_ptr<const ReplayTimeline> loadHistory(const ReplayEntry& entry) {
    auto run = std::make_shared<ReplayTimeline>();
    run->entry = entry;
    if (entry.cooperative()) loadCoop(*run);
    else loadSolo(*run);
    for (const auto& room : run->rooms) for (const auto& step : room.steps)
        if (step.views.size() != entry.players.size() || step.caption.empty())
            throw std::runtime_error("Incomplete replay step");
    return run;
}

bool ReplayCursor::advance() {
    if (done()) return false;
    ++step;
    return true;
}

bool ReplayCursor::switchViewer() {
    if (!run->entry.cooperative()) return false;
    viewer = 1 - viewer;
    return true;
}
} // namespace frontend::ui::runtime
