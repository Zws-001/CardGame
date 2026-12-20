#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/ChapterRequest.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "network/NetworkHost.h"
#include "network/BattleViewCodec.h"
#include "ui/BattleFeedbackQueue.h"
#include "ui/EnemyMechanic.h"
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

void testEnemyFeedback() {
    using namespace frontend::ui;
    const auto& data = gameplayData();
    int passives = 0;
    for (const auto& encounter : data.encounters) {
        for (const auto& enemy : encounter.second) {
            const auto* mechanic = phaseMechanic(enemy.definitionId);
            check(bool(mechanic) == (enemy.phaseThreshold > 0), "passive mapped by entity instead of definition");
            if (!mechanic) continue;
            ++passives;
            check(phaseHelp(enemy, enemy.hp).find("每场一次") != std::string::npos &&
                  phaseHelp(enemy, enemy.phaseThreshold).find("已触发") != std::string::npos,
                  "phase tooltip did not switch at threshold");
            // The second hit must be absorbed by the shield granted between hits.
            BattleConfig config{"phase", encounter.first, 4, {data.players.front()}, {enemy}, data.cards};
            config.players.front().deck = {"arc_pulse"};
            config.players.front().relics.clear();
            config.enemies.front().hp = enemy.phaseThreshold + 1;
            config.cards.at("arc_pulse").effects = {{EffectType::Damage, 1, 2}};
            BattleEngine engine;
            engine.initialize(config);
            const auto card = engine.snapshotFor(1).selfHand.front();
            const auto result = engine.playCard({1, 1, card.instanceId, {enemy.id}, {}, 0});
            const auto state = engine.snapshotFor(1);
            BattleFeedbackQueue feedback;
            feedback.push(state, result.events);
            std::vector<std::string> order;
            for (int i = 0; i < 8 && !feedback.empty(); ++i)
                feedback.advance(.5f, [&](const BattleEvent& e) { order.push_back(e.type); },
                                 [](const auto&, const auto&) {});
            check(result.success && state.enemies.front().block == enemy.phaseBlock - 1 &&
                  order == std::vector<std::string>{"DAMAGE_DEALT", "BLOCK_GAINED",
                                                    "ENEMY_INTENT_CHANGED", "DAMAGE_DEALT"},
                  "phase shield or intent appeared after the second hit");
        }
    }
    check(passives == 2, "expected furnace and signal tower passives");
    for (const auto* room : {"drone-yard", "signal-tower"}) {
        BattleEngine engine;
        engine.initialize({"duo", room, 2, data.players, data.encounters.at(room), data.cards});
        const auto caster = engine.snapshotFor(1).enemies.back();
        const auto target = caster.intent->targetIds.front();
        check(engine.endTurn({1, 1, 0}).success, "first end turn");
        const auto step = engine.endTurn({2, 1, 1});
        check(std::any_of(step.events.begin(), step.events.end(), [&](const BattleEvent& event) {
            return event.type == "STATUS_APPLIED" && event.actor == caster.id && event.target == target &&
                   event.statusId == "weak" && event.totalStacks == 1;
        }), "debuff did not reach the player identified in the intent");
        BattleFeedbackQueue feedback;
        feedback.push(engine.snapshotFor(1), step.events);
        int starts = 0, debuffs = 0;
        for (int i = 0; i < 20 && !feedback.empty(); ++i) {
            feedback.advance(.5f, [&](const BattleEvent& event) {
                if (event.type == "TURN_STARTED") ++starts;
                if (event.type == "STATUS_APPLIED" && event.target == target &&
                    event.actor == caster.id && event.statusId == "weak") ++debuffs;
            }, [](const auto&, const auto&) {});
        }
        check(feedback.empty() && starts == 1 && debuffs == 1, "duplicate turn or debuff feedback");
    }
}

