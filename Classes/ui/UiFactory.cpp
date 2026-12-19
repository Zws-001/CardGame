#include "ui/UiFactory.h"

#include "ui/UiTheme.h"
#include "ui/CocosGUI.h"
#include "ui/assets/AssetLibrary.h"

#include <cmath>
#include <algorithm>
#include <utility>

USING_NS_CC;

namespace frontend::ui {

Vec2 visibleCenter() {
    auto* director = Director::getInstance();
    const auto size = director->getVisibleSize();
    return director->getVisibleOrigin() + Vec2(size.width * .5f, size.height * .5f);
}

cocos2d::ui::TextField* makeTextField(const std::string& placeholder, const Size& size,
                                      int maxLength, TextHAlignment alignment) {
    auto* field = cocos2d::ui::TextField::create(placeholder, fontPath(), 22);
    field->setMaxLengthEnabled(true);
    field->setMaxLength(maxLength);
    field->ignoreContentAdaptWithSize(false);
    field->setTouchEnabled(true);
    field->setTouchAreaEnabled(true);
    field->setTouchSize(size);
    field->setCursorEnabled(true);
    field->setContentSize(size);
    field->setTextAreaSize(size);
    field->setTextHorizontalAlignment(alignment);
    field->setTextVerticalAlignment(TextVAlignment::CENTER);
    field->setTextColor(ink());
    field->setPlaceHolderColor(inkMuted());
    return field;
}

Rect centeredRect(const Vec2& center, const Size& size) {
    return Rect(center.x - size.width * .5f, center.y - size.height * .5f, size.width, size.height);
}

void bindTap(Node* node, std::function<bool(Vec2)> hit, std::function<void()> action,
             std::function<bool()> canPress) {
    auto inside = [node, hit = std::move(hit)](Touch* touch) {
        return hit(node->convertToNodeSpace(touch->getLocation()));
    };
    auto* listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [inside, canPress](Touch* touch, Event*) {
        return (!canPress || canPress()) && inside(touch);
    };
    listener->onTouchEnded = [inside, action](Touch* touch, Event*) {
        if (inside(touch) && action) action();
    };
    node->getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, node);
}

void bindTap(Node* node, const Rect& bounds, std::function<void()> action, std::function<bool()> canPress) {
    bindTap(node, [bounds](Vec2 p) { return bounds.containsPoint(p); }, std::move(action), std::move(canPress));
}

Sprite* addSprite(Node* parent, const std::string& path, const Size& maxSize, const Vec2& position, int layer) {
    auto* sprite = AssetLibrary::createSprite(path, maxSize);
    if (sprite) {
        sprite->setPosition(position);
        parent->addChild(sprite, layer);
    }
    return sprite;
}

Sprite* addSceneBackground(Node* scene, const std::string& asset, int layer) {
    auto* image = Sprite::create(AssetLibrary::sceneBackground(asset));
    if (!image) return nullptr;
    auto* director = Director::getInstance();
    const auto visible = director->getVisibleSize();
    const auto source = image->getContentSize();
    image->setScale(std::max(visible.width / source.width, visible.height / source.height));
    image->setPosition(visibleCenter());
    scene->addChild(image, layer);
    return image;
}

void drawCutPanel(DrawNode* node, const Vec2& center, const Size& size, float corner,
                  const Color4B& fill, Border edge, float innerScale, Border inner) {
    const float left = center.x - size.width * .5f, right = center.x + size.width * .5f;
    const float bottom = center.y - size.height * .5f, top = center.y + size.height * .5f;
    Vec2 points[] = {
        {left + corner, bottom}, {right - corner, bottom}, {right, bottom + corner}, {right, top - corner},
        {right - corner, top}, {left + corner, top}, {left, top - corner}, {left, bottom + corner}
    };
    node->drawPolygon(points, 8, toColor4F(fill), edge.width, toColor4F(edge.color));
    if (innerScale <= 0) return;
    for (auto& point : points) point = center + (point - center) * innerScale;
    node->drawPolygon(points, 8, Color4F(0, 0, 0, 0), inner.width, toColor4F(inner.color));
}

void fillPolygon(DrawNode* node, const std::vector<Vec2>& points, const Color4B& color) {
    node->drawPolygon(points.data(), static_cast<int>(points.size()), toColor4F(color), 0, toColor4F(color));
}

