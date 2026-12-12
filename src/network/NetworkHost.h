#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

#include "HostCommandDispatcher.h"
#include "HostServer.h"

class NetworkHost : public std::enable_shared_from_this<NetworkHost>
{
public:
    using LocalMessageHandler = std::function<void(std::string)>;
    using Endpoint = asio::ip::tcp::endpoint;

    NetworkHost(asio::io_context& io, RoomSession room, LocalMessageHandler onLocalMessage,
                std::shared_ptr<BattleBackend> battle = {});
    ~NetworkHost();

#ifdef CARDGAME_NETWORK_WITH_CORE
    static std::shared_ptr<NetworkHost> createWithCore(asio::io_context& io,
        std::string roomId, std::string roomName, std::string hostNickname,
        LocalMessageHandler onLocalMessage);
#endif

    // Call once, on the network thread or before running io_context.
    Endpoint listen(const Endpoint& endpoint);
    void submitLocal(std::string message);
    std::string request(std::string type, nlohmann::json payload = nlohmann::json::object());
    void stop();

private:
    using SessionId = HostServer::SessionId;
    using Clock = std::chrono::steady_clock;

    void receive(SessionId id, const std::string& text);
    void publish(HostCommandDispatcher::DispatchResult result, std::optional<SessionId> requester);
    void send(SessionId id, std::string message);
    void publishRoomState();
    void scheduleIdleCheck();

    asio::io_context& io_;
    RoomSession room_;
    std::shared_ptr<BattleBackend> battle_;
    HostCommandDispatcher dispatcher_;
    LocalMessageHandler onLocalMessage_;
    asio::steady_timer idleTimer_;
    std::shared_ptr<HostServer> server_;
    std::unordered_map<SessionId, Clock::time_point> activity_;
    std::atomic<std::uint64_t> nextLocalId_{1};
    bool stopping_ = false;
};

