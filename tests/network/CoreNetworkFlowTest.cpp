#include "network/NetworkBattleGateway.h"
#include "network/NetworkClient.h"
#include "network/NetworkHost.h"
#include "core/NetworkBattleBackend.h"
#include "core/GameplaySeed.h"
#include "core/GameplayData.h"
#include <fstream>
#include "application/RemoteBattleGateway.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using Json = nlohmann::json;
using namespace std::chrono_literals;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class FixtureBattle final : public BattleBackend
{
public:
    BattleBackendResult start(const std::string&, const std::string& encounter,
                              const std::vector<RoomMemberSnapshot>& players) override
    {
        require(players.size() == 2, "Battle did not receive two players");
        require(players[0].ready && players[1].ready, "Battle received unready players");
        if (encounter != "fixture") {
            return {"INVALID_ENCOUNTER", "Unknown test encounter"};
        }
        revision = 0;
        return {};
    }

    BattleBackendResult apply(std::uint32_t playerId, const BattleAction& action) override
    {
        require(playerId == 2, "Battle action did not use the joined player's real ID");
        ++revision;
        BattleBackendResult result{"OK", "", revision};
        if (action.kind == BattleAction::Kind::EndTurn) {
            result.summary = {{"result", "VICTORY"}, {"reason", "ALL_ENEMIES_DEAD"},
                              {"totalRounds", 1}, {"durationMs", 25}, {"players", Json::array()}};
        }
        return result;
    }

    BattleView view(std::uint32_t playerId) const override
    {
        auto events = Json::array();
        if (revision > 0) {
            events.push_back({{"eventId", revision}, {"type", "FIXTURE"}});
        }
        return {{{"viewer", playerId}, {"privateCard", "card-" + std::to_string(playerId)}},
                events, revision};
    }

    BattleBackendResult abort(const std::string& reason) override
    {
        return {"OK", "", ++revision, {{"reason", reason}, {"result", "ABORTED"},
                                      {"totalRounds", 1}, {"durationMs", 25}, {"players", Json::array()}}};
    }

    std::uint64_t revision = 0;
};

const Json* find(const std::vector<Json>& messages, const std::string& type,
                 const std::string& requestId = {})
{
    for (auto message = messages.rbegin(); message != messages.rend(); ++message) {
        if (message->at("type") == type &&
            (requestId.empty() || message->value("requestId", std::string{}) == requestId)) {
            return &*message;
        }
    }
    return nullptr;
}

bool publishedToBoth(const std::vector<Json>& host, const std::vector<Json>& guest,
                     const std::string& battleId, std::uint64_t revision) {
    bool terminal=false;
    for (const auto* log : {&host,&guest}) {
        const auto* packet=find(*log, revision?"BATTLE_UPDATE":"BATTLE_START");
        if (!packet || packet->at("battleId")!=battleId ||
            packet->at("payload").at("revision")<revision) return false;
        const auto& phase=packet->at("payload").at("snapshot").at("phase");
        if (phase=="VICTORY" || phase=="DEFEAT" || phase=="ABORTED") terminal=true;
    }
    if (!terminal) return true;
    const auto* end=find(guest,"BATTLE_END");
    return end && end->at("battleId")==battleId;
}

void verifyDelayedTurn() {
    RoomSession room("room","Test","Host","content");
    NetworkBattleBackend core(55);
    HostCommandDispatcher dispatcher(room,&core);
    int serial=0;
    auto send=[&](bool guest, const char* type, Json payload) {
        Json cmd={{"type",type},{"v",1},{"requestId",std::to_string(++serial)},{"roomId","room"},
                  {"battleId",dispatcher.activeBattleId()},{"payload",payload}};
        return guest ? dispatcher.dispatch(1,cmd.dump()) : dispatcher.dispatchLocal(cmd.dump());
    };
    require(send(true,"JOIN_REQ",{{"nickname","Guest"},{"contentVersion","content"}}).roomChanged,"join");
    Json replayJoin = {{"type","JOIN_REQ"},{"v",ProtocolVersion+1},{"requestId","1"},
        {"roomId","room"},{"battleId",dispatcher.activeBattleId()},
        {"payload",{{"nickname","Guest"},{"contentVersion","content"}}}};
    auto incompatible = dispatcher.dispatch(1,replayJoin.dump());
    require(Json::parse(incompatible.response).at("payload").at("errorCode")=="VERSION_MISMATCH" &&
            !incompatible.roomChanged,"Cached join bypassed protocol version check");
    for (bool guest:{false,true}) {
        require(send(guest,"SELECT_CHARACTER_REQ",{{"characterId","ironclad"}}).roomChanged,"select");
        require(send(guest,"READY_REQ",{{"ready",true}}).roomChanged,"ready");
    }
    send(false,"START_CHAPTER_REQ",{{"expectedRoomRevision",room.snapshot().roomRevision}});
    const auto node=core.chapterView(1).at("availableNodeIds").front();
    auto start=send(false,"CHAPTER_SELECT_NODE_REQ",{{"expectedRevision",0},{"nodeId",node}});
    const auto battle=dispatcher.activeBattleId();
    std::vector<Json> host,guest;
    for(const auto& p:start.publications) (p.recipient?guest:host).push_back(Json::parse(p.message));
    require(publishedToBoth(host,guest,battle,0),"start missing");
    for (const char* command : {"USE_POTION_REQ", "DISCARD_POTION_REQ"}) {
        auto denied = send(true, command, {{"round",1},{"expectedRevision",0},{"index",999}});
        require(Json::parse(denied.response)["payload"]["errorCode"]=="INVALID_POTION_SLOT" &&
                denied.publications.empty(),"Potion routing or rejection changed battle");
    }
    auto turn=send(false,"END_TURN_REQ",{{"round",1},{"expectedRevision",0}});
    for(const auto& p:turn.publications) if(!p.recipient) host.push_back(Json::parse(p.message));
    require(!publishedToBoth(host,guest,battle,1),"Accepted stale peer view");
    auto early=send(true,"END_TURN_REQ",{{"round",1},{"expectedRevision",0}});
    require(Json::parse(early.response)["payload"]["errorCode"]=="STALE_STATE","Expected stale turn");
    for(const auto& p:turn.publications) if(p.recipient) guest.push_back(Json::parse(p.message));
    require(publishedToBoth(host,guest,battle,1),"Missing updated guest view");
    auto retry=send(true,"END_TURN_REQ",{{"round",1},{"expectedRevision",1}});
    require(Json::parse(retry.response)["payload"]["ok"]==true && core.view(1).snapshot.at("round")==2,
            "Synchronized turn did not advance");
    std::cout<<"PASS: delayed update, stale rejection, synchronized end turn without TCP\\n";
}