void bindVerticalScroll(Node* owner, bool& dragging, float wheelStep,
                        std::function<bool(Vec2)> canDrag, std::function<void(float)> scrollBy) {
    auto* wheel = EventListenerMouse::create();
    wheel->onMouseScroll = [scrollBy, wheelStep](Event* event) {
        // Desktop Cocos reports positive Y for a down-scroll. Move the content up.
        scrollBy(static_cast<EventMouse*>(event)->getScrollY() * wheelStep);
    };
    auto* drag = EventListenerTouchOneByOne::create();
    drag->setSwallowTouches(false);
    drag->onTouchBegan = [canDrag, &dragging](Touch* touch, Event*) {
        dragging = false;
        return canDrag(touch->getLocation());
    };
    drag->onTouchMoved = [scrollBy, &dragging](Touch* touch, Event*) {
        const float distance = touch->getLocation().y - touch->getStartLocation().y;
        if (!dragging && std::abs(distance) <= 10.f) return;
        scrollBy(dragging ? touch->getDelta().y : distance);
        // Keep this set until the next press so releasing a drag cannot select an item.
        dragging = true;
    };
    auto* dispatcher = owner->getEventDispatcher();
    dispatcher->addEventListenerWithSceneGraphPriority(wheel, owner);
    dispatcher->addEventListenerWithSceneGraphPriority(drag, owner);
}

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
    float fontSize, const Color4B& color) {
    auto label = makeLabel(text, fontSize, color);
    auto item = MenuItemLabel::create(
        label, [onClick](Ref*) { onClick(); });
    item->setPosition(position);
    return item;
}

namespace {
Node* ribbonButton(const Vec2& position, const Size& size, const std::function<void()>& onClick) {
    auto* button = Node::create();
    button->setPosition(position);
    button->setContentSize(size);
    const Rect bounds = centeredRect(Vec2::ZERO, size);
    bindTap(button, [button, bounds](Vec2 point) {
        return button->isVisible() && button->getParent() && bounds.containsPoint(point);
    }, onClick);
    return button;
}
}  // namespace

Node* makeRibbonBackButton(const Vec2& position, const std::function<void()>& onClick) {
    auto* button = ribbonButton(position, Size(190, 80), onClick);
    auto* ribbon = DrawNode::create();
    fillPolygon(ribbon, {{-82,-32}, {84,-32}, {61,0}, {88,32}, {-82,32}, {-54,0}}, Color4B(116,25,18,242));
    fillPolygon(ribbon, {{-81,-28}, {76,-28}, {56,0}, {80,28}, {-81,28}, {-57,0}}, Color4B(78,16,12,255));
    ribbon->drawLine(Vec2(-82, -32), Vec2(84, -32), toColor4F(Color4B(200, 164, 93, 235)));
    button->addChild(ribbon, 0);

    const auto path = AssetLibrary::uiArtwork("little_arrow");
    if (auto* arrow = path.empty() ? nullptr : Sprite::create(path)) {
        arrow->setScale(1.75f);
        arrow->setRotation(180.f);
        arrow->setColor(Color3B(239, 231, 208));
        button->addChild(arrow, 1);
    }
    return button;
}

Node* makeRibbonProceedButton(const Vec2& position, const std::function<void()>& onClick) {
    const Size size(222, 104);
    auto* button = ribbonButton(position, size, onClick);
    addSprite(button, AssetLibrary::uiArtwork("proceed_button"), size, Vec2::ZERO, 0);
    auto* label = addLabel(button, "前进", 22.f, Vec2(-22, 0), Color4B(247, 237, 211, 255), Size::ZERO, 1);
    label->enableOutline(Color4B(58, 12, 8, 230), 2.f);

    return button;
}

Node* makeRectangleButton(
    const std::string& text,
    const Vec2& position,
    const std::function<void()>& onClick,
    const Size& size,
    float fontSize) {
    auto button = Node::create();
    button->setContentSize(size);
    button->setPosition(position);
    auto frame = makePanel(
        size,
        Color4B(39, 31, 25, 245),
        Color4B(154, 120, 73, 245));
    button->addChild(frame, 0);

    auto* item = makeMenuButton(text, Vec2::ZERO, onClick, fontSize, Color4B(241, 232, 211, 255));
    addMenu(button, 1, item);
    return button;
}

Node* makeInputBlocker(
    const Size& size,
    const Vec2& position) {
    auto blocker = Node::create();
    blocker->setContentSize(size);
    blocker->setPosition(position);

    auto touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan =
        [](Touch*, Event*) { return true; };
    Director::getInstance()
        ->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(
            touch, blocker);

    auto mouse = EventListenerMouse::create();
    const auto block = [](Event* event) { event->stopPropagation(); };
    mouse->onMouseDown = block;
    mouse->onMouseUp = block;
    mouse->onMouseMove = block;
    mouse->onMouseScroll = block;
    Director::getInstance()
        ->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(
            mouse, blocker);
    return blocker;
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
    const Size& dimensions, int layer) {
    auto label = makeLabel(text, fontSize, color, dimensions);
    label->setPosition(position);
    parent->addChild(label, layer);
    return label;
}

Label* addCenteredLabel(Node* parent, const std::string& text, float fontSize, const Vec2& position,
                        const Color4B& color, const Size& dimensions, int layer, TextVAlignment vertical) {
    auto* label = addLabel(parent, text, fontSize, position, color, dimensions, layer);
    label->setAlignment(TextHAlignment::CENTER, vertical);
    return label;
}

}  // namespace frontend::ui
