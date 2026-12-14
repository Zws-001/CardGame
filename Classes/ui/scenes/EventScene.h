#pragma once

#include <array>
#include <string>

#include "cocos2d.h"

namespace frontend::ui {
class TeammatePanel;
}

namespace frontend {

class EventScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = true,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost);

private:
    void chooseEggOption(int playerIndex, int optionIndex);
    void returnToMap();
    void refreshUI();

    bool multiplayer_ = true;
    bool localPlayerIsHost_ = true;
    std::array<int, 2> choices_{-1, -1};
    std::array<ui::TeammatePanel*, 2> playerPanels_{};
    std::array<std::array<cocos2d::MenuItemLabel*, 2>, 2> optionButtons_{};
    std::array<cocos2d::Label*, 2> selectionLabels_{};
    cocos2d::Label* exitLabel_ = nullptr;
    cocos2d::MenuItemLabel* exitButton_ = nullptr;
    cocos2d::Label* resultLabel_ = nullptr;
};

}  // namespace frontend
