#include "core/NetworkBattleBackend.h"
#include "core/GameplaySeed.h"
#include "application/RemoteBattleGateway.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using Json = nlohmann::json;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

// Replace only the TCP transport. Both the gateway and authoritative Core are real.
void potionRoundTrip(NetworkBattleBackend& game, const std::string& battleId, bool discard) {
    std::string request;
    Json payload;
    RemoteBattleGateway remote([&, serial=0](std::string type, Json body) mutable {
        request = std::move(type);
        payload = std::move(body);
        return std::to_string(++serial);
    });
    IBattleGateway& gateway = remote;
    int replies=0, updates=0;
    CommandResponse response{};
    BattleSnapshot latest{};
    std::string effect;
    gateway.setResultHandler([&](const auto& r) { ++replies; response=r; });
    gateway.setUpdateHandler([&](Revision, const auto& s, const auto& events, auto) {
        ++updates;
        latest=s;
        if (!events.empty()) effect=events.front().type;
    });
    auto publish = [&](const char* type, Revision revision) {
        auto view=game.view(1);
        remote.receive({{"type",type},{"battleId",battleId},{"payload",{
            {"snapshot",view.snapshot},{"events",view.events},{"lastEventId",view.lastEventId},{"revision",revision}}}});
        remote.pumpCallbacks();
    };
    const Json noise={{"type","COMMAND_RES"},{"requestId","unrelated"},{"payload",Json::object()}};
    for (int i=0; i<513; ++i) remote.receive(noise);
    publish("BATTLE_START",0);
    const auto count=latest.selfPotions.size();
    require(count && updates==1,"Initial remote potion snapshot missing");
    gateway.requestSnapshot();
    const auto id=gateway.usePotion({999,1,0,0,discard});
    require(id=="3" && request==(discard?"DISCARD_POTION_REQ":"USE_POTION_REQ") &&
            payload==Json{{"round",1},{"index",0},{"expectedRevision",0}},"Invalid remote potion request");
    const auto result=game.applyPotion(1,battleId,payload.at("round"),payload.at("expectedRevision"),
                                       payload.at("index"),request=="DISCARD_POTION_REQ");
    const Json reply={{"type","COMMAND_RES"},{"battleId",battleId},{"requestId",id},{"payload",{
        {"ok",result.errorCode=="OK"},{"errorCode",result.errorCode},{"message",""},{"revision",result.revision}}}};
    auto malformed=reply;
    malformed["payload"].erase("ok");
    remote.receive(malformed);
    remote.pumpCallbacks();
    require(response.requestId==id && response.errorCode=="INVALID_MESSAGE","Malformed receipt lost its request ID");
    replies=0;
    for (int i=0; i<513; ++i) remote.receive(noise);
    remote.receive(reply);
    remote.receive(reply);
    require(!replies,"Potion callback dispatched on receive");
    publish("BATTLE_UPDATE",result.revision);
    require(replies==1 && response.success && response.requestId==id && updates==2 &&
            latest.selfPotions.size()+1==count && effect==(discard?"POTION_DISCARDED":"POTION_USED"),
            "Remote potion response/update mismatch");
    int finishes=0;
    gateway.setFinishHandler([&](const auto&) { ++finishes; });
    remote.receive({{"type","BATTLE_END"},{"battleId",battleId},{"payload",{
        {"revision",result.revision},{"reason","PLAYER_LEFT"},{"result","ABORTED"},
        {"totalRounds",1},{"durationMs",0},{"players",Json::array()}}}});
    for (int i=0; i<513; ++i) remote.receive(noise);
    remote.pumpCallbacks();
    require(finishes==1,"Overflow lost battle summary");
}

