#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend {

class RewardScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();
    bool init() override;
    CREATE_FUNC(RewardScene);

private:
    void takeReward(const std::string& id, bool relic);
    void skipReward();
    void leaveReward();
};

}  // namespace frontend