template<class Predicate>
void waitFor(asio::io_context& io, Predicate complete, const char* description,
             std::chrono::seconds duration = 3s)
{
    const auto timeout = std::chrono::steady_clock::now() + duration;
    while (!complete() && std::chrono::steady_clock::now() < timeout) {
        io.restart();
        io.run_for(10ms);
    }
    require(complete(), description);
}

const Json& reply(asio::io_context& io, const std::vector<Json>& messages,
                  const std::string& id, const std::string& type = "COMMAND_RES")
{
    waitFor(io, [&] { return find(messages, type, id) != nullptr; }, "Response did not arrive");
    return find(messages, type, id)->at("payload");
}

void verifyDispatcher()
{
    RoomSession room("room", "Test room", "Host", "content");
    HostCommandDispatcher dispatcher(room);
    const auto join = R"({"v":1,"type":"JOIN_REQ","requestId":"one","payload":{"nickname":"Guest","contentVersion":"content"}})";
    require(dispatcher.dispatch(1, join).roomChanged, "Join should change room");
    require(!dispatcher.dispatch(1, join).roomChanged, "Duplicate join changed room");
    const auto conflict = R"({"v":1,"type":"JOIN_REQ","requestId":"one","payload":{"nickname":"Other","contentVersion":"content"}})";
    require(Json::parse(dispatcher.dispatch(1, conflict).response)["payload"]["errorCode"] ==
        "REQUEST_ID_CONFLICT", "Conflicting request ID was accepted");
    const auto select = R"({"v":1,"type":"SELECT_CHARACTER_REQ","requestId":"two","roomId":"room","payload":{"characterId":"silent"}})";
    require(Json::parse(dispatcher.dispatch(2, select).response)["payload"]["errorCode"] ==
        "UNAUTHORIZED", "Unjoined connection changed a character");
    require(dispatcher.dispatch(1, select).roomChanged, "Joined player could not select");
    require(!dispatcher.dispatch(1, select).roomChanged && room.snapshot().roomRevision == 3,
        "Replayed request changed room revision");
    const auto ping = R"({"v":1,"type":"PING","requestId":"ping","payload":{"timestamp":1234}})";
    const auto pong = Json::parse(dispatcher.dispatch(1, ping).response);
    require(pong["type"] == "PONG" && pong["payload"]["timestamp"] == 1234, "PONG did not echo PING");
}

enum class Flow { Finish, GuestDisconnect, HostClose };

