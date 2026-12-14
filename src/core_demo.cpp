#include "core/AdventureController.h"
#include "core/replay/BattleReplay.h"
#include "core/replay/AdventureReplay.h"
#include "core/replay/AdventureHistory.h"

#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>

using Replay = cardgame::replay::BattleReplay<BattleConfig, PlayCardCommand, EndTurnCommand>;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

BattleSummary runBattle(const BattleConfig& config, bool allowDefeat = false) {
    BattleEngine engine;
    engine.initialize(config);
    const auto digest = [](const BattleEngine& game) { return game.stateDigest(); };
    const auto rules = config.players.size() > 1 ? BattleEngine::CooperativeRulesVersion : BattleEngine::RulesVersion;
    Replay replay(config, rules, "demo-content-1", engine.getRevision(), digest(engine));
    for (int round = 0; round < 25 && !engine.isFinished(); ++round) {
        for (const auto& player : config.players) {
            if (engine.isFinished()) break;
            const auto initial = engine.snapshotFor(player.id);
            for (const auto& card : initial.selfHand) {
                if (engine.isFinished()) break;
                const auto view = engine.snapshotFor(player.id);
                const auto& def = config.cards.at(card.definitionId);
                if (std::any_of(def.effects.begin(), def.effects.end(),
                                [](const Effect& e) { return e.type == EffectType::Discard; })) continue;
                std::vector<EntityId> targets;
                if (def.target == TargetType::SingleEnemy) {
                    const auto target = std::find_if(view.enemies.begin(), view.enemies.end(),
                                                     [](const EnemyView& e) { return e.hp > 0; });
                    if (target == view.enemies.end()) break;
                    targets.push_back(target->id);
                }
                PlayCardCommand command{player.id, view.round, card.instanceId, targets, {}, engine.getRevision()};
                const auto result = engine.playCard(command);
                replay.record(command, result, digest(engine));
            }
            if (engine.isFinished()) break;
            EndTurnCommand command{player.id, engine.snapshotFor(player.id).round, engine.getRevision()};
            const auto result = engine.endTurn(command);
            replay.record(command, result, digest(engine));
        }
    }
    require(engine.getPhase() == BattlePhase::Victory || (allowDefeat && engine.getPhase()==BattlePhase::Defeat),
            "Battle did not reach the expected outcome");
    BattleEngine fresh;
    const auto verified = replay.verify(fresh, rules, "demo-content-1", digest);
    require(verified.failure == cardgame::replay::Failure::None, "Battle replay diverged");
    std::cout << config.battleId << " finished in " << engine.summary().totalRounds
              << " rounds; replay verified " << verified.verifiedSteps << " actions\n";
    return engine.summary();
}

void checkCooperativeRules() {
    BattleEngine game;
    auto config = demoBattle(55, true);
    game.initialize(config);
    const auto privateView = game.snapshotFor(2);
    const auto before = game.stateDigest();
    const auto wrongOwner = game.playCard({1, 1, privateView.selfHand.front().instanceId, {}, {}, 0});
    require(wrongOwner.errorCode == "NOT_YOUR_CARD" && game.stateDigest() == before,
            "Player must not use a teammate's card");
    require(game.endTurn({1, 1, 0}).success && game.snapshotFor(2).round == 1,
            "First player must not trigger enemy phase");
    require(game.endTurn({2, 1, 0}).errorCode == "STALE_STATE", "Reject stale shared revision");
    const auto next = game.endTurn({2, 1, 1});
    require(next.success && game.snapshotFor(1).round == 2, "Second player advances the round");
    const auto visible = BattleEngine::eventsFor(next.events, 1);
    require(std::count_if(visible.begin(), visible.end(), [](const BattleEvent& event) {
        return event.type == "PHASE_CHANGED";
    }) == 1, "Exactly one enemy phase");
    for (const auto& event : visible)
        if (event.privateTo == 2) require(event.cards.empty(), "Private card data leaked");
}

