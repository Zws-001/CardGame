#pragma once

#include <asio.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "ui/runtime/BattleSession.h"

struct CooperativeRoomAction;
class NetworkBattleGateway;
class NetworkClient;
class NetworkHost;
class RemoteBattleGateway;

namespace frontend::ui::runtime {

struct CoopRoomMember {
    std::uint32_t playerId = 0;
    std::string nickname;
    std::optional<std::string> characterId;
    bool ready = false;
    bool connected = false;
};

class CoopNetworkRuntime : public BattleSession {
public:
    static CoopNetworkRuntime& instance();
    ~CoopNetworkRuntime();

    bool startHost(
        const std::string& nickname,
        std::uint16_t port = 7777);
    bool joinHost(
        const std::string& address,
        std::uint16_t port,
        const std::string& nickname);
    void leave();
    void pump();
    const std::string& disconnectNotice() const { return disconnectNotice_; }

    bool active() const;
    bool isHost() const;
    bool connected() const;
    bool hasRoom() const;
    bool hasChapter() const;
    std::string localError() const;
    void clearError();

    std::string roomId() const;
    std::string serverAddress() const;
    std::string hostJoinAddresses() const;
    std::uint64_t roomRevision() const;
    std::uint32_t localPlayerId() const;
    std::uint32_t hostPlayerId() const;
    const std::vector<CoopRoomMember>& roomMembers() const;
    const nlohmann::json& chapter() const;
    bool hasCurrentChapterBattleSnapshot() const;

    std::string selectCharacter(const std::string& characterId);
    std::string setReady(bool ready);
    std::string startChapter();
    std::string selectChapterNode(int nodeId);
    std::string chapterAction(const CooperativeRoomAction& action);
    std::optional<CommandResponse> takeChapterActionResult(const std::string& requestId);
    std::string requestChapterSnapshot();

private:
    CoopNetworkRuntime();
    void enqueue(std::uint64_t session, nlohmann::json message);
    void processMessage(const nlohmann::json& message);
    std::string submitNetwork(
        std::string type,
        nlohmann::json payload);
    std::string trackChapterRequest(std::string id);
    void resetUiState();

    asio::io_context io_;
    asio::executor_work_guard<asio::io_context::executor_type> workGuard_;
    std::thread ioThread_;
    mutable std::mutex objectMutex_;
    std::mutex inboxMutex_;
    std::shared_ptr<NetworkHost> host_;
    std::shared_ptr<NetworkClient> client_;
    std::string hostJoinAddresses_;
    std::shared_ptr<NetworkBattleGateway> chapterGateway_;
    std::shared_ptr<RemoteBattleGateway> battleGateway_;
    std::deque<nlohmann::json> inbox_;

    std::uint64_t session_ = 0;
    std::string disconnectNotice_;
    bool active_ = false;
    bool hostMode_ = false;
    bool connected_ = false;
    bool hasRoom_ = false;
    bool hasChapter_ = false;
    std::uint64_t roomRevision_ = 0;
    std::uint32_t localPlayerId_ = 0;
    std::uint32_t hostPlayerId_ = 0;
    std::string roomId_;
    std::string serverAddress_;
    std::string localError_;
    std::string trackedChapterRequestId_;
    std::optional<CommandResponse> chapterActionResult_;
    std::vector<CoopRoomMember> roomMembers_;
    nlohmann::json chapter_ = nlohmann::json::object();
};

}  // namespace frontend::ui::runtime
