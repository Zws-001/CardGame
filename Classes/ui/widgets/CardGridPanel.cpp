#include "ui/widgets/CardGridPanel.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/CardPresentation.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kPersistentHudHeight = 112.0f;
constexpr float kGridTopInset = 215.0f;
constexpr float kGridBottom = 120.0f;

}  // namespace

CardGridPanel* CardGridPanel::create(
    const std::string& title,
    const std::string& subtitle,
    Mode mode) {
    return makeNode(&CardGridPanel::initWithOptions, title, subtitle, mode);
}

bool CardGridPanel::initWithOptions(
    const std::string& title,
    const std::string& subtitle,
    Mode mode) {
    if (!Node::init()) {
        return false;
    }
    mode_ = mode;
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    setContentSize(visible);

    auto shade = LayerColor::create(
        Color4B(2, 5, 6, 150),
        visible.width,
        std::max(0.0f, visible.height - kPersistentHudHeight));
    shade->setPosition(origin);
    addChild(shade, -3);
    addChild(makeInputBlocker(visible, origin), -2);

    const float centerX =
        origin.x + visible.width * 0.5f;
    const float top = origin.y + visible.height;
    title_ = addCenteredLabel(this, title, 34, Vec2(centerX, top - 148), Color4B(239, 226, 197, 255),
                              Size(760, 52), 8, TextVAlignment::TOP);
    title_->enableOutline(Color4B(5, 8, 9, 235), 2);
    subtitle_ = addCenteredLabel(this, subtitle, 18, Vec2(centerX, top - 195), Color4B(211, 203, 183, 238),
                                 Size(900, 42), 8, TextVAlignment::TOP);
    subtitle_->enableOutline(Color4B(5, 8, 9, 225), 2);

    addChild(
        makeRibbonBackButton(
            Vec2(origin.x + 90.0f, origin.y + 72.0f),
            [this] {
                if (auto close = closeHandler_) close();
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
        auto* glyph = addLabel(confirmHit_, "√", 52, Vec2::ZERO, Color4B(237, 233, 211, 255), Size::ZERO, 1);
        glyph->enableOutline(Color4B(11, 27, 32, 255), 6);
        glyph->setScaleX(1.22f);
        bindTap(confirmHit_, Rect(-125, -50, 250, 100), [this] { confirmFocusedCard(); },
                [this] { return confirmHit_->isVisible(); });
    }

    const Rect bounds(origin.x, origin.y + kGridBottom, visible.width,
                      std::max(0.f, visible.height - kGridTopInset - kGridBottom));
    auto* viewport = ClippingRectangleNode::create(bounds);
    addChild(viewport, 2);
    cardLayer_ = Node::create();
    // Scroll before child cards handle hover or claim a touch.
    viewport->addChild(cardLayer_, -1);
    emptyLabel_ = addCenteredLabel(this, "这里暂时没有卡牌。", 21, Vec2(centerX, origin.y + visible.height * .47f),
                                   Color4B(220, 211, 191, 235), Size(720, 76), 4);
    emptyLabel_->enableOutline(Color4B(5, 8, 9, 230), 2);
    emptyLabel_->setVisible(false);

    bindVerticalScroll(viewport, draggingGrid_, 70.f,
        [this, bounds](Vec2 p) { return maxGridOffset_ > 0 && bounds.containsPoint(p); },
        [this](float delta) { scrollBy(delta); });
    return true;
}

void CardGridPanel::refreshBrowse(const std::string& title, const std::string& subtitle,
                                  const std::vector<CardViewData>& cards) {
    title_->setString(title);
    subtitle_->setString(subtitle);
    if (detailLabel_ && std::equal(cards.begin(), cards.end(), cards_.begin(), cards_.end(),
            [](const auto& a, const auto& b) {
                return a.instanceId == b.instanceId && a.artworkId == b.artworkId && a.cost == b.cost;
            })) return;
    const auto focus = focusedCardId_;
    setCards(cards); // Keeps the scroll node and clamps its offset to the new content.
    if (!focus.empty()) {
        for (std::size_t i = 0; i < cards_.size(); ++i)
            if (cardId(i) == focus) return focusCard(i);
    }
}

void CardGridPanel::setCards(const std::vector<CardViewData>& cards) {
    if (!cardLayer_) {
        return;
    }
    clearSelectionPreview();
    cardLayer_->removeAllChildren();
    cardViews_.clear();
    cards_ = cards;
    focusedCardId_.clear();
    focusedIndex_ = static_cast<std::size_t>(-1);
    selectionCommitted_ = false;
    showConfirmation(false);

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    constexpr float cardScale = 1.28f;
    constexpr float horizontalGap = 235.0f;
    constexpr float verticalGap = 315.0f;
    constexpr std::size_t columns = 5;
    const float startX =
        origin.x + visible.width * 0.5f - horizontalGap * 2.0f;
    const float startY = origin.y + visible.height - 385.0f;

    for (std::size_t index = 0; index < cards_.size(); ++index) {
        if (mode_ == Mode::Browse) cards_[index].playable = true;
        auto* cardView = CardView::create(cards_[index]);
        cardView->setCardScale(cardScale);
        cardView->setOpacity(255);
        cardView->setClickHandler([this, index](const std::string&) {
            if (draggingGrid_ || selectionCommitted_) return;
            if (mode_ != Mode::Discard) {
                focusCard(index);
            } else if (selectionHandler_) {
                selectionCommitted_ = true;
                auto select = selectionHandler_;
                select(index);
            }
        });
        cardView->setPosition(Vec2(
            startX + static_cast<float>(index % columns) * horizontalGap,
            startY - static_cast<float>(index / columns) * verticalGap));
        cardLayer_->addChild(cardView, 3);
        cardViews_.push_back(cardView);
    }

    const float bottomCenter = origin.y + kGridBottom + verticalGap / 2;
    maxGridOffset_ = cardViews_.empty() ? 0.f : std::max(0.f, bottomCenter - cardViews_.back()->getPositionY());
    scrollBy(0.f);
    emptyLabel_->setVisible(cards_.empty());
    if (mode_ == Mode::Discard) return;
    if (!detailLabel_) {
        detailLabel_ = addCenteredLabel(this, "", 21, Vec2(origin.x + visible.width * .5f, origin.y + 72),
                                        Color4B(230, 222, 201, 235), Size(820, 54), 8);
        detailLabel_->enableOutline(Color4B(4, 8, 9, 230), 2);
    }
    detailLabel_->setString(mode_ == Mode::Select ? "选择一张牌进行升级。" : "");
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
    showConfirmation(false);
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
        showConfirmation(true);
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

    detailLabel_->setString(cards_[index].name + " · " + cards_[index].description);
}

void CardGridPanel::showConfirmation(bool visible) {
    if (!confirmHit_) return;
    confirmHit_->setVisible(visible);
    confirmBanner_->setVisible(visible);
    if (visible) confirmHit_->setOpacity(255);
}

void CardGridPanel::confirmFocusedCard() {
    if (selectionCommitted_ ||
        mode_ != Mode::Select ||
        focusedIndex_ >= cards_.size() ||
        !cards_[focusedIndex_].playable) {
        return;
    }
    // A successful network submission closes and releases the forge overlay.
    if (auto select = selectionHandler_) select(focusedIndex_);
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
    clearSelectionPreview();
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

    const auto preview = [this, center](const CardViewData& data, float offset) {
        auto* card = CardView::create(data);
        card->setInteractionEnabled(false);
        card->setCardScale(1.70f);
        card->setPosition(center + Vec2(offset, 0));
        selectionPreview_->addChild(card, 2);
        return card;
    };
    const auto& current = cards_[focusedIndex_];
    previewBefore_ = preview(current, -220);
    const auto definition = cardCatalog().find(current.artworkId + "+");
    if (definition == cardCatalog().end()) return;
    const auto upgraded = cardViewData(definition->second, current.characterId,
                                       current.instanceId + "-upgrade-preview");
    previewAfter_ = preview(upgraded, 220);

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

void CardGridPanel::scrollBy(float delta) {
    const float y = cardLayer_->getPositionY() + delta;
    cardLayer_->setPositionY(std::clamp(y, 0.f, maxGridOffset_));
}

}  // namespace frontend::ui
