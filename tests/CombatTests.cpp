#include "core/BattleEngine.h"
#include "core/GameplayData.h"
#include "core/HostBattleSession.h"
#include "core/HostBattleDispatch.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>

#include "core/TransactionProbe.h"
#if defined(CARDGAME_TEST_FAULTS) && defined(_MSC_VER) && _ITERATOR_DEBUG_LEVEL != 0
using transaction_probe::allocationCountdown;
#else
namespace { int allocationCountdown = -1; }

void* operator new(std::size_t size) {
    if (allocationCountdown == 0) {
        allocationCountdown = -1;
        throw std::bad_alloc{};
    }
    if (allocationCountdown > 0) --allocationCountdown;
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
#endif

namespace {
void require(bool pass, const char* message) {
    if (!pass) throw std::runtime_error(message);
}

BattleConfig fixture(bool coop = false) {
    BattleConfig config{"test", "boundary", 11,
        {{1, "engineer", 10, 10, 3, 8, {"hit", "wide", "poison", "discard", "hand"}, {}}},
        {{101, 5, {0}}, {102, 10, {0}}}, {}};
    if (coop) config.players.push_back({2, "engineer", 12, 12, 3, 2, {"hand"}, {}});
    config.cards = {
        {"hit", {"hit", CardType::Attack, TargetType::SingleEnemy, 1, {{EffectType::Damage, 3, 3}}}},
        {"wide", {"wide", CardType::Attack, TargetType::AllEnemies, 1, {{EffectType::Damage, 2}}}},
        {"poison", {"poison", CardType::Skill, TargetType::SingleEnemy, 1, {{EffectType::Poison, 10}}}},
        {"discard", {"discard", CardType::Skill, TargetType::Self, 0, {{EffectType::Discard, 2}}}},
        {"hand", {"hand", CardType::Skill, TargetType::Self, 4, {{EffectType::Block, 2}}}}
    };
    return config;
}

PlayCardCommand play(const BattleEngine& engine, const std::string& id, std::vector<EntityId> targets = {}) {
    const auto view = engine.snapshotFor(1);
    for (const auto& card : view.selfHand)
        if (card.definitionId == id) return {1, view.round, card.instanceId, std::move(targets), {}, engine.getRevision()};
    throw std::runtime_error("Missing fixture card");
}

template<class Run>
void rejected(BattleEngine& engine, const char* code, Run run) {
    const auto before = engine.stateDigest();
    const auto revision = engine.getRevision();
    const auto result = run();
    require(!result.success && result.errorCode == code, code);
    require(result.events.empty() && result.revision == revision &&
            engine.getRevision() == revision && before == engine.stateDigest(),
            "Reject changed state, revision, event cursor or RNG");
}

void deathAndRejections() {
    BattleEngine engine;
    engine.initialize(fixture());
    rejected(engine, "NOT_ENOUGH_ENERGY", [&] { return engine.playCard(play(engine, "hand")); });
    auto discard = play(engine, "discard");
    const auto selected = play(engine, "hand").cardInstanceId;
    discard.discardChoices = {selected, selected};
    rejected(engine, "INVALID_CHOICE", [&] { return engine.playCard(discard); });
    const auto hit = engine.playCard(play(engine, "hit", {101}));
    require(hit.success && std::count_if(hit.events.begin(), hit.events.end(), [](const BattleEvent& event) {
        return event.type == "DAMAGE_DEALT";
    }) == 2, "Multi-hit must stop on lethal");
    rejected(engine, "INVALID_TARGET", [&] { return engine.playCard(play(engine, "poison", {101})); });
    const auto area = engine.playCard(play(engine, "wide"));
    require(area.success && engine.snapshotFor(1).enemies[1].hp == 8 &&
            std::none_of(area.events.begin(), area.events.end(), [](const BattleEvent& event) {
                return event.target == 101;
            }), "Area damage hit a dead enemy");
    require(engine.playCard(play(engine, "poison", {102})).success, "Poison failed");
    const auto ending = engine.endTurn({1, 1, engine.getRevision()});
    require(ending.success && engine.getPhase() == BattlePhase::Victory &&
            engine.snapshotFor(1).players[0].hp == 10, "Poison kill should prevent the last attack");
    rejected(engine, "BATTLE_FINISHED", [&] { return engine.endTurn({1, 1, engine.getRevision()}); });
}

void survivingPlayer() {
    BattleEngine engine;
    auto config = fixture(true);
    config.seed = 0;
    config.players[0].hp = 1;
    config.enemies = {{101, 10, {1}}};
    engine.initialize(config);
    require(engine.endTurn({1, 1, 0}).success, "First end turn failed");
    rejected(engine, "TURN_ENDED", [&] { return engine.endTurn({1, 1, 1}); });
    require(engine.endTurn({2, 1, 1}).success, "Second end turn failed");
    require(engine.snapshotFor(2).players[0].hp == 0, "Enemy failed to kill first player");
    rejected(engine, "PLAYER_DEAD", [&] { return engine.endTurn({1, 2, 2}); });
    require(engine.endTurn({2, 2, 2}).success && engine.snapshotFor(2).round == 3,
            "Surviving player could not advance independently");
}

void checkCooperativeTargetRotation() {
    BattleEngine game;
    auto config = fixture(true);
    config.seed = 0;
    config.players.front().hp = 6;
    config.enemies = {{101, 20, {1}}, {107, 20, {3}}};
    game.initialize(config);
    const auto initial = game.snapshotFor(1);
    require(initial.enemies[0].target == 1 && initial.enemies[1].target == 2 &&
            game.snapshotFor(2).enemies[0].intent->targetIds == std::vector<EntityId>{1},
            "Both viewers must see the same staggered targets");
    require(game.endTurn({2, 1, 0}).success && game.endTurn({1, 1, 1}).success,
            "Turn submission order changed resolution");
    const auto next = game.snapshotFor(1);
    require(next.players[0].hp == 5 && next.players[1].hp == 9 &&
            next.enemies[0].target == 2 && next.enemies[1].target == 1,
            "Damage must follow the shown targets, then alternate");
    auto alternate = config;
    alternate.seed = 1;
    game.initialize(alternate);
    require(game.snapshotFor(1).enemies[0].target == 2, "Seed must determine the opening side");

    config.players.front().hp = 1;
    config.enemies.push_back({120, 20, {2}});
    game.initialize(config);
    require(game.endTurn({1, 1, 0}).success, "First player could not end turn");
    const auto result = game.endTurn({2, 1, 1});
    const auto retarget = std::find_if(result.events.begin(), result.events.end(), [](const auto& event) {
        return event.type == "ENEMY_INTENT_CHANGED" && event.actor == 120 &&
               event.intent && event.intent->targetIds == std::vector<EntityId>{2};
    });
    const auto hit = std::find_if(result.events.begin(), result.events.end(), [](const auto& event) {
        return event.type == "DAMAGE_DEALT" && event.actor == 120 && event.target == 2;
    });
    require(result.success && hit != result.events.end() && retarget < hit &&
            game.snapshotFor(2).players[1].hp == 7, "Late retarget must be published before the new target is hit");
}

void invalidConfigAndRollback() {
    BattleEngine engine;
    auto config = fixture();
    engine.initialize(config);
    const auto baseline = engine.stateDigest();
    config.cards.at("hit").target = TargetType::Self;
    bool threw = false;
    try { engine.initialize(config); } catch (const std::invalid_argument&) { threw = true; }
    require(threw && engine.stateDigest() == baseline, "Invalid config must preserve old battle");

    const auto command = play(engine, "hit", {101});
    int failures = 0;
    bool completed = false;
    for (int position = 0; position < 512; ++position) {
        allocationCountdown = position;
        const auto result = engine.playCard(command);
        allocationCountdown = -1;
        if (result.success) { completed = true; break; }
        ++failures;
        require(result.errorCode == "INTERNAL_ERROR" && result.events.empty() &&
                engine.stateDigest() == baseline, "Allocation failure partially committed a command");
    }
    #if defined(CARDGAME_TEST_FAULTS) && defined(_MSC_VER) && _ITERATOR_DEBUG_LEVEL != 0
    require(completed && failures >= 4 && engine.getRevision() == 1, "Transaction probe sweep incomplete");
#else
    require(completed && failures > 10 && engine.getRevision() == 1, "Injected fault sweep incomplete");
#endif
}

void dedupAndPrivacy() {
    HostBattleSession host(fixture(true));
    const auto first = host.submit(1, "end", EndTurnCommand{2, 1, 0});
    require(first.reply.success && first.updates.size() == 2, "Host dispatch failed");
    const auto second = host.submit(2, "end", EndTurnCommand{2, 1, 1});
    require(second.reply.success && second.reply.revision == 2, "Same ID across players must be independent");
    const auto retry = host.submit(1, "end", EndTurnCommand{1, 1, 0});
    require(retry.reply.success && retry.reply.revision == 1 && retry.updates.empty() &&
            host.engine().getRevision() == 2, "Retry must return cached reply without broadcasting");
    const auto conflict = host.submit(1, "end", EndTurnCommand{1, 2, 2});
    require(conflict.reply.errorCode == "REQUEST_ID_CONFLICT" && conflict.updates.empty(), "Changed retry accepted");
    bool sawRedacted = false;
    for (const auto& update : second.updates) {
        require(update.recipient == update.snapshot.selfPlayerId, "Wrong recipient snapshot");
        for (const auto& card : update.snapshot.selfHand)
            require(card.instanceId.front() == (update.recipient == 1 ? '1' : '2'), "Opponent hand leaked");
        for (const auto& event : update.events) {
            if (event.privateTo && event.privateTo != update.recipient) {
                require(event.cards.empty() && event.drawnCards.empty() && event.amount > 0,
                        "Teammate card IDs or definitions leaked");
                sawRedacted = true;
            }
        }
    }
    require(sawRedacted, "Test did not exercise redaction");
}

void departureAndCapacity() {
    HostBattleSession host(fixture(true));
    const auto original = host.submit(1, "end", EndTurnCommand{1, 1, 0});
    require(original.reply.success, "First command failed");
    for (int i = 1; i < 4096; ++i) {
        const auto rejected = host.submit(1, std::to_string(i), EndTurnCommand{1, 1, 1});
        require(rejected.reply.errorCode == "TURN_ENDED", "Cache fill failed");
    }
    require(host.submit(1, "extra", EndTurnCommand{1, 1, 1}).reply.errorCode ==
        "REQUEST_LIMIT_EXCEEDED", "Missing cache capacity check");
    require(host.submit(1, "end", EndTurnCommand{1, 1, 0}).reply.success,
            "Full cache must serve a retry");
    require(!host.depart(99, HostBattleSession::Departure::Voluntary).terminal,
            "Unknown player aborted battle");
    const auto left = host.depart(1, HostBattleSession::Departure::Voluntary);
    require(left.terminal && left.terminal->result == BattlePhase::Aborted &&
            left.terminal->reason == "PLAYER_LEFT" && left.updates.size() == 1 &&
            left.updates.front().recipient == 2 && left.updates.front().revision == 2 &&
            left.updates.front().snapshot.phase == BattlePhase::Aborted,
            "Departure failed to notify remaining player");
    const auto abortedState = host.engine().stateDigest();
    require(host.submit(2, "queued", EndTurnCommand{2, 1, 1}).reply.errorCode == "BATTLE_FINISHED" &&
            host.engine().stateDigest() == abortedState, "Queued command changed aborted battle");
    require(!host.depart(1, HostBattleSession::Departure::Disconnected).terminal &&
            host.engine().stateDigest() == abortedState, "Repeated departure advanced the battle");
    require(host.submit(1, "end", EndTurnCommand{1, 1, 0}).reply.success,
            "Terminal session must still return its original acknowledgement");

    HostBattleSession disconnect(fixture(true));
    const auto lost = disconnect.depart(2, HostBattleSession::Departure::Disconnected);
    require(lost.terminal && lost.terminal->reason == "PLAYER_DISCONNECTED" &&
            lost.updates.size() == 1 && lost.updates.front().recipient == 1,
            "Disconnect did not notify the remaining player");

    auto finalSetup = fixture(true);
    finalSetup.enemies.resize(1);
    HostBattleSession completed(finalSetup);
    const auto lethal = play(completed.engine(), "hit", {101});
    require(completed.submit(1, "victory", lethal).reply.success &&
            completed.engine().getPhase() == BattlePhase::Victory, "Expected victory before departure");
    require(!completed.depart(1, HostBattleSession::Departure::Voluntary).terminal &&
            completed.engine().getPhase() == BattlePhase::Victory, "Departure overwrote victory");

    HostBattleSession bounded(fixture(true));
    auto oversized = play(bounded.engine(), "hit", {101});
    oversized.discardChoices.resize(10, "oversized");
    require(bounded.submit(1, "bounded", oversized).reply.errorCode == "INVALID_PARAMETER" &&
            bounded.engine().getRevision() == 0, "Oversized command entered Core");
}
}

void checkDepartureDispatch() {
    HostBattleDispatch host(fixture(true), {{"host-local", 1}, {"peer", 2}});
    require(!host.onDisconnected("peer", "previous-battle").terminal, "Old disconnect affected active battle");
    require(!host.onLeave("unknown", "test").terminal, "Unbound session triggered departure");
    require(host.submit("peer", "test", "before", EndTurnCommand{1, 1, 0}).reply.success,
            "Dispatcher failed to bind command to sender");
    const auto departure = host.onLeave("peer", "test");
    require(departure.terminal && departure.terminal->reason == "PLAYER_LEFT" &&
            departure.updates.size() == 1 && departure.updates.front().recipient == 1 &&
            departure.updates.front().revision == 2, "Dispatcher lost terminal update");
    require(!host.onDisconnected("peer", "test").terminal, "Duplicate notification emitted a terminal update");
    require(host.submit("host-local", "test", "after", EndTurnCommand{1, 1, 1}).reply.errorCode ==
            "BATTLE_FINISHED", "Queued action reached a closed battle");
    HostBattleDispatch disconnected(fixture(true), {{"host-local", 1}, {"peer", 2}});
    const auto lost = disconnected.onDisconnected("peer", "test");
    require(lost.terminal && lost.terminal->reason == "PLAYER_DISCONNECTED",
            "Active disconnect did not close battle");
}

void checkDrawExhaustion() {
    auto config = fixture();
    config.players.front().deck = {"draw", "hit"};
    config.players.front().draw = 5;
    config.cards.emplace("draw", CardDefinition{"draw", CardType::Skill, TargetType::Self,
                                                0, {{EffectType::Draw, 5}}});
    BattleEngine engine;
    engine.initialize(config);
    auto view = engine.snapshotFor(1);
    require(view.selfHand.size() == 2 && view.players.front().drawCount == 0 &&
            view.players.front().discardCount == 0, "Initial draw should stop at two available cards");

    const auto emptyDraw = engine.playCard(play(engine, "draw"));
    require(emptyDraw.success && engine.snapshotFor(1).selfHand.size() == 1 &&
            std::none_of(emptyDraw.events.begin(), emptyDraw.events.end(), [](const BattleEvent& event) {
                return event.type == "DECK_SHUFFLED" || event.type == "CARD_DRAWN";
            }), "Empty piles should stop drawing without a shuffle or draw event");

    const auto next = engine.endTurn({1, 1, engine.getRevision()});
    view = engine.snapshotFor(1);
    require(next.success && view.round == 2 && view.selfHand.size() == 2 &&
            view.players.front().drawCount == 0 && view.players.front().discardCount == 0,
            "Draw should stop after exhausting the shuffled discard pile");
    require(std::count_if(next.events.begin(), next.events.end(), [](const BattleEvent& event) {
        return event.type == "DECK_SHUFFLED";
    }) == 1 && std::count_if(next.events.begin(), next.events.end(), [](const BattleEvent& event) {
        return event.type == "CARD_DRAWN" && event.amount == 2;
    }) == 1, "Expected one shuffle and a draw event with the actual count");
}

void checkShuffleAfterExhaustion() {
    auto config = fixture();
    config.players.front().draw = 3;
    BattleEngine engine;
    engine.initialize(config);
    require(engine.snapshotFor(1).players.front().drawCount == 2, "Expected two cards in draw pile");
    const auto next = engine.endTurn({1, 1, 0});
    const auto shuffled = std::find_if(next.events.begin(), next.events.end(), [](const BattleEvent& event) {
        return event.type == "DECK_SHUFFLED";
    });
    const auto drawn = std::find_if(next.events.begin(), next.events.end(), [](const BattleEvent& event) {
        return event.type == "CARD_DRAWN";
    });
    const auto view = engine.snapshotFor(1);
    require(next.success && shuffled != next.events.end() && drawn != next.events.end() &&
            drawn < shuffled && shuffled->amount == 3 && drawn->amount == 2 &&
            std::next(shuffled) != next.events.end() && std::next(shuffled)->type == "CARD_DRAWN" &&
            std::next(shuffled)->amount == 1 &&
            view.selfHand.size() == 3 && view.players.front().drawCount == 2 &&
            view.players.front().discardCount == 0, "Expected old pile to be drawn before recycling the three discards");

    config.players.front().draw = 10;
    const CardDefinition refill{"refill", CardType::Skill, TargetType::Self, 0, {{EffectType::Draw, 8}}};
    config.cards.emplace(refill.id, refill);
    config.players.front().deck.assign(11, refill.id);
    engine.initialize(config);
    const auto filled = engine.playCard(play(engine, "refill"));
    const auto full = engine.snapshotFor(1);
    require(filled.success && full.selfHand.size() == 10 && full.players.front().drawCount == 0 &&
            full.players.front().discardCount == 1 &&
            std::none_of(filled.events.begin(), filled.events.end(), [](const auto& event) {
                return event.type == "DECK_SHUFFLED";
            }), "Draw must respect remaining hand space and keep the resolving card out of the pile");
}

void checkExtendedCombatRules() {
    auto config = fixture();
    auto& player = config.players.front();
    player.energy = 10;
    player.draw = 10;
    player.deck = {"hit", "hit", "hit", "guard", "power", "poison", "multiply", "fumes"};
    player.relics = {"precision_badge", "reinforced_brace"};
    config.cards.emplace("guard", CardDefinition{"guard", CardType::Skill, TargetType::Self, 1,
                                                  {{EffectType::Block, 6}}});
    config.cards.emplace("power", CardDefinition{"power", CardType::Power, TargetType::Self, 1,
        {{EffectType::Barricade, 1}, {EffectType::Metallicize, 2}}, Destination::Power});
    config.cards.emplace("multiply", CardDefinition{"multiply", CardType::Skill, TargetType::SingleEnemy, 1,
        {{EffectType::MultiplyPoison, 2}}, Destination::Exhaust});
    config.cards.emplace("fumes", CardDefinition{"fumes", CardType::Power, TargetType::Self, 1,
        {{EffectType::NoxiousFumes, 2}}, Destination::Power});
    config.enemies = {{101, 70, {2}, "test-boss", "Test Boss", 65, 4, {8}}};
    BattleEngine engine;
    engine.initialize(config);
    const auto first = engine.snapshotFor(1);
    require(first.enemies[0].intent && first.enemies[0].intent->damage == 2 &&
            first.selfHand[0].ownerId == 1 && first.selfHand[0].currentCost == 1 &&
            first.selfHand[0].playable, "Missing initial DTO details");
    auto result = engine.playCard(play(engine, "hit", {101}));
    const auto intent = engine.snapshotFor(1).enemies[0].intent;
    require(result.success && intent && intent->damage == 8, "Boss did not switch behavior");
    require(std::any_of(result.events.begin(), result.events.end(), [](const BattleEvent& event) {
        return event.type == "DAMAGE_DEALT" && event.damageType == "ATTACK" && event.blockedDamage == 3 &&
               event.rawDamage == 3 && event.hpDamage == 0 && event.oldBlock == 4 && event.newBlock == 1;
    }), "Damage event did not show boss phase block");
    require(engine.playCard(play(engine, "hit", {101})).success, "Second attack failed");
    result = engine.playCard(play(engine, "hit", {101}));
    require(result.success && std::count_if(result.events.begin(), result.events.end(), [](const auto& e) {
        return e.type == "RELIC_TRIGGERED";
    }) == 2, "Relics did not trigger exactly once per third attack");
    require(engine.playCard(play(engine, "guard")).success &&
            engine.snapshotFor(1).players[0].block == 11, "Dexterity did not affect card block");
    require(engine.playCard(play(engine, "power")).success &&
            engine.playCard(play(engine, "fumes")).success &&
            engine.playCard(play(engine, "poison", {101})).success, "Power or poison failed");
    require(engine.playCard(play(engine, "multiply", {101})).success &&
            engine.snapshotFor(1).enemies[0].statuses.at(EffectType::Poison) == 20,
            "Poison multiplication failed");
    require(engine.endTurn({1, 1, engine.getRevision()}).success, "Power round failed");
    const auto next = engine.snapshotFor(1);
    require(next.round == 2 && next.players[0].block == 5 && next.players[0].exhaustCount == 1 &&
            next.enemies[0].statuses.at(EffectType::Poison) == 21,
            "Metallicize, Barricade, exhaust or next-round fumes mismatch");
}

void checkPlayableCharacterRules() {
    const auto& data = gameplayData();
    auto engineer = data.players.front();
    require(engineer.draw == 4, "Engineer must draw four cards in the standard game");
    engineer.draw = 5;
    // Exercise these effects independently of the current starter deck.
    engineer.deck = {"seal_bulkhead", "bulkhead", "arc_pulse", "arc_pulse", "arc_pulse"};
    for (const auto& player : data.players)
        require(player.relics.empty(), "Characters must start without relics");
    engineer.relics = {"field_kit", "precision_badge", "reserve_plating"};
    BattleConfig config{"characters", "training", 55, {engineer},
        {{101, 100, {2}}}, data.cards};
    BattleEngine engine;
    engine.initialize(config);
    require(engine.snapshotFor(1).players.front().statuses.at(EffectType::Strength) == 1,
            "Field kit must apply at battle start");
    require(engine.playCard(play(engine, "seal_bulkhead")).success &&
            engine.playCard(play(engine, "bulkhead")).success, "Engineer block retention combo failed");
    auto end = engine.endTurn({1, 1, engine.getRevision()});
    require(end.success && engine.snapshotFor(1).players.front().block == 7 &&
            std::count_if(end.events.begin(), end.events.end(), [](const auto& event) {
                return event.type == "RELIC_TRIGGERED" && event.relicId == "reserve_plating";
            }) == 1, "End-turn relic must trigger once and its block must be retained");
    require(!engine.endTurn({1, 1, engine.getRevision()}).success, "An old round cannot trigger the relic again");

    require(engine.playCard(play(engine, "arc_pulse", {101})).success &&
            engine.playCard(play(engine, "arc_pulse", {101})).success, "Engineer attacks failed");
    const auto thirdAttack = engine.playCard(play(engine, "arc_pulse", {101}));
    require(thirdAttack.success && std::any_of(thirdAttack.events.begin(), thirdAttack.events.end(),
            [](const auto& event) { return event.type == "RELIC_TRIGGERED" && event.relicId == "precision_badge"; }),
            "Precision badge did not trigger alongside the other equipped relics");

    auto pathfinder = data.players.back();
    pathfinder.id = 1;
    pathfinder.deck = {"corrode", "compound_reagent"};
    config.players = {pathfinder};
    engine.initialize(config);
    require(engine.playCard(play(engine, "corrode", {101})).success &&
            engine.playCard(play(engine, "compound_reagent", {101})).success &&
            engine.snapshotFor(1).enemies.front().statuses.at(EffectType::Poison) == 8 &&
            engine.snapshotFor(1).players.front().exhaustCount == 2, "Pathfinder poison combo failed");
    end = engine.endTurn({1, 1, engine.getRevision()});
    require(end.success && engine.snapshotFor(1).enemies.front().hp == 92 &&
            engine.snapshotFor(1).enemies.front().statuses.at(EffectType::Poison) == 7,
            "Poison tick and decay failed");
}

int main() {
    try {
        deathAndRejections();
        survivingPlayer();
        checkCooperativeTargetRotation();
        invalidConfigAndRollback();
        dedupAndPrivacy();
        departureAndCapacity();
        checkDepartureDispatch();
        checkDrawExhaustion();
        checkShuffleAfterExhaustion();
        checkExtendedCombatRules();
        checkPlayableCharacterRules();
        std::cout << "Passed: rejection, lethal resolution, rollback, deduplication, privacy, departure and draw exhaustion.\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
