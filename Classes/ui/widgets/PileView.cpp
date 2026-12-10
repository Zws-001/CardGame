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
    auto view = new (std::nothrow) PileView();
    if (view && view->initWithData(title, count, characterId)) {
        view->autorelease();
        return view;
    }
    delete view;
    return nullptr;
}

bool PileView::initWithData(
    const std::string& title,
    int count,
    const std::string& characterId) {
    if (!Node::init()) {
        return false;
    }
    title_ = title;
    characterId_ = characterId;
    count_ = count;
    setContentSize(Size(kWidth, kHeight));
    setAnchorPoint(Vec2::ANCHOR_MIDDLE);

    background_ = DrawNode::create();
    addChild(background_, 0);
    backArtwork_ = AssetLibrary::createSprite(
        AssetLibrary::cardArtwork(characterId_, "打击"),
        Size(58.0f, 78.0f));
    if (backArtwork_) {
        backArtwork_->setPosition(Vec2(8.0f, 6.0f));
        backArtwork_->setColor(Color3B(96, 82, 67));
        backArtwork_->setOpacity(225);
        addChild(backArtwork_, 2);
    }
    auto titleLabel = makeLabel(title_, 15.0f, Color4B(239, 226, 202, 255));
    titleLabel->setPosition(Vec2(0.0f, 42.0f));
    addChild(titleLabel, 3);
    countLabel_ = makeLabel("", 21.0f, Color4B(249, 237, 211, 255));
    countLabel_->setPosition(Vec2(31.0f, -27.0f));
    addChild(countLabel_, 3);
    refresh();

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(PileView::onTouchBegan, this);
    listener->onTouchEnded = CC_CALLBACK_2(PileView::onTouchEnded, this);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
    return true;
}

void PileView::setCount(int count) {
    count_ = count;
    refresh();
}

void PileView::setCharacterId(const std::string& characterId) {
    if (characterId_ == characterId) {
        return;
    }
    characterId_ = characterId;
    if (backArtwork_) {
        removeChild(backArtwork_, true);
        backArtwork_ = nullptr;
    }
    backArtwork_ = AssetLibrary::createSprite(
        AssetLibrary::cardArtwork(characterId_, "打击"),
        Size(58.0f, 78.0f));
    if (backArtwork_) {
        backArtwork_->setPosition(Vec2(8.0f, 6.0f));
        backArtwork_->setColor(Color3B(96, 82, 67));
        backArtwork_->setOpacity(225);
        addChild(backArtwork_, 2);
    }
}

void PileView::setClickHandler(std::function<void()> handler) {
    clickHandler_ = std::move(handler);
}

bool PileView::onTouchBegan(Touch* touch, Event*) {
    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (!Rect(-kWidth * 0.5f, -kHeight * 0.5f, kWidth, kHeight)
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
    if (Rect(-kWidth * 0.5f, -kHeight * 0.5f, kWidth, kHeight)
            .containsPoint(local) &&
        clickHandler_) {
        clickHandler_();
    }
}

void PileView::refresh() {
    if (!background_ || !countLabel_) {
        return;
    }
    background_->clear();
    background_->drawSolidCircle(
        Vec2(0.0f, -3.0f),
        55.0f,
        0.0f,
        32,
        toColor4F(Color4B(15, 20, 19, 105)));
    background_->drawRect(
        Vec2(-23.0f, -38.0f),
        Vec2(39.0f, 40.0f),
        toColor4F(Color4B(213, 190, 146, 220)));
    background_->drawSolidCircle(
        Vec2(33.0f, -32.0f),
        17.0f,
        0.0f,
        24,
        toColor4F(Color4B(29, 38, 36, 245)));
    background_->drawCircle(
        Vec2(33.0f, -32.0f),
        17.0f,
        0.0f,
        24,
        false,
        toColor4F(Color4B(220, 181, 91, 255)));
    countLabel_->setString(std::to_string(count_));
}

}  // namespace frontend::ui
