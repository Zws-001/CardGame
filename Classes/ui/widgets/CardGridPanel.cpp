#include "ui/widgets/CardGridPanel.h"

#include <algorithm>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {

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
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    setContentSize(visible);
    setPosition(origin);

    auto shade = LayerColor::create(
        Color4B(12, 16, 15, 205), visible.width, visible.height);
    shade->setPosition(Vec2::ZERO);
    addChild(shade, -1);

    auto panel = makePanel(
        Size(visible.width - 120.0f, visible.height - 90.0f),
        Color4B(242, 234, 219, 250),
        border());
    panel->setPosition(center);
    addChild(panel, 0);

    auto titleLabel = makeLabel(title_, 34.0f, ink());
    titleLabel->setPosition(Vec2(center.x, origin.y + visible.height - 78.0f));
    addChild(titleLabel, 2);
    auto subtitleLabel = makeLabel(subtitle_, 18.0f, inkMuted());
    subtitleLabel->setPosition(
        Vec2(center.x, origin.y + visible.height - 116.0f));
    addChild(subtitleLabel, 2);

    auto close = makeMenuButton(
        "返回",
        Vec2(origin.x + 100.0f, origin.y + 68.0f),
        [this] {
            if (closeHandler_) {
                closeHandler_();
            }
        },
        20.0f);
    auto menu = Menu::create(close, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 4);
    return true;
}

void CardGridPanel::setCards(const std::vector<CardViewData>& cards) {
    for (auto* view : cardViews_) {
        view->removeFromParent();
    }
    cardViews_.clear();
    cards_ = cards;
    if (previewCard_) {
        previewCard_->removeFromParent();
        previewCard_ = nullptr;
    }
    focusedCardId_.clear();

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const float startX = origin.x + visible.width * 0.5f - 440.0f;
    const float startY = origin.y + visible.height - 300.0f;
    constexpr float horizontalGap = 205.0f;
    constexpr float verticalGap = 235.0f;
    constexpr std::size_t columns = 4;
    constexpr std::size_t maxVisibleCards = 12;

    for (std::size_t index = 0;
         index < cards_.size() && index < maxVisibleCards;
         ++index) {
        auto* cardView = CardView::create(cards_[index]);
        cardView->setClickHandler([this, index](const std::string&) {
            focusCard(index);
        });
        cardView->setPosition(Vec2(
            startX + static_cast<float>(index % columns) * horizontalGap,
            startY - static_cast<float>(index / columns) * verticalGap));
        addChild(cardView, 3);
        cardViews_.push_back(cardView);
    }

    detailLabel_ = makeLabel(
        mode_ == Mode::Select
            ? "首先点击一张牌查看效果，再次点击同一张牌确认。"
            : "点击卡牌查看详细信息。",
        18.0f,
        inkMuted(),
        Size(300.0f, 340.0f));
    detailLabel_->setPosition(
        Vec2(origin.x + visible.width - 230.0f, origin.y + 380.0f));
    detailLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    detailLabel_->setVerticalAlignment(TextVAlignment::TOP);
    addChild(detailLabel_, 3);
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

void CardGridPanel::focusCard(std::size_t index) {
    if (index >= cards_.size() || index >= cardViews_.size()) {
        return;
    }
    if (mode_ == Mode::Select &&
        focusedCardId_ == cards_[index].instanceId &&
        selectionHandler_) {
        selectionHandler_(index);
        return;
    }

    focusedCardId_ = cards_[index].instanceId;
    for (std::size_t cardIndex = 0; cardIndex < cardViews_.size(); ++cardIndex) {
        cardViews_[cardIndex]->setSelected(cardIndex == index);
    }

    if (previewCard_) {
        previewCard_->removeFromParent();
    }
    previewCard_ = CardView::create(cards_[index]);
    previewCard_->setInteractionEnabled(false);
    previewCard_->setScale(1.42f);
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    previewCard_->setPosition(Vec2(
        origin.x + visible.width - 245.0f,
        origin.y + visible.height - 300.0f));
    addChild(previewCard_, 4);

    if (detailProvider_) {
        detailLabel_->setString(detailProvider_(index));
    } else {
        detailLabel_->setString(
            cards_[index].name + "\n\n" + cards_[index].description);
    }
}

}  // namespace frontend::ui
