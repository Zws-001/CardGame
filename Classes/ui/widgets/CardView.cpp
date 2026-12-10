#include "ui/widgets/CardView.h"

#include <utility>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kCardWidth = 156.0f;
constexpr float kCardHeight = 202.0f;

}  // namespace

CardView* CardView::create(const CardViewData& data) {
    auto view = new (std::nothrow) CardView();
    if (view && view->initWithData(data)) {
        view->autorelease();
        return view;
    }
    delete view;
    return nullptr;
}

bool CardView::initWithData(const CardViewData& data) {
    if (!Node::init()) {
        return false;
    }

    data_ = data;
    setContentSize(Size(kCardWidth, kCardHeight));
    setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    setCascadeColorEnabled(true);
    setCascadeOpacityEnabled(true);

    background_ = makePanel(
        Size(kCardWidth, kCardHeight), panel(), border());
    addChild(background_, 0);

    const std::string artPath = AssetLibrary::cardArtwork(
        data_.characterId, data_.name);
    artwork_ = AssetLibrary::createSprite(
        artPath, Size(kCardWidth - 14.0f, 105.0f));
    if (artwork_) {
        artwork_->setPosition(Vec2(0.0f, 5.0f));
        addChild(artwork_, 1);
    }

    costLabel_ = makeLabel(std::to_string(data_.cost), 24.0f, ink());
    costLabel_->setPosition(Vec2(-52.0f, 76.0f));
    addChild(costLabel_, 2);

    nameLabel_ = makeLabel(data_.name, 23.0f, ink());
    nameLabel_->setPosition(Vec2(0.0f, 76.0f));
    addChild(nameLabel_, 2);

    typeLabel_ = makeLabel(data_.type, 17.0f, inkMuted());
    typeLabel_->setPosition(Vec2(0.0f, -51.0f));
    addChild(typeLabel_, 2);

    descriptionLabel_ = makeLabel(
        data_.description, 15.0f, ink(), Size(130.0f, 42.0f));
    descriptionLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    descriptionLabel_->setVerticalAlignment(TextVAlignment::CENTER);
    descriptionLabel_->setPosition(Vec2(0.0f, -75.0f));
    addChild(descriptionLabel_, 2);

    refreshVisual();

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(CardView::onTouchBegan, this);
    listener->onTouchMoved = CC_CALLBACK_2(CardView::onTouchMoved, this);
    listener->onTouchEnded = CC_CALLBACK_2(CardView::onTouchEnded, this);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const Vec2 local =
            convertToNodeSpace(mouse->getLocationInView());
        hovered_ = Rect(
                       -kCardWidth * 0.5f,
                       -kCardHeight * 0.5f,
                       kCardWidth,
                       kCardHeight)
                       .containsPoint(local);
        refreshVisual();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);
    return true;
}

void CardView::setSelected(bool selected) {
    selected_ = selected;
    refreshVisual();
}

void CardView::setPlayable(bool playable) {
    data_.playable = playable;
    refreshVisual();
}

void CardView::setEnergyAvailable(int energy) {
    energyAvailable_ = energy;
    refreshVisual();
}

void CardView::setInteractionEnabled(bool enabled) {
    interactionEnabled_ = enabled;
}

void CardView::setTurnEnded(bool ended) {
    interactionEnabled_ = !ended;
    if (!ended) {
        setScale(1.0f);
        setOpacity(255);
        setColor(Color3B::WHITE);
        return;
    }

    setSelected(false);
    runAction(Spawn::create(
        MoveBy::create(0.24f, Vec2(0.0f, -48.0f)),
        ScaleTo::create(0.24f, 0.86f),
        FadeTo::create(0.24f, 130),
        TintTo::create(0.24f, 145, 145, 145),
        nullptr));
}

const std::string& CardView::instanceId() const {
    return data_.instanceId;
}

void CardView::setClickHandler(
    std::function<void(const std::string&)> handler) {
    clickHandler_ = std::move(handler);
}

void CardView::setDragHandler(
    std::function<void(const std::string&, const Vec2&)> handler) {
    dragHandler_ = std::move(handler);
}

bool CardView::onTouchBegan(Touch* touch, Event*) {
    if (!data_.playable || !interactionEnabled_) {
        return false;
    }
    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (!Rect(
            -kCardWidth * 0.5f,
            -kCardHeight * 0.5f,
            kCardWidth,
            kCardHeight)
             .containsPoint(local)) {
        return false;
    }
    pressed_ = true;
    dragged_ = false;
    touchStartWorld_ = touch->getLocation();
    setScale(1.08f);
    return true;
}

void CardView::onTouchMoved(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    if (touch->getLocation().distance(touchStartWorld_) > 22.0f) {
        dragged_ = true;
    }
}

void CardView::onTouchEnded(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    pressed_ = false;
    refreshVisual();

    if (dragged_ && dragHandler_) {
        dragHandler_(data_.instanceId, touch->getLocation());
        return;
    }

    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (Rect(
            -kCardWidth * 0.5f,
            -kCardHeight * 0.5f,
            kCardWidth,
            kCardHeight)
            .containsPoint(local) &&
        clickHandler_) {
        clickHandler_(data_.instanceId);
    }
}

void CardView::refreshVisual() {
    if (!background_) {
        return;
    }

    removeChild(background_, true);
    background_ = makePanel(
        Size(kCardWidth, kCardHeight),
        selected_ ? panelSecondary() : panel(),
        selected_ ? accent() : border());
    addChild(background_, 0);
    background_->setLocalZOrder(0);

    const uint8_t opacity = data_.playable ? 255 : 115;
    costLabel_->setTextColor(
        data_.cost > energyAvailable_ ? danger() : ink());
    costLabel_->setOpacity(opacity);
    nameLabel_->setOpacity(opacity);
    typeLabel_->setOpacity(opacity);
    descriptionLabel_->setOpacity(opacity);
    setScale(selected_ ? 1.04f : (hovered_ ? 1.06f : 1.0f));
}

}  // namespace frontend::ui
