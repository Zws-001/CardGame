#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/ReplayTimeline.h"
#include "core/NetworkBattleBackend.h"
#include "application/RemoteBattleGateway.h"
#include "core/GameplaySeed.h"
#include "core/GameplayData.h"
#include <algorithm>
#include <fstream>
#include <iostream>

using namespace frontend::ui::runtime;
namespace fs = std::filesystem;
using Json = nlohmann::json;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void checkPiles(const ReplayCursor& cursor, const BattleSnapshot& live) {
    const auto& frame = cursor.frame();
    check(frame.battle.has_value(), "missing replay snapshot");
    const auto& shown = *frame.battle;
    check(shown.selfPlayerId == live.selfPlayerId && shown.round == live.round, "wrong replay perspective");
    const auto samePile = [&](const auto& replay, const auto& actual) {
        return std::equal(replay.begin(), replay.end(), actual.begin(), actual.end(),
            [&](const CardInstance& a, const CardInstance& b) {
                return a.ownerId == live.selfPlayerId && a.instanceId == b.instanceId &&
                       a.definitionId == b.definitionId && a.upgraded == b.upgraded;
            });
    };
    check(samePile(shown.selfDrawPile, live.selfDrawPile), "draw pile differs from live snapshot");
    check(samePile(shown.selfDiscardPile, live.selfDiscardPile), "discard pile differs from live snapshot");
    const auto self = std::find_if(shown.players.begin(), shown.players.end(),
        [&](const auto& p) { return p.id == live.selfPlayerId; });
    check(self != shown.players.end() && self->drawCount == shown.selfDrawPile.size() &&
          self->discardCount == shown.selfDiscardPile.size(), "pile counts disagree");
}

void testSolo() {
    auto& game = AdventureRuntime::instance();
    check(game.start("silent"), "start");
    const auto id = game.adventure().availableNodeIds.front();
    check(!game.selectNode(-1) && game.selectNode(id) && game.beginBattle(), "enter");
    game.playCard("invalid", {});
    game.pumpBattle();
    int turns = 0;
    while (!game.controller().isFinished() && turns < 60) {
        game.endTurn();
        game.pumpBattle();
        ++turns;
    }
    check(!game.historySaveFailed() && listHistory().size() == 1, "solo settlement");
    auto entry = listHistory().front();
    check(entry.result == "DEFEAT" && entry.name == entry.time, "solo metadata");
    renameHistory(entry, "测试记录");
    check(listHistory().front().name == "测试记录", "solo rename");
    ReplayCursor c{loadHistory(entry), 0};
    check(c.run->rooms.size() == 1 && c.current().node.id == id, "visited only");
    check(c.current().steps.size() == turns + 1 && !c.switchViewer(), "rejected commands must not be recorded");
    while (c.advance()) check(c.frame().battle.has_value(), "lost battle feedback");
    check(c.frame().state.phase == "DEFEAT" && !c.advance(), "end of room");
    game.reset();
}

void testCoop() {
    NetworkBattleBackend game(55, "history/cooperative");
    std::vector<RoomMemberSnapshot> members{
        {1, "Host", "ironclad", true, true}, {2, "Guest", "silent", true, true}};
    check(game.chapterCommand("START_CHAPTER_REQ", "offline", 1, Json::object(), members).errorCode == "OK", "start coop");
    const auto state = game.chapterView(1);
    check(game.chapterCommand("CHAPTER_SELECT_NODE_REQ", "offline", 1,
        {{"nodeId",state.at("availableNodeIds").front()}, {"expectedRevision",state.at("revision")}}, members).errorCode == "OK", "enter coop");
    check(game.apply(2, {BattleAction::Kind::EndTurn, 1, 0, {}, {}, {}}).errorCode == "OK", "guest end");
    const auto host = RemoteBattleGateway::decodeSnapshot(game.view(1).snapshot);
    const auto guest = RemoteBattleGateway::decodeSnapshot(game.view(2).snapshot);
    const auto guestDeck = game.chapterView(2).at("masterDeck");
    check(game.apply(1, {BattleAction::Kind::EndTurn, 1, 1, {}, {}, {}}).errorCode == "OK", "host end");
    const auto nextRound = RemoteBattleGateway::decodeSnapshot(game.view(2).snapshot);
    game.abort("PLAYER_LEFT");
    check(game.abortChapter(), "abort");
    const auto entries = listHistory();
    check(entries.size() == 2, "merged history");
    const auto& entry = entries.at(entries.front().cooperative() ? 0 : 1);
    check(entry.id == game.savedChapterId() && entry.time == entry.name, "host history");
    renameHistory(entry, "双人记录");
    ReplayCursor c{loadHistory(entry), 0};
    check(c.frame().battle->selfPlayerId == 1 && c.advance(), "default host");
    check(c.action().caption.find("队友") != std::string::npos, "guest action");
    checkPiles(c, host);
    check(c.switchViewer() && c.step == 1 && c.frame().battle->selfPlayerId == 2, "same instant");
    checkPiles(c, guest);
    check(guestDeck == c.frame().state.masterDeck, "wrong guest deck");
    check(c.switchViewer() && c.step == 1, "return to host changed the step");
    checkPiles(c, host);
    check(c.switchViewer(), "return to guest");
    for (const auto& card : c.frame().battle->selfHand) check(card.ownerId == 2, "private hand");
    check(c.advance() && c.frame().battle->round == 2 && !c.frame().events.empty(), "round as one step");
    checkPiles(c, nextRound);
    check(!nextRound.selfDiscardPile.empty(), "discard inspection case missing");
    check(c.advance() && c.done() && c.frame().state.phase == "ABORTED", "coop end");
}

