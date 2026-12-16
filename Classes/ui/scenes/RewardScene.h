#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend {

class RewardScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true);
    bool initWithOptions(
        bool multiplayer,
        bool localPlayerIsHost);
    void update(float delta) override;

private:
    void takeReward(const std::string& id, bool relic);
    void skipReward();
    void showPotionChoices();
    void leaveReward();
    bool buildDemoReward();
    bool buildNetworkReward();
    void syncNetworkReward();
    void submitNetworkReward(const std::string& action, const std::string& id = {});
    void openHudMap();
    void showHudDeck();

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool networkMode_ = false;
    bool networkActionPending_ = false;
    bool networkPotionPresent_ = false;
    std::string networkRewardError_;
    cocos2d::Label* networkHint_ = nullptr;
    std::string networkPhase_;
};

}  // namespace frontend