bool sameMap(const MapDTO& a, const MapDTO& b) {
    if (a.startNodeId != b.startNodeId || a.nodes.size() != b.nodes.size()) return false;
    for (std::size_t i = 0; i < a.nodes.size(); ++i) {
        const auto& x = a.nodes[i];
        const auto& y = b.nodes[i];
        if (x.id != y.id || x.floor != y.floor || x.column != y.column ||
            x.type != y.type || x.encounterId != y.encounterId || x.next != y.next ||
            x.pairedElite != y.pairedElite) return false;
    }
    return true;
}

MapDTO seededMap(unsigned seed) {
    AdventureController adventure(seed);
    require(adventure.startAdventure("engineer"), "Generate map");
    return adventure.getMap();
}

void checkMapRoutes() {
    const auto example = seededMap(55);
    require(sameMap(example, seededMap(55)), "Same seed changed the map");
    AdventureController automatic;
    require(automatic.startAdventure("engineer"), "Automatic adventure start failed");
    const auto originalSeed = automatic.seed();
    require(sameMap(automatic.getMap(), seededMap(originalSeed)), "Saved seed did not reproduce map");
    require(automatic.startAdventure("engineer") && automatic.seed() != originalSeed,
            "Automatic adventure seed did not change");
    bool changed = false;
    int mapsWithoutFullEliteFloor = 0;
    int mapsWithEarlyElite = 0;
    int mapsWithExtraElite = 0;
    for (unsigned seed = 0; seed < 256; ++seed) {
        const auto map = seededMap(seed);
        changed |= !sameMap(example, map);
        require(map.nodes.size() >= 38 && map.nodes.size() <= 62, "Map size outside bounds");
        std::map<int, const MapNode*> byId;
        std::map<int, int> incoming;
        std::map<int, bool> uncovered{{map.startNodeId, true}};
        std::map<int, int> roomsByFloor, elitesByFloor;
        int branches = 0;
        std::size_t specialRooms = 0;
        bool extraElite = false;
        int shops = 0;
        for (const auto& node : map.nodes) {
            require(byId.emplace(node.id, &node).second, "Duplicate node ID");
            ++roomsByFloor[node.floor];
            if (node.type == "ELITE") ++elitesByFloor[node.floor];
            if (node.type == "ELITE" || node.type == "REST" || node.type == "SHOP") ++specialRooms;
            if (node.type == "ELITE" && !node.pairedElite) extraElite = true;
            if (node.next.size() > 1) ++branches;
            if (node.type == "SHOP") {
                ++shops;
                require(node.floor >= 5, "Shop in one of the first four floors");
            }
            if (node.floor != AdventureController::FinalFloor) require(!node.next.empty(), "Dead end before boss");
            for (int to : node.next) ++incoming[to];
        }
        require(branches >= 3, "Too few branches");
        require(shops >= 3 && shops <= 5, "Expected three to five shops");
        require(specialRooms <= (map.nodes.size() - 1) * 2 / 3, "Map exceeded special room budget");
        if (extraElite) ++mapsWithExtraElite;
        bool fullEliteFloor = false;
        for (const auto& floor : elitesByFloor)
            fullEliteFloor |= floor.second == roomsByFloor.at(floor.first);
        if (!fullEliteFloor) ++mapsWithoutFullEliteFloor;
        if (elitesByFloor.count(2) || elitesByFloor.count(3)) ++mapsWithEarlyElite;
        for (const auto& node : map.nodes) {
            if (node.floor != 0) require(incoming[node.id] > 0, "Unreachable node");
            require(!node.type.empty(), "Unassigned room");
            for (int to : node.next) {
                const auto* target = byId.at(to);
                require(target->floor == node.floor + 1, "Edge must advance one floor");
                if (node.pairedElite) require(target->type == "REST", "Paired elite must lead directly to rest");
                else if (uncovered[node.id]) uncovered[to] = true;
            }
            if (node.type == "ELITE" && !node.pairedElite)
                require(std::any_of(node.next.begin(), node.next.end(), [&](int id) {
                    return byId.at(id)->type != "REST";
                }), "Extra elite became bound to rest");
            if (node.type == "BOSS") require(!uncovered[node.id], "Found a route without an elite");
            if (node.floor == AdventureController::FinalFloor - 1)
                require(node.type == "REST", "Missing pre-boss rest");
        }
    }
    require(changed, "Different seeds should vary map generation");
    require(mapsWithoutFullEliteFloor >= 230 && mapsWithEarlyElite >= 64,
            "Elite placement became concentrated again");
    require(mapsWithExtraElite >= 230, "Independent elite placement became too rare");
    std::cout << mapsWithoutFullEliteFloor << "/256 maps without a full elite floor; "
              << mapsWithEarlyElite << "/256 with an elite on floor 2 or 3; "
              << mapsWithExtraElite << "/256 with an independent elite.\n";
}

