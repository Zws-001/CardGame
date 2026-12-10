#pragma once

#include "cocos2d.h"

namespace frontend {

class ResultScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool victory,
        bool multiplayer = false,
        bool localPlayerIsHost = true,
        bool floorComplete = false);
    bool initWithOptions(
        bool victory,
        bool multiplayer,
        bool localPlayerIsHost,
        bool floorComplete);

private:
    void restart();
    void returnToMenu();
    void returnToRoom();
    void returnToMultiplayerLobby();
    bool victory_ = true;
    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool floorComplete_ = false;
};

}  // namespace frontend
