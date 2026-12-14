#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend::ui {

struct EnemyPanelData {
    std::string name;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    std::string intent;
    std::string status;
};

class EnemyPanel : public cocos2d::Node {
public:
    static EnemyPanel* create(const EnemyPanelData& data);
    bool initWithData(const EnemyPanelData& data);
    void refresh(const EnemyPanelData& data);

private:
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* health_ = nullptr;
    cocos2d::Label* intent_ = nullptr;
    cocos2d::Label* details_ = nullptr;
    cocos2d::DrawNode* healthBar_ = nullptr;
};

}  // namespace frontend::ui
