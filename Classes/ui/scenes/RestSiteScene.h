#pragma once

#include <array>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace frontend::ui {
class CardGridPanel;
class TeammatePanel;
}

namespace frontend {

class RestSiteScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createCampfirePreview();
    static cocos2d::Scene* createScene(
        bool multiplayer = true,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost);
    void update(float delta) override;

private:
    enum class RestAction {
        None,
        Rest,
        Forge,
        Mend,
    };

    void chooseAction(int playerIndex, RestAction action);
    void openForgeOverlay(int playerIndex);
    void closeForgeOverlay(bool cancelSelection);
    void resolveRestSite();
    void returnToMap();
    void refreshUI(bool animateHealth = false);
    bool buildCoreRest();
    bool buildOriginalRestCore();
    bool buildOriginalRestCoop();
    bool buildNetworkRest();
    void syncNetworkRest(float delta);
    bool submitNetworkRestAction(const char* action, std::size_t index = 0);
    void setNetworkActionsEnabled(bool enabled);
    void openHudMap();
    void showHudDeck();

    bool multiplayer_ = true;
    bool localPlayerIsHost_ = true;
    bool resolved_ = false;
    std::array<RestAction, 2> selections_{
        RestAction::None, RestAction::None};
    std::array<bool, 2> actionCommitted_{false, false};
    std::array<int, 2> restHealAmounts_{0, 0};
    std::array<ui::TeammatePanel*, 2> playerPanels_{};
    std::array<cocos2d::Label*, 2> actionStatus_{};
    std::array<std::array<cocos2d::MenuItemLabel*, 3>, 2> actionButtons_{};
    std::array<std::string, 2> forgeResults_;
    cocos2d::Label* finishLabel_ = nullptr;
    cocos2d::MenuItemLabel* finishButton_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
    ui::CardGridPanel* forgePanel_ = nullptr;
    int forgePlayerIndex_ = -1;
    bool networkMode_ = false;
    bool previewCampfire_ = false;
    std::string networkActionRequestId_;
    float networkActionElapsed_ = 0.0f;
    bool networkActionSyncRequested_ = false;
    cocos2d::Label* networkHint_ = nullptr;
};

}  // namespace frontend
