#include "network/NetworkBattleGateway.h"
#include "network/NetworkClient.h"
#include "network/NetworkHost.h"
#ifdef CARDGAME_NETWORK_WITH_CORE
#include "core/GameplayData.h"
#endif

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

void verifyNetwork(Flow flow)
{
    asio::io_context io;
    std::vector<Json> hostMessages;
    std::vector<Json> guestMessages;
    auto battle = std::make_shared<FixtureBattle>();
    auto host = std::make_shared<NetworkHost>(
        io, RoomSession("room", "Test room", "Host", "content"),
        [&](std::string text) { hostMessages.push_back(Json::parse(text)); }, battle);
    auto guest = std::make_shared<NetworkClient>(
        io, [&](Json message) { guestMessages.push_back(std::move(message)); });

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
    require(reply(io, guestMessages, guestGateway.startBattle("fixture", expectedRoomRevision)).at("errorCode") ==
        "NOT_HOST", "Guest could start a battle");
    require(reply(io, hostMessages, hostGateway.startBattle("fixture", expectedRoomRevision)).at("ok"),
        "Host could not start a battle");
    waitFor(io, [&] { return find(guestMessages, "BATTLE_START") != nullptr; }, "Guest did not receive battle start");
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

#ifdef CARDGAME_NETWORK_WITH_CORE
void verifyRealCore()
{
    asio::io_context io;
    std::vector<Json> hostMessages;
    std::vector<Json> guestMessages;
    auto host = NetworkHost::createWithCore(io, "real", "Real battle", "Host",
        [&](std::string text) { hostMessages.push_back(Json::parse(text)); });
    auto guest = std::make_shared<NetworkClient>(
        io, [&](Json message) { guestMessages.push_back(std::move(message)); });
    const auto endpoint = host->listen({asio::ip::address_v4::loopback(), 0});

    const auto joinId = guest->join(endpoint, "Guest", gameplayData().version);
    require(reply(io, guestMessages, joinId, "JOIN_RES").at("ok"), "Could not join real room");
    require(reply(io, guestMessages, guest->selectCharacter("silent")).at("ok"), "Guest select failed");
    require(reply(io, guestMessages, guest->ready(true)).at("ok"), "Guest ready failed");
    require(reply(io, hostMessages, host->request("SELECT_CHARACTER_REQ", {{"characterId", "ironclad"}})).at("ok"),
        "Host select failed");
    const auto ready = reply(io, hostMessages, host->request("READY_REQ", {{"ready", true}}));
    const auto roomRevision = ready.at("roomRevision");

    const auto startId = host->request("START_BATTLE_REQ",
        {{"encounterId", "relay-yard"}, {"expectedRoomRevision", roomRevision}});
    require(reply(io, hostMessages, startId).at("ok"), "Real Core failed to initialize");
    waitFor(io, [&] { return find(guestMessages, "BATTLE_START") != nullptr; }, "Real battle did not start");
    const auto& start = find(guestMessages, "BATTLE_START")->at("payload");
    const auto& before = start.at("snapshot");
    require(before.at("selfPlayerId") == 2 && before.at("players").at(1).at("characterId") == "silent",
        "Guest's wire character does not match the selected character");
    require(start.at("lastEventId").get<std::uint64_t>() > 0, "Initial events were not published");
    bool foundPrivateDraw = false;
    for (const auto& event : start.at("events")) {
        if (event.at("type") == "CARD_DRAWN" && event.at("data").at("playerId") == 1) {
            foundPrivateDraw = true;
            require(!event.at("data").contains("cards"), "Host draws leaked to the guest");
        }
    }
    require(foundPrivateDraw, "Initial draw event missing");

    const auto& hand = before.at("selfHand");
    // The guest draws four of eight cards. Prefer block, then a single-effect attack or poison.
    auto card = hand.end();
    for (const auto* id : {"bulkhead", "arc_pulse", "corrode"}) {
        card = std::find_if(hand.begin(), hand.end(), [id](const Json& c) { return c.at("definitionId") == id; });
        if (card != hand.end()) break;
    }
    require(card != hand.end(), "No supported opening card in the real guest hand");
    const auto& definition = gameplayData().cards.at(card->at("definitionId").get<std::string>());
    const auto& enemy = before.at("enemies").at(0);
    auto targets = Json::array();
    if (definition.target == TargetType::SingleEnemy) targets.push_back(enemy.at("entityId"));
    const auto actor = before.at("players").at(1);
    const auto energy = actor.at("energy").get<int>();
    const auto block = actor.at("block").get<int>();
    const auto effect = definition.effects.front();
    const auto enemyHp = enemy.at("hp").get<int>();
    const auto playId = guest->submit("PLAY_CARD_REQ", {{"round", before.at("round")},
        {"expectedRevision", start.at("revision")}, {"cardInstanceId", card->at("instanceId")},
        {"targetIds", targets}, {"discardChoices", Json::array()}});
    require(reply(io, guestMessages, playId).at("revision") == 1, "Real play did not advance the revision");
    waitFor(io, [&] { return find(guestMessages, "BATTLE_UPDATE") != nullptr; }, "Real update did not arrive");
    const auto& update = find(guestMessages, "BATTLE_UPDATE")->at("payload");
    const auto& guestView = update.at("snapshot").at("players").at(1);
    require(guestView.at("energy") == energy - definition.cost, "Core did not apply card cost");
    const auto& target = update.at("snapshot").at("enemies").at(0);
    if (effect.type == EffectType::Block) {
        require(guestView.at("block") == block + effect.amount, "Missing block");
    } else if (effect.type == EffectType::Damage) {
        require(target.at("hp") == enemyHp - effect.amount, "Missing attack damage");
    } else {
        const auto& statuses = target.at("statuses");
        require(effect.type == EffectType::Poison && std::any_of(statuses.begin(), statuses.end(),
            [&](const Json& status) { return status.at("statusId") == "poison" && status.at("stacks") == effect.amount; }),
            "Missing poison stacks");
    }
    const auto& hostHand = find(hostMessages, "BATTLE_UPDATE")->at("payload").at("snapshot").at("selfHand");
    for (const auto& card : hostHand) {
        require(card.at("ownerId") == 1, "Guest hand leaked to the host view");
    }

    const auto syncId = guest->submit("SYNC_REQ", {{"lastRevision", 0}, {"lastEventId", 0}});
    require(reply(io, guestMessages, syncId, "SYNC_RES").at("revision") == 1, "Real sync returned a stale revision");
    const auto endId = guest->submit("END_TURN_REQ", {{"round", 1}, {"expectedRevision", 1}});
    require(reply(io, guestMessages, endId).at("revision") == 2, "Real Core did not end the guest turn");

    guest->disconnect();
    waitFor(io, [&] { return find(hostMessages, "BATTLE_END") != nullptr; }, "Real disconnect did not abort battle");
    const auto& end = find(hostMessages, "BATTLE_END")->at("payload");
    require(end.at("result") == "ABORTED" && end.at("reason") == "PLAYER_DISCONNECTED" &&
        end.at("players").size() == 2, "Real end summary missing");
    host->stop();
    io.restart();
    io.run();
}
#endif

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

int main()
{
    try {
        verifyDispatcher();
        verifyNetwork(Flow::Finish);
        verifyNetwork(Flow::GuestDisconnect);
        verifyNetwork(Flow::HostClose);
#ifdef CARDGAME_NETWORK_WITH_CORE
        verifyRealCore();
        std::cout << "PASS: real Core over TCP\n";
#endif
        verifyHeartbeatAndIdleTimeout();
        std::cout << "PASS: lobby, replay, battle, sync, privacy, shutdown, heartbeat, and idle timeout\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

