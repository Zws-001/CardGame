#pragma once

#include "common/CommandResponse.h"
#include "core/CooperativeAdventure.h"
#include <optional>

namespace frontend::ui::runtime {
class AdventureRuntime;
class CoopNetworkRuntime;

using RoomAction = CooperativeRoomAction;
using Choice = RoomAction::Kind;

// Each live scene owns its request. Unbound scenes (replays and map overlays) are read-only.
class ChapterRequest {
public:
    void bind(bool multiplayer);
    bool pending() const { return !id_.empty(); }
    // Success means applied locally or queued for the host. Only the latter is pending.
    bool selectNode(int nodeId);
    bool submit(const RoomAction& action);
    const std::string& errorCode() const { return error_; }
    std::optional<CommandResponse> poll(float dt);
    void clear();

private:
    AdventureRuntime* solo_ = nullptr;
    CoopNetworkRuntime* network_ = nullptr;
    std::string id_, error_;
    bool finishOnReceipt_ = false;
    float elapsed_ = 0;
};

}  // namespace frontend::ui::runtime
