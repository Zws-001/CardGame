#pragma once

#include "cocos2d.h"

namespace frontend::ui {

class EnergyOrb : public cocos2d::Node {
public:
    CREATE_FUNC(EnergyOrb);
    bool init() override;
    void setEnergy(int current, int maximum);

private:
    void drawOrb(bool highlighted);

    cocos2d::DrawNode* orb_ = nullptr;
    cocos2d::Sprite* artwork_ = nullptr;
    cocos2d::Label* count_ = nullptr;
    bool highlighted_ = false;
};

}  // namespace frontend::ui
