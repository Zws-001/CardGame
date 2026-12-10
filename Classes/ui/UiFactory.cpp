#include "ui/UiFactory.h"

#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {

Label* makeLabel(
    const std::string& text,
    float fontSize,
    const Color4B& color,
    const Size& dimensions) {
    auto label = Label::createWithTTF(text, fontPath(), fontSize);
    label->setTextColor(color);
    if (dimensions.width > 0.0f || dimensions.height > 0.0f) {
        label->setDimensions(dimensions.width, dimensions.height);
        label->setHorizontalAlignment(TextHAlignment::LEFT);
        label->setVerticalAlignment(TextVAlignment::TOP);
    }
    return label;
}

MenuItemLabel* makeMenuButton(
    const std::string& text,
    const Vec2& position,
    const std::function<void()>& onClick,
    float fontSize) {
    auto label = makeLabel(text, fontSize, ink());
    auto item = MenuItemLabel::create(
        label, [onClick](Ref*) { onClick(); });
    item->setPosition(position);
    return item;
}

DrawNode* makePanel(
    const Size& size,
    const Color4B& fill,
    const Color4B& borderColor) {
    auto panel = DrawNode::create();
    const Vec2 half(size.width * 0.5f, size.height * 0.5f);
    panel->drawSolidRect(Vec2(-half.x, -half.y), half, toColor4F(fill));
    panel->drawRect(Vec2(-half.x, -half.y), half, toColor4F(borderColor));
    return panel;
}

Label* addLabel(
    Node* parent,
    const std::string& text,
    float fontSize,
    const Vec2& position,
    const Color4B& color,
    const Size& dimensions) {
    auto label = makeLabel(text, fontSize, color, dimensions);
    label->setPosition(position);
    parent->addChild(label, 2);
    return label;
}

}  // namespace frontend::ui
