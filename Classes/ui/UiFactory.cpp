#include "ui/UiFactory.h"

#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

#include <vector>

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

Node* makeRibbonBackButton(
    const Vec2& position,
    const std::function<void()>& onClick) {
    auto button = Node::create();
    button->setPosition(position);
    button->setContentSize(Size(190.0f, 80.0f));

    auto ribbon = DrawNode::create();
    auto fill = [ribbon](
                    const std::vector<Vec2>& points,
                    const Color4B& color) {
        ribbon->drawPolygon(
            points.data(),
            static_cast<int>(points.size()),
            toColor4F(color),
            0.0f,
            toColor4F(color));
    };
    fill(
        {
            Vec2(-82.0f, -32.0f),
            Vec2(84.0f, -32.0f),
            Vec2(61.0f, 0.0f),
            Vec2(88.0f, 32.0f),
            Vec2(-82.0f, 32.0f),
            Vec2(-54.0f, 0.0f),
        },
        Color4B(116, 25, 18, 242));
    fill(
        {
            Vec2(-81.0f, -28.0f),
            Vec2(76.0f, -28.0f),
            Vec2(56.0f, 0.0f),
            Vec2(80.0f, 28.0f),
            Vec2(-81.0f, 28.0f),
            Vec2(-57.0f, 0.0f),
        },
        Color4B(78, 16, 12, 255));
    ribbon->drawLine(
        Vec2(-82.0f, -32.0f),
        Vec2(84.0f, -32.0f),
        toColor4F(Color4B(200, 164, 93, 235)));
    button->addChild(ribbon, 0);

    const std::string arrowPath =
        AssetLibrary::uiArtwork("little_arrow");
    if (!arrowPath.empty()) {
        auto arrow = Sprite::create(arrowPath);
        if (arrow) {
            arrow->setScale(1.75f);
            arrow->setRotation(180.0f);
            arrow->setColor(Color3B(239, 231, 208));
            button->addChild(arrow, 1);
        }
    }

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [button](Touch* touch, Event*) {
        if (!button->isVisible() || !button->getParent()) {
            return false;
        }
        return Rect(-95.0f, -40.0f, 190.0f, 80.0f)
            .containsPoint(
                button->convertToNodeSpace(touch->getLocation()));
    };
    listener->onTouchEnded =
        [button, onClick](Touch* touch, Event*) {
            if (button->isVisible() &&
                button->getParent() &&
                Rect(-95.0f, -40.0f, 190.0f, 80.0f)
                    .containsPoint(
                        button->convertToNodeSpace(
                            touch->getLocation())) &&
                onClick) {
                onClick();
            }
        };
    Director::getInstance()
        ->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(listener, button);
    return button;
}

Node* makeRibbonProceedButton(
    const Vec2& position,
    const std::function<void()>& onClick) {
    auto button = Node::create();
    button->setPosition(position);
    button->setContentSize(Size(222.0f, 104.0f));

    auto image = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("proceed_button"),
        Size(222.0f, 104.0f));
    if (image) {
        button->addChild(image, 0);
    }
    auto label = makeLabel(
        "前进",
        22.0f,
        Color4B(247, 237, 211, 255));
    label->enableOutline(Color4B(58, 12, 8, 230), 2.0f);
    label->setPosition(Vec2(-22.0f, 0.0f));
    button->addChild(label, 1);

    auto mouse = EventListenerMouse::create();
    mouse->onMouseDown =
        [button, onClick](Event* event) {
            auto* mouseEvent = dynamic_cast<EventMouse*>(event);
            if (!button->isVisible() || !button->getParent() ||
                !mouseEvent) {
                return;
            }
            if (Rect(-111.0f, -52.0f, 222.0f, 104.0f)
                    .containsPoint(
                        button->convertToNodeSpace(
                            mouseEvent->getLocationInView())) &&
                onClick) {
                onClick();
            }
        };
    Director::getInstance()
        ->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(mouse, button);

    auto touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [button](Touch* current, Event*) {
        if (!button->isVisible() || !button->getParent()) {
            return false;
        }
        return Rect(-111.0f, -52.0f, 222.0f, 104.0f)
            .containsPoint(
                button->convertToNodeSpace(current->getLocation()));
    };
    touch->onTouchEnded =
        [button, onClick](Touch* current, Event*) {
            if (button->isVisible() && button->getParent() &&
                Rect(-111.0f, -52.0f, 222.0f, 104.0f)
                    .containsPoint(
                        button->convertToNodeSpace(
                            current->getLocation())) &&
                onClick) {
                onClick();
            }
        };
    Director::getInstance()
        ->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(touch, button);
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

    auto item = makeMenuButton(
        text,
        Vec2::ZERO,
        onClick,
        fontSize);
    if (auto* label =
            dynamic_cast<Label*>(item->getLabel())) {
        label->setTextColor(
            Color4B(241, 232, 211, 255));
    }
    auto menu = Menu::create(item, nullptr);
    menu->setPosition(Vec2::ZERO);
    button->addChild(menu, 1);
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
    mouse->onMouseDown =
        [](Event* event) {
            if (event) {
                event->stopPropagation();
            }
        };
    mouse->onMouseUp =
        mouse->onMouseDown;
    mouse->onMouseMove =
        [](Event* event) {
            if (event) {
                event->stopPropagation();
            }
        };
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
    const Size& dimensions) {
    auto label = makeLabel(text, fontSize, color, dimensions);
    label->setPosition(position);
    parent->addChild(label, 2);
    return label;
}

}  // namespace frontend::ui
