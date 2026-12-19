#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/ChapterRequest.h"

struct MapNode;

namespace frontend {
namespace ui::runtime { struct ReplayTimeline; }

class AdventureMapScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createReplay(std::shared_ptr<const ui::runtime::ReplayTimeline> run,
                                         int previewNodeId = 0);
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true,
        const std::string& returnLabel = {});
    bool init() override;
    void update(float delta) override;
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost);

private:
    std::shared_ptr<const ui::runtime::ReplayTimeline> replay_;
    int previewNodeId_ = 0;
    void buildMap(const std::vector<MapNode>& nodes, const std::vector<int>& available, int current);
    void addLegend(float mapLeft, float mapWidth);
    void chooseNode(int nodeId);
    void enterRoom(const std::string& phase);
    void updateHint(const std::string& text);

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    std::string returnLabel_;
    ui::runtime::ChapterRequest request_;
    std::string networkPhase_;
    std::uint64_t networkRevision_ = 0;
    float networkBattleWaitElapsed_ = 0.0f;
    bool networkBattleSnapshotRequested_ = false;
    float guestMapSyncElapsed_ = 0.0f;
    cocos2d::Label* hint_ = nullptr;
    bool mapDragging_ = false;
};

}  // namespace frontend
