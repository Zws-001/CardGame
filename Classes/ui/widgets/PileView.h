#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"

namespace frontend::ui {

class PileView : public cocos2d::Node {
public:
    static PileView* create(
        const std::string& title,
        int count,
        const std::string& characterId = "ironclad");
    bool initWithData(
        const std::string& title,
        int count,
        const std::string& characterId);

    void setCount(int count);
    void setCharacterId(const std::string& characterId);
    void setClickHandler(std::function<void()> handler);

private:
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);
    void refresh();

    std::string title_;
    std::string characterId_;
    int count_ = 0;
    cocos2d::DrawNode* background_ = nullptr;
    cocos2d::Sprite* backArtwork_ = nullptr;
    cocos2d::Label* countLabel_ = nullptr;
    std::function<void()> clickHandler_;
    bool pressed_ = false;
};

}  // namespace frontend::ui