void testBuffFeedback() {
    const auto& data = gameplayData();
    BattleConfig config{"buff", "furnace-sentinel", 42, {data.players.front()},
                        data.encounters.at("furnace-sentinel"), data.cards};
    config.players.front().deck = {"iron_shell"};
    BattleEngine engine;
    engine.initialize(config);
    frontend::ui::BattleFeedbackQueue feedback;
    const auto card = engine.snapshotFor(1).selfHand.front();
    auto result = engine.playCard({1, 1, card.instanceId, {}, {}, 0});
    check(result.success, "buff card rejected");
    feedback.push(engine.snapshotFor(1), result.events);
    result = engine.endTurn({1, 1, engine.getRevision()});
    check(result.success, "enemy buff turn rejected");
    feedback.push(engine.snapshotFor(1), result.events);
    std::vector<std::string> buffs;
    for (int i = 0; i < 16 && !feedback.empty(); ++i) {
        feedback.advance(.5f, [&](const BattleEvent& event) {
            if (event.type == "STATUS_APPLIED" && event.actor == event.target)
                buffs.push_back(std::to_string(event.target) + "/" + event.statusId);
        }, [](const auto&, const auto&) {});
    }
    check(buffs == std::vector<std::string>{"1/metallicize", "101/strength"}, "self buff order or target");
}

void testFeedbackOrder() {
    frontend::ui::BattleFeedbackQueue queue;
    BattleSnapshot state{};
    state.enemies.push_back({});
    state.enemies.front().hp = 14;
    BattleEvent hit{}, block{}, exhaust{};
    hit.type = "DAMAGE_DEALT";
    block.type = "BLOCK_GAINED";
    exhaust.type = "CARD_EXHAUSTED";
    std::vector<std::string> seen;
    auto advance = [&](float dt) {
        queue.advance(dt, [&](const auto& event) { seen.push_back(event.type); },
            [&](const auto&, const auto& enemies) { seen.push_back(std::to_string(enemies.front().hp)); });
    };
    queue.push(state, {});
    check(queue.empty(), "sync delayed an idle hand");
    queue.push(state, {hit, hit});
    advance(0);
    state.enemies.front().hp = 9;
    queue.push(state, {block, exhaust});
    state.enemies.front().hp = 7;
    queue.push(state, {});
    advance(.01f);
    check(seen.size() == 1, "rapid commands interrupted the first hit");
    for (int i = 0; i < 10; ++i) advance(.5f);
    check(queue.empty() && seen == std::vector<std::string>{
        "DAMAGE_DEALT", "DAMAGE_DEALT", "14", "BLOCK_GAINED", "CARD_EXHAUSTED", "7"},
        "queued card effects or final sync out of order");
}

void testIntentEffects() {
    for (const auto& type : {"BUFF", "DEBUFF"}) {
        const auto base = std::string(type) == "BUFF" ? BattleEngine::Strengthen : BattleEngine::Weaken;
        auto effect = base;
        effect.amount += 5; // Must survive both encoders, not be replaced by the legacy default.
        auto data = cardgame::wire::intent(IntentView{type, 0, 0, {1}, 0, {effect}, ""});
        const auto decode = [&] {
            return RemoteBattleGateway::decodeEvent(
                {{"eventId", 1}, {"type", "ENEMY_INTENT_CHANGED"}, {"data", {{"intent", data}}}}, 1);
        };
        const auto event = decode();
        check(event.intent && event.intent->effects.size() == 1 &&
              event.intent->effects.front().type == effect.type &&
              event.intent->effects.front().amount == effect.amount, "intent effect lost in transit");
        data["effects"] = Json::array();
        check(decode().intent->effects.at(0).amount == base.amount, "legacy intent lost its default");
    }
}

void testRoomDisconnect() {
    auto& runtime = CoopNetworkRuntime::instance();
    asio::io_context io;
    const auto wait = [&](auto ready) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!ready() && std::chrono::steady_clock::now() < deadline) {
            io.restart();
            io.poll();
            runtime.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        check(ready(), "Room notification timed out");
    };
    enum class Exit { CloseRoom, DropSocket, SilentHost };
    for (const auto mode : {Exit::CloseRoom, Exit::DropSocket, Exit::SilentHost}) {
        auto host = std::make_shared<NetworkHost>(io,
            RoomSession("test", "test", "host", gameplayData().version), [](std::string) {});
        const auto addr = host->listen({asio::ip::address_v4::loopback(), 0});
        check(runtime.joinHost("127.0.0.1", addr.port(), "guest"), "Join failed");
        wait([&] { return runtime.hasRoom(); });
        check(runtime.disconnectNotice().empty(), "Old disconnect leaked into new room");
        if (mode == Exit::SilentHost) {
            // Keep the TCP socket open without servicing the host's heartbeat requests.
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
            while (runtime.disconnectNotice().empty() && std::chrono::steady_clock::now() < deadline) {
                runtime.pump();
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(runtime.disconnectNotice().find("未响应") != std::string::npos, "Heartbeat timeout missing");
        } else {
            if (mode == Exit::CloseRoom) host->stop();
            else host.reset();
            wait([&] { return !runtime.disconnectNotice().empty(); });
        }
        check(!runtime.connected(), "Disconnected UI still connected");
        runtime.leave();
        check(!runtime.hasRoom() && runtime.disconnectNotice().empty(), "Room cleanup failed");
    }
}

