#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend::ui {

struct TeammatePanelData {
    std::string name;
    std::string character;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int handCount = 0;
    std::string status;
    bool turnEnded = false;
};

class TeammatePanel : public cocos2d::Node {
public:
    static TeammatePanel* create(const TeammatePanelData& data);
    bool initWithData(const TeammatePanelData& data);
    void refresh(const TeammatePanelData& data);
    void refreshAnimated(const TeammatePanelData& data, float duration = 0.45f);

private:
    void drawHealthBar(float hpValue);

    TeammatePanelData data_;
    float displayedHp_ = 0.0f;
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* health_ = nullptr;
    cocos2d::Label* state_ = nullptr;
    cocos2d::DrawNode* healthBar_ = nullptr;
};

}  // namespace frontend::ui
