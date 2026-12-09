#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "Client.h"
#include "Protocol.h"

class NetworkClient : public std::enable_shared_from_this<NetworkClient>
{
public:
    using Json = nlohmann::json;
    using MessageHandler = std::function<void(Json)>;
    using Endpoint = asio::ip::tcp::endpoint;

    NetworkClient(asio::io_context& io, MessageHandler onMessage);
    ~NetworkClient();

    std::string join(Endpoint endpoint, std::string nickname, std::string contentVersion);
    std::string selectCharacter(std::string characterId);
    std::string ready(bool value);
    std::string leave();
    std::string submit(std::string type, Json payload = Json::object());
    void disconnect();

private:
    using Clock = std::chrono::steady_clock;
    enum class State { Idle, Connecting, Connected };

    struct Pending
    {
        std::string type;
        Clock::time_point deadline;
    };

    std::string nextRequestId();
    void attachTransport();
    void receive(const std::string& text);
    void sendRequest(const std::string& id, const std::string& type, Json payload);
    void emitError(const std::string& id, const char* code, const std::string& message);
    void reset(const std::string& reason);
    void tick();

    asio::io_context& io_;
    MessageHandler onMessage_;
    asio::steady_timer timer_;
    std::shared_ptr<Client> transport_;
    std::atomic<std::uint64_t> nextId_{1};
    State state_ = State::Idle;
    std::uint64_t generation_ = 0;
    std::optional<JoinRequestMessage> join_;
    std::unordered_map<std::string, Pending> pending_;
    Clock::time_point connectDeadline_{};
    Clock::time_point lastReceived_{};
    Clock::time_point nextPing_{};
    std::string pingId_;
    std::string roomId_;
    std::optional<std::uint64_t> roomRevision_;
    std::string battleId_;
    std::uint64_t revision_ = 0;
    std::uint64_t lastEventId_ = 0;
    bool battleEnded_ = false;
};

