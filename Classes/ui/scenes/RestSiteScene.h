#pragma once

#include <array>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace frontend::ui {
class CardGridPanel;
}

#include <memory>

namespace frontend {
namespace ui::runtime { struct ReplayCursor; }

class RestSiteScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = true,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost,
                         std::shared_ptr<const ui::runtime::ReplayCursor> replay = {});
    void update(float delta) override;

private:
    std::shared_ptr<const ui::runtime::ReplayCursor> replay_;
    void addCampfire(const cocos2d::Vec2& center);
    void addOptions(const cocos2d::Vec2& center, float promptY, bool hatch);
    void rest();
    void finishSoloAction();
    void openForgeOverlay();
    void closeForgeOverlay();
    void syncNetworkRest(float delta);
    bool submitNetworkRestAction(const char* action, std::size_t index = 0);
    void setActionsEnabled(bool enabled);
    void openHudMap();
    void showHudDeck();

    bool multiplayer_ = true;
    bool localPlayerIsHost_ = true;
    std::array<cocos2d::MenuItemLabel*, 3> actionButtons_{};
    ui::CardGridPanel* forgePanel_ = nullptr;
    std::string networkActionRequestId_;
    float networkActionElapsed_ = 0.0f;
    bool networkActionSyncRequested_ = false;
    cocos2d::Label* hint_ = nullptr;
};

}  // namespace frontend
