#include "ui/widgets/PileView.h"

#include <utility>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kWidth = 118.0f;
constexpr float kHeight = 116.0f;

}  // namespace

PileView* PileView::create(
    const std::string& title,
    int count,
    const std::string& characterId) {
    return makeNode(&PileView::initWithData, title, count, characterId);
}

bool PileView::initWithData(
    const std::string& title,
    int count,
    const std::string& characterId) {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(kWidth, kHeight));
    setAnchorPoint(Vec2::ANCHOR_MIDDLE);

    auto* background = DrawNode::create();
    addChild(background, 0);
    background->drawSolidCircle(
        Vec2(0.0f, -3.0f),
        55.0f,
        0.0f,
        32,
        toColor4F(Color4B(15, 20, 19, 105)));
    background->drawRect(
        Vec2(-23.0f, -38.0f),
        Vec2(39.0f, 40.0f),
        toColor4F(Color4B(213, 190, 146, 220)));
    background->drawSolidCircle(
        Vec2(33.0f, -32.0f),
        17.0f,
        0.0f,
        24,
        toColor4F(Color4B(29, 38, 36, 245)));
    background->drawCircle(
        Vec2(33.0f, -32.0f),
        17.0f,
        0.0f,
        24,
        false,
        toColor4F(Color4B(220, 181, 91, 255)));
    if (auto* back = addSprite(this, AssetLibrary::cardArtwork(characterId, "打击"), Size(58, 78), Vec2(8, 6), 2)) {
        back->setColor(Color3B(96, 82, 67));
        back->setOpacity(225);
    }
    addLabel(this, title, 15, Vec2(0, 42), Color4B(239, 226, 202, 255), Size::ZERO, 3);
    countLabel_ = addLabel(this, "", 21, Vec2(31, -27), Color4B(249, 237, 211, 255), Size::ZERO, 3);
    setCount(count);

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(PileView::onTouchBegan, this);
    listener->onTouchEnded = CC_CALLBACK_2(PileView::onTouchEnded, this);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
    return true;
}

void PileView::setCount(int count) {
    countLabel_->setString(std::to_string(count));
}

void PileView::setClickHandler(std::function<void()> handler) {
    clickHandler_ = std::move(handler);
}

bool PileView::onTouchBegan(Touch* touch, Event*) {
    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (!centeredRect(Vec2::ZERO, getContentSize())
             .containsPoint(local)) {
        return false;
    }
    pressed_ = true;
    setScale(0.96f);
    return true;
}

void PileView::onTouchEnded(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    pressed_ = false;
    setScale(1.0f);
    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (centeredRect(Vec2::ZERO, getContentSize())
            .containsPoint(local) &&
        clickHandler_) {
        clickHandler_();
    }
}

}  // namespace frontend::ui
