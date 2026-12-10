#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"

namespace frontend {

class AdventureMapScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true,
        bool returnToBattle = false);
    bool init() override;
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost);

private:
    bool buildSinglePlayerMap();
    bool buildMultiplayerMap();
    void openBattle(bool boss);
    void selectMultiplayerNode(const std::string& nodeId);
    void chooseMapNode(const std::string& nodeId);
    void simulateTeammateSelection();
    void enterSelectedNode();
    void refreshRouteMarkers();
    void returnToMenu();
    void updateHint(const std::string& text);

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool returnToBattle_ = false;
    cocos2d::Label* hint_ = nullptr;
    cocos2d::Label* consensusLabel_ = nullptr;
    cocos2d::Node* routeMarkerLayer_ = nullptr;
    std::vector<cocos2d::Vec2> nodePositions_;
};

}  // namespace frontend
