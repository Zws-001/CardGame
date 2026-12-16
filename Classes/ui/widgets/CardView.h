#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"

namespace frontend::ui {

struct CardViewData {
    std::string characterId;
    std::string instanceId;
    std::string name;
    std::string type;
    std::string description;
    int cost = 0;
    bool requiresTarget = false;
    bool playable = true;
    std::string artworkId;
    bool dragToEnemy = false;
    std::string upgradedDescription;
};

cocos2d::Label* addCardText(cocos2d::Node* card, const CardViewData& data,
                            bool battle, const cocos2d::Color4B& color);
void showCardKeywords(cocos2d::Node* card, const std::string& id, bool visible);

class CardView : public cocos2d::Node {
public:
    static CardView* create(const CardViewData& data);
    bool initWithData(const CardViewData& data);

    void setSelected(bool selected);
    void setPlayable(bool playable);
    void setEnergyAvailable(int energy);
    void setInteractionEnabled(bool enabled);
    void setTurnEnded(bool ended);
    void setCardScale(float scale);
    const std::string& instanceId() const;
    void setClickHandler(std::function<void(const std::string&)> handler);
    void setDragHandler(
        std::function<void(const std::string&, const cocos2d::Vec2&)> handler);

private:
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchMoved(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);
    void refreshVisual();

    CardViewData data_;
    cocos2d::DrawNode* background_ = nullptr;
    cocos2d::Sprite* artwork_ = nullptr;
    cocos2d::Sprite* energyOrb_ = nullptr;
    cocos2d::Label* costLabel_ = nullptr;
    cocos2d::Label* nameLabel_ = nullptr;
    cocos2d::Label* typeLabel_ = nullptr;
    cocos2d::Label* descriptionLabel_ = nullptr;
    std::function<void(const std::string&)> clickHandler_;
    std::function<void(const std::string&, const cocos2d::Vec2&)> dragHandler_;
    bool selected_ = false;
    bool pressed_ = false;
    bool hovered_ = false;
    bool dragged_ = false;
    bool interactionEnabled_ = true;
    int energyAvailable_ = 99;
    float baseScale_ = 1.0f;
    cocos2d::Vec2 touchStartWorld_;
};

}  // namespace frontend::ui