void checkCardRewards() {
    std::set<std::vector<CardDefinitionId>> distinctOffers;
    const auto definitions = demoBattle(0, false).cards;
    for (unsigned seed = 0; seed < 16; ++seed) {
        AdventureController adventure(seed);
        require(adventure.startAdventure("engineer") &&
                adventure.selectMapNode(adventure.getSnapshot().availableNodeIds.front()),
                "Could not reach normal reward fixture");
        const auto config = adventure.createBattleConfig();
        require(adventure.completeBattle({config.battleId, "ALL_ENEMIES_DEAD",
                BattlePhase::Victory, 1, {{1, 40, 0, 0, 0}}}), "Could not complete reward fixture");
        const auto choices = adventure.getReward().choices;
        require(choices.size() == 3 && std::set<CardDefinitionId>(choices.begin(), choices.end()).size() == 3 &&
                choices == adventure.getReward().choices, "Reward must be stable with three distinct options");
        for (const auto& id : choices) require(definitions.count(id) == 1, "Unknown reward card");
        distinctOffers.insert(choices);
        auto skipped = adventure;
        const auto before = adventure.getSnapshot().masterDeck;
        require(!adventure.chooseCardReward("not-in-card-pool") && adventure.getSnapshot().masterDeck == before,
                "Invalid reward modified deck");
        require(adventure.chooseCardReward(choices.front()) && !adventure.chooseCardReward(choices.back()) &&
                adventure.getSnapshot().masterDeck.size() == before.size() + 1, "Reward must grant exactly one");
        require(skipped.skipReward() && skipped.getSnapshot().masterDeck == before &&
                skipped.getReward().choices.empty(), "Skip must not grant a card");
    }
    require(distinctOffers.size() > 1, "Reward offers did not vary across seeds");
}

void showMap(const MapDTO& map) {
    for (const auto& node : map.nodes) {
        std::cout << "Floor " << node.floor << " | " << node.id << " " << node.type;
        if (!node.encounterId.empty()) std::cout << " (" << node.encounterId << ")";
        for (int to : node.next) std::cout << " -> " << to;
        std::cout << '\n';
    }
}

