#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend::ui {

struct PlayerPanelData {
    std::string name;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int energy = 0;
    int maxEnergy = 0;
    std::string relic;
    std::string status;
};

class PlayerPanel : public cocos2d::Node {
public:
    static PlayerPanel* create(const PlayerPanelData& data);
    bool initWithData(const PlayerPanelData& data);
    void refresh(const PlayerPanelData& data);

private:
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* health_ = nullptr;
    cocos2d::Label* resources_ = nullptr;
    cocos2d::Label* details_ = nullptr;
    cocos2d::DrawNode* healthBar_ = nullptr;
};

}  // namespace frontend::ui
