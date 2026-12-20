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
    asio::post(io_, [self, nickname, port, session = session_] {
        try {
            auto backend = std::make_shared<NetworkBattleBackend>();
            auto host = std::make_shared<NetworkHost>(
                self->io_,
                RoomSession(
                    "room",
                    "Spire Adventure",
                    nickname,
                    gameplayData().version),
                [self, session](std::string text) {
                    try {
                        self->enqueue(session, Json::parse(text));
                    } catch (const Json::exception& error) {
                        self->enqueue(session, {{"type","LOCAL_ERROR"}, {"payload",{{"message",error.what()}}}});
                    }
                },
                backend);
            const auto endpoint = host->listen(
                {asio::ip::address_v4::any(), port});
            auto joinAddresses = describeJoinAddresses(self->io_, endpoint.port());
            {
                std::lock_guard<std::mutex> lock(self->objectMutex_);
                if (session != self->session_) {
                    host->stop();
                    return;
                }
                self->host_ = std::move(host);
                self->hostJoinAddresses_ = std::move(joinAddresses);
                self->serverAddress_ = "0.0.0.0:" + std::to_string(endpoint.port());
            }
        } catch (const std::exception& error) {
            self->enqueue(session, {{"type","START_FAILED"}, {"payload",{{"message",
                std::string("无法创建房间：") + error.what()}}}});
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
    asio::post(io_, [self, ip, port, nickname, session = session_] {
        try {
            auto client = std::make_shared<NetworkClient>(
                self->io_,
                [self, session](Json message) {
                    self->enqueue(session, std::move(message));
                });
            client->join(
                {ip, port}, nickname, gameplayData().version);
            std::lock_guard<std::mutex> lock(
                self->objectMutex_);
            if (session != self->session_) {
                client->disconnect();
                return;
            }
            self->client_ = std::move(client);
        } catch (const std::exception& error) {
            self->enqueue(session, {{"type","START_FAILED"}, {"payload",{{"message",
                std::string("无法加入房间：") + error.what()}}}});
        }
    });
    return true;
}

void CoopNetworkRuntime::leave() {
    const auto self = this;
    std::shared_ptr<NetworkHost> host;
    std::shared_ptr<NetworkClient> client;
    {
        std::scoped_lock lock(objectMutex_, inboxMutex_);
        ++session_;
        inbox_.clear();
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
        if (!disconnectNotice_.empty()) {
            connected_ = false;
            return;
        }
    }
    battleGateway_->pumpCallbacks();
}

void CoopNetworkRuntime::enqueue(std::uint64_t session, Json message) {
    std::lock_guard<std::mutex> lock(inboxMutex_);
    if (session != session_) return;
    inbox_.push_back(std::move(message));
}

void CoopNetworkRuntime::processMessage(const Json& message) {
    const auto body = message.find("payload");
    if (body == message.end() || !body->is_object()) return;
    const auto type = message.value("type", std::string{});
    const auto& payload = *body;
    if (type == "ROOM_CLOSED") {
        disconnectNotice_ = "房主已关闭房间。";
        return;
    }
    if (type == "START_FAILED") {
        disconnectNotice_ = payload.value("message", "无法启动联机。");
        return;
    }
    if (type == "LOCAL_ERROR" && !connected_ && payload.value("errorCode", "") == "REQUEST_TIMEOUT") {
        disconnectNotice_ = "连接房主超时，请检查地址和端口。";
        return;
    }
    if (type == "LOCAL_ERROR" && payload.value("errorCode", "") == "DISCONNECTED") {
        disconnectNotice_ = !connected_ ? "无法连接房主，请检查地址和端口。" :
            payload.value("message", "") == "No response from the host"
                ? "房主长时间未响应，连接已断开。" : "与房主的连接已断开。";
        return;
    }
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
        const bool hadGuest = roomMembers_.size() > 1;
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
        if (hostMode_ && hadGuest && roomMembers_.size() < 2) {
            if (hasChapter_) disconnectNotice_ = "队友已离开房间。";
            else localError_ = "队友已离开，等待新玩家加入。";
        } else if (roomMembers_.size() > 1) {
            localError_.clear();
        }
        return;
    }
    if (type == "CHAPTER_STATE") {
        if (payload.value("phase", "") == "ABORTED") {
            disconnectNotice_ = hostMode_ ? "队友已离开，本次联机冒险已结束。" : "房主已离开，本次联机冒险已结束。";
            return;
        }
        chapter_ = payload;
        hasChapter_ = true;
        return;
    }
    if (type == "BATTLE_START" || type == "BATTLE_UPDATE" || type == "SYNC_RES" || type == "BATTLE_END") {
        const auto view = payload.find("snapshot");
        if (view != payload.end() && (!view->is_object() ||
            !view->contains("selfPlayerId") || view->at("selfPlayerId") != localPlayerId_)) return;
        battleGateway_->receive(message);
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
    std::lock_guard<std::mutex> lock(objectMutex_);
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

bool CoopNetworkRuntime::hasCurrentChapterBattleSnapshot() const {
    const auto expected = chapter_.value("battleId", std::string{});
    const auto id = battleGateway_->activeBattleId();
    const auto& state = battleSnapshot();
    return !id.empty() && !state.players.empty() && state.selfPlayerId == localPlayerId_ &&
        (state.phase == BattlePhase::Initializing || state.phase == BattlePhase::Player ||
         state.phase == BattlePhase::Enemy) && (expected.empty() || expected == id);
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
    return trackChapterRequest(chapterGateway_->selectChapterNode(
        nodeId, chapter_.value("revision", std::uint64_t{})));
}

std::string CoopNetworkRuntime::chapterAction(const CooperativeRoomAction& action) {
    const auto name = NetworkBattleBackend::actionName(action.kind);
    if (!hasChapter_ || !name) return {};
    if (action.isShop() && !chapter_.contains("shopView")) return {};
    const auto id = action.isShop() ? chapter_.at("shopView").value("shopId", std::string{}) : action.id;
    return trackChapterRequest(chapterGateway_->chapterAction(
        name, chapter_.value("revision", std::uint64_t{}), id, action.index));
}

std::string CoopNetworkRuntime::trackChapterRequest(std::string id) {
    trackedChapterRequestId_ = id;
    chapterActionResult_.reset();
    return id;
}

std::optional<CommandResponse> CoopNetworkRuntime::takeChapterActionResult(const std::string& requestId) {
    if (!chapterActionResult_ || chapterActionResult_->requestId != requestId) return std::nullopt;
    trackedChapterRequestId_.clear();
    return std::exchange(chapterActionResult_, std::nullopt);
}

std::string CoopNetworkRuntime::requestChapterSnapshot() {
    return chapterGateway_->requestChapterSnapshot();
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
    disconnectNotice_.clear();
    hasRoom_ = false;
    hasChapter_ = false;
    roomRevision_ = 0;
    localPlayerId_ = 0;
    hostPlayerId_ = 0;
    roomId_.clear();
    localError_.clear();
    trackedChapterRequestId_.clear();
    chapterActionResult_.reset();
    roomMembers_.clear();
    chapter_ = Json::object();
    bindBattle(*battleGateway_);
}

}  // namespace frontend::ui::runtime
