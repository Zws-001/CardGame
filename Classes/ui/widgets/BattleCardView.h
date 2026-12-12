#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"
#include "ui/widgets/CardView.h"

namespace frontend::ui {

class BattleCardView : public cocos2d::Node {
public:
    static BattleCardView* create(const CardViewData& data);
    bool initWithData(const CardViewData& data);

    void setSelected(bool selected);
    void setHovered(bool hovered);
    void setPlayable(bool playable);
    void setEnergyAvailable(int energy);
    void setInteractionEnabled(bool enabled);
    void setTurnEnded(bool ended);
    const std::string& instanceId() const;
    void setClickHandler(std::function<void(const std::string&)> handler);
    void setDragHandler(
        std::function<void(const std::string&, const cocos2d::Vec2&)> handler);

private:
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchMoved(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchCancelled(cocos2d::Touch* touch, cocos2d::Event* event);
    void restoreAfterDrag();
    void refreshVisual();

    CardViewData data_;
    cocos2d::DrawNode* background_ = nullptr;
    cocos2d::Sprite* artwork_ = nullptr;
    cocos2d::Sprite* energyOrb_ = nullptr;
    cocos2d::Label* costLabel_ = nullptr;
    cocos2d::Label* nameLabel_ = nullptr;
    cocos2d::Label* nameShadow_ = nullptr;
    cocos2d::Label* typeLabel_ = nullptr;
    cocos2d::Label* descriptionLabel_ = nullptr;
    std::function<void(const std::string&)> clickHandler_;
    std::function<void(const std::string&, const cocos2d::Vec2&)> dragHandler_;
    bool selected_ = false;
    bool pressed_ = false;
    bool hovered_ = false;
    bool dragged_ = false;
    bool interactionEnabled_ = true;
    bool turnEnded_ = false;
    int energyAvailable_ = 99;
    cocos2d::Vec2 touchStartWorld_;
    cocos2d::Vec2 dragStartPosition_;
    int dragStartZOrder_ = 0;
};

}  // namespace frontend::ui