void runAdventure(unsigned seed, bool takeRightmost) {
    AdventureController adventure(seed);
    require(adventure.startAdventure("engineer"), "Start adventure");
    const auto map = adventure.getMap();
    std::set<int> shopRoute, bypassRoute;
    for (auto node = map.nodes.rbegin(); node != map.nodes.rend(); ++node) {
        if (node->type == "SHOP" || std::any_of(node->next.begin(), node->next.end(),
            [&](int id) { return shopRoute.count(id) != 0; })) shopRoute.insert(node->id);
        if (node->type != "SHOP" && (node->type == "BOSS" ||
            std::any_of(node->next.begin(), node->next.end(),
                [&](int id) { return bypassRoute.count(id) != 0; }))) bypassRoute.insert(node->id);
    }
    int visited = 0;
    bool visitedShop = false;
    while (!adventure.isFinished() && visited < AdventureController::FinalFloor) {
        const auto choices = adventure.getSnapshot().availableNodeIds;
        require(!choices.empty() && !adventure.selectMapNode(-1), "Invalid routing accepted");
        int selected = takeRightmost ? choices.back() : choices.front();
        if (takeRightmost && !visitedShop) {
            const auto next = std::find_if(choices.rbegin(), choices.rend(),
                [&](int id) { return shopRoute.count(id) != 0; });
            require(next != choices.rend(), "Lost shop route");
            selected = *next;
        } else if (!takeRightmost) {
            const auto next = std::find_if(choices.begin(), choices.end(),
                [&](int id) { return bypassRoute.count(id) != 0; });
            require(next != choices.end(), "Lost route that bypasses shop");
            selected = *next;
        }
        require(adventure.selectMapNode(selected), "Enter linked room");
        ++visited;
        if (adventure.getSnapshot().phase == "SHOP") {
            const auto stock = adventure.getShop();
            const auto before = adventure.getSnapshot();
            require(stock.size() >= 2 && stock[0].id != stock[1].id, "Invalid shop inventory");
            auto noPurchase = adventure;
            require(noPurchase.leaveShop() && noPurchase.getSnapshot().gold == before.gold,
                    "Leaving without purchase changed gold");
            if (before.gold >= stock[0].price) {
                require(adventure.buyShopItem(0) && adventure.getShop()[0].sold &&
                    !adventure.buyShopItem(0) && !adventure.buyShopItem(stock.size()) &&
                    adventure.getSnapshot().gold == before.gold - stock[0].price &&
                    adventure.getSnapshot().masterDeck.size() == before.masterDeck.size() + 1,
                        "Shop purchase or repeat rejection failed");
            }
            auto spendMore = adventure;
            for (std::size_t item = 0; item < stock.size(); ++item) {
                const auto remaining = spendMore.getSnapshot().gold;
                const auto currentItem = spendMore.getShop()[item];
                if (!currentItem.sold && remaining < currentItem.price)
                    require(!spendMore.buyShopItem(item) && spendMore.getSnapshot().gold == remaining &&
                            !spendMore.getShop()[item].sold, "Unaffordable purchase changed the shop");
                else if (!currentItem.sold)
                    require(spendMore.buyShopItem(item), "Affordable purchase failed");
            }
            std::cout << "Shop on floor " << visited << ": " << before.gold << " gold before buying, "
                      << adventure.getSnapshot().gold << " after buying.\n";
            require(adventure.leaveShop() && adventure.getShop().empty() && !adventure.buyShopItem(1),
                    "Purchase allowed after leaving shop");
            visitedShop = true;
            continue;
        }
        if (adventure.getSnapshot().phase == "REST") {
            auto removePath = adventure;
            auto expectedDeck = removePath.getSnapshot().masterDeck;
            require(!removePath.removeCard(expectedDeck.size()) &&
                    removePath.getSnapshot().masterDeck == expectedDeck,
                    "Out-of-range removal changed the deck");
            if (expectedDeck.size() > 1) {
                expectedDeck.erase(expectedDeck.begin());
                require(removePath.removeCard(0) && removePath.getSnapshot().masterDeck == expectedDeck &&
                        !removePath.rest() && !removePath.upgradeCard(0) && !removePath.removeCard(0),
                        "Removing one card must consume the rest room");
            }
            auto cardPath = adventure;
            require(cardPath.upgradeCard(0) && !cardPath.rest(), "Card upgrade must consume the rest room");
            auto relicPath = adventure;
            const auto relics = relicPath.getSnapshot().relicIds;
            if (!relics.empty())
                require(relicPath.upgradeRelic(relics.front()) && !relicPath.rest(), "Relic upgrade must consume the rest room");
            else
                require(!relicPath.upgradeRelic("field_kit") && relicPath.rest(), "Missing relic must not consume the rest room");
            require(adventure.rest() && !adventure.rest(), "Resolve one rest action");
            continue;
        }
        const auto beforeGold = adventure.getSnapshot().gold;
        const auto summary = runBattle(adventure.createBattleConfig());
        require(adventure.completeBattle(summary) && !adventure.completeBattle(summary), "Resolve battle once");
        const auto phase = adventure.getSnapshot().phase;
        if (adventure.getPotionReward().present) require(adventure.skipPotionReward(),"Potion skip failed");
        const int gained = phase == "REWARD" ? 18 : phase == "RELIC_REWARD" ? 32 : 0;
        require(adventure.getSnapshot().gold == beforeGold + gained, "Wrong battle gold reward");
        if (phase == "REWARD") {
            require(visited == 1 ? adventure.chooseCardReward(adventure.getReward().choices.front()) :
                    adventure.skipReward(),
                    "Resolve card reward");
        } else if (phase == "RELIC_REWARD") {
            const auto relics = adventure.getRelicReward();
            const auto owned = adventure.getSnapshot().relicIds;
            require(!relics.empty() && relics.size() <= 3, "Invalid number of relic options");
            for (const auto& relic : relics)
                require(std::find(owned.begin(), owned.end(), relic) == owned.end(), "Owned relic offered again");
            require(takeRightmost ? adventure.skipReward() : adventure.chooseRelicReward(relics.front()),
                    "Resolve elite reward");
        }
    }
    require(visited == AdventureController::FinalFloor && adventure.getSnapshot().phase == "VICTORY",
            "Finish thirteen-floor adventure");
    require(visitedShop == takeRightmost, "Shop route selection failed");
}

