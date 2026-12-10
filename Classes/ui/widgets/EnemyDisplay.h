#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"

namespace frontend::ui {

struct EnemyDisplayData {
    std::string monsterId;
    std::string name;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    std::string intent;
    std::string status;
    bool boss = false;
};

class EnemyDisplay : public cocos2d::Node {
public:
    static EnemyDisplay* create(const EnemyDisplayData& data);
    bool initWithData(const EnemyDisplayData& data);
    void refresh(const EnemyDisplayData& data);

private:
    struct HoverRegion {
        cocos2d::Rect area;
        std::string description;
    };

    cocos2d::Sprite* portrait_ = nullptr;
    cocos2d::Node* intentGroup_ = nullptr;
    cocos2d::Node* statusGroup_ = nullptr;
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* nameShadow_ = nullptr;
    cocos2d::Label* health_ = nullptr;
    cocos2d::Sprite* blockIcon_ = nullptr;
    cocos2d::Label* block_ = nullptr;
    cocos2d::Label* tooltip_ = nullptr;
    cocos2d::DrawNode* healthLayer_ = nullptr;
    std::vector<HoverRegion> hoverRegions_;
};

}  // namespace frontend::ui
