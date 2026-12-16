#include "ui/widgets/CardGridPanel.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/CardPresentation.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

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

constexpr float kPersistentHudHeight = 112.0f;

}  // namespace

CardGridPanel* CardGridPanel::create(
    const std::string& title,
    const std::string& subtitle,
    Mode mode) {
    auto panel = new (std::nothrow) CardGridPanel();
    if (panel && panel->initWithOptions(title, subtitle, mode)) {
        panel->autorelease();
        return panel;
    }
    delete panel;
    return nullptr;
}

bool CardGridPanel::initWithOptions(
    const std::string& title,
    const std::string& subtitle,
    Mode mode) {
    if (!Node::init()) {
        return false;
    }
    title_ = title;
    subtitle_ = subtitle;
    mode_ = mode;
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    setContentSize(visible);
    setPosition(origin);

    auto shade = LayerColor::create(
        Color4B(2, 5, 6, 150),
        visible.width,
        std::max(0.0f, visible.height - kPersistentHudHeight));
    shade->setPosition(origin);
    addChild(shade, -3);
    addChild(makeInputBlocker(visible, origin), -2);

    const float centerX =
        origin.x + visible.width * 0.5f;
    auto titleLabel = makeLabel(
        title_,
        34.0f,
        Color4B(239, 226, 197, 255),
        Size(760.0f, 52.0f));
    titleLabel->setHorizontalAlignment(TextHAlignment::CENTER);
    titleLabel->enableOutline(Color4B(5, 8, 9, 235), 2.0f);
    titleLabel->setPosition(
        Vec2(centerX, origin.y + visible.height - 148.0f));
    addChild(titleLabel, 8);

    auto subtitleLabel = makeLabel(
        subtitle_,
        18.0f,
        Color4B(211, 203, 183, 238),
        Size(900.0f, 42.0f));
    subtitleLabel->setHorizontalAlignment(TextHAlignment::CENTER);
    subtitleLabel->enableOutline(Color4B(5, 8, 9, 225), 2.0f);
    subtitleLabel->setPosition(
        Vec2(centerX, origin.y + visible.height - 195.0f));
    addChild(subtitleLabel, 8);

    addChild(
        makeRibbonBackButton(
            Vec2(origin.x + 90.0f, origin.y + 72.0f),
            [this] {
                if (closeHandler_) {
                    closeHandler_();
                }
            }),
        11);

    if (mode_ == Mode::Select) {
        confirmBanner_ = DrawNode::create();
        auto* confirmRibbon = confirmBanner_;
        const float right = origin.x + visible.width;
        fillPolygon(
            confirmRibbon,
            {
                Vec2(right - 300.0f, origin.y + 40.0f),
                Vec2(right - 34.0f, origin.y + 40.0f),
                Vec2(right - 54.0f, origin.y + 72.0f),
                Vec2(right - 34.0f, origin.y + 104.0f),
                Vec2(right - 300.0f, origin.y + 104.0f),
                Vec2(right - 274.0f, origin.y + 72.0f),
            },
            Color4B(26, 82, 101, 242));
        fillPolygon(
            confirmRibbon,
            {
                Vec2(right - 297.0f, origin.y + 44.0f),
                Vec2(right - 43.0f, origin.y + 44.0f),
                Vec2(right - 61.0f, origin.y + 72.0f),
                Vec2(right - 43.0f, origin.y + 100.0f),
                Vec2(right - 297.0f, origin.y + 100.0f),
                Vec2(right - 276.0f, origin.y + 72.0f),
            },
            Color4B(20, 56, 72, 255));
        confirmRibbon->drawLine(
            Vec2(right - 300.0f, origin.y + 40.0f),
            Vec2(right - 34.0f, origin.y + 40.0f),
            toColor4F(Color4B(117, 154, 159, 220)));
        addChild(confirmRibbon, 8);
        confirmBanner_->setVisible(false);

        confirmHit_ = Node::create();
        confirmHit_->setPosition(
            Vec2(right - 164.0f, origin.y + 72.0f));
        confirmHit_->setVisible(false);
        addChild(confirmHit_, 10);
        confirmGlyph_ = makeLabel(
            "√",
            52.0f,
            Color4B(237, 233, 211, 255));
        confirmGlyph_->enableOutline(
            Color4B(11, 27, 32, 255), 6.0f);
        confirmGlyph_->setScaleX(1.22f);
        confirmGlyph_->setPosition(Vec2::ZERO);
        confirmHit_->addChild(confirmGlyph_, 1);

        auto confirmListener = EventListenerTouchOneByOne::create();
        confirmListener->setSwallowTouches(true);
        confirmListener->onTouchBegan =
            [this](Touch* touch, Event*) {
                if (!confirmHit_) {
                    return false;
                }
                if (!confirmHit_->isVisible()) {
                    return false;
                }
                const Vec2 local =
                    confirmHit_->convertToNodeSpace(
                        touch->getLocation());
                return Rect(-125.0f, -50.0f, 250.0f, 100.0f)
                    .containsPoint(local);
            };
        confirmListener->onTouchEnded =
            [this](Touch* touch, Event*) {
                if (!confirmHit_) {
                    return;
                }
                const Vec2 local =
                    confirmHit_->convertToNodeSpace(
                        touch->getLocation());
                if (Rect(-125.0f, -50.0f, 250.0f, 100.0f)
                        .containsPoint(local)) {
                    confirmFocusedCard();
                }
            };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            confirmListener, confirmHit_);
    }

    cardLayer_ = Node::create();
    addChild(cardLayer_, 2);
    emptyLabel_ = makeLabel(
        "这里暂时没有卡牌。",
        21.0f,
        Color4B(220, 211, 191, 235),
        Size(720.0f, 76.0f));
    emptyLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    emptyLabel_->setVerticalAlignment(TextVAlignment::CENTER);
    emptyLabel_->enableOutline(Color4B(5, 8, 9, 230), 2.0f);
    emptyLabel_->setPosition(
        Vec2(centerX, origin.y + visible.height * 0.47f));
    emptyLabel_->setVisible(false);
    addChild(emptyLabel_, 4);

    auto scrollMouse = EventListenerMouse::create();
    scrollMouse->onMouseScroll = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        gridOffset_ = std::clamp(
            gridOffset_ + mouse->getScrollY() * 70.0f,
            0.0f,
            maxGridOffset_);
        updateGridPosition();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        scrollMouse, this);

    auto scrollTouch = EventListenerTouchOneByOne::create();
    scrollTouch->setSwallowTouches(false);
    scrollTouch->onTouchBegan = [this](Touch* touch, Event*) {
        dragStartY_ = touch->getLocation().y;
        dragLastY_ = dragStartY_;
        draggingGrid_ = false;
        return maxGridOffset_ > 0.0f;
    };
    scrollTouch->onTouchMoved = [this](Touch* touch, Event*) {
        const float current = touch->getLocation().y;
        if (std::abs(current - dragStartY_) > 10.0f) {
            draggingGrid_ = true;
        }
        if (!draggingGrid_) {
            return;
        }
        gridOffset_ = std::clamp(
            gridOffset_ - (current - dragLastY_),
            0.0f,
            maxGridOffset_);
        dragLastY_ = current;
        updateGridPosition();
    };
    scrollTouch->onTouchEnded = [this](Touch*, Event*) {
        draggingGrid_ = false;
    };
    scrollTouch->onTouchCancelled = [this](Touch*, Event*) {
        draggingGrid_ = false;
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        scrollTouch, this);

    const std::string trackPath =
        AssetLibrary::uiArtwork("small_scrollbar_track_center");
    const std::string trainPath =
        AssetLibrary::uiArtwork("small_scrollbar_train");
    if (!trackPath.empty()) {
        scrollTrack_ = Sprite::create(trackPath);
        if (scrollTrack_) {
            scrollTrack_->setScaleX(1.8f);
            scrollTrack_->setScaleY(
                (visible.height - 300.0f) /
                scrollTrack_->getContentSize().height);
            scrollTrack_->setPosition(
                Vec2(origin.x + visible.width - 22.0f,
                     origin.y + visible.height * 0.5f));
            scrollTrack_->setOpacity(155);
            scrollTrack_->setVisible(false);
            addChild(scrollTrack_, 6);
        }
    }
    if (!trainPath.empty()) {
        scrollTrain_ = Sprite::create(trainPath);
        if (scrollTrain_) {
            scrollTrain_->setScale(1.8f);
            scrollTrain_->setPosition(
                Vec2(origin.x + visible.width - 22.0f,
                     origin.y + visible.height - 160.0f));
            scrollTrain_->setVisible(false);
            addChild(scrollTrain_, 7);
        }
    }
    return true;
}

