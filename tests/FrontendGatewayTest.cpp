#include "application/FrontendBattleFixture.h"
#include "application/LocalBattleGateway.h"
#include "core/AdventureController.h"
#include "../Classes/ui/CardPresentation.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <set>

namespace {
void require(bool value, const char* error) {
    if (!value) throw std::runtime_error(error);
}
}

int main() {
    try {
        std::set<EffectType> statuses;
        for (const auto& icon : frontend::ui::statusIcons) {
            require(statuses.insert(icon.type).second, "Duplicate battle status");
            const auto info = frontend::ui::keywordInfo(icon.keyword);
            require(!info.name.empty() && !info.description.empty(), "Missing status tooltip");
        }
        require(statuses.count(EffectType::Metallicize) && statuses.count(EffectType::Barricade) &&
                statuses.count(EffectType::NoxiousFumes), "Missing persistent status");
        for (const auto& [id, definition] : cardCatalog()) {
            const auto grid = frontend::ui::cardViewData(definition, "silent", "grid");
            CardInstance instance{};
            instance.instanceId = "hand";
            instance.definitionId = id;
            instance.currentCost = definition.cost + 1;
            instance.playable = false;
            const auto hand = frontend::ui::battleCardData(definition, "silent", instance);
            require(grid.artworkId == id && hand.artworkId == id && grid.name == hand.name &&
                    grid.description == hand.description && grid.type == hand.type &&
                    grid.characterId == hand.characterId,
                    "Grid and hand presentation differ");
            require(grid.cost == definition.cost && grid.playable && hand.instanceId == "hand" &&
                    hand.cost == instance.currentCost && !hand.playable, "Battle card state lost");
        }
        for (int seed = 1; seed <= 256; ++seed) {
            for (bool playPoison : {false, true}) {
                auto config = demoBattle(seed, false);
                const auto player = std::find_if(gameplayData().players.begin(), gameplayData().players.end(),
                    [](const auto& p) { return p.characterId == "pathfinder"; });
                require(player != gameplayData().players.end(), "Missing silent starter configuration");
                config.players = {*player};
                config.players.front().id = 1;
                config.enemies = {{101, 1000, {0}}};
                LocalBattleGateway local(config, 1);
                BattleSnapshot view{};
                Revision revision = 0;
                CommandResponse response{};
                int shuffles = 0;
                local.setUpdateHandler([&](Revision r, const auto& s, const auto& events, auto) {
                    view = s;
                    revision = r;
                    for (const auto& event : events) if (event.type == "DECK_SHUFFLED") ++shuffles;
                });
                local.setResultHandler([&](const auto& r) { response = r; });
                local.requestSnapshot();
                local.pumpCallbacks();
                std::set<std::string> firstCycle;
                bool sawRecycle = false;
                for (int round = 1; round <= 3; ++round) {
                    require(view.round == round && view.selfHand.size() == 4, "Unexpected round or opening hand");
                    const auto& own = view.players.front();
                    require(view.selfHand.size() + view.selfDrawPile.size() + view.selfDiscardPile.size() +
                            own.exhaustCount + own.powerCount == 8, "Starter deck conservation failed");
                    if (seed == 55) {
                        std::cout << "TRACE poison=" << playPoison << " round=" << round << " hand:";
                        for (const auto& card : view.selfHand)
                            std::cout << ' ' << card.definitionId << '(' << card.instanceId << ')';
                        std::cout << " draw=" << own.drawCount << " discard=" << own.discardCount
                                  << " exhaust=" << own.exhaustCount << '\n';
                    }
                    if (round <= 2) {
                        require(shuffles == 0, "Discard was shuffled before the original draw pile was exhausted");
                        for (const auto& card : view.selfHand) {
                            require(firstCycle.insert(card.instanceId).second, "Card repeated during first eight draws");
                            sawRecycle = sawRecycle || card.definitionId == "recycle";
                        }
                    } else {
                        require(shuffles == 1 && firstCycle.size() == 8 && sawRecycle,
                                "First two rounds missed a starter card or recycle");
                        require(own.exhaustCount == (playPoison ? 2 : 0) && own.discardCount == 0 &&
                                own.drawCount == (playPoison ? 2 : 4), "Round-three piles disagree with played poison cards");
                        break;
                    }
                    const auto hand = view.selfHand;
                    if (playPoison) for (const auto& card : hand) {
                        if (card.definitionId != "corrode") continue;
                        local.playCard({1, round, card.instanceId, {101}, {}, revision});
                        local.pumpCallbacks();
                        require(response.success, "Corrode play failed");
                    }
                    local.endTurn({1, round, revision});
                    local.pumpCallbacks();
                    require(response.success, "Sequential round transition failed");
                }
            }
        }
        std::cout << "PASS: 512 three-round silent starter draw sequences\n";
        for (const auto* discardedDefinition : {"corrode", "iron_shell"}) {
            auto config = demoBattle(55, false);
            config.players.resize(1);
            auto& player = config.players.front();
            player.id = 1;
            player.relics.clear();
            player.draw = 2;
            player.deck = {"recycle", discardedDefinition};
            LocalBattleGateway local(config, 1);
            BattleSnapshot view{};
            CommandResponse response{};
            local.setUpdateHandler([&](Revision, const auto& snapshot, const auto&, auto) { view = snapshot; });
            local.setResultHandler([&](const auto& result) { response = result; });
            local.requestSnapshot();
            local.pumpCallbacks();
            const auto recycle = std::find_if(view.selfHand.begin(), view.selfHand.end(),
                [](const auto& card) { return card.definitionId == "recycle"; });
            const auto selected = std::find_if(view.selfHand.begin(), view.selfHand.end(),
                [&](const auto& card) { return card.definitionId == discardedDefinition; });
            const auto selectedId = selected->instanceId;
            local.playCard({1, 1, recycle->instanceId, {}, {selectedId}, 0});
            local.pumpCallbacks();
            require(response.success && view.players.front().exhaustCount == 0 &&
                    view.players.front().powerCount == 0 && view.selfDiscardPile.size() == 1 &&
                    view.selfHand.size() == 1 && view.selfHand.front().instanceId == selectedId,
                    "Discarding an exhaust or power card incorrectly used its played destination");
        }
        for (int deckSize : {2, 8}) {
            auto config = demoBattle(55, false);
            config.players.resize(1);
            auto& player = config.players.front();
            player.id = 1;
            player.relics.clear();
            player.draw = 2;
            player.deck.assign(deckSize, "recycle");
            LocalBattleGateway local(config, 1);
            BattleSnapshot view{};
            CommandResponse response{};
            local.setUpdateHandler([&](Revision, const auto& snapshot, const auto&, auto) { view = snapshot; });
            local.setResultHandler([&](const auto& result) { response = result; });
            local.requestSnapshot();
            local.pumpCallbacks();
            const auto played = view.selfHand[0].instanceId;
            const auto discarded = view.selfHand[1].instanceId;
            local.playCard({1, 1, played, {}, {discarded}, 0});
            local.pumpCallbacks();
            require(response.success, "Recycle was rejected");
            const auto contains = [&](const auto& pile) {
                return std::any_of(pile.begin(), pile.end(), [&](const auto& card) {
                    return card.instanceId == discarded;
                });
            };
            require(view.selfHand.size() + view.selfDrawPile.size() + view.selfDiscardPile.size() ==
                        static_cast<std::size_t>(deckSize) && view.players.front().exhaustCount == 0,
                    "Recycle removed or exhausted a card");
            require(deckSize == 2 ? contains(view.selfHand) : contains(view.selfDiscardPile),
                    "Recycle discard did not enter discard or get redrawn after shuffling");
        }
        // UI upgrade previews must use explicit Core definitions, including
        // cards whose upgrade changes cost rather than adding effect numbers.
        for (const auto& [id, card] : cardCatalog()) {
            const auto text = frontend::ui::cardDescription(card);
            const auto keywords = frontend::ui::cardKeywords(card);
            const auto body = frontend::ui::cardDescription(card, false, false);
            require(body.find("消耗") == std::string::npos, "Exhaust duplicated in card body");
            require(std::count_if(keywords.begin(), keywords.end(), [](const auto& entry) {
                return entry.name == "消耗";
            }) == (card.destination == Destination::Exhaust ? 1 : 0), "Missing or duplicated exhaust label");
            for (const auto& entry : keywords) {
                require(!entry.name.empty() && !entry.description.empty(), "Empty card tooltip");
                require(entry.name.find('%') == std::string::npos, "Percentage leaked onto keyword row");
                if (entry.name == "虚弱" || entry.name == "易伤")
                    require(entry.description.find(entry.name == "虚弱" ? "25%" : "50%") != std::string::npos,
                            "Missing damage modifier in tooltip");
            }
            if (id == "recycle" || id == "recycle+")
                require(keywords.size() == 1 && keywords.front().name == "弃牌", "Recycle must explain discard");
            require((text.find("消耗") != std::string::npos) == (card.destination == Destination::Exhaust),
                    "Exhaust keyword disagrees with destination");
            if (card.target == TargetType::AllEnemies)
                require(text.find("所有敌人") != std::string::npos, "Missing area target");
            if (id.empty() || id.back() == '+') continue;
            const auto next = cardCatalog().find(id + "+");
            if (next == cardCatalog().end()) continue;
            require(frontend::ui::cardDescription(card, true) ==
                    frontend::ui::cardDescription(next->second),
                    "Upgrade preview differs from the backend definition");
        }
        for (const auto& definition : gameplayData().players) {
            for (int bonus = 0; bonus <= 2; ++bonus) {
                auto config = demoBattle(55, false);
                auto player = definition;
                player.id = 1;
                player.relics = bonus == 0 ? std::vector<std::string>{} :
                    std::vector<std::string>{bonus == 1 ? "spare_pouch" : "spare_pouch+"};
                config.players = {player};
                LocalBattleGateway local(config, 1);
                BattleSnapshot snapshot{};
                local.setUpdateHandler([&](Revision, const auto& view, const auto&, auto) { snapshot = view; });
                local.requestSnapshot();
                local.pumpCallbacks();
                require(snapshot.selfHand.size() == static_cast<std::size_t>(definition.draw + bonus),
                        "Opening hand disagrees with backend draw and relic configuration");
                local.endTurn({1, 1, 0});
                local.pumpCallbacks();
                require(snapshot.round == 2 &&
                        snapshot.selfHand.size() == static_cast<std::size_t>(definition.draw),
                        "Opening relic bonus incorrectly persisted into round two");
            }
        }
        {
            auto config = makeFrontendBattleConfig();
            config.players.front().potionIds = {"block_potion", "energy_potion"};
            LocalBattleGateway local(config, 1);
            IBattleGateway& gateway = local;
            CommandResponse response{};
            BattleSnapshot view{};
            gateway.setResultHandler([&](const auto& r) { response = r; });
            gateway.setUpdateHandler([&](Revision, const auto& s, const auto&, auto) { view = s; });
            auto id = gateway.usePotion({99, 1, 0, 0, false});
            require(response.requestId.empty(), "Synchronous potion response");
            local.pumpCallbacks();
            require(response.success && response.requestId == id && view.selfPotions.size() == 1 &&
                    view.players.front().block == 12, "Local use failed");
            const auto energy = view.players.front().energy;
            id = gateway.usePotion({99, 1, 0, 1, true});
            local.pumpCallbacks();
            require(response.success && response.requestId == id && view.selfPotions.empty() &&
                    view.players.front().energy == energy, "Discard applied an effect");
        }
        const auto fixture = makeFrontendBattleSample();
        require(fixture.revision == 0 && fixture.snapshot.selfHand.size() == 5 &&
                fixture.snapshot.players.front().hp == 80 && fixture.snapshot.enemies.front().intent &&
                !fixture.events.empty(), "Invalid initial fixture");
        LocalBattleGateway local(makeFrontendBattleConfig(), 1);
        IBattleGateway& gateway = local;
        std::vector<std::string> order;
        CommandResponse response{};
        BattleSnapshot snapshot{};
        Revision revision = 0;
        std::uint64_t cursor = 0;
        std::vector<std::string> eventTypes;
        gateway.setResultHandler([&](const CommandResponse& value) {
            response = value;
            order.push_back("result");
        });
        gateway.setUpdateHandler([&](Revision value, const BattleSnapshot& updated,
                                      const std::vector<BattleEvent>& events, std::uint64_t last) {
            revision = value;
            snapshot = updated;
            require(last >= cursor, "Event cursor regressed");
            cursor = last;
            for (const auto& event : events) eventTypes.push_back(event.type);
            order.push_back("update");
        });
        gateway.setFinishHandler([&](const BattleSummary& summary) {
            require(summary.result == BattlePhase::Victory, "Wrong terminal callback");
            order.push_back("finish");
        });
        gateway.requestSnapshot();
        require(order.empty(), "Snapshot delivered synchronously");
        local.pumpCallbacks();
        require(order == std::vector<std::string>{"update"} && revision == 0 &&
                eventTypes.empty() && cursor == fixture.lastEventId, "Initial sync mismatch");

        const auto play = [&](const std::string& definition, std::vector<EntityId> targets,
                              Revision expected) {
            const auto card = std::find_if(snapshot.selfHand.begin(), snapshot.selfHand.end(),
                [&](const CardInstance& item) { return item.definitionId == definition; });
            require(card != snapshot.selfHand.end(), "Card missing");
            order.clear();
            const auto id = gateway.playCard({99, snapshot.round, card->instanceId, targets, {}, expected});
            require(!id.empty() && order.empty(), "Result dispatched before request ID");
            local.pumpCallbacks();
            require(response.requestId == id && order.front() == "result", "Wrong correlated reply");
        };
        play("expensive", {101}, 0);
        require(response.errorCode == "NOT_ENOUGH_ENERGY" && order.size() == 1, "Wrong energy rejection");
        play("targeted", {999}, 0);
        require(response.errorCode == "INVALID_TARGET" && order.size() == 1, "Wrong target rejection");
        play("targeted", {101}, 0);
        require(response.success && revision == 1 && snapshot.enemies.front().hp == 7 &&
                order == std::vector<std::string>({"result", "update"}), "Attack did not settle");
        play("guard", {}, 0);
        require(response.errorCode == "STALE_STATE" && order.size() == 1, "Wrong revision rejection");
        gateway.endTurn({1, 1, 1});
        local.pumpCallbacks();
        require(revision == 2 && snapshot.round == 2, "End turn did not progress");
        play("finisher", {101}, 2);
        require(order == std::vector<std::string>({"result", "update", "finish"}), "Terminal ordering mismatch");
        for (const auto* type : {"CARD_PLAYED", "ENERGY_CHANGED", "DAMAGE_DEALT",
                                 "ENEMY_INTENT_CHANGED", "TURN_ENDED", "BATTLE_FINISHED"})
            require(std::find(eventTypes.begin(), eventTypes.end(), type) != eventTypes.end(), type);
        order.clear();
        gateway.requestSnapshot();
        gateway.clearHandlers();
        gateway.setUpdateHandler([&](auto&&...) { order.push_back("unexpected"); });
        local.pumpCallbacks();
        require(order.empty(), "Cleared scene callback was delivered");

        LocalBattleGateway exiting(makeFrontendBattleConfig(), 1);
        int results = 0;
        int updatesAfterExit = 0;
        exiting.setResultHandler([&](const CommandResponse&) {
            ++results;
            exiting.clearHandlers();
        });
        exiting.setUpdateHandler([&](auto&&...) { ++updatesAfterExit; });
        exiting.endTurn({1, 1, 0});
        exiting.requestSnapshot();
        exiting.pumpCallbacks();
        require(results == 1 && updatesAfterExit == 0, "Exit during callback leaked a queued update");

        bool rejectedWorker = false;
        std::thread worker([&] {
            try { exiting.requestSnapshot(); } catch (const std::logic_error&) { rejectedWorker = true; }
        });
        worker.join();
        require(rejectedWorker, "Gateway accepted a callback request on the wrong thread");
        std::cout << "PASS: initial snapshot, deferred callbacks, rejection, battle events, victory, scene cleanup\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
