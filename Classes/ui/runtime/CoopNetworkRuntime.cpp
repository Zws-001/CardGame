#include "ui/runtime/CoopNetworkRuntime.h"

#include "application/RemoteBattleGateway.h"
#include "core/GameplayData.h"
#include "core/NetworkBattleBackend.h"
#include "network/NetworkBattleGateway.h"
#include "network/NetworkClient.h"
#include "network/NetworkHost.h"
#include "network/RoomSession.h"

#include <algorithm>
#include <chrono>
#include <utility>

#ifdef _WIN32
#include <iphlpapi.h>
#endif

namespace frontend::ui::runtime {
namespace {

using Json = nlohmann::json;

std::string describeJoinAddresses([[maybe_unused]] asio::io_context& io, std::uint16_t port) {
    std::vector<asio::ip::address_v4> addresses;
#ifdef _WIN32
    ULONG size = 15 * 1024;
    std::vector<unsigned char> buffer(size);
    auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                            GAA_FLAG_SKIP_DNS_SERVER;
    auto result = GetAdaptersAddresses(AF_INET, flags, nullptr, adapters, &size);
    if (result == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        result = GetAdaptersAddresses(AF_INET, flags, nullptr, adapters, &size);
    }
    if (result == NO_ERROR) {
        for (auto* adapter = adapters; adapter; adapter = adapter->Next) {
            if (adapter->OperStatus != IfOperStatusUp) continue;
            for (auto* item = adapter->FirstUnicastAddress; item; item = item->Next) {
                const auto* address = item->Address.lpSockaddr;
                if (!address || address->sa_family != AF_INET) continue;
                const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(address);
                addresses.emplace_back(ntohl(ipv4->sin_addr.s_addr));
            }
        }
    }
#else
    asio::error_code error;
    const auto name = asio::ip::host_name(error);
    if (!error) {
        asio::ip::tcp::resolver resolver(io);
        for (const auto& entry : resolver.resolve(asio::ip::tcp::v4(), name, "", error)) {
            addresses.push_back(entry.endpoint().address().to_v4());
        }
    }
#endif
    addresses.erase(std::remove_if(addresses.begin(), addresses.end(), [](const auto& address) {
        return address.is_loopback() || address.is_unspecified();
    }), addresses.end());
    std::sort(addresses.begin(), addresses.end());
    addresses.erase(std::unique(addresses.begin(), addresses.end()), addresses.end());

    const auto suffix = ":" + std::to_string(port);
    if (addresses.empty()) return "127.0.0.1" + suffix + "（仅本机可用）";

    std::string display;
    for (const auto& address : addresses) {
        if (!display.empty()) display += "    ";
        display += address.to_string() + suffix;
    }
    return display;
}

BattlePhase battlePhase(const std::string& name) {
    if (name == "INITIALIZING") return BattlePhase::Initializing;
    if (name == "PLAYER") return BattlePhase::Player;
    if (name == "ENEMY") return BattlePhase::Enemy;
    if (name == "VICTORY") return BattlePhase::Victory;
    if (name == "DEFEAT") return BattlePhase::Defeat;
    return BattlePhase::Aborted;
}

CardInstance battleCard(const Json& value) {
    CardInstance card{
        value.at("instanceId"),
        value.at("definitionId"),
        value.at("ownerId"),
        value.at("upgraded"),
        value.at("currentCost"),
        value.at("playable")};
    if (!value.at("unplayableReason").is_null()) {
        card.unplayableReason =
            value.at("unplayableReason").get<std::string>();
    }
    return card;
}

std::map<EffectType, int> battleStatuses(const Json& items) {
    static const std::map<std::string, EffectType> types{
        {"poison", EffectType::Poison},
        {"strength", EffectType::Strength},
        {"weak", EffectType::Weak},
        {"vulnerable", EffectType::Vulnerable},
        {"dexterity", EffectType::Dexterity},
        {"metallicize", EffectType::Metallicize},
        {"barricade", EffectType::Barricade},
        {"noxious_fumes", EffectType::NoxiousFumes}};
    std::map<EffectType, int> result;
    for (const auto& item : items) {
        const auto found =
            types.find(item.at("statusId").get<std::string>());
        if (found != types.end()) {
            result.emplace(found->second, item.at("stacks"));
        }
    }
    return result;
}

std::optional<IntentView> battleIntent(const Json& value) {
    if (value.is_null()) {
        return std::nullopt;
    }
    return IntentView{
        value.at("type"),
        value.at("damage"),
        value.at("hitCount"),
        value.at("targetIds"),
        value.at("block"),
        {},
        value.at("description")};
}

BattleSnapshot parseBattleSnapshot(const Json& value) {
    BattleSnapshot snapshot{
        value.at("round"),
        battlePhase(value.at("phase")),
        value.at("selfPlayerId"),
        {},
        {},
        {}};
    for (const auto& item : value.at("players")) {
        PlayerView player{
            item.at("playerId"),
            item.at("hp"),
            item.at("maxHp"),
            item.at("block"),
            item.at("energy"),
            item.at("turnEnded"),
            item.at("handCount"),
            item.at("drawCount"),
            item.at("discardCount"),
            item.at("exhaustCount"),
            item.at("powerCount"),
            battleStatuses(item.at("statuses")),
            item.at("characterId"),
            item.at("nickname"),
            item.at("maxEnergy"),
            item.at("alive"),
            item.at("connected")};
        for (const auto& relic : item.at("relics")) {
            player.relics.push_back({
                relic.at("relicId"),
                relic.at("counter"),
                relic.at("active")});
        }
        snapshot.players.push_back(std::move(player));
    }
    for (const auto& item : value.at("enemies")) {
        const auto intent = battleIntent(item.at("intent"));
        snapshot.enemies.push_back({
            item.at("entityId"),
            item.at("hp"),
            item.at("maxHp"),
            item.at("block"),
            intent ? intent->damage : 0,
            intent && !intent->targetIds.empty()
                ? intent->targetIds.front()
                : 0,
            battleStatuses(item.at("statuses")),
            item.at("definitionId"),
            item.at("name"),
            item.at("alive"),
            intent});
    }
    for (const auto& item : value.at("selfHand")) {
        snapshot.selfHand.push_back(battleCard(item));
    }
    if (value.contains("selfDrawPile"))
        for (const auto& item : value.at("selfDrawPile")) snapshot.selfDrawPile.push_back(battleCard(item));
    if (value.contains("selfDiscardPile"))
        for (const auto& item : value.at("selfDiscardPile")) snapshot.selfDiscardPile.push_back(battleCard(item));
    if (value.contains("potionIds") &&
        value["potionIds"].is_array()) {
        snapshot.selfPotions =
            value["potionIds"].get<std::vector<std::string>>();
    }
    return snapshot;
}

std::uint64_t unsignedValue(const Json& value) {
    if (!value.is_number_integer()) {
        return 0;
    }
    if (value.is_number_unsigned()) {
        return value.get<std::uint64_t>();
    }
    const auto number = value.get<std::int64_t>();
    return number < 0 ? 0 : static_cast<std::uint64_t>(number);
}

}  // namespace

CoopNetworkRuntime& CoopNetworkRuntime::instance() {
    static CoopNetworkRuntime runtime;
    return runtime;
}

CoopNetworkRuntime::CoopNetworkRuntime()
    : workGuard_(asio::make_work_guard(io_)),
      ioThread_([this] { io_.run(); }),
      chapterGateway_(std::make_shared<NetworkBattleGateway>(
          [this](std::string type, Json payload) {
              return submitNetwork(
                  std::move(type), std::move(payload));
          })) {
    resetUiState();
}

CoopNetworkRuntime::~CoopNetworkRuntime() {
    workGuard_.reset();
    io_.stop();
    if (ioThread_.joinable()) {
        ioThread_.join();
    }
}

bool CoopNetworkRuntime::startHost(
    const std::string& nickname,
    std::uint16_t port) {
    if (active_) {
        leave();
    }
    active_ = true;
    hostMode_ = true;
    connected_ = false;
    resetUiState();
    const auto self = this;
    asio::post(io_, [self, nickname, port] {
        try {
            auto backend = std::make_shared<NetworkBattleBackend>();
            auto host = std::make_shared<NetworkHost>(
                self->io_,
                RoomSession(
                    "room",
                    "Spire Adventure",
                    nickname,
                    gameplayData().version),
                [self](std::string text) {
                    try {
                        self->enqueue(Json::parse(text));
                    } catch (const Json::exception& error) {
                        std::lock_guard<std::mutex> lock(
                            self->inboxMutex_);
                        self->localError_ = error.what();
                    }
                },
                backend);
            const auto endpoint = host->listen(
                {asio::ip::address_v4::any(), port});
            auto joinAddresses = describeJoinAddresses(self->io_, endpoint.port());
            {
                std::lock_guard<std::mutex> lock(self->objectMutex_);
                self->host_ = std::move(host);
                self->hostJoinAddresses_ = std::move(joinAddresses);
                self->hostPlayerId_ = 1;
                self->roomId_ = "room";
                self->serverAddress_ =
                    "0.0.0.0:" + std::to_string(endpoint.port());
            }
        } catch (const std::exception& error) {
            std::lock_guard<std::mutex> lock(self->inboxMutex_);
            self->localError_ =
                std::string("无法创建房间：") + error.what();
            self->active_ = false;
        }
    });
    return true;
}

bool CoopNetworkRuntime::joinHost(
    const std::string& address,
    std::uint16_t port,
    const std::string& nickname) {
    if (active_) {
        leave();
    }
    asio::ip::address ip;
    try {
        ip = asio::ip::make_address(address);
    } catch (const std::exception& error) {
        localError_ =
            std::string("无效的房主地址：") + error.what();
        return false;
    }
    active_ = true;
    hostMode_ = false;
    connected_ = false;
    resetUiState();
    serverAddress_ = address + ":" + std::to_string(port);
    const auto self = this;
    asio::post(io_, [self, ip, port, nickname] {
        try {
            auto client = std::make_shared<NetworkClient>(
                self->io_,
                [self](Json message) {
                    self->enqueue(std::move(message));
                });
            client->join(
                {ip, port}, nickname, gameplayData().version);
            std::lock_guard<std::mutex> lock(
                self->objectMutex_);
            self->client_ = std::move(client);
        } catch (const std::exception& error) {
            std::lock_guard<std::mutex> lock(self->inboxMutex_);
            self->localError_ =
                std::string("无法加入房间：") + error.what();
            self->active_ = false;
        }
    });
    return true;
}

void CoopNetworkRuntime::leave() {
    const auto self = this;
    std::shared_ptr<NetworkHost> host;
    std::shared_ptr<NetworkClient> client;
    {
        std::lock_guard<std::mutex> lock(objectMutex_);
        host = host_;
        client = client_;
        host_.reset();
        client_.reset();
        hostJoinAddresses_.clear();
    }
    asio::post(io_, [host, client] {
        if (host) {
            host->stop();
        }
        if (client) {
            client->leave();
            client->disconnect();
        }
    });
    active_ = false;
    hostMode_ = false;
    connected_ = false;
    resetUiState();
}

void CoopNetworkRuntime::pump() {
    std::deque<Json> messages;
    {
        std::lock_guard<std::mutex> lock(inboxMutex_);
        messages.swap(inbox_);
    }
    for (const auto& message : messages) {
        processMessage(message);
    }
    battleGateway_->pumpCallbacks();
}

void CoopNetworkRuntime::enqueue(Json message) {
    std::lock_guard<std::mutex> lock(inboxMutex_);
    inbox_.push_back(std::move(message));
}

void CoopNetworkRuntime::processMessage(const Json& message) {
    if (!message.is_object()) {
        return;
    }
    const auto type = message.value("type", std::string{});
    const auto payload = message.value(
        "payload", Json::object());
    if ((type == "COMMAND_RES" || type == "LOCAL_ERROR" || type == "ERROR") &&
        !trackedChapterRequestId_.empty() &&
        message.value("requestId", std::string{}) == trackedChapterRequestId_) {
        chapterActionResult_ = CommandResponse{
            trackedChapterRequestId_,
            payload.value("ok", false),
            payload.value("errorCode", std::string{}),
            payload.value("message", std::string{}),
            unsignedValue(payload.value("chapterRevision", Json(0))),
        };
    }
    if (type == "ERROR" || type == "LOCAL_ERROR") {
        localError_ = payload.value(
            "message",
            payload.value("errorCode", std::string("网络错误")));
        battleGateway_->receive(message);
        return;
    }
    if (type == "COMMAND_RES") {
        if (!payload.value("ok", true)) {
            localError_ = payload.value(
                "message",
                payload.value(
                    "errorCode",
                    std::string("请求被拒绝")));
        }
        if (payload.contains("chapter") &&
            payload["chapter"].is_object()) {
            chapter_ = payload["chapter"];
            hasChapter_ = true;
            chapterChanged_ = true;
        }
        battleGateway_->receive(message);
        return;
    }
    if (type == "SYNC_RES") {
        if (payload.contains("snapshot") &&
            payload["snapshot"].is_object()) {
            readBattleSnapshot(message);
        }
        battleGateway_->receive(message);
        return;
    }
    if (type == "JOIN_RES") {
        const bool ok = payload.value("ok", false);
        if (!ok) {
            localError_ = payload.value(
                "message", payload.value(
                    "errorCode", std::string("加入房间失败")));
            connected_ = false;
            return;
        }
        connected_ = true;
        localPlayerId_ =
            payload.value("playerId", 0U);
        hostPlayerId_ =
            payload.value("hostId", 1U);
        roomId_ = message.value("roomId", std::string{});
        roomRevision_ =
            unsignedValue(payload.value(
                "roomRevision", Json(0)));
        return;
    }
    if (type == "ROOM_STATE") {
        connected_ = true;
        hasRoom_ = true;
        roomId_ = message.value("roomId", roomId_);
        roomRevision_ =
            unsignedValue(payload.value(
                "roomRevision", Json(roomRevision_)));
        hostPlayerId_ =
            payload.value("hostId", hostPlayerId_);
        if (hostMode_) {
            localPlayerId_ = hostPlayerId_;
        }
        roomMembers_.clear();
        const auto members = payload.value(
            "members", Json::array());
        if (members.is_array()) {
            for (const auto& item : members) {
                CoopRoomMember member;
                member.playerId =
                    item.value("playerId", 0U);
                member.nickname =
                    item.value("nickname", std::string{});
                if (item.contains("characterId") &&
                    item["characterId"].is_string()) {
                    member.characterId =
                        item["characterId"].get<std::string>();
                }
                member.ready =
                    item.value("ready", false);
                member.connected =
                    item.value("connected", false);
                roomMembers_.push_back(std::move(member));
            }
        }
        return;
    }
    if (type == "CHAPTER_STATE") {
        chapter_ = payload;
        hasChapter_ = true;
        chapterChanged_ = true;
        return;
    }
    if (type == "BATTLE_START" ||
        type == "BATTLE_UPDATE" ||
        type == "BATTLE_END") {
        if (type != "BATTLE_END") {
            readBattleSnapshot(message);
        } else if (message.value("battleId", std::string{}) == battleSnapshotId_) {
            battleSnapshotId_.clear();
        }
        battleGateway_->receive(message);
    }
}

void CoopNetworkRuntime::readBattleSnapshot(const Json& message) {
    try {
        const auto& payload = message.at("payload");
        auto snapshot = parseBattleSnapshot(payload.at("snapshot"));
        auto id = message.at("battleId").get<std::string>();
        if (snapshot.selfPlayerId != localPlayerId_) return;
        if (id == battleSnapshotId_ &&
            payload.value("revision", Revision{}) < latestBattle_.value("revision", Revision{})) return;
        latestBattle_ = payload;
        latestBattleSnapshot_ = std::move(snapshot);
        battleSnapshotId_ = std::move(id);
    } catch (const std::exception&) {
        localError_ = "无法解析后端战斗快照";
    }
}

bool CoopNetworkRuntime::active() const {
    return active_;
}

bool CoopNetworkRuntime::isHost() const {
    return hostMode_;
}

bool CoopNetworkRuntime::connected() const {
    return connected_;
}

bool CoopNetworkRuntime::hasRoom() const {
    return hasRoom_;
}

bool CoopNetworkRuntime::hasChapter() const {
    return hasChapter_;
}

bool CoopNetworkRuntime::chapterChanged() {
    const bool changed = chapterChanged_;
    chapterChanged_ = false;
    return changed;
}

std::string CoopNetworkRuntime::localError() const {
    std::lock_guard<std::mutex> lock(
        const_cast<std::mutex&>(inboxMutex_));
    return localError_;
}

void CoopNetworkRuntime::clearError() {
    std::lock_guard<std::mutex> lock(inboxMutex_);
    localError_.clear();
}

std::string CoopNetworkRuntime::roomId() const {
    return roomId_;
}

std::string CoopNetworkRuntime::serverAddress() const {
    return serverAddress_;
}

std::string CoopNetworkRuntime::hostJoinAddresses() const {
    std::lock_guard<std::mutex> lock(objectMutex_);
    return hostJoinAddresses_;
}

std::uint64_t CoopNetworkRuntime::roomRevision() const {
    return roomRevision_;
}

std::uint32_t CoopNetworkRuntime::localPlayerId() const {
    return localPlayerId_;
}

std::uint32_t CoopNetworkRuntime::hostPlayerId() const {
    return hostPlayerId_;
}

const std::vector<CoopRoomMember>&
CoopNetworkRuntime::roomMembers() const {
    return roomMembers_;
}

const Json& CoopNetworkRuntime::chapter() const {
    return chapter_;
}

const Json& CoopNetworkRuntime::latestBattle() const {
    return latestBattle_;
}

const BattleSnapshot&
CoopNetworkRuntime::latestBattleSnapshot() const {
    return latestBattleSnapshot_;
}

bool CoopNetworkRuntime::hasCurrentChapterBattleSnapshot() const {
    const auto expected = chapter_.value("battleId", std::string{});
    const auto phase = latestBattleSnapshot_.phase;
    return !battleSnapshotId_.empty() && !latestBattleSnapshot_.players.empty() &&
        latestBattleSnapshot_.selfPlayerId == localPlayerId_ &&
        (phase == BattlePhase::Initializing || phase == BattlePhase::Player || phase == BattlePhase::Enemy) &&
        (expected.empty() || expected == battleSnapshotId_);
}

std::string CoopNetworkRuntime::selectCharacter(
    const std::string& characterId) {
    return submitNetwork(
        "SELECT_CHARACTER_REQ",
        {{"characterId", characterId}});
}

std::string CoopNetworkRuntime::setReady(bool ready) {
    return submitNetwork(
        "READY_REQ", {{"ready", ready}});
}

std::string CoopNetworkRuntime::startChapter() {
    if (!hostMode_) {
        return {};
    }
    return chapterGateway_->startChapter(roomRevision_);
}

std::string CoopNetworkRuntime::selectChapterNode(int nodeId) {
    if (!hostMode_ || !hasChapter_) {
        return {};
    }
    return chapterGateway_->selectChapterNode(
        nodeId, unsignedValue(chapter_.value(
                     "revision", Json(0))));
}

std::string CoopNetworkRuntime::chapterAction(
    const std::string& action,
    const std::string& id,
    std::size_t index,
    bool trackResult) {
    if (!hasChapter_) {
        return {};
    }
    auto requestId = chapterGateway_->chapterAction(
        action,
        unsignedValue(chapter_.value(
            "revision", Json(0))),
        id,
        index);
    if (trackResult) {
        trackedChapterRequestId_ = requestId;
        chapterActionResult_.reset();
    }
    return requestId;
}

std::optional<CommandResponse> CoopNetworkRuntime::takeChapterActionResult(const std::string& requestId) {
    if (!chapterActionResult_ || chapterActionResult_->requestId != requestId) return std::nullopt;
    trackedChapterRequestId_.clear();
    return std::exchange(chapterActionResult_, std::nullopt);
}

std::string CoopNetworkRuntime::requestChapterSnapshot() {
    return chapterGateway_->requestChapterSnapshot();
}

std::shared_ptr<RemoteBattleGateway>
CoopNetworkRuntime::battleGateway() const {
    return battleGateway_;
}

void CoopNetworkRuntime::pumpBattleCallbacks() {
    battleGateway_->pumpCallbacks();
}

std::string CoopNetworkRuntime::submitNetwork(
    std::string type,
    Json payload) {
    std::shared_ptr<NetworkHost> host;
    std::shared_ptr<NetworkClient> client;
    {
        std::lock_guard<std::mutex> lock(objectMutex_);
        host = host_;
        client = client_;
    }
    if (host) {
        return host->request(std::move(type), std::move(payload));
    }
    if (client) {
        return client->submit(std::move(type), std::move(payload));
    }
    localError_ = "尚未连接房主";
    return {};
}

void CoopNetworkRuntime::resetUiState() {
    // A new room can reuse the previous room's battle IDs. Its revision,
    // event cursor and finished flag must start fresh.
    battleGateway_ = std::make_shared<RemoteBattleGateway>(
        [this](std::string type, Json payload) {
            return submitNetwork(std::move(type), std::move(payload));
        });
    connected_ = false;
    hasRoom_ = false;
    hasChapter_ = false;
    chapterChanged_ = false;
    roomRevision_ = 0;
    localPlayerId_ = 0;
    hostPlayerId_ = 0;
    roomId_.clear();
    localError_.clear();
    trackedChapterRequestId_.clear();
    chapterActionResult_.reset();
    roomMembers_.clear();
    chapter_ = Json::object();
    latestBattle_ = Json::object();
    battleSnapshotId_.clear();
    latestBattleSnapshot_ = {};
}

}  // namespace frontend::ui::runtime
