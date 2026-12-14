#include "core/CooperativeAdventure.h"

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
#endif

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void requireUnchanged(const CooperativeAdventureView& before, const CooperativeAdventureView& after) {
    const auto& a = before.player;
    const auto& b = after.player;
    require(before.revision == after.revision && before.waitingForPartner == after.waitingForPartner &&
            a.currentNodeId == b.currentNodeId && a.phase == b.phase && a.hp == b.hp &&
            a.potionIds==b.potionIds && a.potionReward==b.potionReward &&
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
        for (const auto& character : {"engineer", "pathfinder"}) {
            int differentRewards=0;
            for (unsigned seed=1; seed<=32; ++seed) {
                CooperativeAdventure same("personal-rewards", seed,
                    {11,character,"Host"}, {22,character,"Guest"});
                require(same.selectNode(11,same.view(11)->player.availableNodeIds.front(),0), "Same-role room");
                const auto config=same.battleConfig().value();
                auto replay=same;
                BattleSummary win{config.battleId,"",BattlePhase::Victory,1,
                    {{11,20,0,0,0},{22,20,0,0,0}}};
                require(same.completeBattle(win) && replay.completeBattle(win), "Same-role victory");
                const auto host=same.view(11).value();
                const auto guest=same.view(22).value();
                require(!host.cardRewards.empty() && !guest.cardRewards.empty() &&
                        host.cardRewards==replay.view(11)->cardRewards &&
                        guest.cardRewards==replay.view(22)->cardRewards, "Personal reward replay mismatch");
                differentRewards += host.cardRewards!=guest.cardRewards;
                require(same.act(11,{Kind::ChooseCard,0,host.cardRewards.front()},host.revision), "Personal choice");
                require(same.view(22)->cardRewards==guest.cardRewards &&
                        same.view(22)->player.masterDeck==guest.player.masterDeck, "Partner reward changed");
            }
            require(differentRewards>0, "Same-role rewards still share one random stream");
        }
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
            for (auto actor:{11u,22u}) {
                auto v=run.view(actor).value();
                if (!v.player.potionReward.empty())
                    require(run.act(actor,{Kind::SkipPotion},v.revision),"Could not skip potion");
            }
            a=run.view(11).value();
            b=run.view(22).value();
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
                    require(run.view(11)->player.gold==a.player.gold && !run.view(11)->shop[0].sold,
                            "Charged before partner decision");
                    auto expected=run.view(22)->revision;
                    auto both=run;
                    const auto second=b.shop.at(1);
                    require(b.player.gold>=second.price,"Test shop too expensive");
                    verifyRollback(both,[&]{return both.act(22,{Kind::BuyItem,1},expected);});
                    auto left=both.view(11).value(), right=both.view(22).value();
                    require(left.player.gold==a.player.gold-a.shop[0].price &&
                            right.player.gold==b.player.gold-second.price &&
                            left.shop[1].sold && right.shop[0].sold &&
                            left.player.masterDeck.size()==a.player.masterDeck.size()+1 &&
                            right.player.masterDeck.size()==b.player.masterDeck.size()+1 &&
                            left.shopView.lastResolution=="PURCHASED","Pair failed");
                    auto poor=run;
                    require(poor.act(11,{Kind::ClearSelection},expected),"Reset choice failed");
                    for (int n=0;n<16;++n) {
                        auto guest=poor.view(22).value();
                        auto slot=std::find_if(guest.shopView.slots.begin()+1,guest.shopView.slots.end(),
                            [](const auto& s){return s.available && s.type=="CARD";});
                        if (slot==guest.shopView.slots.end()) break;
                        require(poor.act(22,{Kind::BuyItem,slot->slotIndex},guest.revision) &&
                                poor.act(11,{Kind::SkipPurchase},guest.revision+1),"Guest purchase failed");
                    }
                    auto wallet=poor.view(22).value();
                    auto expensive=std::find_if(wallet.shopView.slots.begin()+1,wallet.shopView.slots.end(),
                        [](const auto& s){return s.disabledReason=="NOT_ENOUGH_GOLD";});
                    require(expensive!=wallet.shopView.slots.end(),"Missing unaffordable item");
                    require(poor.act(11,{Kind::BuyItem},wallet.revision) &&
                            poor.act(22,{Kind::BuyItem,expensive->slotIndex},wallet.revision+1) &&
                            poor.view(11)->shopView.lastResolution=="SHOP_TRANSACTION_REJECTED" &&
                            poor.view(11)->player.gold==a.player.gold && !poor.view(11)->shop[0].sold &&
                            poor.view(22)->player.gold==wallet.player.gold &&
                            poor.view(11)->shopView.selections.front().choice=="NONE","Partial transaction");
                    auto cancel=run;
                    require(cancel.act(11,{Kind::ClearSelection},expected) &&
                            cancel.act(22,{Kind::LeaveShop},expected+1) &&
                            cancel.act(11,{Kind::BuyItem},expected+2) &&
                            cancel.view(11)->shop[0].sold &&
                            !cancel.act(22,{Kind::BuyItem,1},expected+3),"Cancel or solo purchase after departure failed");
                    auto disconnected=run;
                    require(disconnected.abort() && disconnected.view(11)->player.gold==a.player.gold &&
                            !disconnected.act(22,{Kind::SkipPurchase},expected),"Abort settled pending purchase");
                    auto skips=run;
                    require(skips.act(11,{Kind::ClearSelection},expected) &&
                            skips.act(11,{Kind::SkipPurchase},expected+1) &&
                            skips.act(22,{Kind::SkipPurchase},expected+2) &&
                            skips.view(11)->shopView.lastResolution=="SKIPPED" &&
                            skips.view(11)->player.gold==a.player.gold,"Double skip failed");
                    verifyRollback(run,[&]{return run.act(22,{Kind::SkipPurchase},expected);});
                    require(run.view(11)->player.gold==a.player.gold-a.shop[0].price && run.view(22)->shop[0].sold,
                            "Skip did not settle purchase");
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