void CardGridPanel::setCards(const std::vector<CardViewData>& cards) {
    if (!cardLayer_) {
        return;
    }
    clearSelectionPreview();
    cardLayer_->removeAllChildren();
    cardViews_.clear();
    cards_ = cards;
    if (previewCard_) {
        previewCard_->removeFromParent();
        previewCard_ = nullptr;
    }
    focusedCardId_.clear();
    focusedIndex_ = static_cast<std::size_t>(-1);
    selectionCommitted_ = false;
    if (confirmHit_) {
        confirmHit_->setVisible(false);
    }
    if (confirmBanner_) {
        confirmBanner_->setVisible(false);
    }

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    constexpr float cardScale = 1.28f;
    constexpr float horizontalGap = 235.0f;
    constexpr float verticalGap = 315.0f;
    constexpr std::size_t columns = 5;
    const float startX =
        origin.x + visible.width * 0.5f - horizontalGap * 2.0f;
    const float startY =
        origin.y + visible.height -
        385.0f;

    for (std::size_t index = 0; index < cards_.size(); ++index) {
        auto* cardView = CardView::create(cards_[index]);
        cardView->setCardScale(cardScale);
        cardView->setOpacity(255);
        if (mode_ == Mode::Discard) {
            cardView->setClickHandler([this, index](const std::string&) {
                if (selectionCommitted_ || !selectionHandler_) return;
                selectionCommitted_ = true;
                auto select = selectionHandler_;
                select(index);
            });
        } else {
            if (mode_ == Mode::Browse) cardView->setPlayable(true);
            cardView->setClickHandler([this, index](const std::string&) {
                focusCard(index);
            });
        }
        cardView->setPosition(Vec2(
            startX + static_cast<float>(index % columns) * horizontalGap,
            startY - static_cast<float>(index / columns) * verticalGap));
        cardLayer_->addChild(cardView, 3);
        cardViews_.push_back(cardView);
    }

    const std::size_t rows =
        cards_.empty() ? 0 : (cards_.size() + columns - 1) / columns;
    const float lastCardY =
        startY - static_cast<float>(rows > 0 ? rows - 1 : 0) * verticalGap;
    maxGridOffset_ = std::max(
        0.0f,
        origin.y + 125.0f - lastCardY);
    gridOffset_ = std::clamp(gridOffset_, 0.0f, maxGridOffset_);
    updateGridPosition();
    if (emptyLabel_) {
        emptyLabel_->setVisible(cards_.empty());
    }

    if (detailLabel_) {
        detailLabel_->removeFromParent();
        detailLabel_ = nullptr;
    }
    if (mode_ == Mode::Discard) {
        return;
    }
    detailLabel_ = makeLabel(
        mode_ == Mode::Select ? "选择一张牌进行升级。" : "",
        21.0f,
        Color4B(230, 222, 201, 235),
        Size(820.0f, 54.0f));
    detailLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    detailLabel_->setVerticalAlignment(TextVAlignment::CENTER);
    detailLabel_->enableOutline(Color4B(4, 8, 9, 230), 2.0f);
    detailLabel_->setPosition(
        Vec2(origin.x + visible.width * 0.5f,
             origin.y + 72.0f));
    addChild(detailLabel_, 8);
}