void winBattle(NetworkBattleBackend& game, std::uint64_t revision=0) {
    for (int round = 1; round <= 15; ++round) {
        for (const auto actor : {1u, 2u}) {
            for (int step = 0; step < 4; ++step) {
                const auto view = game.view(actor);
                const auto& snapshot = view.snapshot;
                const auto& player = snapshot.at("players").at(actor - 1);
                if (!player.at("alive").get<bool>()) break;
                BattleAction action;
                action.round = round;
                action.expectedRevision = revision;
                const auto& hand = snapshot.at("selfHand");
                const auto card = std::find_if(hand.begin(), hand.end(), [](const auto& c) {
                    return c.at("definitionId") == "arc_pulse" && c.at("playable") == true;
                });
                if (card != hand.end() && step < 3) {
                    const auto& enemies = snapshot.at("enemies");
                    const auto enemy = std::find_if(enemies.begin(), enemies.end(), [](const auto& e) {
                        return e.at("alive") == true;
                    });
                    require(enemy != enemies.end(), "No living enemy before terminal summary");
                    action.kind = BattleAction::Kind::PlayCard;
                    action.cardInstanceId = card->at("instanceId");
                    action.targetIds = {enemy->at("entityId")};
                }
                const auto result = game.apply(actor, action);
                require(result.errorCode == "OK", "Simulated battle command rejected");
                revision = result.revision;
                if (result.summary.is_object()) {
                    require(result.summary.at("result") == "VICTORY", "Simulated chapter battle was lost");
                    return;
                }
                if (action.kind == BattleAction::Kind::EndTurn) break;
            }
        }
    }
    throw std::runtime_error("Simulated chapter battle did not finish");
}
}

