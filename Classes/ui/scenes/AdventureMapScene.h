#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "cocos2d.h"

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
    void enableMapScroll();
    void chooseNetworkNode(int nodeId);
    void syncNetworkChapter();
    void chooseCoreNode(int nodeId);
    void enterCoreNode(int nodeId);
    void showDeck();
    void setMapScroll(float offset);
    void updateMapScroll();
    void updateHint(const std::string& text);

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    std::string returnLabel_;
    bool chapterNavigationLocked_ = false;
    std::string networkPhase_;
    std::uint64_t networkRevision_ = 0;
    float networkRequestElapsed_ = 0.0f;
    bool networkSnapshotRequested_ = false;
    float networkChapterPollElapsed_ = 0.0f;
    float networkBattleWaitElapsed_ = 0.0f;
    bool networkBattleSnapshotRequested_ = false;
    float guestMapSyncElapsed_ = 0.0f;
    cocos2d::Label* hint_ = nullptr;
    cocos2d::Node* mapCanvas_ = nullptr;
    bool deckPanelOpen_ = false;
    float mapScroll_ = 0.0f;
    float mapScrollMax_ = 0.0f;
    float mapViewportHeight_ = 0.0f;
    float mapDragStartY_ = 0.0f;
    float mapDragLastY_ = 0.0f;
    bool mapDragging_ = false;
};

}  // namespace frontend
