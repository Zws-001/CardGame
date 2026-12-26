#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"
#include "ui/CardPresentation.h"

namespace frontend::ui {

// Labels and sprites are owned by the card node. Each view keeps its own input and frame.
class CardFace {
public:
    enum class Style { Grid, Hand };
    void build(cocos2d::Node* parent, const CardViewData& data, Style style);
    void refresh(bool affordable, uint8_t opacity);

private:
    bool hand_ = false;
    cocos2d::Sprite* artwork_ = nullptr;
    cocos2d::Label* cost_ = nullptr;
    cocos2d::Label* title_ = nullptr;
    cocos2d::Label* shadow_ = nullptr;
    cocos2d::Label* type_ = nullptr;
    cocos2d::Label* description_ = nullptr;
};

void enableCardPreview(cocos2d::Node* owner, cocos2d::EventListenerTouchOneByOne* listener,
                       const CardViewData& data, bool draggable);
void showCardKeywords(cocos2d::Node* card, const std::string& id, bool visible);

class CardView : public cocos2d::Node {
public:
    static CardView* create(const CardViewData& data);
    bool initWithData(const CardViewData& data);

    void setSelected(bool selected);
    void setInteractionEnabled(bool enabled);
    void setCardScale(float scale);
    void setClickHandler(std::function<void(const std::string&)> handler);

private:
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event* event);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event* event);
    bool containsPoint(const cocos2d::Vec2& world) const;
    void updateScale();
    void refreshFrame();

    CardViewData data_;
    cocos2d::DrawNode* background_ = nullptr;
    CardFace face_;
    std::function<void(const std::string&)> clickHandler_;
    bool selected_ = false;
    bool pressed_ = false;
    bool hovered_ = false;
    bool interactionEnabled_ = true;
    float baseScale_ = 1.0f;
};

}  // namespace frontend::ui
