#include "ui/widgets/BattleHud.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/GameplayData.h"
#include "ui/RelicPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/SceneNavigator.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

const Color4B kHudText(241, 232, 211, 255);
const Color4B kHudMuted(181, 176, 157, 255);
const Color4B kHudGold(218, 177, 91, 255);

std::string potionDescription(const std::string& potionId) {
    const auto found = gameplayData().potions.find(potionId);
    if (found != gameplayData().potions.end()) {
        return found->second.name + "：" +
               found->second.description;
    }
    if (potionId == "fire_potion") {
        return "火焰药水：对目标造成伤害";
    }
    if (potionId == "weak_potion") {
        return "虚弱药水：给予目标 3 层虚弱";
    }
    return potionId;
}

constexpr float kRelicSpacing = 56.f;
constexpr float kRelicRowHeight = 52.f;
constexpr float kSlotSize = 48.f;

int relicColumns(float width) {
    return std::max(1, static_cast<int>((width - 64.f) / kRelicSpacing));
}

void addIconButton(Node* parent, const std::string& asset, Vec2 position, Size size,
                   std::function<void()> onClick) {
    const auto path = AssetLibrary::uiArtwork(asset);
    if (!AssetLibrary::exists(path)) return;
    if (touchLayout) {
        auto* icon = addSprite(parent, path, size, position, 3);
        if (icon) bindTap(parent, centeredRect(position, Size(72, 72)), onClick);
        return;
    }
    auto* item = MenuItemImage::create(path, path, [onClick](Ref*) { if (onClick) onClick(); });
    if (!item) return;
    const auto original = item->getContentSize();
    item->setScale(std::min(size.width / original.width, size.height / original.height));
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(position);
    menu->setContentSize(size);
    parent->addChild(menu, 3);
}

}  // namespace

BattleHud* BattleHud::create(
    const BattleHudData& data,
    std::function<void()> mapHandler,
    std::function<void()> deckHandler) {
    return makeNode(&BattleHud::initWithData, data, std::move(mapHandler), std::move(deckHandler));
}

bool BattleHud::initWithData(
    const BattleHudData& data,
    std::function<void()> mapHandler,
    std::function<void()> deckHandler) {
    if (!Node::init()) {
        return false;
    }
    const Size visible = layoutBounds().size;
    const Vec2 origin = layoutBounds().origin;
    const float centerX = visible.width * 0.5f;
    const float top = visible.height;
    constexpr float mainHeight = 78.0f;
    const int columns = relicColumns(visible.width);
    const int rows = (static_cast<int>(data.relicIds.size()) + columns - 1) / columns;
    const float relicAreaHeight = rows ? 10.f + rows * kRelicRowHeight : 0.f;
    setContentSize(visible);
    setPosition(origin);
    auto background = DrawNode::create();
    background->drawSolidRect(
        Vec2(0.0f, visible.height - mainHeight),
        Vec2(visible.width, visible.height),
        toColor4F(Color4B(16, 24, 25, 242)));
    background->drawSolidRect(
        Vec2(0.0f, visible.height - mainHeight),
        Vec2(visible.width, visible.height - mainHeight + 3.0f),
        toColor4F(Color4B(95, 77, 52, 255)));
    addChild(background, 0);

    addSprite(this, AssetLibrary::characterIcon(data.characterId), Size(64, 64), Vec2(38, top - 40), 2);
    const auto stat = [this, top](const char* asset, float iconX, float textX, float font, Color4B color) {
        addSprite(this, AssetLibrary::uiArtwork(asset), Size(34, 34), Vec2(iconX, top - 36), 2);
        return addLabel(this, "", font, Vec2(textX, top - 36), color);
    };
    hpLabel_ = stat("top_bar_heart", 94, 164, 24, Color4B(232, 91, 78, 255));
    blockLabel_ = addLabel(this, "", 13, Vec2(87, top - 64), Color4B(127, 191, 224, 255));
    goldLabel_ = stat("top_bar_gold", 242, 280, 22, Color4B(231, 193, 94, 255));

    potionLayer_ = Node::create();
    addChild(potionLayer_, 3);
    addSprite(this, AssetLibrary::mapNodeArtwork(data.roomType), Size(44, 44), Vec2(512, top - 37), 3);
    roomLabel_ = addLabel(this, "", 13, Vec2(512, top - 67), kHudMuted);
    floorLabel_ = stat("top_bar_floor", 582, 616, 21, kHudText);
    actLabel_ = addLabel(this, "", 12, Vec2(616, top - 66), kHudMuted);
    roundLabel_ = addLabel(this, "", 18, Vec2(centerX, top - 62), Color4B(211, 203, 183, 235));

    const Vec2 utility(visible.width - (data.readOnly ? 138.f : 214.f), top - 39);
    addIconButton(this, "top_bar_map", utility, Size(50, 47), std::move(mapHandler));
    addIconButton(this, "top_bar_deck", utility + Vec2(76, 0), Size(50, 46), std::move(deckHandler));
    if (!data.readOnly)
        addIconButton(this, "top_bar_settings", utility + Vec2(152, 0), Size(49, 48),
                      [this, multiplayer = data.multiplayer] { openSettings(multiplayer); });
    deckLabel_ = addLabel(this, "", 14, utility + Vec2(94, -18), kHudGold, Size::ZERO, 4);

    relicLayer_ = Node::create();
    addChild(relicLayer_, 3);

    tooltip_ = makeLabel("", touchLayout ? 21.f : 15.f, kHudText);
    tooltip_->enableOutline(Color4B(8, 10, 10, 230), 2.0f);
    const float tooltipOffset = data.readOnly && data.round > 0 ? std::max(96.f, relicAreaHeight) : relicAreaHeight;
    tooltip_->setPosition(Vec2(centerX, top - mainHeight - tooltipOffset - 24.f));
    tooltip_->setVisible(false);
    addChild(tooltip_, 8);

    const auto regionAt = [this](Vec2 world) -> const HoverRegion* {
        const auto local = convertToNodeSpace(world);
        for (const auto& region : hoverRegions_)
            if (region.area.containsPoint(local)) return &region;
        return nullptr;
    };
    const auto describe = [this, regionAt](Vec2 world, bool visible) {
        if (const auto* region = visible ? regionAt(world) : nullptr) showTooltip(region->description);
        else hideTooltip();
    };
    auto* mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [describe](Event* event) {
        describe(static_cast<EventMouse*>(event)->getLocationInView(), true);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener, this);
    auto* listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this, regionAt](Touch* touch, Event*) {
        const auto* region = regionAt(touch->getLocation());
        return isVisible() && !settingsOverlay_ && region &&
               (touchLayout || (potionHandler_ && region->potionIndex >= 0));
    };
    listener->onTouchEnded = [this, regionAt](Touch* touch, Event*) {
        const auto* region = regionAt(touch->getLocation());
        if (region && region == regionAt(touch->getStartLocation()) &&
            region->potionIndex >= 0 && potionHandler_ && !settingsOverlay_)
            potionHandler_(static_cast<std::size_t>(region->potionIndex));
    };
    enableHold(this, listener, describe);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

    refresh(data);
    return true;
}

