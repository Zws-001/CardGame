#pragma once

#include "cocos2d.h"

namespace frontend::ui {

class EnergyOrb : public cocos2d::Node {
public:
    static EnergyOrb* create();
    bool init() override;
    void setEnergy(int current, int maximum);
    void setHighlighted(bool highlighted);

private:
    void refresh();

    cocos2d::DrawNode* orb_ = nullptr;
    cocos2d::Sprite* artwork_ = nullptr;
    cocos2d::Label* count_ = nullptr;
    int current_ = 0;
    int maximum_ = 0;
    bool highlighted_ = false;
};

}  // namespace frontend::ui
