#pragma once

#include <functional>
#include <string>

#include "ui/UiTheme.h"
#include "cocos2d.h"

namespace frontend::ui {

cocos2d::Label* makeLabel(
    const std::string& text,
    float fontSize,
    const cocos2d::Color4B& color = ink(),
    const cocos2d::Size& dimensions = cocos2d::Size::ZERO);

cocos2d::MenuItemLabel* makeMenuButton(
    const std::string& text,
    const cocos2d::Vec2& position,
    const std::function<void()>& onClick,
    float fontSize = 28.0f);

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
    const cocos2d::Size& dimensions = cocos2d::Size::ZERO);

}  // namespace frontend::ui