void verifyNetwork(Flow flow, bool useCore = false, bool chapter = false, bool finishChapter = false)
{
    asio::io_context io;
    std::vector<Json> hostMessages;
    std::vector<Json> guestMessages;
    auto battle = std::make_shared<FixtureBattle>();
    std::shared_ptr<BattleBackend> backend = battle;
    const auto historyPath = std::filesystem::current_path() / ("CooperativeHistoryTest-" + std::to_string(newGameplaySeed()));
    if (useCore) backend = chapter ? std::make_shared<NetworkBattleBackend>(55, historyPath)
                                   : std::make_shared<NetworkBattleBackend>(55);
    const std::string encounter = useCore ? "relay-yard" : "fixture";
    auto host = std::make_shared<NetworkHost>(
        io, RoomSession("room", "Test room", "Host", "content"),
        [&](std::string text) { hostMessages.push_back(Json::parse(text)); }, backend);
    std::shared_ptr<RemoteBattleGateway> remoteGateway;
    auto guest = std::make_shared<NetworkClient>(io, [&](Json message) {
        if (remoteGateway) remoteGateway->receive(message);
        guestMessages.push_back(std::move(message));
    });
    if (useCore) remoteGateway = std::make_shared<RemoteBattleGateway>(
        [&](std::string type, Json payload) { return guest->submit(std::move(type), std::move(payload)); });

    const auto endpoint = host->listen({asio::ip::address_v4::loopback(), 0});
    const auto rejected = guest->join(endpoint, "Guest", "different-content");
    require(reply(io, guestMessages, rejected, "JOIN_RES").at("errorCode") ==
        "CONTENT_VERSION_MISMATCH", "Guest with incompatible content could join");
    const auto joinId = guest->join(endpoint, "Guest", "content");
    require(reply(io, guestMessages, joinId, "JOIN_RES").at("ok"), "Guest could not join");
    require(find(guestMessages, "ROOM_STATE")->at("payload").at("members").size() == 2,
        "Guest did not receive the joined room snapshot");
    require(reply(io, guestMessages, guest->ready(true)).at("errorCode") == "INVALID_PARAMETER",
        "Ready was accepted without a character");
    require(reply(io, guestMessages, guest->selectCharacter("silent")).at("ok"), "Guest select failed");
    const auto readyReply = reply(io, guestMessages, guest->ready(true));
    const auto readyRevision = readyReply.at("roomRevision");
    require(find(guestMessages, "ROOM_STATE")->at("payload")["members"][1]["ready"],
        "Ready flag was not published");
    require(reply(io, guestMessages, guest->selectCharacter("silent")).at("roomRevision") ==
        readyRevision, "Selecting the same character changed room revision");
    require(reply(io, guestMessages, guest->selectCharacter("ironclad")).at("ok"),
        "Switch character failed");
    require(!find(guestMessages, "ROOM_STATE")->at("payload")["members"][1]["ready"],
        "Switching character did not clear readiness");
    require(reply(io, guestMessages, guest->ready(true)).at("ok"), "Guest ready failed");
    require(reply(io, hostMessages, host->request("SELECT_CHARACTER_REQ", {{"characterId", "ironclad"}})).at("ok"),
        "Host select failed");
    const auto hostReady = reply(io, hostMessages, host->request("READY_REQ", {{"ready", true}}));
    const auto expectedRoomRevision = hostReady.at("roomRevision").get<std::uint64_t>();
    NetworkBattleGateway hostGateway([&](std::string type, Json payload) {
        return host->request(std::move(type), std::move(payload));
    });
    NetworkBattleGateway guestGateway([&](std::string type, Json payload) {
        return guest->submit(std::move(type), std::move(payload));
    });
    if (chapter) {
        const auto state = [&](const auto& messages) { return find(messages, "CHAPTER_STATE")->at("payload"); };
        require(reply(io, hostMessages, hostGateway.startChapter(expectedRoomRevision)).at("ok"),
                "Host could not start chapter");
        waitFor(io, [&] { return find(guestMessages, "CHAPTER_STATE"); }, "Guest did not receive chapter");
        const auto initial = state(guestMessages);
        require(initial["map"] == state(hostMessages)["map"] && initial["selfPlayerId"] == 2,
                "Guest did not receive its own chapter view");
        // The rightmost route at seed 55 gives the host a first-battle potion drop.
        const auto first = initial["availableNodeIds"].back().get<int>();
        require(reply(io, guestMessages, guestGateway.selectChapterNode(first, 0))["errorCode"] == "NOT_HOST",
                "Guest could choose the route");
        require(reply(io, hostMessages, hostGateway.selectChapterNode(first, 0)).at("ok"),
                "Host could not open the first battle");
        waitFor(io, [&] { return find(guestMessages, "BATTLE_START"); }, "First chapter battle did not start");
        const auto firstBattle = find(guestMessages, "BATTLE_START")->at("battleId").get<std::string>();
        require(state(hostMessages)["battleId"] == firstBattle &&
                state(guestMessages)["battleId"] == firstBattle &&
                state(guestMessages)["phase"] == "BATTLE",
                "The chapter update did not identify the guest's active battle");
        const auto guestRecovery = reply(io, guestMessages, guestGateway.requestChapterSnapshot());
        require(guestRecovery.at("ok") && guestRecovery.at("chapter").at("battleId") == firstBattle &&
                guestRecovery.at("chapter").at("selfPlayerId") == 2,
                "Chapter recovery did not identify the active battle for the guest");
        require(reply(io, guestMessages, guestGateway.usePotion(1, 0, 0))["errorCode"] == "INVALID_POTION_SLOT",
                "Guest potion request did not reach the Core");
        require(reply(io, hostMessages, hostGateway.usePotion(1, 0, 0, true))["errorCode"] == "INVALID_POTION_SLOT",
                "Host discard request did not reach the Core");
        std::vector<double> actionMs;
        const auto winBattle = [&](const std::string& battleId) {
            const auto ended = [&] {
                const auto* message = find(guestMessages, "BATTLE_END");
                const auto* hostEnd = find(hostMessages, "BATTLE_END");
                return (message && message->at("battleId") == battleId) ||
                       (hostEnd && hostEnd->at("battleId") == battleId);
            };
            // A receipt can arrive before the peer sees its next private snapshot.
            const auto synchronized = [&](std::uint64_t revision) {
                return publishedToBoth(hostMessages,guestMessages,battleId,revision);
            };
            waitFor(io,[&]{return synchronized(0);},"Missing peer battle start");
            for (int round = 1; round <= 15 && !ended(); ++round) {
                for (int actor = 1; actor <= 2 && !ended(); ++actor) {
                    const auto& messages = actor == 1 ? hostMessages : guestMessages;
                    auto& gateway = actor == 1 ? hostGateway : guestGateway;
                    const auto current = [&]() {
                        const auto* packet = find(messages, "BATTLE_UPDATE");
                        if (packet && packet->at("battleId") != battleId) packet = nullptr;
                        return (packet ? packet : find(messages, "BATTLE_START"))->at("payload");
                    };
                    for (int use = 0; use < 3 && !ended(); ++use) {
                        const auto view = current();
                        const auto& snapshot = view.at("snapshot");
                        if (!snapshot.at("players")[actor - 1].at("alive").get<bool>()) break;
                        const auto& hand = snapshot.at("selfHand");
                        const auto& enemies = snapshot.at("enemies");
                        const auto card = std::find_if(hand.begin(), hand.end(), [](const Json& c) {
                            return c["playable"] == true &&
                                (c["definitionId"] == "arc_pulse" || c["definitionId"] == "arc_pulse+");
                        });
                        const auto target = std::find_if(enemies.begin(), enemies.end(), [](const Json& e) {
                            return e["alive"].get<bool>();
                        });
                        if (card == hand.end() || target == enemies.end()) break;
                        BattleAction action{BattleAction::Kind::PlayCard, static_cast<std::uint32_t>(round),
                            view.at("revision").get<std::uint64_t>(), card->at("instanceId").get<std::string>(),
                            {target->at("entityId").get<std::uint32_t>()}, {}};
                        const auto sentAt = std::chrono::steady_clock::now();
                        require(reply(io, messages, gateway.playCard(action)).at("ok"), "Chapter attack failed");
                        waitFor(io, [&] { return synchronized(action.expectedRevision+1); },
                                "Chapter battle update not received");
                        actionMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sentAt).count());
                    }
                    if (!ended() && current()["snapshot"]["players"][actor - 1]["alive"] == true) {
                        const auto version = current()["revision"].get<std::uint64_t>();
                        const auto response=reply(io, messages, gateway.endTurn(round, version));
                        if (!response.at("ok").get<bool>())
                            throw std::runtime_error("Chapter end turn failed: actor="+std::to_string(actor)+
                                " round="+std::to_string(round)+" revision="+std::to_string(version)+" "+response.dump());
                        waitFor(io, [&] { return synchronized(version+1); }, "Chapter turn update not received");
                    }
                }
            }
            waitFor(io, [&] {
                const auto* last=find(guestMessages,"BATTLE_END");
                return last && last->at("battleId")==battleId;
            }, "Chapter battle did not finish");
            require(find(guestMessages, "BATTLE_END")->at("payload")["result"] == "VICTORY",
                    "Chapter battle did not end in victory");
        };
        winBattle(firstBattle);
        waitFor(io, [&] { return state(guestMessages)["phase"] == "REWARD"; }, "Victory did not open chapter rewards");
        // Carry each private drop to the next battle through the real TCP path.
        for (int actor=1; actor<=2; ++actor) {
            auto& gateway=actor==1 ? hostGateway : guestGateway;
            const auto& messages=actor==1 ? hostMessages : guestMessages;
            const auto current=state(messages);
            if (current.at("potionReward").at("present").get<bool>()) {
                const auto rev=current.at("revision").get<std::uint64_t>();
                require(reply(io,messages,gateway.chapterAction("CLAIM_POTION_REWARD",rev)).at("ok"),"Claim potion");
                waitFor(io,[&]{return state(guestMessages)["revision"]>rev && state(hostMessages)["revision"]>rev;},
                        "Potion decision not published");
            }
        }
        const auto rewards = state(guestMessages);
        const auto card = rewards["cardRewards"][0].get<std::string>();
        require(reply(io, hostMessages, hostGateway.chapterAction("SKIP_REWARD", rewards["revision"])).at("ok"),
                "Host could not skip");
        waitFor(io, [&] { return state(hostMessages)["waitingForPartner"] == true; }, "Host did not wait for guest");
        waitFor(io, [&] {
            return state(guestMessages)["revision"] == state(hostMessages)["revision"];
        }, "Guest did not receive the host reward decision");
        require(reply(io, guestMessages, guestGateway.chapterAction("CHOOSE_CARD", state(guestMessages)["revision"], card)).at("ok"),
                "Guest could not take the card");
        waitFor(io, [&] { return state(guestMessages)["phase"] == "MAP"; }, "Guest did not return to map");
        const auto next = state(hostMessages);
        const auto guestProgress = state(guestMessages);
        require(guestProgress["masterDeck"].size() == rewards["masterDeck"].size() + 1 &&
                next["masterDeck"] == initial["masterDeck"], "Reward was not isolated");
        require(reply(io, hostMessages,
                hostGateway.selectChapterNode(next["availableNodeIds"][0], next["revision"])).at("ok"),
                "Host could not open the second battle");
        waitFor(io, [&] { return find(guestMessages, "BATTLE_START")->at("battleId") != firstBattle; },
                "Guest did not receive second battle");
        const auto second = find(guestMessages, "BATTLE_START")->at("payload").at("snapshot");
        const auto player = second["players"][1];
        require(player["hp"] == guestProgress["hp"] &&
                player["handCount"].get<int>() + player["drawCount"].get<int>() == guestProgress["masterDeck"].size(),
                "Second battle lost the guest's persistent state");
        require(second["potionIds"] == guestProgress["potionIds"], "Guest potion inventory was not carried into battle");
        std::uint64_t potionRevision = 0;
        for (int actor = 1; actor <= 2; ++actor) {
            const auto& bag = (actor == 1 ? next : guestProgress).at("potionIds");
            if (bag.empty()) continue;
            auto& gateway = actor == 1 ? hostGateway : guestGateway;
            const auto& messages = actor == 1 ? hostMessages : guestMessages;
            const auto id = gateway.usePotion(1, 0, potionRevision);
            require(reply(io, messages, id).at("ok"), "A carried potion could not be used");
            ++potionRevision;
            waitFor(io, [&] {
                const auto* host = find(hostMessages, "BATTLE_UPDATE");
                const auto* guest = find(guestMessages, "BATTLE_UPDATE");
                return host && guest && host->at("payload")["revision"] == potionRevision &&
                    guest->at("payload")["revision"] == potionRevision;
            }, "Potion update was not broadcast");
            const auto& otherMessages = actor == 1 ? guestMessages : hostMessages;
            const auto& otherBag = (actor == 1 ? guestProgress : next).at("potionIds");
            const auto otherSize = actor == 2 && !next["potionIds"].empty() ? otherBag.size() - 1 : otherBag.size();
            require(find(messages, "BATTLE_UPDATE")->at("payload")["snapshot"]["potionIds"].size() == bag.size() - 1 &&
                    find(otherMessages, "BATTLE_UPDATE")->at("payload")["snapshot"]["potionIds"].size() == otherSize,
                    "Potion consumption was not isolated to its owner");
            require(reply(io, messages, gateway.usePotion(1, 0, potionRevision - 1))["errorCode"] == "STALE_STATE",
                    "A stale potion request was accepted");
        }
        require(potionRevision > 0, "The chapter fixture did not supply a potion drop");
        if (finishChapter) {
            auto battleId = find(guestMessages, "BATTLE_START")->at("battleId").get<std::string>();
            int wins = 1;
            bool boughtCard = false, rested = false, choseRelic = false;
            for (int floor = 2; floor <= AdventureController::FinalFloor; ++floor) {
                waitFor(io, [&] { return state(guestMessages)["currentNodeId"] == state(hostMessages)["currentNodeId"]; },
                        "Guest did not reach selected room");
                if (state(hostMessages)["phase"] == "BATTLE") {
                    winBattle(battleId);
                    ++wins;
                    waitFor(io, [&] { return state(guestMessages)["phase"] != "BATTLE"; },
                            "Battle did not update chapter phase");
                }
                if (state(hostMessages)["phase"] == "VICTORY") {
                    require(floor == AdventureController::FinalFloor && state(guestMessages)["phase"] == "VICTORY" &&
                            wins >= 3 && boughtCard && rested && choseRelic, "Chapter coverage or boss victory missing");
                    std::cout << "PASS: real TCP chapter, " << wins << " battle victories, shop, rest, elite rewards, boss\n";
                    break;
                }
                for (int actor = 1; actor <= 2; ++actor) {
                    auto& gateway = actor == 1 ? hostGateway : guestGateway;
                    const auto& messages = actor == 1 ? hostMessages : guestMessages;
                    const auto progress = state(messages);
                    const auto send = [&](const std::string& kind, const std::string& id = "", std::size_t index = 0) {
                        const auto revision = state(messages)["revision"].get<std::uint64_t>();
                        require(reply(io, messages, gateway.chapterAction(kind, revision, id, index)).at("ok"),
                                "Chapter room action failed");
                        waitFor(io, [&] { return state(guestMessages)["revision"] > revision; },
                                "Chapter room action did not reach guest");
                    };
                    if (progress.at("potionReward").at("present").get<bool>()) send("SKIP_POTION_REWARD");
                    if (progress["phase"] == "RELIC_REWARD" && !progress["relicRewards"].empty()) {
                        send("CHOOSE_RELIC", progress["relicRewards"][0]);
                        choseRelic = true;
                    } else if (progress["phase"] == "REST") {
                        if (actor == 1) {
                            send("REST");
                            if (!rested) {
                                const auto staleRevision = progress["revision"].get<std::uint64_t>();
                                const auto rejected = reply(io, guestMessages,
                                    guestGateway.chapterAction("UPGRADE_CARD", staleRevision, {}, 0));
                                require(rejected.at("errorCode") == "STALE_STATE",
                                    "Campfire accepted a choice based on the previous revision");
                            }
                        } else if (!rested) {
                            const auto& deck = progress.at("masterDeck");
                            const auto slot = std::find_if(deck.begin(), deck.end(), [](const Json& card) {
                                const auto id = card.get<std::string>();
                                return !id.empty() && id.back() != '+';
                            });
                            require(slot != deck.end(), "Campfire fixture has no upgradeable card");
                            const auto index = static_cast<std::size_t>(slot - deck.begin());
                            send("UPGRADE_CARD", "", index);
                            require(state(guestMessages)["masterDeck"][index] == slot->get<std::string>() + "+" &&
                                    state(guestMessages)["phase"] == "MAP",
                                "Guest could not retry forge with the new campfire revision");
                            rested = true;
                        } else {
                            send("REST");
                        }
                    } else if (progress["phase"] == "SHOP") {
                        if (!boughtCard && progress["gold"] >= progress["shop"][0]["price"]) {
                            send("SELECT_SHOP_ITEM",progress.at("shopView").at("shopId").get<std::string>());
                            const auto rev=state(guestMessages).at("revision").get<std::uint64_t>();
                            require(reply(io,guestMessages,guestGateway.chapterAction("SKIP_SHOP_PURCHASE",rev)).at("ok"),
                                    "Partner did not skip");
                            waitFor(io,[&]{return state(hostMessages)["revision"]>rev && state(guestMessages)["revision"]>rev;},
                                    "Shop selection not settled");
                            require(state(hostMessages)["shop"][0]["sold"]==true,"Purchase not committed");
                            boughtCard = true;
                        }
                        send("LEAVE_SHOP");
                    } else {
                        send("SKIP_REWARD");
                    }
                }
                const auto ready = state(hostMessages);
                const auto& options = ready.at("availableNodeIds");
                int selected = options.front();
                for (const auto& node : ready["map"]["nodes"]) {
                    if (std::find(options.begin(), options.end(), node["id"]) == options.end()) continue;
                    if ((!boughtCard && node["type"] == "SHOP") || (!rested && node["type"] == "REST") ||
                        (!choseRelic && node["type"] == "ELITE")) {
                        selected = node["id"];
                        break;
                    }
                }
                require(reply(io, hostMessages, hostGateway.selectChapterNode(selected, ready["revision"])).at("ok"),
                        "Host could not advance the chapter");
                waitFor(io, [&] { return state(guestMessages)["currentNodeId"] == selected; }, "Guest did not advance");
                if (state(hostMessages)["phase"] == "BATTLE") {
                    waitFor(io, [&] { return find(guestMessages, "BATTLE_START")->at("battleId") != battleId; },
                            "Guest did not receive the next battle");
                    battleId = find(guestMessages, "BATTLE_START")->at("battleId").get<std::string>();
                }
            }
            require(state(hostMessages)["phase"] == "VICTORY", "Full chapter did not reach victory");
        } else {
            guest->disconnect();
            waitFor(io, [&] { return state(hostMessages)["phase"] == "ABORTED"; }, "Disconnect did not end chapter");
        }
        using cardgame::replay::CooperativeHistory;
        const auto core = std::dynamic_pointer_cast<NetworkBattleBackend>(backend);
        require(core->saveChapterHistory() && !core->savedChapterId().empty(), "Chapter history did not save");
        const CooperativeHistory history(historyPath);
        const auto entries = history.list();
        require(entries.size() == 1 && entries[0]["result"] == (finishChapter ? "VICTORY" : "ABORTED") &&
                entries[0]["players"].size() == 2 && entries[0]["seed"] == 55, "Wrong history labels");
        const auto id = core->savedChapterId();
        history.rename(id, "Cooperative test");
        require(history.list()[0]["name"] == "Cooperative test", "History rename failed");
        int frames = 0;
        const auto replayStarted = std::chrono::steady_clock::now();
        history.play(id, 2, [&](const Json& progress, const Json& battle, const Json&) {
            require(progress["selfPlayerId"] == 2, "History leaked other adventure state");
            if (battle.is_object()) {
                for (const auto& c : battle.at("selfHand"))
                    require(c["ownerId"] == 2, "History leaked another hand");
            }
            ++frames;
        });
        const auto replayMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - replayStarted).count();
        require(frames == entries[0]["actions"].get<int>() + 1, "Playback frame count does not match actions");
        if (finishChapter) {
            std::sort(actionMs.begin(), actionMs.end());
            std::cout << "PROFILE: attack samples=" << actionMs.size()
                      << ", median_ms=" << actionMs[actionMs.size() / 2]
                      << ", p95_ms=" << actionMs[(actionMs.size() * 95 + 99) / 100 - 1]
                      << ", history_actions=" << frames - 1
                      << ", history_bytes=" << std::filesystem::file_size(historyPath / id / "run.json")
                      << ", verify_and_play_ms=" << replayMs << '\n';
            const auto file = historyPath / id / "run.json";
            Json tampered;
            { std::ifstream in(file); in >> tampered; }
            tampered["rulesVersion"] = "obsolete";
            { std::ofstream out(file); out << tampered; }
            bool rejected = false;
            try { history.play(id, 2); } catch (const std::runtime_error&) { rejected = true; }
            require(rejected, "Incompatible cooperative history was accepted");
        }
        std::filesystem::remove(historyPath / id / "run.json");
        std::filesystem::remove(historyPath / id / "entry.json");
        std::filesystem::remove(historyPath / id);
        std::filesystem::remove(historyPath);
        host->stop();
        io.restart();
        io.run();
        return;
    }
    require(reply(io, guestMessages, guestGateway.startBattle(encounter, expectedRoomRevision)).at("errorCode") ==
        "NOT_HOST", "Guest could start a battle");
    require(reply(io, hostMessages, hostGateway.startBattle(encounter, expectedRoomRevision)).at("ok"),
        "Host could not start a battle");
    waitFor(io, [&] { return find(guestMessages, "BATTLE_START") != nullptr; }, "Guest did not receive battle start");
    if (useCore) {
        std::vector<CommandResponse> responses;
        int updates = 0;
        BattleSnapshot projected{};
        Revision projectedRevision = 0;
        remoteGateway->setResultHandler([&](const CommandResponse& result) { responses.push_back(result); });
        remoteGateway->setUpdateHandler([&](Revision revision, const BattleSnapshot& state, const auto&, auto) {
            const auto self = std::find_if(state.players.begin(), state.players.end(),
                [&](const PlayerView& player) { return player.id == state.selfPlayerId; });
            require(self != state.players.end() &&
                    state.selfDrawPile.size() == static_cast<std::size_t>(self->drawCount) &&
                    state.selfDiscardPile.size() == static_cast<std::size_t>(self->discardCount),
                    "Remote frontend pile contents disagree with authoritative counts");
            for (const auto* pile : {&state.selfDrawPile, &state.selfDiscardPile}) {
                for (const auto& card : *pile) {
                    require(card.ownerId == state.selfPlayerId && !card.playable &&
                            cardCatalog().count(card.definitionId) != 0,
                            "Remote frontend received an invalid or another player's pile card");
                }
            }
            projected = state;
            projectedRevision = revision;
            ++updates;
        });
        require(updates == 0, "Network handler invoked the UI directly");
        remoteGateway->pumpCallbacks();
        require(updates == 1 && projected.selfPlayerId == 2 && projectedRevision == 0 &&
                projected.selfHand[0].ownerId == 2, "Client adapter did not publish the initial private snapshot");
        remoteGateway->requestSnapshot();
        waitFor(io, [&] { return find(guestMessages, "SYNC_RES") != nullptr; }, "Typed gateway did not request sync");
        require(updates == 1, "Sync callback ran before pump");
        remoteGateway->pumpCallbacks();
        require(updates == 2 && projectedRevision == 0, "Sync snapshot not delivered");
        const auto local = find(hostMessages, "BATTLE_START")->at("payload")["snapshot"];
        const auto remote = find(guestMessages, "BATTLE_START")->at("payload")["snapshot"];
        require(local["selfHand"][0]["ownerId"] == 1 && remote["selfHand"][0]["ownerId"] == 2,
                "Actual Core leaked the wrong hand");
        BattleAction action;
        action.round = 1;
        action.cardInstanceId = local["selfHand"][0]["instanceId"].get<std::string>();
        require(reply(io, guestMessages, guestGateway.playCard(action))["errorCode"] == "NOT_YOUR_CARD",
                "Real battle accepted the host's card from the guest");
        for (const auto& card : remote["selfHand"]) {
            if (card["definitionId"] != "arc_pulse") continue;
            action.cardInstanceId = card["instanceId"].get<std::string>();
            action.targetIds = {remote["enemies"][0]["entityId"].get<std::uint32_t>()};
            break;
        }
        require(!action.targetIds.empty(), "No real attack in guest hand");
        const auto attack = remoteGateway->playCard({2, 1, action.cardInstanceId, action.targetIds, {}, 0});
        require(reply(io, guestMessages, attack)["revision"] == 1,
                "Guest could not play a real attack");
        waitFor(io, [&] {
            const auto update = find(guestMessages, "BATTLE_UPDATE");
            return update && update->at("payload")["snapshot"]["enemies"][0]["hp"].get<int>() <
                remote["enemies"][0]["hp"].get<int>();
        }, "Real attack did not reduce enemy health");
        require(responses.empty(), "Command callback ran before pump");
        remoteGateway->pumpCallbacks();
        require(responses.size() == 1 && responses.front().requestId == attack && responses.front().success &&
                projectedRevision == 1, "Typed result or battle update did not reach frontend");
        require(std::any_of(projected.selfDiscardPile.begin(), projected.selfDiscardPile.end(),
                [&](const CardInstance& card) { return card.instanceId == action.cardInstanceId; }),
                "Played card did not appear in the remote frontend discard pile");
        require(reply(io, guestMessages, guestGateway.endTurn(1, 1))["revision"] == 2,
                "Remote turn did not update Core");
        require(reply(io, hostMessages, hostGateway.endTurn(1, 2))["revision"] == 3,
                "Local turn did not update Core");
        waitFor(io, [&] {
            const auto update = find(guestMessages, "BATTLE_UPDATE");
            return update && update->at("payload")["snapshot"]["round"] == 2;
        }, "Real Core round two was not published");
        remoteGateway->pumpCallbacks();
        require(projected.round == 2 && projectedRevision == 3 && !projected.selfDiscardPile.empty(),
                "Next-round pile snapshot did not reach the remote frontend");
        guest->disconnect();
        waitFor(io, [&] { return find(hostMessages, "BATTLE_END") != nullptr; }, "Real Core did not abort");
        require(find(hostMessages, "BATTLE_END")->at("payload")["result"] == "ABORTED", "Wrong terminal result");
        bool finished = false;
        remoteGateway->setFinishHandler([&](const BattleSummary& result) { finished = result.result == BattlePhase::Aborted; });
        remoteGateway->receive(*find(hostMessages, "BATTLE_END"));
        require(!finished, "Finish ran before pump");
        remoteGateway->pumpCallbacks();
        require(finished, "Terminal packet did not reach the typed client handler");
        remoteGateway->requestSnapshot();
        remoteGateway->clearHandlers();
        remoteGateway->pumpCallbacks();
        host->stop();
        io.restart();
        io.run();
        return;
    }
    require(find(hostMessages, "BATTLE_START")->at("payload")["snapshot"]["privateCard"] == "card-1" &&
        find(guestMessages, "BATTLE_START")->at("payload")["snapshot"]["privateCard"] == "card-2",
        "Host and guest did not get separate private snapshots");

    if (flow == Flow::HostClose) {
        host->stop();
        try {
            waitFor(io, [&] { return find(guestMessages, "ROOM_CLOSED") != nullptr; },
                    "Room closure was lost during socket shutdown");
        } catch (...) {
            for (const auto& message : guestMessages) {
                std::cerr << "guest: " << message.dump() << '\n';
            }
            throw;
        }
        require(find(guestMessages, "BATTLE_END")->at("payload")["reason"] == "HOST_CLOSED",
                "Guest did not receive the aborted result before room closure");
        io.restart();
        io.run();
        return;
    }

    if (flow == Flow::GuestDisconnect) {
        guest->disconnect();
        waitFor(io, [&] { return find(hostMessages, "BATTLE_END") != nullptr; },
                "Host was not notified of the aborted battle");
        require(find(hostMessages, "BATTLE_END")->at("payload")["reason"] == "PLAYER_DISCONNECTED",
                "Aborted battle had the wrong reason");
        const auto& state = find(hostMessages, "ROOM_STATE")->at("payload");
        require(state["phase"] == "FINISHED" && state["members"].size() == 1,
                "Disconnected guest remained in the finished room");
        host->stop();
        io.restart();
        io.run();
        return;
    }

    BattleAction play;
    play.round = 1;
    play.cardInstanceId = "fixture-card";
    require(reply(io, guestMessages, guestGateway.playCard(play)).at("revision") == 1, "Play did not advance revision");
    require(reply(io, guestMessages, guestGateway.playCard(play)).at("errorCode") == "STALE_STATE",
        "Stale play was accepted");
    waitFor(io, [&] { return find(guestMessages, "SYNC_RES") != nullptr; }, "Client did not request synchronization");
    require(find(guestMessages, "SYNC_RES")->at("payload")["snapshot"]["viewer"] == 2 &&
        battle->revision == 1, "Sync returned the wrong snapshot or changed revision");
    require(reply(io, guestMessages, guestGateway.endTurn(1, 1)).at("ok"), "End turn failed");
    waitFor(io, [&] { return find(guestMessages, "BATTLE_END") != nullptr; }, "Battle result did not arrive");
    require(find(guestMessages, "BATTLE_UPDATE")->at("payload")["revision"] == 2,
        "Final update was not delivered");

    require(reply(io, guestMessages, guest->leave()).at("ok"), "Leave reply was lost during disconnect");
    waitFor(io, [&] {
        const auto state = find(hostMessages, "ROOM_STATE");
        return state && state->at("payload").at("members").size() == 1;
    }, "Host did not receive the disconnected room snapshot");
    host->stop();
    io.restart();
    io.run();
    require(find(hostMessages, "ROOM_CLOSED") != nullptr, "Host did not receive room closure");
}