void testSolo() {
    auto& game = AdventureRuntime::instance();
    check(game.start("silent"), "start");
    const auto id = game.adventure().availableNodeIds.front();
    ChapterRequest request;
    check(!request.selectNode(id) && !request.submit({Choice::Rest}), "read-only scene submitted a command");
    request.bind(false);
    check(!request.submit({Choice::ClearSelection}) && !request.submit({Choice::BuyItem, 1}) &&
          !request.pending() && game.adventure().phase == "MAP", "invalid room action changed run");
    check(!request.selectNode(-1) && request.selectNode(id) && !request.pending() && game.beginBattle(), "enter");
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

void testPendingBattleAction(const Json& view) {
    struct Session : BattleSession { using BattleSession::bindBattle; } session;
    int sent = 0, receipts = 0;
    Json command;
    RemoteBattleGateway gateway([&](std::string, Json body) {
        command = std::move(body);
        return std::to_string(++sent);
    });
    session.bindBattle(gateway);
    session.attachBattleUi({}, [&](const CommandResponse&) { ++receipts; }, {});
    auto snapshot = [&](int version) {
        gateway.receive({{"type", version ? "BATTLE_UPDATE" : "BATTLE_START"}, {"battleId", "test"},
            {"payload", {{"revision", version}, {"snapshot", view}, {"events", Json::array()}, {"lastEventId", 0}}}});
        gateway.pumpCallbacks();
    };
    auto reply = [&](const std::string& id, bool ok, int version) {
        gateway.receive({{"type", "COMMAND_RES"}, {"requestId", id}, {"payload", {{"ok", ok},
            {"errorCode", ok ? "OK" : "STALE_STATE"}, {"message", ""}, {"revision", version}}}});
        gateway.pumpCallbacks();
    };
    snapshot(0);
    const auto card = session.battleSnapshot().selfHand.at(0).instanceId;
    const auto end = session.endTurn();
    snapshot(1); // Teammate acted before our command reached the host.
    reply("unrelated", false, 1);
    check(session.busy() && session.playCard(card, {}).empty() && session.usePotion(0).empty() &&
          session.endTurn().empty() && sent == 1, "teammate update unlocked turn");
    reply(end, false, 1);
    check(!session.busy() && receipts == 1, "stale turn not released");
    const auto play = session.playCard(card, {});
    check(command.at("expectedRevision") == 1 && session.pendingCard() == card, "stale play");
    reply(play, true, 3);
    snapshot(2);
    check(session.busy() && session.pendingCard() == card && receipts == 2, "early acknowledgement unlocked play");
    snapshot(3);
    check(!session.busy() && session.pendingCard().empty(), "acknowledged play still pending");
    const auto potion = session.usePotion(0);
    session.detachBattleUi();
    snapshot(4);
    check(session.busy(), "map reset pending request");
    reply(potion, true, 4);
    check(!session.busy() && receipts == 2, "late receipt leaked into detached scene");
    reply(session.playCard(card, {}), false, 4);
    check(!session.busy() && session.pendingCard().empty(), "rejected card remained hidden");
}

void testCoop() {
    NetworkBattleBackend game(55, "history/cooperative");
    std::vector<RoomMemberSnapshot> members{
        {1, "Host", "ironclad", true, true}, {2, "Guest", "silent", true, true}};
    check(game.chapterCommand("START_CHAPTER_REQ", "offline", 1, Json::object(), members).errorCode == "OK", "start coop");
    const auto state = game.chapterView(1);
    check(game.chapterCommand("CHAPTER_SELECT_NODE_REQ", "offline", 1,
        {{"nodeId",state.at("availableNodeIds").front()}, {"expectedRevision",state.at("revision")}}, members).errorCode == "OK", "enter coop");
    testPendingBattleAction(game.view(1).snapshot);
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
    // Use the recorded states as fixtures, including rooms with more than one outstanding reward.
    AdventurePlayback playback(recording);
    while (playback.position() < playback.size()) {
        const auto action = playback.nextAction();
        auto player = playback.current().adventure();
        check(playback.step(), "recording failed to advance");
        using K = AdventureReplay::Kind;
        static const std::map<K, Choice> personal{
            {K::CardReward, Choice::ChooseCard}, {K::RelicReward, Choice::ChooseRelic},
            {K::Rest, Choice::Rest}, {K::UpgradeCard, Choice::UpgradeCard}, {K::Skip, Choice::SkipReward},
            {K::ClaimPotion, Choice::ClaimPotion}, {K::SkipPotion, Choice::SkipPotion},
            {K::ReplacePotion, Choice::ReplacePotion}
        };
        const auto choice = personal.find(action.kind);
        if (choice == personal.end()) continue;
        const RoomAction command{choice->second, std::size_t(action.index), action.id};
        check(command.applyPersonal(player) == "OK", "room command rejected");
        const auto actual = player.getSnapshot();
        const auto expected = playback.current().adventure().getSnapshot();
        check(actual.phase == expected.phase && actual.hp == expected.hp &&
              actual.masterDeck == expected.masterDeck && actual.relicIds == expected.relicIds &&
              actual.potionIds == expected.potionIds && actual.potionReward == expected.potionReward,
              "room decision diverged from verified replay");
    }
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
    frontend::ui::BattleFeedbackQueue feedback;
    game.attachBattleUi([&](Revision, const BattleSnapshot& state,
                            const std::vector<BattleEvent>& events, std::uint64_t) {
        feedback.push(state, events);
    }, {}, {});
    const auto before = game.battleSnapshot();
    // Exclude draw-only cards and damage conditional on previously accumulated block.
    const auto feedbackCard = [](const auto& hand) -> const CardInstance& {
        const auto it = std::find_if(hand.begin(), hand.end(), [](const CardInstance& c) {
            return c.playable && c.definitionId != "signal_boost" && c.definitionId != "pressure_ram";
        });
        check(it != hand.end(), "missing starter card with visible feedback");
        return *it;
    };
    const auto& card = feedbackCard(before.selfHand);
    const auto& definition = cardCatalog().at(card.definitionId);
    std::vector<EntityId> targets;
    if (definition.target == TargetType::SingleEnemy) targets.push_back(before.enemies.front().id);
    game.playCard(card.instanceId, targets);
    game.pumpBattle();
    check(game.revision() == 1, "accepted card");
    const auto after = game.battleSnapshot();
    check(!feedback.empty() && after.selfHand.size() + 1 == before.selfHand.size(), "first card lingered");
    const auto& second = feedbackCard(after.selfHand);
    targets.clear();
    if (cardCatalog().at(second.definitionId).target == TargetType::SingleEnemy)
        targets.push_back(after.enemies.front().id);
    game.playCard(second.instanceId, targets);
    game.pumpBattle();
    const auto latest = game.battleSnapshot();
    check(game.revision() == 2 && latest.selfHand.size() + 2 == before.selfHand.size(),
          "second play waited for feedback");
    game.playCard(card.instanceId, targets);
    game.pumpBattle();
    check(game.revision() == 2 && !feedback.empty(), "rejected play changed battle");
    int batches = 0;
    for (int i = 0; i < 40 && !feedback.empty(); ++i)
        feedback.advance(.5f, [](const auto&) {}, [&](const auto&, const auto&) { ++batches; });
    check(batches == 2 && feedback.empty(), "lost card effects");
    game.detachBattleUi();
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
    check(cursor.advance() && cursor.frame().battle.has_value(), "second card missing");
    checkPiles(cursor, latest);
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
    testIntentEffects();
    testEnemyFeedback();
    testBuffFeedback();
    testFeedbackOrder();
    testRoomDisconnect();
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
