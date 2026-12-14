#pragma once

#include <vector>

#include "cocos2d.h"

namespace frontend {

class TreasureScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = true,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost);

private:
    void selectRelic(int relicIndex);
    void cycleTeammateSelection();
    void claimRelic();
    void returnToMap();
    void refreshMarkers();

    bool multiplayer_ = true;
    bool localPlayerIsHost_ = true;
    bool claimed_ = false;
    bool avatarDisplayReady_ = false;
    int localSelection_ = -1;
    int teammateSelection_ = -1;
    std::vector<cocos2d::Vec2> relicPositions_;
    cocos2d::Node* markerLayer_ = nullptr;
    cocos2d::Label* teammateLabel_ = nullptr;
    cocos2d::MenuItemLabel* claimButton_ = nullptr;
    cocos2d::Label* claimLabel_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
};

}  // namespace frontend
