#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ui/runtime/BattleSession.h"

struct CooperativeRoomAction;
class LocalBattleGateway;

namespace frontend::ui::runtime {

class AdventureRuntime : public BattleSession {
public:
    static AdventureRuntime& instance();

    bool start(const std::string& roomCharacterId);
    void reset();
    bool active() const;

    const AdventureController& controller() const;
    AdventureSnapshot adventure() const;
    const MapDTO& map() const;
    const MapNode* findNode(int nodeId) const;

    bool selectNode(int nodeId);
    bool beginBattle();
    bool battleActive() const;
    void pumpBattle();
    void stopBattle();

    std::string act(const CooperativeRoomAction& action);
    bool historySaveFailed() const { return saveFailed_; }


private:
    AdventureRuntime() = default;
    ~AdventureRuntime();

    using Action = cardgame::replay::AdventureReplay::Action;
    bool record(bool accepted, Action action);
    void saveHistory();
    std::vector<Action> actions_;
    bool saveFailed_ = false;

    AdventureController controller_;
    MapDTO map_{};
    std::unique_ptr<LocalBattleGateway> gateway_;
    bool summaryCommitted_ = false;
};

}  // namespace frontend::ui::runtime