void BattleHud::setPotionHandler(std::function<void(std::size_t)> handler) {
    potionHandler_ = std::move(handler);
}

void BattleHud::refresh(const BattleHudData& data) {
    hpLabel_->setString(
        std::to_string(data.hp) + " / " + std::to_string(data.maxHp));
    const bool hasBlock = data.block > 0;
    blockLabel_->setVisible(hasBlock);
    if (hasBlock) {
        blockLabel_->setString(
            "格挡 " + std::to_string(data.block));
    }
    goldLabel_->setString(std::to_string(data.gold));
    roomLabel_->setString(data.roomName);
    floorLabel_->setString(std::to_string(data.floor));
    actLabel_->setString("第 " + std::to_string(data.act) + " 幕");
    roundLabel_->setVisible(data.round > 0);
    roundLabel_->setString(
        data.round > 0
            ? data.title + " · 第 " + std::to_string(data.round) + " 回合"
            : data.title);
    deckLabel_->setString(std::to_string(data.deckCount));

    if (renderedRelicIds_ != data.relicIds ||
        renderedPotionIds_ != data.potionIds ||
        renderedPotionCapacity_ != data.potionCapacity) {
        hideTooltip();
        hoverRegions_.clear();
        rebuildRelics(data.relicIds);
        rebuildPotions(data.potionIds, data.potionCapacity);
    }
}

void BattleHud::rebuildRelics(const std::vector<std::string>& relicIds) {
    renderedRelicIds_ = relicIds;
    relicLayer_->removeAllChildren();
    const int columns = relicColumns(getContentSize().width);
    const Size size(kSlotSize, kSlotSize);
    for (int i = 0; i < static_cast<int>(relicIds.size()); ++i) {
        const Vec2 position(32.f + (i % columns) * kRelicSpacing,
                            getContentSize().height - 104.f - (i / columns) * kRelicRowHeight);
        if (!addSprite(relicLayer_, AssetLibrary::relicArtwork(relicIds[i]), size, position, 0)) continue;
        const auto relic = relicPresentation(relicIds[i]);
        hoverRegions_.push_back({centeredRect(position, size), relic.name + "：" + relic.description});
    }
}

