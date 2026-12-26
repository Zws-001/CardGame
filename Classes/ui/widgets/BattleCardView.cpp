#include "ui/widgets/BattleCardView.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kCardWidth = 176.0f;
constexpr float kCardHeight = 270.0f;

}  // namespace

BattleCardView* BattleCardView::create(const CardViewData& data) {
    return makeNode(&BattleCardView::initWithData, data);
}

bool BattleCardView::initWithData(const CardViewData& data) {
    if (!Node::init()) {
        return false;
    }
    data_ = data;
    setContentSize(Size(kCardWidth, kCardHeight));
    background_ = DrawNode::create();
    addChild(background_, 0);

    face_.build(this, data_, CardFace::Style::Hand);
    auto artFrame = DrawNode::create();
    artFrame->drawRect(
        Vec2(-76.0f, -37.0f),
        Vec2(76.0f, 89.0f),
        toColor4F(Color4B(87, 61, 38, 220)));
    addChild(artFrame, 2);

    refreshVisual();

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(BattleCardView::onTouchBegan, this);
    listener->onTouchMoved = CC_CALLBACK_2(BattleCardView::onTouchMoved, this);
    listener->onTouchEnded = CC_CALLBACK_2(BattleCardView::onTouchEnded, this);
    listener->onTouchCancelled =
        CC_CALLBACK_2(BattleCardView::onTouchCancelled, this);
    enableCardPreview(this, listener, data_, true);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

    return true;
}

void BattleCardView::setSelected(bool selected) {
    selected_ = selected;
    refreshVisual();
}

void BattleCardView::setHovered(bool hovered) {
    showCardKeywords(this, data_.artworkId, hovered && !pressed_ && !turnEnded_);
    if (hovered_ == hovered) {
        return;
    }
    hovered_ = hovered;
    refreshVisual();
}

void BattleCardView::setEnergyAvailable(int energy) {
    energyAvailable_ = energy;
    refreshVisual();
}

bool BattleCardView::refreshIfSameCard(const CardViewData& data) {
    if (data.instanceId != data_.instanceId || data.artworkId != data_.artworkId ||
        data.name != data_.name || data.cost != data_.cost || data.description != data_.description)
        return false;
    if (data.playable != data_.playable) {
        data_.playable = data.playable;
        refreshVisual();
    }
    return true;
}

void BattleCardView::setTurnEnded(bool ended) {
    if (ended) setHovered(false);
    turnEnded_ = ended;
    selected_ = false;
    setColor(ended ? Color3B(130, 130, 130) : Color3B::WHITE);
    setOpacity(ended ? 155 : 255);
    refreshVisual();
}

const std::string& BattleCardView::instanceId() const {
    return data_.instanceId;
}

void BattleCardView::setClickHandler(
    std::function<void(const std::string&)> handler) {
    clickHandler_ = std::move(handler);
}

void BattleCardView::setDragHandler(
    std::function<void(const std::string&, const Vec2&)> handler) {
    dragHandler_ = std::move(handler);
}

bool BattleCardView::onTouchBegan(Touch* touch, Event*) {
    if (!touchLayout && (!data_.playable || turnEnded_)) {
        return false;
    }
    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (!centeredRect(Vec2::ZERO, Size(kCardWidth, kCardHeight))
             .containsPoint(local)) {
        return false;
    }
    pressed_ = true;
    setHovered(false);
    dragged_ = false;
    touchStartWorld_ = touch->getLocation();
    dragStartPosition_ = getPosition();
    dragStartZOrder_ = getLocalZOrder();
    return true;
}

void BattleCardView::onTouchMoved(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    const Vec2 delta = touch->getLocation() - touchStartWorld_;
    if (!dragged_ && delta.length() > dragThreshold && data_.playable && !turnEnded_) {
        stopAllActions();
        dragged_ = true;
        setLocalZOrder(100);
    }
    if (dragged_) {
        setPosition(dragStartPosition_ + delta);
        setScale(1.03f);
    }
}

void BattleCardView::onTouchEnded(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    pressed_ = false;
    if (turnEnded_ || !data_.playable) return restoreAfterDrag();
    if (dragged_ && dragHandler_) {
        restoreAfterDrag();
        retain();
        dragHandler_(data_.instanceId, touch->getLocation());
        release();
        return;
    }
    restoreAfterDrag();

    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (centeredRect(Vec2::ZERO, Size(kCardWidth, kCardHeight))
            .containsPoint(local) &&
        clickHandler_) {
        retain();
        clickHandler_(data_.instanceId);
        release();
    }
}

void BattleCardView::onTouchCancelled(Touch*, Event*) {
    pressed_ = false;
    restoreAfterDrag();
}

void BattleCardView::restoreAfterDrag() {
    if (!dragged_) {
        return;
    }
    dragged_ = false;
    setPosition(dragStartPosition_);
    setLocalZOrder(dragStartZOrder_);
    setScale(1.0f);
    refreshVisual();
}

void BattleCardView::refreshVisual() {
    if (!background_) {
        return;
    }

    background_->clear();

    const auto layer = [this](float inset, const Color4B& color, float y = 0.f) {
        const Size size(kCardWidth - 2 * inset, kCardHeight - 2 * inset);
        drawCutPanel(background_, Vec2(0, y), size, 9, color, {color, 0});
    };
    layer(0, Color4B(12, 15, 14, 175), -6);
    if (selected_ || hovered_)
        layer(-4, selected_ ? Color4B(255, 210, 117, 255) : Color4B(216, 195, 147, 235));
    const Color4B frameColor = characterCardFrame(data_.characterId);
    layer(0, selected_ ? Color4B(255, 218, 135, 255) : frameColor);
    layer(5, characterCardBody(data_.characterId));
    background_->drawRect(
        Vec2(-81.0f, -kCardHeight * 0.5f + 7.0f),
        Vec2(81.0f, kCardHeight * 0.5f - 7.0f),
        toColor4F(Color4B(111, 82, 50, 190)));

    const Color4B accent = frameColor;
    background_->drawSolidPoly(
        std::vector<Vec2>{
            Vec2(-77.0f, 94.0f),
            Vec2(77.0f, 94.0f),
            Vec2(77.0f, 122.0f),
            Vec2(71.0f, 128.0f),
            Vec2(-71.0f, 128.0f),
            Vec2(-77.0f, 122.0f),
        }
            .data(),
        6,
        toColor4F(accent));
    background_->drawLine(
        Vec2(-77.0f, 94.0f),
        Vec2(77.0f, 94.0f),
        toColor4F(Color4B(238, 208, 145, 225)));

    background_->drawSolidRect(
        Vec2(-77.0f, -70.0f),
        Vec2(77.0f, -42.0f),
        toColor4F(accent));
    background_->drawRect(
        Vec2(-77.0f, -70.0f),
        Vec2(77.0f, -42.0f),
        toColor4F(Color4B(238, 208, 145, 220)));

    background_->drawSolidCircle(
        Vec2(-63.0f, 110.0f),
        19.0f,
        0.0f,
        28,
        toColor4F(Color4B(24, 31, 25, 255)));
    background_->drawCircle(
        Vec2(-63.0f, 110.0f),
        19.0f,
        0.0f,
        28,
        false,
        toColor4F(accent));

    const uint8_t opacity =
        data_.playable && !turnEnded_ ? 255 : 145;
    face_.refresh(data_.cost <= energyAvailable_, opacity);
}

}  // namespace frontend::ui
