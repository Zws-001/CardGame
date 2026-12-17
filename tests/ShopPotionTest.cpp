#include "core/GameplayData.h"
#include "core/HostBattleSession.h"
#include "core/ShopSystem.h"
#include <iostream>
#include <stdexcept>
#include <set>
#include <algorithm>

namespace {
void check(bool ok,const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void inventories() {
    AdventureSnapshot a,b;
    a.phase=b.phase="SHOP";
    a.gold=b.gold=500;
    a.potionCapacity=b.potionCapacity=3;
    a.characterId="engineer";
    std::set<std::size_t> totals[2];
    for (unsigned seed=0;seed<512;++seed) {
        b.characterId=seed%2?"engineer":"pathfinder";
        for (int duo=0;duo<=1;++duo) {
            auto shop=ShopSystem::generate(seed,42,a,duo?&b:nullptr);
            const auto copy=ShopSystem::generate(seed,42,a,duo?&b:nullptr);
            const auto& data=gameplayData();
            const auto& ranges=duo?data.shop.duo:data.shop.solo;
            int counts[4]{};
            std::set<std::string> ids;
            check(shop.size()==copy.size(),"Seed size mismatch");
            totals[duo].insert(shop.size());
            for (std::size_t i=0;i<shop.size();++i) {
                const auto& item=shop[i];
                check(item.id==copy[i].id && item.price==copy[i].price &&
                      ids.insert(item.id).second,"Duplicate item or nondeterministic inventory");
                int category=item.type=="RELIC"?2:3;
                if (item.type=="CARD") {
                    const auto& card=data.cards.at(item.id);
                    category=card.rarity=="RARE"?1:0;
                    check(!card.keywordIds.empty() && !card.description.empty() && !card.assetId.empty(),
                          "Missing card data");
                    check(card.characterId=="common" || card.characterId==a.characterId ||
                          (duo && card.characterId==b.characterId),"Wrong role pool");
                }
                ++counts[category];
                const auto range=data.shop.prices[category];
                check(item.price>=range[0] && item.price<=range[1],"Price range");
            }
            check(counts[0]==5 && counts[1]==2,"Expected five common and two rare cards");
            for (int i=2;i<4;++i) check(counts[i]>=ranges[i][0] && counts[i]<=ranges[i][1],"Item count");
        }
    }
    check(totals[0]==std::set<std::size_t>{10,11,12} &&
          totals[1]==std::set<std::size_t>{12,13,14},"Missing inventory sizes");
    ShopSystem::Inventory stock{{"heal_potion","POTION",15},{"field_kit","RELIC",70}};
    a.relicIds={"field_kit+"};
    check(ShopSystem::check(a,stock,1)=="RELIC_ALREADY_OWNED" && ShopSystem::check(b,stock,1).empty(),"Personal filter");
    a.potionIds={"heal_potion","heal_potion","draw_potion"};
    check(ShopSystem::buy(a,stock,0)=="POTION_SLOTS_FULL" && !stock[0].sold && a.gold==500,"Full bag charged");
    a.potionIds.clear();
    for (int capacity : {-1, 0}) {
        a.potionCapacity = capacity;
        check(ShopSystem::buy(a,stock,0)=="POTION_SLOTS_FULL" && a.potionIds.empty() &&
              !stock[0].sold && a.gold==500,"Invalid capacity charged player");
    }
    a.potionCapacity = 3;
    a.gold=14;
    check(ShopSystem::buy(a,stock,0)=="NOT_ENOUGH_GOLD" && a.potionIds.empty(),"Overspend");
    a.gold=15;
    check(ShopSystem::buy(a,stock,0).empty() && a.potionIds.size()==1 && a.gold==0 &&
          ShopSystem::check(b,stock,0)=="SHOP_ITEM_SOLD" && stock.size()==2,"Slot changed");
    std::cout<<"1024 inventories verified, 7 cards each, solo 10-12 items, duo 12-14 items\n";
}

void effects() {
    {
        auto cfg=demoBattle(88,true);
        for (auto& p : cfg.players) {p.deck=std::vector<std::string>(12,"bulkhead"); p.draw=4; p.relics.clear();}
        BattleEngine engine;
        engine.initialize(cfg);
        const auto verify=[&] {
            const auto digest=engine.stateDigest();
            for (const auto& p : cfg.players) {
                const auto view=engine.snapshotFor(p.id);
                const auto own=std::find_if(view.players.begin(),view.players.end(),
                    [&](const PlayerView& row){return row.id==p.id;});
                check(view.selfDrawPile.size()==own->drawCount &&
                      view.selfDiscardPile.size()==own->discardCount,"Pile count mismatch");
                for (const auto* pile : {&view.selfDrawPile,&view.selfDiscardPile})
                    for (const auto& card : *pile)
                        check(card.ownerId==p.id && !card.playable && cardCatalog().count(card.definitionId),"Private pile projection");
            }
            const auto stranger=engine.snapshotFor(999);
            check(stranger.selfDrawPile.empty() && stranger.selfDiscardPile.empty() &&
                  engine.stateDigest()==digest,"Pile browsing changed state or leaked cards");
        };
        verify();
        for(int turn=0;turn<3;++turn) {
            for(const auto& p : cfg.players) {
                const auto hand=engine.snapshotFor(p.id).selfHand;
                check(engine.playCard({p.id,engine.snapshotFor(p.id).round,hand.front().instanceId,{}, {},engine.getRevision()}).success,"Pile play");
                verify();
                check(engine.endTurn({p.id,engine.snapshotFor(p.id).round,engine.getRevision()}).success,"Pile turn");
                verify();
            }
        }
    }
    auto config=demoBattle(88,true);
    config.enemies.resize(1);
    config.enemies.front().attacks={0};
    auto& p=config.players.front();
    p.hp=10;
    p.relics.clear();
    p.draw=1;
    for (const auto& [id,def]:gameplayData().potions) {
        p.potionIds={id};
        BattleEngine engine;
        engine.initialize(config);
        const auto before=engine.stateDigest();
        check(!engine.usePotion({2,1,0,0}).success && !engine.usePotion({1,1,1,0}).success &&
              engine.stateDigest()==before,"Invalid use mutated battle");
        const auto result=engine.usePotion({1,1,0,0});
        check(result.success && result.revision==1 && !engine.usePotion({1,1,0,0}).success,"Consumed twice");
        auto view=engine.snapshotFor(1);
        auto self=view.players.front();
        check(view.selfPotions.empty() && view.players[1].hp==config.players[1].hp &&
              engine.summary().players[0].potionIds.empty(),"Item not self-only");
        if (def.effect=="Block") check(self.block==12,"Block");
        if (def.effect=="Energy") check(self.energy==5,"Energy");
        if (def.effect=="Strength") check(self.statuses.at(EffectType::Strength)==2,"Strength");
        if (def.effect=="Dexterity") check(self.statuses.at(EffectType::Dexterity)==2,"Dexterity");
        if (def.effect=="Heal") check(self.hp==25,"Healing");
        if (def.effect=="Draw") check(view.selfHand.size()==4,"Draw");
        if (def.effect=="Regen") {
            for (int r=1;r<=4;++r) {
                check(engine.endTurn({1,r,engine.getRevision()}).success &&
                      engine.endTurn({2,r,engine.getRevision()}).success,"Regeneration turn");
                check(engine.snapshotFor(1).players[0].hp==10+std::min(r,3)*4,"Regen duration");
            }
        }
    }
    p.potionIds={"heal_potion","block_potion"};
    HostBattleSession host(config);
    PotionCommand use{2,1,0,0};
    auto first=host.submit(1,"once",use);
    check(first.reply.success && host.engine().snapshotFor(1).players[0].hp==25 &&
          host.engine().snapshotFor(2).selfPotions.empty(),"Forged identity");
    check(host.submit(1,"once",use).updates.empty() &&
          host.submit(1,"once",PotionCommand{1,1,1,0}).reply.errorCode=="REQUEST_ID_CONFLICT","Receipt cache");
    check(host.submit(1,"end",EndTurnCommand{1,1,1}).reply.success &&
          host.submit(1,"late",PotionCommand{1,1,0,2}).reply.errorCode=="TURN_ENDED","Late use");
    std::cout<<"Potion commands, identity and retransmission verified\n";
}

void drops() {
    for (const auto& character : {"engineer", "pathfinder"}) {
        for (unsigned seed=1; seed<=128; ++seed) {
            AdventureController run(seed);
            check(run.startAdventure(character) &&
                  run.selectMapNode(run.getSnapshot().availableNodeIds.front()), "Reward setup");
            const auto config=run.createBattleConfig();
            BattleSummary win{config.battleId,"",BattlePhase::Victory,1,{{1,20,0,0,0}}};
            check(run.completeBattle(win), "Reward victory");
            const auto reward=run.getReward();
            check(!reward.choices.empty(), "Empty card reward");
            for (const auto& id : reward.choices) {
                const auto& card=gameplayData().cards.at(id);
                check(card.characterId==character || card.characterId=="common", "Foreign character reward");
            }
            const auto& foreign=gameplayData().players[std::string(character)=="engineer" ? 1 : 0];
            for (const auto& [id,card] : gameplayData().cards)
                if (card.characterId==foreign.characterId)
                    check(!run.chooseCardReward(id), "Foreign reward accepted");
        }
    }
    bool fullBagVerified=false;
    int drops=0;
    for (unsigned seed=1;seed<=128;++seed) {
        AdventureController game(seed);
        check(game.startAdventure("engineer") && game.selectMapNode(game.getSnapshot().availableNodeIds.front()),"Start");
        auto battle=game.createBattleConfig();
        auto other=game;
        BattleSummary win{battle.battleId,"",BattlePhase::Victory,1,{{1,20,0,0,0}}};
        check(game.completeBattle(win) && other.completeBattle(win) &&
              game.getPotionReward().potionId==other.getPotionReward().potionId,"Drop mismatch");
        if (!game.getPotionReward().present) continue;
        ++drops;
        auto cardFirst = game;
        const auto chosen = cardFirst.getReward().choices.front();
        const auto drop = cardFirst.getPotionReward().potionId;
        check(cardFirst.chooseCardReward(chosen) && cardFirst.getSnapshot().phase == "POTION_REWARD" &&
              cardFirst.claimPotionReward() == "OK" && cardFirst.getSnapshot().phase == "MAP" &&
              cardFirst.getSnapshot().masterDeck.back() == chosen &&
              cardFirst.getSnapshot().potionIds == std::vector<std::string>{drop} &&
              !cardFirst.getPotionReward().present, "Card-first potion claim lost a reward");
        if (!fullBagVerified) {
            auto run=game;
            for (int step=0; step<AdventureController::FinalFloor*4 && !run.isFinished(); ++step) {
                const auto s=run.getSnapshot();
                if (s.phase=="MAP") run.selectMapNode(s.availableNodeIds.front());
                else if (s.phase=="BATTLE") {
                    auto cfg=run.createBattleConfig();
                    BattleSummary victory{cfg.battleId,"",BattlePhase::Victory,1,{{1,20,0,0,0}}};
                    victory.players.front().potionIds=s.potionIds;
                    check(run.completeBattle(victory),"Simulated victory rejected");
                } else if (s.phase=="REST") run.rest();
                else if (s.phase=="SHOP") run.leaveShop();
                else if (s.phase=="TREASURE") run.claimTreasure();
                else if (s.phase=="POTION_REWARD") {
                    if (run.claimPotionReward()=="OK") continue;
                    auto skip=run;
                    check(skip.skipPotionReward() && skip.getSnapshot().phase=="MAP" &&
                          skip.getSnapshot().potionIds==s.potionIds,"Full-bag skip changed bag");
                    auto expected=s.potionIds;
                    expected.at(1)=s.potionReward;
                    check(run.replacePotionReward(expected.size())=="INVALID_POTION_SLOT" &&
                          run.replacePotionReward(1)=="OK" && run.getSnapshot().potionIds==expected &&
                          run.getSnapshot().phase=="MAP" && run.replacePotionReward(1)=="NO_POTION_REWARD",
                          "Full-bag replacement did not resolve exactly once");
                    fullBagVerified=true;
                    break;
                } else check(run.skipReward(),"Unexpected reward phase");
            }
        }
        check(game.skipReward() && game.getSnapshot().phase=="POTION_REWARD" &&
              game.claimPotionReward()=="OK" && game.claimPotionReward()=="NO_POTION_REWARD" &&
              game.getSnapshot().phase=="MAP" && game.discardPotion(0) && !game.discardPotion(0),"Reward order");
        check(other.claimPotionReward()=="OK" && other.chooseCardReward(chosen) &&
              other.getSnapshot().potionIds == cardFirst.getSnapshot().potionIds &&
              other.getSnapshot().masterDeck == cardFirst.getSnapshot().masterDeck, "Potion before card");
    }
    check(drops>0 && drops<128,"Constant drops");
    check(fullBagVerified,"No full-bag replacement tested");
    std::cout<<drops<<" potion drops in 128 seeded first rooms\n";
}
}
int main() try {
    for (const auto& [id, base] : gameplayData().cards) {
        if (id.back() == '+') continue;
        const auto& catalog = cardCatalog();
        auto upgraded = catalog.find(id + "+");
        check(upgraded != catalog.end(), "Hand lookup lost an upgraded card");
        check(upgraded->second.target == base.target && upgraded->second.cost == base.cost,
              "Upgrade changed targeting or cost");
    }
    inventories();
    check(hasCardUpgrade("arc_pulse") && !hasCardUpgrade("arc_pulse+") &&
          !hasCardUpgrade("acid_circuit") && !hasCardUpgrade("pressure_ram") &&
          !hasCardUpgrade("missing"), "Forge accepted a cosmetic or unknown upgrade");
    {
        auto cfg=demoBattle(55,false);
        cfg.enemies=gameplayData().encounters.at("scrap-crossing");
        auto& enemy=cfg.enemies.front();
        enemy.attacks={1,1,7};
        enemy.strengthenAt=0;
        enemy.weakenAt=1;
        enemy.doubleHitAt=-1;
        const auto actor=cfg.players.front().id;
        BattleEngine engine;
        engine.initialize(cfg);
        auto view=engine.snapshotFor(actor);
        const auto hp=view.players.front().hp;
        check(view.enemies.front().intent->type=="BUFF" && engine.endTurn({actor,1,0}).success,"Strength intent");
        view=engine.snapshotFor(actor);
        check(view.players.front().hp==hp && view.enemies.front().statuses.at(EffectType::Strength)==2 &&
              view.enemies.front().intent->type=="DEBUFF" && engine.endTurn({actor,2,1}).success,"Strength resolution");
        view=engine.snapshotFor(actor);
        check(view.players.front().hp==hp && view.players.front().statuses.at(EffectType::Weak)==1 &&
              view.enemies.front().intent->damage==9,"Weakness or strengthened attack preview");
    }
    {
        auto cfg=demoBattle(55,false);
        cfg.enemies.resize(1);
        auto& enemy=cfg.enemies.front();
        enemy.attacks={6,8};
        enemy.defendAt=0;
        enemy.doubleHitAt=1;
        cfg.players.front().relics.clear();
        const auto actor=cfg.players.front().id;
        BattleEngine engine;
        engine.initialize(cfg);
        auto view=engine.snapshotFor(actor);
        check(view.enemies.front().intent->type=="BLOCK" && view.enemies.front().intent->block==6,
              "Defense was not announced");
        const int hp=view.players.front().hp;
        check(engine.endTurn({actor,1,0}).success,"Defense turn failed");
        view=engine.snapshotFor(actor);
        check(view.players.front().hp==hp && view.enemies.front().block==6 &&
              view.enemies.front().intent->hitCount==2 && view.enemies.front().intent->damage==4,
              "Defense or multi-hit preview disagreed");
        auto result=engine.endTurn({actor,2,1});
        check(result.success && hp-engine.snapshotFor(actor).players.front().hp==8 &&
              std::count_if(result.events.begin(),result.events.end(),[](const auto& event){
                  return event.type=="DAMAGE_DEALT"; })==2,"Announced hits did not resolve");
    }
    auto config = demoBattle(88, false);
    auto& player = config.players.front();
    player.deck = {"recycle", "arc_pulse"};
    player.draw = 2;
    BattleEngine recycle;
    recycle.initialize(config);
    const auto initial = recycle.snapshotFor(player.id);
    const auto pick = std::find_if(initial.selfHand.begin(), initial.selfHand.end(),
        [](const auto& card) { return card.definitionId == "recycle"; });
    check(pick != initial.selfHand.end(),"Recycle not drawn");
    auto other = initial.selfHand.at(pick == initial.selfHand.begin() ? 1 : 0).instanceId;
    PlayCardCommand play{player.id,1,pick->instanceId,{},{},0};
    check(recycle.playCard(play).errorCode=="INVALID_CHOICE" && recycle.getRevision()==0,
          "Missing discard consumed recycle");
    play.discardChoices={other};
    const auto resolved = recycle.playCard(play);
    check(resolved.success && std::any_of(resolved.events.begin(),resolved.events.end(),
        [&](const auto& e) { return e.type=="CARD_DISCARDED" && e.cards==play.discardChoices; }),
        "Recycle ignored selected card instance");
    player.deck = {"arc_pulse+"};
    player.relics.clear();
    config.cards.emplace("arc_pulse+", cardCatalog().at("arc_pulse+"));
    BattleEngine battle;
    battle.initialize(config);
    const auto before = battle.snapshotFor(player.id);
    const auto& card = before.selfHand.at(0);
    const auto& enemy = before.enemies.at(0);
    check(card.upgraded && card.playable &&
          battle.playCard({player.id,1,card.instanceId,{enemy.id},{},0}).success &&
          enemy.hp - battle.snapshotFor(player.id).enemies.front().hp == 8,
          "Upgraded arc pulse should be drawn, playable and deal 8 damage");
    effects();
    drops();
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
