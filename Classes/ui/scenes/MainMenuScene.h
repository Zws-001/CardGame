#pragma once

#include "cocos2d.h"

namespace frontend {

class MainMenuScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();
    bool init() override;

    CREATE_FUNC(MainMenuScene);

private:
    void startSinglePlayer();
    void startMultiplayer();
    void exitGame();
};

}  // namespace frontend
