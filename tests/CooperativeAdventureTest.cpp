#include "core/CooperativeAdventure.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>

namespace { int allocationCountdown = -1; }

void* operator new(std::size_t bytes) {
    if (allocationCountdown == 0) {
        allocationCountdown = -1;
        throw std::bad_alloc{};
    }
    if (allocationCountdown > 0) --allocationCountdown;
    if (auto* result = std::malloc(bytes ? bytes : 1)) return result;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void requireUnchanged(const CooperativeAdventureView& before, const CooperativeAdventureView& after) {
    const auto& a = before.player;
    const auto& b = after.player;
    require(before.revision == after.revision && before.waitingForPartner == after.waitingForPartner &&
            a.currentNodeId == b.currentNodeId && a.phase == b.phase && a.hp == b.hp &&
            a.gold == b.gold && a.masterDeck == b.masterDeck && a.relicIds == b.relicIds &&
            a.availableNodeIds == b.availableNodeIds && before.cardRewards == after.cardRewards &&
            before.relicRewards == after.relicRewards &&
            std::equal(before.shop.begin(), before.shop.end(), after.shop.begin(), after.shop.end(),
                [](const ShopItem& left, const ShopItem& right) {
                    return left.id == right.id && left.type == right.type &&
                           left.price == right.price && left.sold == right.sold;
                }), "Failed command partially changed chapter state");
}

template<class Command>
void verifyRollback(CooperativeAdventure& run, Command command) {
    const auto host = run.view(11).value();
    const auto guest = run.view(22).value();
    for (int allocation = 0; allocation < 8192; ++allocation) {
        allocationCountdown = allocation;
        try {
            const bool committed = command();
            allocationCountdown = -1;
            require(allocation > 0 && committed && run.view(11)->revision == host.revision + 1,
                    "Fault sweep did not finish with one successful commit");
            return;
        } catch (const std::bad_alloc&) {
            allocationCountdown = -1;
            requireUnchanged(host, run.view(11).value());
            requireUnchanged(guest, run.view(22).value());
        }
    }
    throw std::runtime_error("Fault sweep incomplete");
}
}

int main() {
    try {
        using Kind = CooperativeRoomAction::Kind;
        CooperativeAdventure run("coop-test", 55, {11, "engineer", "Host"}, {22, "pathfinder", "Guest"});
        const auto id = run.view(11)->player.availableNodeIds.front();
        require(!run.view(99) && !run.selectNode(22, id, 0) && !run.selectNode(11, id, 1),
                "Unauthorized player or stale revision could select a room");
        int battles = 0;
        bool purchased = false;
        bool earnedCard = false;
        bool verifiedCarryover = false;
        for (int floor = 1; floor <= AdventureController::FinalFloor; ++floor) {
            auto a = run.view(11).value();
            const auto node = a.player.availableNodeIds.front();
            if (floor == 1)
                verifyRollback(run, [&] { return run.selectNode(11, node, a.revision); });
            else
                require(run.selectNode(11, node, a.revision), "Host could not advance the chapter");
            if (const auto config = run.battleConfig()) {
                ++battles;
                BattleEngine engine;
                engine.initialize(*config);
                require(config->players[0].id == 11 && config->players[1].id == 22 &&
                        engine.snapshotFor(22).selfPlayerId == 22, "Battle ownership changed");
                if (earnedCard && !verifiedCarryover) {
                    const auto b = run.view(22).value();
                    require(config->players[1].deck == b.player.masterDeck && config->players[1].hp == b.player.hp &&
                            config->players[0].deck == run.view(11)->player.masterDeck, "Progress did not carry");
                    verifiedCarryover = true;
                }
                BattleSummary win{config->battleId, "", BattlePhase::Victory, 2,
                    {{11, config->players[0].hp, 0, 0, 0}, {22, battles == 1 ? 0 : config->players[1].hp, 0, 0, 0}}};
                auto invalid = win;
                invalid.players.back().id = 99;
                require(!run.completeBattle(invalid) && run.battleConfig().has_value(), "Invalid summary mutated room");
                if (battles == 1) verifyRollback(run, [&] { return run.completeBattle(win); });
                else require(run.completeBattle(win), "Battle settlement failed");
                require(!run.completeBattle(win), "Battle settled more than once");
                if (battles == 1) {
                    auto leaving = run;
                    const auto guest = leaving.view(22).value();
                    require(guest.player.phase == "REWARD" && leaving.abort() && !leaving.abort() &&
                            !leaving.act(22, {Kind::ChooseCard, 0, guest.cardRewards.front()}, guest.revision) &&
                            !leaving.completeBattle(win) && leaving.view(11)->player.phase == "ABORTED" &&
                            leaving.view(22)->player.masterDeck == guest.player.masterDeck,
                            "A departure allowed a late reward or a second settlement");
                }
                if (battles == 1) require(run.view(22)->player.hp == 1, "Downed partner did not recover after victory");
            }
            a = run.view(11).value();
            auto b = run.view(22).value();
            if (a.player.phase == "VICTORY") {
                require(floor == AdventureController::FinalFloor &&
                        b.player.phase == "VICTORY" && battles >= 2 && verifiedCarryover && purchased,
                        "Chapter did not finish for both players");
                std::cout << "PASS: shared chapter, separate rewards, persistent decks and HP, authority and revisions\n";
                return 0;
            }
            if (a.player.phase == "REWARD") {
                require(!b.cardRewards.empty(), "Guest has no reward");
                require(run.act(11, {Kind::SkipReward}, a.revision), "Host could not skip reward");
                require(run.view(11)->waitingForPartner && run.view(11)->player.availableNodeIds.empty() &&
                        !run.selectNode(11, node, a.revision + 1), "Host could leave before guest finished");
                require(!run.act(22, {Kind::ChooseCard, 0, b.cardRewards.front()}, b.revision),
                        "Stale guest action was accepted");
                require(run.act(22, {Kind::ChooseCard, 0, b.cardRewards.front()}, run.view(22)->revision) &&
                        run.view(22)->player.masterDeck.size() == b.player.masterDeck.size() + 1 &&
                        run.view(11)->player.masterDeck == a.player.masterDeck, "Reward went to the wrong player");
                earnedCard = true;
            } else {
                if (a.player.phase == "SHOP" && !purchased && !a.shop.empty() && a.player.gold >= a.shop[0].price) {
                    verifyRollback(run, [&] { return run.act(11, {Kind::BuyItem}, a.revision); });
                    require(!run.act(11, {Kind::BuyItem}, a.revision) &&
                            !run.act(11, {Kind::BuyItem}, a.revision + 1), "Shop charged for a repeated purchase");
                    a = run.view(11).value();
                    b = run.view(22).value();
                    purchased = true;
                }
                const auto action = a.player.phase == "REST" ? Kind::Rest :
                    a.player.phase == "SHOP" ? Kind::LeaveShop : Kind::SkipReward;
                require(run.act(11, {action}, a.revision) &&
                        run.act(22, {action}, run.view(22)->revision), "Players could not finish room");
            }
        }
        throw std::runtime_error("Boss was not reached");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