void CardGridPanel::setDetailProvider(
    std::function<std::string(std::size_t)> provider) {
    detailProvider_ = std::move(provider);
}

void CardGridPanel::setSelectionHandler(
    std::function<void(std::size_t)> handler) {
    selectionHandler_ = std::move(handler);
}

void CardGridPanel::setCloseHandler(std::function<void()> handler) {
    closeHandler_ = std::move(handler);
}

void CardGridPanel::playSelectionSuccess() {
    if (!selectionPreview_ || !previewAfter_) {
        return;
    }
    selectionCommitted_ = true;
    if (confirmBanner_) {
        confirmBanner_->setVisible(false);
    }
    if (confirmHit_) {
        confirmHit_->setVisible(false);
    }
    selectionPreview_->stopAllActions();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.51f);

    if (previewBefore_) {
        previewBefore_->runAction(Spawn::create(
            FadeTo::create(0.16f, 0),
            MoveBy::create(0.16f, Vec2(-42.0f, -10.0f)),
            ScaleTo::create(0.16f, 1.56f),
            nullptr));
    }
    if (selectionArrows_) {
        selectionArrows_->runAction(FadeTo::create(0.12f, 0));
    }

    previewAfter_->runAction(Sequence::create(
        Spawn::create(
            MoveTo::create(0.20f, center),
            ScaleTo::create(0.20f, 1.76f),
            nullptr),
        DelayTime::create(0.04f),
        MoveBy::create(0.045f, Vec2(10.0f, 0.0f)),
        MoveBy::create(0.045f, Vec2(-20.0f, 0.0f)),
        MoveBy::create(0.045f, Vec2(20.0f, 0.0f)),
        MoveBy::create(0.045f, Vec2(-16.0f, 0.0f)),
        MoveBy::create(0.045f, Vec2(6.0f, 0.0f)),
        Spawn::create(
            TintTo::create(0.10f, 255, 224, 132),
            ScaleTo::create(0.10f, 1.82f),
            nullptr),
        Spawn::create(
            TintTo::create(0.16f, 255, 255, 255),
            ScaleTo::create(0.16f, 1.76f),
            nullptr),
        nullptr));
}