void verifyHeartbeatAndIdleTimeout()
{
    asio::io_context io;
    std::vector<Json> guestMessages;
    auto host = std::make_shared<NetworkHost>(
        io, RoomSession("room", "Timeout test", "Host", "content"),
        NetworkHost::LocalMessageHandler{});
    auto guest = std::make_shared<NetworkClient>(
        io, [&](Json message) { guestMessages.push_back(std::move(message)); });
    const auto endpoint = host->listen({asio::ip::address_v4::loopback(), 0});

    asio::ip::tcp::socket silentPeer(io);
    silentPeer.connect(endpoint);
    char ignored = 0;
    bool silentPeerClosed = false;
    silentPeer.async_read_some(asio::buffer(&ignored, 1),
        [&](const asio::error_code& error, std::size_t) {
            silentPeerClosed = error == asio::error::eof || error == asio::error::connection_reset;
        });

    const auto joinId = guest->join(endpoint, "Guest", "content");
    require(reply(io, guestMessages, joinId, "JOIN_RES").at("ok"), "Guest could not join timeout test");
    waitFor(io, [&] { return silentPeerClosed; }, "Idle peer was not disconnected", 19s);
    require(reply(io, guestMessages, guest->selectCharacter("silent")).at("ok"),
            "Active heartbeat session did not survive the idle window");

    host->stop();
    waitFor(io, [&] { return find(guestMessages, "ROOM_CLOSED") != nullptr; },
            "Active guest did not receive room closure after timeout test");
    io.restart();
    io.run();
}
}

