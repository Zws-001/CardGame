#pragma once

#include "cocos2d.h"

namespace frontend {

class RewardScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();
    bool init() override;
    CREATE_FUNC(RewardScene);

private:
    void takeReward();
    void skipReward();
};

}  // namespace frontend