int main() {
    try {
        const auto base = std::filesystem::current_path();
        const auto work = base /
            ("OfflineChapterTest-" + std::to_string(newGameplaySeed()));
        require(std::filesystem::create_directory(work), "Isolated history directory");
        const auto directory = work / "history" / "cooperative";
        NetworkBattleBackend game(55, directory);
        const std::vector<RoomMemberSnapshot> members{
            {1, "Host", "ironclad", true, true}, {2, "Guest", "ironclad", true, true}};
        const std::string runId = "offline-chapter";
        require(game.chapterCommand("START_CHAPTER_REQ", runId, 1, Json::object(), members).errorCode == "OK",
                "Could not start offline chapter");
        int battles = 0, potions = 0, shops = 0;
        for (int floor = 1; floor <= AdventureController::FinalFloor; ++floor) {
            const auto state = game.chapterView(1);
            const auto room = game.chapterCommand("CHAPTER_SELECT_NODE_REQ", runId, 1,
                {{"nodeId", state.at("availableNodeIds").front()}, {"expectedRevision", state.at("revision")}}, members);
            require(room.errorCode == "OK", "Could not advance offline chapter");
            if (!room.battleId.empty()) {
                if (!game.view(1).snapshot.at("potionIds").empty()) {
                    require(game.applyPotion(1,"wrong",1,0,0,false).errorCode=="STALE_STATE","Old battle accepted");
                    potionRoundTrip(game,room.battleId,potions==1);
                    require(game.applyPotion(1,room.battleId,1,0,0,false).errorCode=="STALE_STATE","Repeated potion");
                    ++potions;
                    winBattle(game,1);
                } else winBattle(game);
                ++battles;
            }
            if (game.chapterView(1).at("phase") == "VICTORY") break;
            if (game.chapterView(1).at("phase")=="SHOP") {
                ++shops;
                const auto command=[&](int actor,const char* name) {
                    const auto s=game.chapterView(actor).at("shopView");
                    return game.chapterCommand("CHAPTER_ACTION_REQ",runId,actor,{{"action",name},
                        {"index",0},{"id",s.at("shopId")},{"expectedRevision",s.at("revision")}},members).errorCode;
                };
                const auto before=game.chapterView(1);
                require(game.chapterCommand("CHAPTER_ACTION_REQ",runId,1,
                    {{"action","SELECT_SHOP_ITEM"},{"expectedRevision",before.at("revision")}},members).errorCode=="INVALID_SHOP_SLOT" &&
                    game.chapterView(1)==before,"Missing slot purchased first item");
                require(command(1,"SELECT_SHOP_ITEM")=="OK" && command(2,"SELECT_SHOP_ITEM")=="OK" &&
                    game.chapterView(1)["shopView"]["lastResolution"]=="SAME_SHOP_ITEM","Same item conflict");
                const auto guest = game.chapterView(2);
                const auto price = guest.at("shop").at(0).at("price").get<int>();
                require(command(2,"SUBMIT_SHOP_PURCHASE")=="OK" &&
                    game.chapterView(1)["shop"][0]["sold"]==true &&
                    game.chapterView(2)["gold"]==guest.at("gold").get<int>()-price &&
                    game.chapterView(1)["gold"]==before.at("gold"), "Independent purchase failed");
                const auto after = game.chapterView(1);
                require(command(1,"SUBMIT_SHOP_PURCHASE")=="SHOP_ITEM_SOLD" &&
                    game.chapterView(1)==after, "Sold item charged twice");
            }
            for (const auto actor : {1u, 2u}) {
                const auto rewards=game.chapterView(actor);
                if (rewards.at("potionReward").at("present").get<bool>()) {
                    const auto partner = actor == 1 ? 2u : 1u;
                    const auto partnerBag = game.chapterView(partner).at("potionIds");
                    auto expected = rewards.at("potionIds");
                    if (rewards.at("potionSlotsFree").get<int>() > 0)
                        expected.push_back(rewards.at("potionReward").at("potionId"));
                    const auto action=rewards.at("potionSlotsFree").get<int>()?"CLAIM_POTION_REWARD":"SKIP_POTION_REWARD";
                    require(game.chapterCommand("CHAPTER_ACTION_REQ",runId,actor,
                        {{"action",action},{"expectedRevision",rewards.at("revision")}},members).errorCode=="OK","Potion decision");
                    const auto updated = game.chapterView(actor);
                    require(updated.at("potionIds") == expected && !updated.at("potionReward").at("present").get<bool>() &&
                            updated.at("phase") == rewards.at("phase") && game.chapterView(partner).at("potionIds") == partnerBag,
                            "Potion decision changed partner bag or skipped an unclaimed reward");
                }
                const auto own = game.chapterView(actor);
                const auto phase = own.at("phase").get<std::string>();
                Json payload{{"expectedRevision", own.at("revision")}};
                if (phase == "REST") {
                    for (const char* action : {"UPGRADE_CARD", "REMOVE_CARD"}) {
                        payload["action"] = action;
                        require(game.chapterCommand("CHAPTER_ACTION_REQ",runId,actor,payload,members).errorCode
                                == "INVALID_PARAMETER" && game.chapterView(actor)==own,
                                "Rest action without a selected card changed the chapter");
                    }
                    payload["action"] = "REST";
                }
                else if (phase == "SHOP") payload["action"] = "LEAVE_SHOP";
                else if (actor == 2 && floor == 1 && phase == "REWARD") {
                    payload["action"] = "CHOOSE_CARD";
                    payload["id"] = own.at("cardRewards").front();
                } else payload["action"] = "SKIP_REWARD";
                require(game.chapterCommand("CHAPTER_ACTION_REQ", runId, actor, payload, members).errorCode == "OK",
                        "Could not complete offline chapter room");
            }
        }
        const auto history = cardgame::replay::CooperativeHistory(directory);
        const auto entries = history.list();
        require(battles > 1 && game.chapterView(2).at("phase") == "VICTORY" &&
                entries.size() == 1 && entries.front().at("floor") == AdventureController::FinalFloor &&
                !game.savedChapterId().empty(), "Offline run did not reach the boss or save");
        std::cout<<"Shops "<<shops<<", potions "<<potions<<std::endl;
        require(shops && potions>=2,"Offline replay did not exercise shop and potion");
        int battleFrames = 0;
        history.play(game.savedChapterId(), 2, [&](const Json& progress, const Json& battle, const Json&) {
            require(progress.at("selfPlayerId") == 2, "Wrong replay perspective");
            if (battle.is_object()) ++battleFrames;
        });
        require(battleFrames > battles, "Playback omitted battle actions");
        std::filesystem::current_path(work);
        const auto run = frontend::ui::runtime::loadHistory(frontend::ui::runtime::listHistory().at(0));
        std::filesystem::current_path(base);
        require(run->rooms.size() == AdventureController::FinalFloor, "Missing visited rooms");
        std::size_t count = 0;
        bool marked = false, sold = false;
        for (const auto& room : run->rooms) for (const auto& step : room.steps) {
            ++count;
            require(step.views.size() == 2 && !step.caption.empty(), "Unpaired replay step");
            const auto& frame = step.views.front();
            if (frame.state.phase == "SHOP") {
                if (!frame.shop.empty() && frame.shop.front().sold) sold = true;
                for (const auto& choice : frame.selections) if (choice.choice == "BUY") marked = true;
            }
        }
        require(count == entries.front().at("actions") && marked && sold, "Lost shop selections or actions");
        const auto entry = directory / game.savedChapterId();
        std::filesystem::remove(entry / "entry.json");
        std::filesystem::remove(entry / "run.json");
        std::filesystem::remove(entry);
        std::filesystem::remove(directory);
        std::filesystem::remove(work / "history");
        std::filesystem::remove(work);
        std::cout << "PASS: offline chapter, " << battles << " battles and validated replay\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
