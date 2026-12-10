#include "ui/widgets/PlayerDisplay.h"

#include <algorithm>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {

PlayerDisplay* PlayerDisplay::create(const PlayerDisplayData& data) {
    auto display = new (std::nothrow) PlayerDisplay();
    if (display && display->initWithData(data)) {
        display->autorelease();
        return display;
    }
    delete display;
    return nullptr;
}

bool PlayerDisplay::initWithData(const PlayerDisplayData& data) {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(260.0f, 300.0f));

    auto shadow = DrawNode::create();
    shadow->drawSolidCircle(
        Vec2(0.0f, -58.0f),
        74.0f,
        0.0f,
        36,
        toColor4F(Color4B(9, 15, 14, 100)));
    shadow->setScaleY(0.24f);
    addChild(shadow, 0);

    portrait_ = AssetLibrary::createSprite(
        AssetLibrary::characterCombat(data.characterId),
        Size(230.0f, 230.0f));
    if (portrait_) {
        portrait_->setPosition(Vec2(0.0f, 47.0f));
        addChild(portrait_, 1);
    }

    nameShadow_ = makeLabel(
        "", 20.0f, Color4B(10, 14, 13, 225));
    nameShadow_->setPosition(Vec2(1.0f, -73.0f));
    addChild(nameShadow_, 2);
    name_ = makeLabel(
        "", 20.0f, Color4B(247, 236, 213, 255));
    name_->setPosition(Vec2(0.0f, -71.0f));
    addChild(name_, 3);

    statusLayer_ = DrawNode::create();
    addChild(statusLayer_, 2);
    health_ = makeLabel(
        "", 15.0f, Color4B(249, 238, 215, 255));
    health_->setPosition(Vec2(-16.0f, -101.0f));
    addChild(health_, 4);
    blockIcon_ = AssetLibrary::createSprite(
        AssetLibrary::potionArtwork("intent_defend"),
        Size(20.0f, 20.0f));
    if (blockIcon_) {
        blockIcon_->setPosition(Vec2(81.0f, -101.0f));
        addChild(blockIcon_, 4);
    }
    block_ = makeLabel(
        "", 16.0f, Color4B(169, 219, 244, 255));
    block_->setPosition(Vec2(107.0f, -101.0f));
    addChild(block_, 4);

    details_ = makeLabel(
        "", 14.0f, Color4B(211, 218, 203, 255),
        Size(236.0f, 24.0f));
    details_->setPosition(Vec2(0.0f, -128.0f));
    details_->setHorizontalAlignment(TextHAlignment::CENTER);
    addChild(details_, 3);
    refresh(data);
    return true;
}

void PlayerDisplay::refresh(const PlayerDisplayData& data) {
    if (portrait_) {
        portrait_->setColor(
            data.turnEnded ? Color3B(140, 140, 140) : Color3B::WHITE);
        portrait_->setOpacity(data.turnEnded ? 175 : 255);
    }
    const std::string displayName =
        (data.local ? "你 · " : "") + data.name +
        (data.turnEnded ? " · 已结束" : "");
    name_->setString(displayName);
    nameShadow_->setString(displayName);
    health_->setString(
        std::to_string(data.hp) + " / " + std::to_string(data.maxHp));
    block_->setString(
        data.block > 0 ? std::to_string(data.block) : "");
    if (blockIcon_) {
        blockIcon_->setVisible(data.block > 0);
    }
    details_->setString(
        data.status.empty() || data.status == "状态：无"
            ? "手牌 " + std::to_string(data.handCount)
            : data.status);

    statusLayer_->clear();
    constexpr float width = 210.0f;
    const float hpRatio =
        data.maxHp > 0
            ? std::clamp(
                  static_cast<float>(data.hp) /
                      static_cast<float>(data.maxHp),
                  0.0f,
                  1.0f)
            : 0.0f;
    const Vec2 left(-width * 0.5f, -113.0f);
    const Vec2 right(width * 0.5f, -90.0f);
    statusLayer_->drawSolidRect(
        left, right, toColor4F(Color4B(43, 27, 24, 255)));
    statusLayer_->drawSolidRect(
        left,
        Vec2(left.x + width * hpRatio, right.y),
        toColor4F(Color4B(193, 54, 47, 255)));
    if (data.block > 0 && data.maxHp > 0) {
        const float blockRatio = std::clamp(
            static_cast<float>(data.block) /
                static_cast<float>(data.maxHp),
            0.0f,
            1.0f);
        const float blockStart = left.x + width * hpRatio;
        statusLayer_->drawSolidRect(
            Vec2(blockStart, left.y),
            Vec2(
                std::min(right.x, blockStart + width * blockRatio),
                right.y),
            toColor4F(Color4B(71, 148, 196, 255)));
    }
    statusLayer_->drawRect(
        left, right, toColor4F(Color4B(228, 197, 132, 225)));
}

}  // namespace frontend::ui
