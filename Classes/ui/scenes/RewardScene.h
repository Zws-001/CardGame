#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/ChapterRequest.h"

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
    void submitReward(const ui::runtime::RoomAction& action);
    void rewardFailed(const std::string& message);
    void skipReward();
    void showPotionChoices(const std::string& reward, const std::vector<std::string>& bag);
    void showCardChoices(const std::vector<std::string>& choices);
    void showRelicChoices(const std::vector<std::string>& choices);
    bool actionPending() const { return leaving_ || request_.pending(); }

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool leaving_ = false;
    ui::runtime::ChapterRequest request_;
    bool networkPotionPresent_ = false;
    cocos2d::Node* rewardHeader_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
    std::string rewardPhase_;
};

}  // namespace frontend