void CardGridPanel::focusCard(std::size_t index) {
    if (selectionCommitted_ ||
        index >= cards_.size() ||
        index >= cardViews_.size()) {
        return;
    }
    if (mode_ == Mode::Select &&
        focusedCardId_ == cards_[index].instanceId) {
        return;
    }

    focusedCardId_ = cards_[index].instanceId;
    focusedIndex_ = index;
    for (std::size_t cardIndex = 0; cardIndex < cardViews_.size(); ++cardIndex) {
        cardViews_[cardIndex]->setOpacity(
            cardIndex == index ? 78 : 62);
        cardViews_[cardIndex]->setSelected(cardIndex == index);
        if (mode_ == Mode::Select) {
            cardViews_[cardIndex]->setCardScale(
                cardIndex == index ? 1.31f : 1.28f);
        }
    }

    if (mode_ == Mode::Select) {
        rebuildSelectionPreview();
        if (detailLabel_) {
            detailLabel_->setString("确认后将消耗本次锻造机会。");
        }
        if (confirmHit_) {
            confirmHit_->setVisible(true);
            confirmHit_->setOpacity(255);
        }
        if (confirmBanner_) {
            confirmBanner_->setVisible(true);
        }
        return;
    }

    if (previewCard_) {
        previewCard_->removeFromParent();
    }
    previewCard_ = CardView::create(cards_[index]);
    previewCard_->setInteractionEnabled(false);
    previewCard_->setScale(1.22f);
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    previewCard_->setPosition(Vec2(
        origin.x + visible.width - 155.0f,
        origin.y + visible.height * 0.5f));
    addChild(previewCard_, 6);

    if (detailProvider_) {
        detailLabel_->setString(detailProvider_(index));
    } else {
        detailLabel_->setString(
            cards_[index].name + " · " +
            cards_[index].description);
    }
}