void recordAdventure(const std::filesystem::path& path) {
    using Run = cardgame::replay::AdventureReplay;
    using Kind = Run::Kind;
    Run run(55, "engineer");
    const auto map = run.adventure().getMap();
    std::set<int> towardShop;
    for (auto node = map.nodes.rbegin(); node != map.nodes.rend(); ++node)
        if (node->type == "SHOP" || std::any_of(node->next.begin(), node->next.end(),
            [&](int to) { return towardShop.count(to) != 0; })) towardShop.insert(node->id);
    require(!run.submit({Kind::Enter, 9999}) && run.actionCount() == 0, "Invalid action entered replay");
    bool bought = false;
    int rests = 0;
    while (!run.adventure().isFinished()) {
        const auto view = run.adventure().getSnapshot();
        if (view.phase == "MAP") {
            int id = view.availableNodeIds.back();
            if (!bought) {
                const auto choice = std::find_if(view.availableNodeIds.rbegin(), view.availableNodeIds.rend(),
                    [&](int to) { return towardShop.count(to) != 0; });
                if (choice != view.availableNodeIds.rend()) id = *choice;
            }
            require(run.submit({Kind::Enter, id}), "Could not record room selection");
        } else if (view.phase == "BATTLE") {
            const auto config = run.adventure().createBattleConfig();
            if (!run.battle()->snapshotFor(1).selfPotions.empty())
                require(run.submit({Kind::UsePotion,0}),"Could not record potion");
            const auto battle = run.battle()->snapshotFor(1);
            require(battle.round <= 25, "Recording strategy did not finish battle");
            for (const auto& card : battle.selfHand) {
                if (run.battle()->isFinished()) break;
                const auto& def = config.cards.at(card.definitionId);
                if (std::any_of(def.effects.begin(), def.effects.end(),
                    [](const auto& effect) { return effect.type == EffectType::Discard; })) continue;
                Run::Action play{Kind::Play, 0, card.instanceId};
                if (def.target == TargetType::SingleEnemy) {
                    const auto latest = run.battle()->snapshotFor(1);
                    const auto enemy = std::find_if(latest.enemies.begin(), latest.enemies.end(),
                        [](const auto& target) { return target.alive; });
                    if (enemy == latest.enemies.end()) break;
                    play.targets.push_back(enemy->id);
                }
                run.submit(std::move(play));
            }
            if (!run.battle()->isFinished()) require(run.submit({Kind::EndTurn}), "Could not record turn");
        } else if (view.phase=="POTION_REWARD") {
            require(run.submit({Kind::ClaimPotion}) || run.submit({Kind::SkipPotion}),"Potion decision failed");
        } else if (view.phase == "REWARD") {
            if (view.masterDeck.size() == 5)
                require(run.submit({Kind::CardReward, 0, run.adventure().getReward().choices.front()}),
                        "Could not record card reward");
            else require(run.submit({Kind::Skip}), "Could not record skipped reward");
        } else if (view.phase == "RELIC_REWARD") {
            const auto options = run.adventure().getRelicReward();
            require(options.empty() ? run.submit({Kind::Skip}) :
                    run.submit({Kind::RelicReward, 0, options.front()}), "Could not record relic reward");
        } else if (view.phase == "REST") {
            const auto action = view.hp < view.maxHp ? Kind::Rest :
                (rests++ == 0 ? Kind::UpgradeCard : Kind::RemoveCard);
            require(run.submit({action}), "Could not record rest room action");
        } else if (view.phase == "SHOP") {
            if (!bought) bought = run.submit({Kind::Buy, 0});
            require(run.submit({Kind::LeaveShop}), "Could not record shop exit");
        } else {
            throw std::runtime_error("Unexpected replay adventure state");
        }
    }
    const auto final = run.adventure().getSnapshot();
    require(final.phase == "VICTORY" && bought, "Expected recorded victory and purchase");
    run.save(path);
    const auto loaded = Run::loadAndVerify(path);
    const auto result = loaded.adventure().getSnapshot();
    require(loaded.actionCount() == run.actionCount() && result.phase == final.phase &&
            result.hp == final.hp && result.gold == final.gold && result.masterDeck == final.masterDeck,
            "Saved adventure replay did not match");
    std::cout << "Whole-run replay verified " << loaded.actionCount() << " actions.\n";
}

