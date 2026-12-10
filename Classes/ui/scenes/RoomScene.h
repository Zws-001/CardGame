#pragma once

#include <cstddef>
#include <vector>

#include "cocos2d.h"

namespace frontend {

class RoomScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(bool host);
    bool initWithHost(bool host);

private:
    void toggleReady();
    void startBattle();
    void leaveRoom();
    void refreshStatus();
    bool allMembersReady() const;

    bool host_ = true;
    bool ready_ = false;
    std::size_t localMemberIndex_ = 0;
    std::vector<cocos2d::Label*> memberStatusLabels_;
    cocos2d::MenuItemLabel* readyButton_ = nullptr;
    cocos2d::MenuItemLabel* startButton_ = nullptr;
    cocos2d::Label* roomHint_ = nullptr;
};

}  // namespace frontend