void CardGridPanel::confirmFocusedCard() {
    if (selectionCommitted_ ||
        mode_ != Mode::Select ||
        focusedIndex_ >= cards_.size() ||
        !cards_[focusedIndex_].playable) {
        return;
    }
    if (selectionHandler_) {
        selectionHandler_(focusedIndex_);
    }
}

void CardGridPanel::clearSelectionPreview() {
    if (selectionPreview_) {
        selectionPreview_->removeFromParent();
        selectionPreview_ = nullptr;
    }
    if (previewCard_) {
        previewCard_->removeFromParent();
        previewCard_ = nullptr;
    }
    previewBefore_ = nullptr;
    previewAfter_ = nullptr;
    selectionArrows_ = nullptr;
}

void CardGridPanel::rebuildSelectionPreview() {
    if (selectionPreview_) {
        selectionPreview_->removeFromParent();
        selectionPreview_ = nullptr;
    }
    if (focusedIndex_ >= cards_.size()) {
        return;
    }

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.51f);
    selectionPreview_ = Node::create();
    addChild(selectionPreview_, 12);

    previewBefore_ = CardView::create(cards_[focusedIndex_]);
    previewBefore_->setInteractionEnabled(false);
    previewBefore_->setCardScale(1.70f);
    previewBefore_->setPosition(Vec2(center.x - 220.0f, center.y));
    selectionPreview_->addChild(previewBefore_, 2);

    CardViewData upgraded = cards_[focusedIndex_];
    if (upgraded.name.empty() ||
        upgraded.name.back() != '+') {
        upgraded.name += "+";
    }
    if (!upgraded.upgradedDescription.empty()) {
        upgraded.description = upgraded.upgradedDescription;
    }
    const auto definition = cardCatalog().find(upgraded.artworkId + "+");
    if (definition != cardCatalog().end()) {
        const auto& card = definition->second;
        upgraded.name = card.name;
        upgraded.type = cardTypeName(card.type);
        upgraded.description = cardDescription(card);
        upgraded.cost = card.cost;
        upgraded.artworkId = card.id;
    }
    upgraded.instanceId += "-upgrade-preview";
    upgraded.playable = true;
    previewAfter_ = CardView::create(upgraded);
    previewAfter_->setInteractionEnabled(false);
    previewAfter_->setCardScale(1.70f);
    previewAfter_->setPosition(Vec2(center.x + 220.0f, center.y));
    selectionPreview_->addChild(previewAfter_, 2);

    selectionArrows_ = DrawNode::create();
    selectionArrows_->setPosition(center);
    const Color4B gold(232, 190, 96, 255);
    for (int index = -1; index <= 1; ++index) {
        const float x = static_cast<float>(index) * 25.0f;
        fillPolygon(
            selectionArrows_,
            {
                Vec2(x - 12.0f, -16.0f),
                Vec2(x + 12.0f, 0.0f),
                Vec2(x - 12.0f, 16.0f),
            },
            gold);
    }
    selectionPreview_->addChild(selectionArrows_, 3);
}

void CardGridPanel::updateGridPosition() {
    if (cardLayer_) {
        cardLayer_->setPosition(Vec2(0.0f, -gridOffset_));
    }
    if (scrollTrain_) {
        const Size visible = Director::getInstance()->getVisibleSize();
        const Vec2 origin = Director::getInstance()->getVisibleOrigin();
        scrollTrain_->setVisible(maxGridOffset_ > 0.0f);
        if (maxGridOffset_ > 0.0f) {
            const float progress = gridOffset_ / maxGridOffset_;
            scrollTrain_->setPosition(Vec2(
                origin.x + visible.width - 22.0f,
                origin.y + visible.height - 160.0f -
                    progress * (visible.height - 330.0f)));
        }
    }
    if (scrollTrack_) {
        scrollTrack_->setVisible(maxGridOffset_ > 0.0f);
    }
}

}  // namespace frontend::ui