void showTrialEffects() {
    auto config = demoBattle(55, false);
    config.players.front().deck = {"static_shower", "counterplate"};
    config.players.front().relics.clear();
    config.enemies = {{101, 12, {0}}, {102, 11, {0}}};
    BattleEngine engine;
    engine.initialize(config);
    const auto play = [&](const std::string& id) {
        const auto snapshot = engine.snapshotFor(1);
        const auto found = std::find_if(snapshot.selfHand.begin(), snapshot.selfHand.end(),
            [&](const CardInstance& card) { return card.definitionId == id; });
        require(found != snapshot.selfHand.end(), "Missing JSON trial card");
        require(engine.playCard({1, 1, found->instanceId, {}, {}, engine.getRevision()}).success,
                "JSON trial card failed");
    };
    play("static_shower");
    auto view = engine.snapshotFor(1);
    require(view.enemies[0].hp == 6 && view.enemies[1].hp == 5, "Static Shower did not hit both enemies twice");
    std::cout << "Static Shower: enemy HP 12 -> 6 and 11 -> 5.\n";
    play("counterplate");
    view = engine.snapshotFor(1);
    require(view.players.front().block == 8, "Counterplate did not double the gained block");
    std::cout << "Counterplate: player block 0 -> 4 -> 8.\n";
}