void testFullRun(const fs::path& path) {
    using namespace cardgame::replay;
    const auto recording = AdventureReplay::loadAndVerify(path);
    const AdventureHistory history("history/solo");
    const auto original = history.saveCompleted(recording);
    const auto copy = history.saveCompleted(recording);
    check(original.id != copy.id && original.seed == copy.seed, "duplicate seed");
    const auto entries = listHistory();
    check(entries.size() == 4, "duplicate records must be kept");
    const auto found = std::find_if(entries.begin(), entries.end(),
        [&](const ReplayEntry& entry) { return entry.id == original.id; });
    check(found != entries.end(), "missing full recording");
    const auto run = loadHistory(*found);
    check(run->rooms.size() == AdventureController::FinalFloor, "one room per visit");
    std::size_t actions = 0;
    bool bought = false, reward = false, rest = false;
    for (auto i = run->rooms.size(); i-- > 0;) {
        ReplayCursor cursor{run, i};
        const auto& first = cursor.frame();
        check(cursor.current().node.id == first.state.currentNodeId, "jump to wrong node");
        check(cursor.current().node.floor == i + 1, "wrong floor");
        if (first.state.phase == "REST") rest = true;
        do {
            ++actions;
            const auto& frame = cursor.frame();
            check(!cursor.action().caption.empty(), "missing description");
            if (frame.state.phase == "REWARD") {
                check(!frame.cards.empty(), "missing reward");
                reward = true;
            }
            if (frame.state.phase == "SHOP" && frame.state.gold < first.state.gold) {
                check(!first.shop.at(0).sold && frame.shop.at(0).sold, "purchase not reflected");
                bought = true;
            }
        } while (cursor.advance());
        check(cursor.frame().state.phase == (i + 1 == run->rooms.size() ? "VICTORY" : "MAP"), "wrong room end");
    }
    check(bought && rest && reward && actions == recording.actionCount(), "incomplete playback");
}

void testAbort() {
    auto& game = AdventureRuntime::instance();
    check(game.start("ironclad"), "start abort case");
    check(game.selectNode(game.adventure().availableNodeIds.front()) && game.beginBattle(), "start battle");
    const auto before = game.battleSnapshot();
    const auto& card = before.selfHand.front();
    const auto& definition = cardCatalog().at(card.definitionId);
    std::vector<EntityId> targets;
    if (definition.target == TargetType::SingleEnemy) targets.push_back(before.enemies.front().id);
    game.playCard(card.instanceId, targets);
    game.pumpBattle();
    check(game.revision() == 1, "accepted card");
    const auto after = game.battleSnapshot();
    game.reset();
    const auto entries = listHistory();
    const auto found = std::find_if(entries.begin(), entries.end(),
        [](const ReplayEntry& entry) { return !entry.cooperative() && entry.result == "ABORTED"; });
    check(found != entries.end(), "missing interrupted solo game");
    ReplayCursor cursor{loadHistory(*found), 0};
    checkPiles(cursor, before);
    check(cursor.advance() && cursor.action().caption.find(definition.name) != std::string::npos &&
          cursor.frame().battle->selfHand.size() == after.selfHand.size(), "card");
    checkPiles(cursor, after);
    check(cursor.advance() && cursor.done(), "abort");
    std::ofstream(fs::path("history/solo") / found->id / "run.replay", std::ios::app) << "bad";
    try {
        loadHistory(*found);
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error("corrupted recording was playable");
}

int main(int argc, char** argv) try {
    const auto base = fs::current_path();
    const auto dir = base / ("ReplayTimelineTest-" + std::to_string(newGameplaySeed()));
    check(fs::create_directory(dir), "isolated directory");
    fs::current_path(dir);
    testSolo();
    testCoop();
    if (argc > 1) testFullRun(argv[1]);
    testAbort();
    fs::current_path(base);
    fs::remove_all(dir);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
