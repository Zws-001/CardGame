#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"

#include <memory>

namespace frontend {
namespace ui::runtime { struct ReplayCursor; }

class RewardScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost,
                         std::shared_ptr<const ui::runtime::ReplayCursor> replay = {});
    void update(float delta) override;

private:
    std::shared_ptr<const ui::runtime::ReplayCursor> replay_;
    void takeReward(const std::string& id, bool relic);
    void skipReward();
    void showPotionChoices();
    void showCardChoices(const std::vector<std::string>& choices);
    void showRelicChoices(const std::vector<std::string>& choices);
    void claimPotion();
    void continueSolo();
    void syncNetworkReward();
    void submitNetworkReward(const std::string& action, const std::string& id = {}, std::size_t slot = 0);
    void openHudMap();
    void showHudDeck();

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool networkActionPending_ = false;
    bool networkPotionPresent_ = false;
    std::string networkRewardError_;
    cocos2d::Label* networkHint_ = nullptr;
    std::string networkPhase_;
};

}  // namespace frontend