void testAdventureHistory(const std::filesystem::path& root) {
    using namespace cardgame::replay;
    std::filesystem::create_directories(root);
    const auto recording = root / "source.replay";
    recordAdventure(recording);
    const auto complete = AdventureReplay::loadAndVerify(recording);
    AdventureHistory history(root / "runs");
    const auto first = history.saveCompleted(complete);
    require(first.result == "VICTORY" && first.floor == AdventureController::FinalFloor &&
            first.characterId == "engineer" && !first.name.empty(), "Wrong victory labels");
    AdventureReplay earlyExit(55, "engineer");
    const auto start = earlyExit.adventure().getSnapshot().availableNodeIds.front();
    require(earlyExit.submit({AdventureReplay::Kind::Enter, start}) &&
            earlyExit.submit({AdventureReplay::Kind::Abort, 0, "PLAYER_LEFT"}), "Could not record exit");
    const auto second = history.saveCompleted(earlyExit);
    require(second.id != first.id && second.result == "ABORTED" && second.floor == 1 &&
            second.seed == first.seed, "Wrong stage or same-seed records collided");
    const auto renamed = history.rename(second.id, "Early exit test");
    require(renamed.name == "Early exit test" && renamed.id == second.id, "Rename altered identity");
    const auto entries = history.list();
    require(std::any_of(entries.begin(), entries.end(), [&](const auto& entry) {
        return entry.id == second.id && entry.name == renamed.name;
    }), "Rename not visible in history");
    auto playback = history.play(first.id);
    require(playback.position() == 0 && playback.step() && !playback.current().lastEvents().empty(),
            "Playback could not provide the first battle events");
    while (playback.step()) {}
    require(playback.position() == complete.actionCount() &&
            playback.current().adventure().getSnapshot().phase == "VICTORY", "History playback diverged");
    require(history.open(second.id).adventure().getSnapshot().phase == "ABORTED", "Rename broke replay");
    std::cout << "PASS: separate same-seed records, labels, rename and step-by-step playback.\n";
}

void checkSeededRuns() {
    int wins=0, losses=0, battles=0;
    for (unsigned seed=1; seed<=16; ++seed) {
        for (const auto character : {"engineer","pathfinder"}) {
            AdventureController game(seed);
            require(game.startAdventure(character),"Could not start seeded run");
            for (int floor=0; floor<AdventureController::FinalFloor && !game.isFinished(); ++floor) {
                const auto exits=game.getSnapshot().availableNodeIds;
                require(!exits.empty() && game.selectMapNode(exits[(seed+floor)%exits.size()]),"Blocked map route");
                auto phase=game.getSnapshot().phase;
                if (phase=="BATTLE") {
                    ++battles;
                    require(game.completeBattle(runBattle(game.createBattleConfig(),true)),"Settlement failed");
                    phase=game.getSnapshot().phase;
                }
                if (phase=="REWARD") require(game.chooseCardReward(game.getReward().choices.at(0)),"Reward failed");
                if (phase=="RELIC_REWARD") require(game.skipReward(),"Relic skip failed");
                if (phase=="SHOP") require(game.leaveShop(),"Shop exit failed");
                if (phase=="REST") require(game.rest(),"Rest failed");
                if (phase=="TREASURE") require(game.claimTreasure(),"Treasure failed");
                if (game.getPotionReward().present) require(game.skipPotionReward(),"Potion skip failed");
            }
            auto outcome=game.getSnapshot().phase;
            require(outcome=="VICTORY" || outcome=="DEFEAT","Chapter did not reach settlement");
            if (outcome=="VICTORY") ++wins; else ++losses;
        }
    }
    std::cout<<"Seeded runs: "<<wins<<" victories, "<<losses<<" defeats, "<<battles<<" battles verified\n";
}

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--playtest") {
            checkSeededRuns();
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--history-test") {
            testAdventureHistory(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--map") {
            showMap(seededMap(static_cast<unsigned>(std::stoul(argv[2]))));
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--record") {
            recordAdventure(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--replay") {
            const auto run = cardgame::replay::AdventureReplay::loadAndVerify(argv[2]);
            std::cout << "Verified " << run.actionCount() << " actions, result "
                      << run.adventure().getSnapshot().phase << ".\n";
            return 0;
        }
        checkCooperativeRules();
        checkMapRoutes();
        checkCardRewards();
        showTrialEffects();
        runBattle(demoBattle(55, true));
        runAdventure(55, false);
        runAdventure(55, true);
        std::cout << "Verified 256 generated maps and two complete adventure routes.\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
