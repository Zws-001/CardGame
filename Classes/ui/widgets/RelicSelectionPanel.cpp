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

std::vector<Vec2> cardOutline() {
    return {
        Vec2(-kCardWidth * 0.5f + 18.0f, -kCardHeight * 0.5f),
        Vec2(kCardWidth * 0.5f - 18.0f, -kCardHeight * 0.5f),
        Vec2(kCardWidth * 0.5f, -kCardHeight * 0.5f + 18.0f),
        Vec2(kCardWidth * 0.5f, kCardHeight * 0.5f - 18.0f),
        Vec2(kCardWidth * 0.5f - 18.0f, kCardHeight * 0.5f),
        Vec2(-kCardWidth * 0.5f + 18.0f, kCardHeight * 0.5f),
        Vec2(-kCardWidth * 0.5f, kCardHeight * 0.5f - 18.0f),
        Vec2(-kCardWidth * 0.5f, -kCardHeight * 0.5f + 18.0f),
    };
}

void drawCardFrame(
    DrawNode* frame,
    bool selected,
    bool pending) {
    frame->clear();
    const auto points = cardOutline();
    const auto fill = selected
                          ? Color4B(68, 47, 30, 248)
                          : Color4B(35, 29, 24, 244);
    const auto border = selected
                            ? Color4B(232, 190, 98, 255)
                            : Color4B(151, 119, 77, 230);
    frame->drawPolygon(
        points.data(),
        static_cast<int>(points.size()),
        toColor4F(fill),
        3.0f,
        toColor4F(border));
    if (selected) {
        auto inner = std::vector<Vec2>();
        inner.reserve(points.size());
        for (const auto& point : points) {
            inner.push_back(point * 0.94f);
        }
        frame->drawPolygon(
            inner.data(),
            static_cast<int>(inner.size()),
            toColor4F(Color4B(0, 0, 0, 0)),
            2.0f,
            toColor4F(Color4B(242, 211, 131, 235)));
    }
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
    auto panel = new (std::nothrow) RelicSelectionPanel();
    if (panel && panel->initWithOptions(title, subtitle)) {
        panel->autorelease();
        return panel;
    }
    delete panel;
    return nullptr;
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
    setPosition(origin);

    auto shade = LayerColor::create(
        Color4B(3, 6, 7, 226),
        visible.width,
        std::max(0.0f, visible.height - kPersistentHudHeight));
    shade->setPosition(origin);
    addChild(shade, -4);

    addChild(
        makeRibbonBackButton(
            Vec2(origin.x + 90.0f, origin.y + 72.0f),
            [this] {
                if (closeHandler_) {
                    closeHandler_();
                }
            }),
        12);

    auto banner = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("reward_banner"),
        Size(720.0f, 176.0f));
    if (banner) {
        banner->setPosition(
            Vec2(origin.x + visible.width * 0.5f,
                 origin.y + visible.height - 170.0f));
        addChild(banner, 2);
    }
    auto titleLabel = makeLabel(
        title,
        34.0f,
        Color4B(61, 42, 28, 255),
        Size(560.0f, 54.0f));
    titleLabel->setHorizontalAlignment(TextHAlignment::CENTER);
    titleLabel->setPosition(
        Vec2(origin.x + visible.width * 0.5f,
             origin.y + visible.height - 167.0f));
    addChild(titleLabel, 3);

    auto subtitleLabel = makeLabel(
        subtitle,
        18.0f,
        Color4B(224, 216, 197, 238),
        Size(780.0f, 46.0f));
    subtitleLabel->setHorizontalAlignment(TextHAlignment::CENTER);
    subtitleLabel->enableOutline(Color4B(6, 10, 11, 230), 2.0f);
    subtitleLabel->setPosition(
        Vec2(origin.x + visible.width * 0.5f,
             origin.y + visible.height - 274.0f));
    addChild(subtitleLabel, 3);

    relicLayer_ = Node::create();
    addChild(relicLayer_, 4);

    hint_ = makeLabel(
        "点击一件遗物以选取；返回不会领取任何奖励。",
        19.0f,
        Color4B(230, 221, 199, 240),
        Size(860.0f, 52.0f));
    hint_->setHorizontalAlignment(TextHAlignment::CENTER);
    hint_->enableOutline(Color4B(4, 7, 8, 230), 2.0f);
    hint_->setPosition(
        Vec2(origin.x + visible.width * 0.5f,
             origin.y + 78.0f));
    addChild(hint_, 8);

    auto skip = makeRectangleButton(
        "跳过遗物奖励",
        Vec2(origin.x + visible.width - 164.0f,
             origin.y + 93.0f),
        [this] {
            if (skipHandler_) {
                skipHandler_();
            }
        },
        Size(208.0f, 53.0f),
        20.0f);
    addChild(skip, 9);
    return true;
}

void RelicSelectionPanel::setRelics(
    const std::vector<RelicSelectionData>& relics) {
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

        auto icon = AssetLibrary::createSprite(
            AssetLibrary::relicArtwork(relics_[index].iconId),
            Size(142.0f, 142.0f));
        if (icon) {
            icon->setPosition(Vec2(0.0f, 58.0f));
            root->addChild(icon, 2);
        }

        auto classification = makeLabel(
            relics_[index].classification,
            16.0f,
            Color4B(205, 169, 102, 255));
        classification->setPosition(Vec2(0.0f, 148.0f));
        root->addChild(classification, 3);

        auto name = makeLabel(
            relics_[index].name,
            25.0f,
            Color4B(242, 231, 205, 255),
            Size(240.0f, 42.0f));
        name->setHorizontalAlignment(TextHAlignment::CENTER);
        name->setPosition(Vec2(0.0f, -36.0f));
        root->addChild(name, 3);

        auto description = makeLabel(
            relics_[index].description,
            16.0f,
            Color4B(220, 211, 191, 240),
            Size(236.0f, 108.0f));
        description->setHorizontalAlignment(TextHAlignment::CENTER);
        description->setVerticalAlignment(TextVAlignment::CENTER);
        description->setPosition(Vec2(0.0f, -108.0f));
        root->addChild(description, 3);

        auto hover = EventListenerMouse::create();
        hover->onMouseMove = [root](Event* event) {
            auto* mouse = dynamic_cast<EventMouse*>(event);
            if (!mouse || !root) {
                return;
            }
            const Vec2 local =
                root->convertToNodeSpace(mouse->getLocationInView());
            const bool inside = Rect(
                -kCardWidth * 0.5f,
                -kCardHeight * 0.5f,
                kCardWidth,
                kCardHeight).containsPoint(local);
            root->setScale(inside ? 1.035f : 1.0f);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            hover, root);

        auto listener = EventListenerTouchOneByOne::create();
        listener->setSwallowTouches(true);
        listener->onTouchBegan = [root](Touch* touch, Event*) {
            const Vec2 local =
                root->convertToNodeSpace(touch->getLocation());
            return Rect(
                -kCardWidth * 0.5f,
                -kCardHeight * 0.5f,
                kCardWidth,
                kCardHeight).containsPoint(local);
        };
        listener->onTouchEnded =
            [this, index, root](Touch* touch, Event*) {
                const Vec2 local =
                    root->convertToNodeSpace(touch->getLocation());
                if (Rect(
                        -kCardWidth * 0.5f,
                        -kCardHeight * 0.5f,
                        kCardWidth,
                        kCardHeight).containsPoint(local)) {
                    selectRelic(index);
                }
            };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            listener, root);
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
