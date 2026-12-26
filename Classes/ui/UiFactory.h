#pragma once

#include <functional>
#include <new>
#include <utility>
#include <string>
#include <vector>

#include "ui/UiTheme.h"
#include "ui/TouchPolicy.h"
#include "cocos2d.h"

namespace cocos2d::ui { class TextField; }

namespace frontend::ui {

// Same lifetime as cocos2d CREATE_FUNC, with arguments for custom initializers.
template<class T, class... Params, class... Args>
T* makeNode(bool (T::*init)(Params...), Args&&... args) {
    auto* node = new (std::nothrow) T();
    if (node && (node->*init)(std::forward<Args>(args)...)) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

constexpr bool touchLayout = CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID;
constexpr float dragThreshold = touchLayout ? TouchPress::threshold : 10.f;
cocos2d::Rect layoutBounds();
cocos2d::Vec2 visibleCenter();
void bindBack(cocos2d::Node* owner, std::function<void()> back);
void enableHold(cocos2d::Node* owner, cocos2d::EventListenerTouchOneByOne* listener,
                std::function<void(cocos2d::Vec2, bool)> preview, bool allowDrag = false);
cocos2d::ui::TextField* makeTextField(const std::string& placeholder, const cocos2d::Size& size,
                                       int maxLength, cocos2d::TextHAlignment alignment);

// Menu items use their parent's coordinates, including nonzero visible origins.
template<class... Items>
cocos2d::Menu* addMenu(cocos2d::Node* parent, int layer, Items*... items) {
    auto* menu = cocos2d::Menu::create(items..., nullptr);
    menu->setPosition(cocos2d::Vec2::ZERO);
    parent->addChild(menu, layer);
    return menu;
}

cocos2d::Rect centeredRect(const cocos2d::Vec2& center, const cocos2d::Size& size);

// Both press and release must hit the same local region. The optional gate only claims the press.
void bindTap(cocos2d::Node* node, std::function<bool(cocos2d::Vec2)> hit,
             std::function<void()> action, std::function<bool()> canPress = {});
void bindTap(cocos2d::Node* node, const cocos2d::Rect& bounds,
             std::function<void()> action, std::function<bool()> canPress = {},
             std::function<void(cocos2d::Vec2, bool)> preview = {});

cocos2d::Sprite* addSprite(cocos2d::Node* parent, const std::string& path,
                           const cocos2d::Size& maxSize, const cocos2d::Vec2& position, int layer);
cocos2d::Sprite* addSceneBackground(cocos2d::Node* scene, const std::string& asset, int layer = -5);

struct Border {
    cocos2d::Color4B color;
    float width;
};
void drawCutPanel(cocos2d::DrawNode* node, const cocos2d::Vec2& center, const cocos2d::Size& size,
                  float corner, const cocos2d::Color4B& fill, Border edge, float innerScale = 0,
                  Border inner = {});
void fillPolygon(cocos2d::DrawNode* node, const std::vector<cocos2d::Vec2>& points,
                 const cocos2d::Color4B& color);

void bindVerticalScroll(cocos2d::Node* owner, bool& dragging, float wheelStep,
                        std::function<bool(cocos2d::Vec2)> canDrag,
                        std::function<void(float)> scrollBy);

cocos2d::Label* makeLabel(
    const std::string& text,
    float fontSize,
    const cocos2d::Color4B& color = ink(),
    const cocos2d::Size& dimensions = cocos2d::Size::ZERO);

cocos2d::MenuItemLabel* makeMenuButton(
    const std::string& text,
    const cocos2d::Vec2& position,
    const std::function<void()>& onClick,
    float fontSize = 28.0f, const cocos2d::Color4B& color = ink());

cocos2d::Node* makeRibbonBackButton(
    const cocos2d::Vec2& position,
    const std::function<void()>& onClick);

cocos2d::Node* makeRibbonProceedButton(
    const cocos2d::Vec2& position,
    const std::function<void()>& onClick);

cocos2d::Node* makeRectangleButton(
    const std::string& text,
    const cocos2d::Vec2& position,
    const std::function<void()>& onClick,
    const cocos2d::Size& size = cocos2d::Size(260.0f, 66.0f),
    float fontSize = 22.0f);

cocos2d::Node* makeInputBlocker(
    const cocos2d::Size& size,
    const cocos2d::Vec2& position = cocos2d::Vec2::ZERO);

cocos2d::DrawNode* makePanel(
    const cocos2d::Size& size,
    const cocos2d::Color4B& fill = panel(),
    const cocos2d::Color4B& borderColor = border());

cocos2d::Label* addLabel(
    cocos2d::Node* parent,
    const std::string& text,
    float fontSize,
    const cocos2d::Vec2& position,
    const cocos2d::Color4B& color = ink(),
    const cocos2d::Size& dimensions = cocos2d::Size::ZERO, int layer = 2);

cocos2d::Label* addCenteredLabel(cocos2d::Node* parent, const std::string& text, float fontSize,
                                 const cocos2d::Vec2& position, const cocos2d::Color4B& color,
                                 const cocos2d::Size& dimensions, int layer,
                                 cocos2d::TextVAlignment vertical = cocos2d::TextVAlignment::CENTER);

}  // namespace frontend::ui
