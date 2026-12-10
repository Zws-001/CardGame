#pragma once

#include "cocos2d.h"

namespace frontend {

class MultiplayerScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();
    bool init() override;
    CREATE_FUNC(MultiplayerScene);

private:
    void openRoom(bool host);
    void returnToMenu();
};

}  // namespace frontend
