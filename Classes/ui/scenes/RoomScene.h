#pragma once

#include <cstddef>
#include <vector>

#include "cocos2d.h"

namespace frontend {

class RoomScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(bool host);
    bool initWithHost(bool host);
    void update(float delta) override;

private:
    void toggleReady();
    void startBattle();
    void leaveRoom();
    void selectCharacter(const std::string& characterId);
    void refreshStatus();
    bool allMembersReady() const;

    bool host_ = true;
    bool enteredChapter_ = false;
    struct MemberRow {
        cocos2d::Node* panel;
        cocos2d::Label* name;
        cocos2d::Label* state;
    };
    cocos2d::Node* memberLayer_ = nullptr;
    std::vector<MemberRow> rows_;
    cocos2d::MenuItemLabel* readyButton_ = nullptr;
    cocos2d::MenuItemLabel* startButton_ = nullptr;
    cocos2d::Label* hostAddressLabel_ = nullptr;
    cocos2d::Label* roomHint_ = nullptr;
};

}  // namespace frontend
