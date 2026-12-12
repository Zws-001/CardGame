#include "application/FrontendBattleFixture.h"
#include "application/LocalBattleGateway.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
void require(bool value, const char* error) {
    if (!value) throw std::runtime_error(error);
}
}

int main() {
    try {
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
