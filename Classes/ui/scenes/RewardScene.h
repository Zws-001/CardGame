#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"

#include <memory>

namespace frontend {
namespace ui::runtime { struct ReplayCursor; }

class RewardScene : public cocos2d::Scene {
public:
    static bool acceptsPhase(const std::string& phase) {
        return phase == "REWARD" || phase == "RELIC_REWARD" || phase == "POTION_REWARD";
    }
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
    void showPotionChoices(const std::string& reward, const std::vector<std::string>& bag);
    void showCardChoices(const std::vector<std::string>& choices);
    void showRelicChoices(const std::vector<std::string>& choices);
    void takePotion(const std::string& action, std::size_t slot = 0);
    void continueSolo();
    void syncNetworkReward();
    void submitNetworkReward(const std::string& action, const std::string& id = {}, std::size_t slot = 0);
    void openHudMap();
    void showHudDeck();

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool actionPending_ = false;
    std::string requestId_;
    float requestElapsed_ = 0;
    bool networkPotionPresent_ = false;
    cocos2d::Label* hint_ = nullptr;
    std::string rewardPhase_;
};

}  // namespace frontend
