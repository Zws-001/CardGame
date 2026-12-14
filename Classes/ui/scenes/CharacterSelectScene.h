#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend {

class CharacterSelectScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();
    bool init() override;
    CREATE_FUNC(CharacterSelectScene);

private:
    void chooseCharacter(const std::string& characterId);
    void returnToMenu();
};

}  // namespace frontend
