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

std::vector<Vec2> outline(float inset = 0.0f) {
    const float left = -kCardWidth * 0.5f + inset;
    const float right = kCardWidth * 0.5f - inset;
    const float bottom = -kCardHeight * 0.5f + inset;
    const float top = kCardHeight * 0.5f - inset;
    constexpr float corner = 9.0f;
    return {
        Vec2(left + corner, bottom),
        Vec2(right - corner, bottom),
        Vec2(right, bottom + corner),
        Vec2(right, top - corner),
        Vec2(right - corner, top),
        Vec2(left + corner, top),
        Vec2(left, top - corner),
        Vec2(left, bottom + corner),
    };
}

void fillPolygon(
    DrawNode* node,
    const std::vector<Vec2>& points,
    const Color4B& color) {
    node->drawPolygon(
        points.data(),
        static_cast<int>(points.size()),
        toColor4F(color),
        0.0f,
        toColor4F(color));
}

}  // namespace

BattleCardView* BattleCardView::create(const CardViewData& data) {
    auto view = new (std::nothrow) BattleCardView();
    if (view && view->initWithData(data)) {
        view->autorelease();
        return view;
    }
    delete view;
    return nullptr;
}

bool BattleCardView::initWithData(const CardViewData& data) {
    if (!Node::init()) {
        return false;
    }
    data_ = data;
    setContentSize(Size(kCardWidth, kCardHeight));
    // Card artwork and hit geometry are centered on the node origin.
    setAnchorPoint(Vec2::ZERO);
    setCascadeColorEnabled(true);
    setCascadeOpacityEnabled(true);

    background_ = DrawNode::create();
    addChild(background_, 0);

    std::string artPath =
        AssetLibrary::cardArtworkById(data_.artworkId);
    if (artPath.empty()) {
        artPath =
            AssetLibrary::cardArtwork(data_.characterId, data_.name);
    }
    if (artPath.empty()) {
        artPath = AssetLibrary::cardArtwork(data_.characterId, "打击");
    }
    artwork_ = AssetLibrary::createSprite(
        artPath,
        Size(kCardWidth - 24.0f, 126.0f));
    if (artwork_) {
        artwork_->setPosition(Vec2(0.0f, 26.0f));
        addChild(artwork_, 1);
    }

    energyOrb_ = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork(
            data_.characterId == "silent"
                ? "card_energy_silent"
                : "card_energy_ironclad"),
        Size(44.0f, 44.0f));
    if (energyOrb_) {
        energyOrb_->setPosition(Vec2(-60.0f, 107.0f));
        addChild(energyOrb_, 3);
    }

    auto artFrame = DrawNode::create();
    artFrame->drawRect(
        Vec2(-76.0f, -37.0f),
        Vec2(76.0f, 89.0f),
        toColor4F(Color4B(87, 61, 38, 220)));
    addChild(artFrame, 2);

    costLabel_ = makeLabel(
        std::to_string(data_.cost), 23.0f, Color4B(251, 240, 206, 255));
    costLabel_->setPosition(Vec2(-60.0f, 107.0f));
    addChild(costLabel_, 4);

    nameShadow_ = makeLabel(
        data_.name, 18.0f, Color4B(12, 15, 15, 225));
    nameShadow_->setPosition(Vec2(17.0f, 105.0f));
    addChild(nameShadow_, 3);
    nameLabel_ = makeLabel(
        data_.name, 18.0f, Color4B(249, 238, 214, 255));
    nameLabel_->setPosition(Vec2(16.0f, 107.0f));
    addChild(nameLabel_, 4);

    typeLabel_ = makeLabel(
        data_.type, 14.0f, Color4B(249, 237, 208, 255));
    typeLabel_->setPosition(Vec2(0.0f, -56.0f));
    addChild(typeLabel_, 4);

    descriptionLabel_ = makeLabel(
        data_.description,
        14.0f,
        Color4B(236, 231, 207, 255),
        Size(148.0f, 58.0f));
    descriptionLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    descriptionLabel_->setVerticalAlignment(TextVAlignment::CENTER);
    descriptionLabel_->setPosition(Vec2(0.0f, -96.0f));
    addChild(descriptionLabel_, 3);

    refreshVisual();

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(BattleCardView::onTouchBegan, this);
    listener->onTouchMoved = CC_CALLBACK_2(BattleCardView::onTouchMoved, this);
    listener->onTouchEnded = CC_CALLBACK_2(BattleCardView::onTouchEnded, this);
    listener->onTouchCancelled =
        CC_CALLBACK_2(BattleCardView::onTouchCancelled, this);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

    return true;
}

void BattleCardView::setSelected(bool selected) {
    selected_ = selected;
    refreshVisual();
}

void BattleCardView::setHovered(bool hovered) {
    if (hovered_ == hovered) {
        return;
    }
    hovered_ = hovered;
    refreshVisual();
}

void BattleCardView::setPlayable(bool playable) {
    data_.playable = playable;
    refreshVisual();
}

void BattleCardView::setEnergyAvailable(int energy) {
    energyAvailable_ = energy;
    refreshVisual();
}

void BattleCardView::setInteractionEnabled(bool enabled) {
    interactionEnabled_ = enabled;
}

void BattleCardView::setTurnEnded(bool ended) {
    interactionEnabled_ = !ended;
    turnEnded_ = ended;
    setSelected(false);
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
    dragStartPosition_ = getPosition();
    dragStartZOrder_ = getLocalZOrder();
    return true;
}

void BattleCardView::onTouchMoved(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    const Vec2 delta = touch->getLocation() - touchStartWorld_;
    if (!dragged_ && delta.length() > 10.0f) {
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
    if (dragged_ && dragHandler_) {
        restoreAfterDrag();
        dragHandler_(data_.instanceId, touch->getLocation());
        return;
    }
    restoreAfterDrag();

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

    auto shadow = outline();
    for (auto& point : shadow) {
        point.y -= 6.0f;
    }
    fillPolygon(background_, shadow, Color4B(12, 15, 14, 175));

    if (selected_ || hovered_) {
        const Color4B glow = selected_
                                 ? Color4B(255, 210, 117, 255)
                                 : Color4B(216, 195, 147, 235);
        fillPolygon(background_, outline(-4.0f), glow);
    }

    const Color4B frameColor =
        characterCardFrame(data_.characterId);
    fillPolygon(
        background_,
        outline(),
        selected_ ? Color4B(255, 218, 135, 255)
                  : frameColor);
    fillPolygon(
        background_,
        outline(5.0f),
        characterCardBody(data_.characterId));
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
    costLabel_->setTextColor(
        data_.cost > energyAvailable_
            ? Color4B(255, 83, 66, 255)
            : Color4B(251, 240, 206, 255));
    costLabel_->setOpacity(opacity);
    nameLabel_->setOpacity(opacity);
    nameShadow_->setOpacity(opacity);
    typeLabel_->setOpacity(opacity);
    descriptionLabel_->setOpacity(opacity);
    if (artwork_) {
        artwork_->setOpacity(opacity);
    }
}

}  // namespace frontend::ui
