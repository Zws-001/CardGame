#include "ui/widgets/RelicSelectionPanel.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kPersistentHudHeight = 112.0f;
constexpr float kCardWidth = 286.0f;
constexpr float kCardHeight = 382.0f;

void drawCardFrame(DrawNode* frame, bool selected, bool pending) {
    frame->clear();
    const auto fill = selected ? Color4B(68, 47, 30, 248) : Color4B(35, 29, 24, 244);
    const auto border = selected ? Color4B(232, 190, 98, 255) : Color4B(151, 119, 77, 230);
    drawCutPanel(frame, Vec2::ZERO, Size(kCardWidth, kCardHeight), 18, fill, {border, 3},
                 selected ? .94f : 0.f, {Color4B(242, 211, 131, 235), 2});
    if (pending) {
        frame->drawSolidCircle(
            Vec2(0.0f, -kCardHeight * 0.5f + 24.0f),
            5.0f,
            0.0f,
            18,
            toColor4F(Color4B(232, 190, 98, 255)));
    }
}

}  // namespace

RelicSelectionPanel* RelicSelectionPanel::create(
    const std::string& title,
    const std::string& subtitle) {
    return makeNode(&RelicSelectionPanel::initWithOptions, title, subtitle);
}

bool RelicSelectionPanel::initWithOptions(
    const std::string& title,
    const std::string& subtitle) {
    if (!Node::init()) {
        return false;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    setContentSize(visible);

    auto shade = LayerColor::create(
        Color4B(3, 6, 7, 150),
        visible.width,
        std::max(0.0f, visible.height - kPersistentHudHeight));
    shade->setPosition(origin);
    addChild(shade, -4);
    addChild(makeInputBlocker(visible, origin), -3);

    addChild(
        makeRibbonBackButton(
            Vec2(origin.x + 90.0f, origin.y + 72.0f),
            [this] {
                if (auto close = closeHandler_) close();
            }),
        12);

    const float centerX = origin.x + visible.width * .5f;
    const float top = origin.y + visible.height;
    addSprite(this, AssetLibrary::uiArtwork("reward_banner"), Size(720, 176), Vec2(centerX, top - 170), 2);
    addCenteredLabel(this, title, 34, Vec2(centerX, top - 167), Color4B(61, 42, 28, 255),
                     Size(560, 54), 3, TextVAlignment::TOP);
    auto* caption = addCenteredLabel(this, subtitle, 18, Vec2(centerX, top - 274), Color4B(224, 216, 197, 238),
                                     Size(780, 46), 3, TextVAlignment::TOP);
    caption->enableOutline(Color4B(6, 10, 11, 230), 2);
    relicLayer_ = Node::create();
    addChild(relicLayer_, 4);
    hint_ = addCenteredLabel(this, "点击一件遗物以选取；返回不会领取任何奖励。", 19, Vec2(centerX, origin.y + 78),
                             Color4B(230, 221, 199, 240), Size(860, 52), 8, TextVAlignment::TOP);
    hint_->enableOutline(Color4B(4, 7, 8, 230), 2);

    auto skip = makeRectangleButton(
        "跳过遗物奖励",
        Vec2(origin.x + visible.width - 164.0f,
             origin.y + 93.0f),
        [this] {
            if (auto skip = skipHandler_) skip();
        },
        Size(208.0f, 53.0f),
        20.0f);
    addChild(skip, 9);
    return true;
}

void RelicSelectionPanel::setRelics(
    const std::vector<RelicPresentationData>& relics) {
    relics_ = relics;
    cards_.clear();
    selectedIndex_ = static_cast<std::size_t>(-1);
    selectionSent_ = false;
    if (relicLayer_) {
        relicLayer_->removeAllChildren();
    }

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const float centerX =
        origin.x + visible.width * 0.5f;
    const float centerY =
        origin.y + visible.height * 0.48f;
    const std::size_t count =
        std::min<std::size_t>(relics_.size(), 3);
    const float spacing = 360.0f;
    const float offset =
        (static_cast<float>(count) - 1.0f) * 0.5f;

    for (std::size_t index = 0; index < count; ++index) {
        auto root = Node::create();
        root->setContentSize(Size(kCardWidth, kCardHeight));
        root->setPosition(Vec2(
            centerX + (static_cast<float>(index) - offset) * spacing,
            centerY));
        relicLayer_->addChild(root, 2);

        auto frame = DrawNode::create();
        drawCardFrame(frame, false, false);
        root->addChild(frame, 0);

        const auto& relic = relics_[index];
        addSprite(root, AssetLibrary::relicArtwork(relic.id), Size(142, 142), Vec2(0, 58), 2);
        addLabel(root, relic.classification, 16, Vec2(0, 148), Color4B(205, 169, 102, 255), Size::ZERO, 3);
        addCenteredLabel(root, relic.name, 25, Vec2(0, -36), Color4B(242, 231, 205, 255),
                         Size(240, 42), 3, TextVAlignment::TOP);
        addCenteredLabel(root, relic.description, 16, Vec2(0, -108), Color4B(220, 211, 191, 240), Size(236, 108), 3);

        const auto bounds = centeredRect(Vec2::ZERO, root->getContentSize());
        auto* hover = EventListenerMouse::create();
        hover->onMouseMove = [root, bounds](Event* event) {
            const auto local = root->convertToNodeSpace(static_cast<EventMouse*>(event)->getLocationInView());
            root->setScale(bounds.containsPoint(local) ? 1.035f : 1.f);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(hover, root);
        bindTap(root, bounds, [this, index] { selectRelic(index); });
        cards_.push_back({root, frame});
    }
    refreshSelection();
}

void RelicSelectionPanel::setSelectionHandler(
    std::function<void(const std::string&)> handler) {
    selectionHandler_ = std::move(handler);
}

void RelicSelectionPanel::setCloseHandler(
    std::function<void()> handler) {
    closeHandler_ = std::move(handler);
}

void RelicSelectionPanel::setSkipHandler(
    std::function<void()> handler) {
    skipHandler_ = std::move(handler);
}

void RelicSelectionPanel::resetSelection(const std::string& message) {
    selectionSent_ = false;
    selectedIndex_ = static_cast<std::size_t>(-1);
    refreshSelection();
    hint_->setString(message);
}

void RelicSelectionPanel::selectRelic(std::size_t index) {
    if (selectionSent_ || index >= relics_.size()) {
        return;
    }
    selectedIndex_ = index;
    selectionSent_ = true;
    refreshSelection();
    if (hint_) {
        hint_->setString(
            "已选择「" + relics_[index].name + "」，正在领取……");
    }
    if (selectionHandler_) {
        selectionHandler_(relics_[index].id);
    }
}

void RelicSelectionPanel::refreshSelection() {
    for (std::size_t index = 0; index < cards_.size(); ++index) {
        const bool selected = index == selectedIndex_;
        drawCardFrame(
            cards_[index].frame,
            selected,
            selected && selectionSent_);
        cards_[index].root->setColor(
            selectedIndex_ == static_cast<std::size_t>(-1) ||
                    selected
                ? Color3B::WHITE
                : Color3B(158, 151, 138));
    }
}

}  // namespace frontend::ui