int main(int argc, char** argv)
{
    try {
        if (argc==2 && std::string(argv[1])=="--offline-turn") {
            verifyDelayedTurn();
            return 0;
        }
        const std::vector<RoomMemberSnapshot> players{
            {1, "Host", "ironclad", true, true}, {2, "Guest", "silent", true, true}
        };
        NetworkBattleBackend automatic;
        require(automatic.start("auto-1", "relay-yard", players).errorCode == "OK", "Automatic start failed");
        const auto originalSeed = automatic.lastBattleSeed();
        automatic.abort("TEST_EXIT");
        require(automatic.start("auto-2", "relay-yard", players).errorCode == "OK" &&
                originalSeed && automatic.lastBattleSeed() != originalSeed, "Host seed did not change");
        NetworkBattleBackend fixed(55);
        require(fixed.start("fixed", "relay-yard", players).errorCode == "OK" &&
                fixed.lastBattleSeed() == 55, "Fixed test seed was ignored");
        verifyNetwork(Flow::Finish, true);
        verifyNetwork(Flow::Finish, true, true);
        verifyNetwork(Flow::Finish, true, true, true);
        verifyDispatcher();
        verifyNetwork(Flow::Finish);
        verifyNetwork(Flow::GuestDisconnect);
        verifyNetwork(Flow::HostClose);
        verifyHeartbeatAndIdleTimeout();
        std::cout << "PASS: lobby, replay, battle, sync, privacy, shutdown, heartbeat, and idle timeout\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