void BattleHud::rebuildPotions(const std::vector<std::string>& potionIds, int potionCapacity) {
    renderedPotionIds_ = potionIds;
    renderedPotionCapacity_ = potionCapacity;
    potionLayer_->removeAllChildren();

    const Size size(kSlotSize, kSlotSize);
    constexpr float startX = 330.f, spacing = 54.f;
    const int slots = std::clamp(potionCapacity, 0, static_cast<int>((545.f - startX) / spacing));
    for (int i = 0; i < slots; ++i) {
        const bool filled = i < static_cast<int>(potionIds.size());
        const Vec2 position(startX + i * spacing, getContentSize().height - 36);
        const auto path = filled ? AssetLibrary::potionArtwork(potionIds[i])
                                 : AssetLibrary::uiArtwork("potion_empty_slot");
        auto* slot = addSprite(potionLayer_, path, size, position, 0);
        if (slot && !filled) {
            slot->setColor(Color3B(132, 141, 136));
            slot->setOpacity(135);
        } else if (!slot && filled) {
            addLabel(potionLayer_, "药", 20, position, kHudGold, Size::ZERO, 0);
        }
        hoverRegions_.push_back({centeredRect(position, size), filled ? potionDescription(potionIds[i]) : "空药水槽",
                                 filled ? i : -1});
    }
}

void BattleHud::showTooltip(const std::string& text) {
    if (!tooltip_) {
        return;
    }
    tooltip_->setString(text);
    tooltip_->setVisible(!text.empty());
}

void BattleHud::hideTooltip() {
    if (tooltip_) {
        tooltip_->setVisible(false);
    }
}

void BattleHud::openSettings(bool multiplayer) {
    if (settingsOverlay_) {
        return;
    }
    const Size visible = layoutBounds().size;
    const Vec2 center(
        visible.width * 0.5f, visible.height * 0.5f);

    settingsOverlay_ = Node::create();
    settingsOverlay_->setContentSize(visible);
    addChild(settingsOverlay_, 50);

    settingsOverlay_->addChild(
        makeInputBlocker(visible), 0);
    auto shade = LayerColor::create(
        Color4B(3, 6, 7, 150),
        visible.width,
        visible.height);
    settingsOverlay_->addChild(shade, 1);
    auto plaque = DrawNode::create();
    drawCutPanel(plaque, center, Size(780, 470), 44, Color4B(49, 35, 25, 252),
                 {Color4B(190, 148, 78, 255), 4}, .94f, {Color4B(232, 207, 151, 180), 2});
    settingsOverlay_->addChild(plaque, 2);
    addSprite(settingsOverlay_, AssetLibrary::uiArtwork("top_bar_settings"), Size(58, 58), center + Vec2(0, 155), 3);
    addCenteredLabel(settingsOverlay_, "设置", 38, center + Vec2(0, 91), Color4B(242, 229, 199, 255),
                     Size(360, 58), 3, TextVAlignment::TOP);
    addCenteredLabel(settingsOverlay_, "退出游戏会立即关闭当前客户端。\n尚未完成的冒险不会从本页面保存。",
                     19, center + Vec2(0, 11), Color4B(214, 202, 179, 242), Size(620, 76), 3);

    auto separator = DrawNode::create();
    separator->drawLine(
        Vec2(center.x - 255.0f, center.y - 52.0f),
        Vec2(center.x + 255.0f, center.y - 52.0f),
        toColor4F(Color4B(142, 106, 61, 170)));
    settingsOverlay_->addChild(separator, 2);
    bindBack(settingsOverlay_, [this] { closeSettings(); });

    const auto option = [center](const char* text, float offset, Color4B color, std::function<void()> action) {
        auto* item = makeMenuButton(text, center + Vec2(0, offset), action, 24, color);
        static_cast<Label*>(item->getLabel())->enableOutline(Color4B(15, 11, 8, 190), 1.5f);
        return item;
    };
    auto* continueButton = option("继续游戏", -95, Color4B(248, 244, 231, 255), [this] { closeSettings(); });
    auto* mainMenuButton = option("返回主界面", -145, kHudText, [this, multiplayer] {
        closeSettings();
        if (multiplayer) runtime::CoopNetworkRuntime::instance().leave();
        else runtime::AdventureRuntime::instance().reset();
        SceneNavigator::replace(MainMenuScene::createScene());
    });
    auto* exitButton = makeMenuButton("退出游戏", center + Vec2(0, -195), [] { Director::getInstance()->end(); },
                                      24, Color4B(210, 102, 85, 255));
    addMenu(settingsOverlay_, 4, continueButton, mainMenuButton, exitButton);
}

void BattleHud::closeSettings() {
    if (settingsOverlay_) {
        settingsOverlay_->removeFromParent();
        settingsOverlay_ = nullptr;
    }
}

}  // namespace frontend::ui
