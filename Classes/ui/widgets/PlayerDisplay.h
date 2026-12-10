#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend::ui {

struct PlayerDisplayData {
    std::string name;
    std::string characterId;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int handCount = 0;
    std::string status;
    bool turnEnded = false;
    bool local = false;
};

class PlayerDisplay : public cocos2d::Node {
public:
    static PlayerDisplay* create(const PlayerDisplayData& data);
    bool initWithData(const PlayerDisplayData& data);
    void refresh(const PlayerDisplayData& data);

private:
    cocos2d::Sprite* portrait_ = nullptr;
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* nameShadow_ = nullptr;
    cocos2d::Label* health_ = nullptr;
    cocos2d::Sprite* blockIcon_ = nullptr;
    cocos2d::Label* block_ = nullptr;
    cocos2d::Label* details_ = nullptr;
    cocos2d::DrawNode* statusLayer_ = nullptr;
};

}  // namespace frontend::ui
