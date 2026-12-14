#include "ui/widgets/PlayerDisplay.h"

#include <algorithm>
#include <cstdlib>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

std::vector<std::pair<std::string, int>> parseStatuses(
    const std::string& text) {
    std::vector<std::pair<std::string, int>> result;
    std::string normalized = text;
    const std::string prefix = "状态：";
    if (normalized.rfind(prefix, 0) == 0) {
        normalized.erase(0, prefix.size());
    }
    std::size_t start = 0;
    while (start < normalized.size()) {
        const std::size_t end = normalized.find(';', start);
        const std::string token = normalized.substr(
            start,
            end == std::string::npos
                ? std::string::npos
                : end - start);
        const std::size_t separator = token.find(':');
        if (separator != std::string::npos) {
            const std::string name = token.substr(0, separator);
            const int stacks = std::max(
                0,
                std::atoi(token.c_str() + separator + 1));
            if (stacks > 0) {
                result.emplace_back(name, stacks);
            }
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return result;
}

std::string statusIconId(const std::string& name) {
    if (name == "中毒") return "poison";
    if (name == "虚弱") return "weak";
    if (name == "易伤") return "vulnerable";
    if (name == "力量") return "strength";
    if (name == "敏捷") return "dexterity";
    if (name == "人工制品") return "artifact";
    if (name == "脆弱") return "frail";
    return "unknown";
}

std::string statusDescription(
    const std::string& name,
    int stacks) {
    return name + "（" + std::to_string(stacks) + "层）";
}

}  // namespace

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
    setContentSize(Size(260.0f, 340.0f));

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
        blockIcon_->setPosition(Vec2(62.0f, -128.0f));
        addChild(blockIcon_, 4);
    }
    block_ = makeLabel(
        "", 16.0f, Color4B(169, 219, 244, 255));
    block_->setPosition(Vec2(88.0f, -128.0f));
    addChild(block_, 4);

    statusGroup_ = Node::create();
    statusGroup_->setPosition(Vec2(0.0f, -166.0f));
    addChild(statusGroup_, 4);

    details_ = makeLabel(
        "", 14.0f, Color4B(211, 218, 203, 255),
        Size(236.0f, 24.0f));
    details_->setPosition(Vec2(0.0f, -205.0f));
    details_->setHorizontalAlignment(TextHAlignment::CENTER);
    addChild(details_, 3);

    tooltip_ = makeLabel(
        "",
        14.0f,
        Color4B(244, 232, 208, 255),
        Size(236.0f, 36.0f));
    tooltip_->setHorizontalAlignment(TextHAlignment::CENTER);
    tooltip_->setVerticalAlignment(TextVAlignment::CENTER);
    tooltip_->enableOutline(Color4B(7, 10, 10, 235), 2.0f);
    tooltip_->setPosition(Vec2(0.0f, -232.0f));
    tooltip_->setVisible(false);
    addChild(tooltip_, 8);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const Vec2 local =
            convertToNodeSpace(mouse->getLocationInView());
        for (const auto& region : hoverRegions_) {
            if (region.area.containsPoint(local)) {
                tooltip_->setString(region.description);
                tooltip_->setVisible(true);
                return;
            }
        }
        tooltip_->setVisible(false);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);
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
        "手牌 " + std::to_string(data.handCount));
    rebuildStatuses(data.status);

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

void PlayerDisplay::rebuildStatuses(const std::string& status) {
    if (!statusGroup_) {
        return;
    }
    statusGroup_->removeAllChildren();
    hoverRegions_.clear();
    const auto statuses = parseStatuses(status);
    constexpr float gap = 34.0f;
    for (std::size_t index = 0; index < statuses.size(); ++index) {
        const Vec2 offset(
            (static_cast<float>(index) -
             (static_cast<float>(statuses.size()) - 1.0f) * 0.5f) *
                gap,
            0.0f);
        auto icon = AssetLibrary::createSprite(
            AssetLibrary::statusArtwork(
                statusIconId(statuses[index].first)),
            Size(29.0f, 29.0f));
        if (!icon) {
            continue;
        }
        icon->setPosition(offset);
        statusGroup_->addChild(icon);
        auto count = makeLabel(
            std::to_string(statuses[index].second),
            13.0f,
            Color4B(247, 234, 206, 255));
        count->enableOutline(Color4B(8, 11, 10, 230), 2.0f);
        count->setPosition(offset + Vec2(10.0f, -9.0f));
        statusGroup_->addChild(count, 4);
        hoverRegions_.push_back({
            Rect(
                offset.x - 17.0f,
                -183.0f,
                34.0f,
                34.0f),
            statusDescription(
                statuses[index].first,
                statuses[index].second),
        });
    }
}

}  // namespace frontend::ui
