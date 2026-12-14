#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace frontend {

class AdventureMapScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true,
        const std::string& returnLabel = {});
    bool init() override;
    void update(float delta) override;
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost);

private:
    bool buildSinglePlayerMap();
    bool buildCoreMap();
    bool buildCoreMapScrollable();
    bool buildMultiplayerMap();
    void openBattle(bool boss);
    void selectMultiplayerNode(const std::string& nodeId);
    void chooseNetworkNode(int nodeId);
    void syncNetworkChapter();
    void chooseMapNode(const std::string& nodeId);
    void chooseCoreNode(int nodeId);
    void enterCoreNode(int nodeId);
    void showCoreShop();
    void showCoreDeck();
    void showNetworkDeck();
    void setCoreMapScroll(float offset);
    void updateCoreMapScroll();
    void simulateTeammateSelection();
    void enterSelectedNode();
    void refreshRouteMarkers();
    void returnToMenu();
    void updateHint(const std::string& text);

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    std::string returnLabel_;
    bool chapterNavigationLocked_ = false;
    std::string networkPhase_;
    std::uint64_t networkRevision_ = 0;
    float networkRequestElapsed_ = 0.0f;
    bool networkSnapshotRequested_ = false;
    float networkBattleWaitElapsed_ = 0.0f;
    bool networkBattleSnapshotRequested_ = false;
    float guestMapSyncElapsed_ = 0.0f;
    cocos2d::Label* hint_ = nullptr;
    cocos2d::Label* consensusLabel_ = nullptr;
    cocos2d::Node* routeMarkerLayer_ = nullptr;
    cocos2d::Node* coreMapCanvas_ = nullptr;
    cocos2d::Node* menuBackButton_ = nullptr;
    bool deckPanelOpen_ = false;
    float coreMapScroll_ = 0.0f;
    float coreMapScrollMax_ = 0.0f;
    float coreMapViewportHeight_ = 0.0f;
    float coreMapDragStartY_ = 0.0f;
    float coreMapDragLastY_ = 0.0f;
    bool coreMapDragging_ = false;
    std::vector<cocos2d::Vec2> nodePositions_;
};

}  // namespace frontend
