#include "ui/widgets/BattleHud.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/GameplayData.h"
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

std::string relicDescription(const std::string& relicId) {
    std::string baseId = relicId;
    if (!baseId.empty() && baseId.back() == '+') {
        baseId.pop_back();
    }
    const auto found = gameplayData().relics.find(baseId);
    if (found != gameplayData().relics.end()) {
        return found->second.name + "：" +
               found->second.description;
    }
    if (relicId == "burning_blood") {
        return "燃烧之血：战斗胜利后恢复 6 点生命";
    }
    if (relicId == "ring_of_the_snake") {
        return "蛇之戒指：每场战斗第一回合额外抽 2 张牌";
    }
    if (relicId == "anchor") {
        return "锚：每场战斗开始时获得 10 点格挡";
    }
    if (relicId == "lantern") {
        return "灯笼：每场战斗第一回合获得 1 点额外能量";
    }
    return relicId;
}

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

Node* makeIconButton(
    const std::string& assetPath,
    const Vec2& position,
    const Size& size,
    const std::function<void()>& onClick) {
    if (!AssetLibrary::exists(assetPath)) {
        return nullptr;
    }
    auto probe = Sprite::create(assetPath);
    if (!probe) {
        return nullptr;
    }
    const float scale = std::min(
        size.width / probe->getContentSize().width,
        size.height / probe->getContentSize().height);
    auto item = MenuItemImage::create(
        assetPath,
        assetPath,
        [onClick](Ref*) {
            if (onClick) {
                onClick();
            }
        });
    if (!item) {
        return nullptr;
    }
    item->setScale(scale);
    auto menu = Menu::create(item, nullptr);
    menu->setPosition(position);
    menu->setContentSize(size);
    return menu;
}

}  // namespace

BattleHud* BattleHud::create(
    const BattleHudData& data,
    std::function<void()> mapHandler,
    std::function<void()> deckHandler,
    std::function<void()> settingsHandler,
    std::function<void()> mainMenuHandler) {
    auto hud = new (std::nothrow) BattleHud();
    if (hud && hud->initWithData(
                   data,
                   std::move(mapHandler),
                   std::move(deckHandler),
                   std::move(settingsHandler),
                   std::move(mainMenuHandler))) {
        hud->autorelease();
        return hud;
    }
    delete hud;
    return nullptr;
}

bool BattleHud::initWithData(
    const BattleHudData& data,
    std::function<void()> mapHandler,
    std::function<void()> deckHandler,
    std::function<void()> settingsHandler,
    std::function<void()> mainMenuHandler) {
    if (!Node::init()) {
        return false;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const float centerX = visible.width * 0.5f;
    const float top = visible.height;
    constexpr float mainHeight = 78.0f;
    constexpr float relicRowHeight = 52.0f;
    constexpr float relicSpacing = 56.0f;
    const int relicColumns = std::max(
        1, static_cast<int>((visible.width - 64.0f) / relicSpacing));
    const int relicRows =
        data.relicIds.empty()
            ? 0
            : static_cast<int>(
                  std::ceil(
                      static_cast<float>(data.relicIds.size()) /
                      static_cast<float>(relicColumns)));
    const float relicAreaHeight =
        relicRows == 0
            ? 0.0f
            : 10.0f + static_cast<float>(relicRows) * relicRowHeight;
    setContentSize(visible);
    setPosition(origin);
    mainMenuHandler_ = std::move(mainMenuHandler);
    if (!data.readOnly && !mainMenuHandler_) {
        mainMenuHandler_ = [] {
            auto& network = runtime::CoopNetworkRuntime::instance();
            if (network.active()) network.leave();
            runtime::AdventureRuntime::instance().reset();
            SceneNavigator::replace(MainMenuScene::createScene());
        };
    }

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

    auto characterIcon = AssetLibrary::createSprite(
        AssetLibrary::characterIcon(data.characterId),
        Size(64.0f, 64.0f));
    if (characterIcon) {
        characterIcon->setPosition(Vec2(38.0f, top - 40.0f));
        addChild(characterIcon, 2);
    }

    auto heartIcon = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("top_bar_heart"),
        Size(34.0f, 34.0f));
    if (heartIcon) {
        heartIcon->setPosition(Vec2(94.0f, top - 36.0f));
        addChild(heartIcon, 2);
    }
    hpLabel_ = makeLabel(
        "", 24.0f, Color4B(232, 91, 78, 255));
    hpLabel_->setPosition(Vec2(164.0f, top - 36.0f));
    addChild(hpLabel_, 2);
    blockLabel_ = makeLabel(
        "", 13.0f, Color4B(127, 191, 224, 255));
    blockLabel_->setPosition(Vec2(87.0f, top - 64.0f));
    addChild(blockLabel_, 2);

    auto goldIcon = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("top_bar_gold"),
        Size(34.0f, 34.0f));
    if (goldIcon) {
        goldIcon->setPosition(Vec2(242.0f, top - 36.0f));
        addChild(goldIcon, 2);
    }
    goldLabel_ = makeLabel(
        "", 22.0f, Color4B(231, 193, 94, 255));
    goldLabel_->setPosition(Vec2(280.0f, top - 36.0f));
    addChild(goldLabel_, 2);

    potionLayer_ = Node::create();
    addChild(potionLayer_, 3);

    auto roomIcon = AssetLibrary::createSprite(
        AssetLibrary::mapNodeArtwork(data.roomType),
        Size(44.0f, 44.0f));
    if (roomIcon) {
        roomIcon->setPosition(Vec2(512.0f, top - 37.0f));
        addChild(roomIcon, 3);
    }
    roomLabel_ = makeLabel("", 13.0f, kHudMuted);
    roomLabel_->setPosition(Vec2(512.0f, top - 67.0f));
    addChild(roomLabel_, 2);

    auto floorIcon = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("top_bar_floor"),
        Size(34.0f, 34.0f));
    if (floorIcon) {
        floorIcon->setPosition(Vec2(582.0f, top - 36.0f));
        addChild(floorIcon, 2);
    }
    floorLabel_ = makeLabel("", 21.0f, kHudText);
    floorLabel_->setPosition(Vec2(616.0f, top - 36.0f));
    addChild(floorLabel_, 2);
    actLabel_ = makeLabel("", 12.0f, kHudMuted);
    actLabel_->setPosition(Vec2(616.0f, top - 66.0f));
    addChild(actLabel_, 2);

    roundLabel_ = makeLabel("", 18.0f, Color4B(211, 203, 183, 235));
    roundLabel_->setPosition(Vec2(centerX, top - 62.0f));
    addChild(roundLabel_, 2);

    const Vec2 utilityPosition(visible.width - (data.readOnly ? 138.f : 214.f), top - 39.0f);
    auto mapButton = makeIconButton(
        AssetLibrary::uiArtwork("top_bar_map"),
        utilityPosition,
        Size(50.0f, 47.0f),
        std::move(mapHandler));
    auto deckButton = makeIconButton(
        AssetLibrary::uiArtwork("top_bar_deck"),
        utilityPosition + Vec2(76.0f, 0.0f),
        Size(50.0f, 46.0f),
        std::move(deckHandler));
    auto settingsButton = data.readOnly ? nullptr : makeIconButton(
        AssetLibrary::uiArtwork("top_bar_settings"),
        utilityPosition + Vec2(152.0f, 0.0f),
        Size(49.0f, 48.0f),
        [this, handler = std::move(settingsHandler)]() mutable {
            if (handler) {
                handler();
            }
            openSettings();
        });
    if (mapButton) {
        addChild(mapButton, 3);
    }
    if (deckButton) {
        addChild(deckButton, 3);
    }
    if (settingsButton) {
        addChild(settingsButton, 3);
    }
    deckLabel_ = makeLabel("", 14.0f, kHudGold);
    deckLabel_->setPosition(utilityPosition + Vec2(94.0f, -18.0f));
    addChild(deckLabel_, 4);

    relicLayer_ = Node::create();
    addChild(relicLayer_, 3);

    tooltip_ = makeLabel("", 15.0f, kHudText);
    tooltip_->enableOutline(Color4B(8, 10, 10, 230), 2.0f);
    const float tooltipOffset = data.readOnly && data.round > 0 ? std::max(96.f, relicAreaHeight) : relicAreaHeight;
    tooltip_->setPosition(Vec2(centerX, top - mainHeight - tooltipOffset - 24.f));
    tooltip_->setVisible(false);
    addChild(tooltip_, 8);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const Vec2 local = convertToNodeSpace(mouse->getLocationInView());
        for (const auto& region : hoverRegions_) {
            if (region.area.containsPoint(local)) {
                showTooltip(region.description);
                return;
            }
        }
        hideTooltip();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);

    auto* potionListener = EventListenerTouchOneByOne::create();
    potionListener->setSwallowTouches(true);
    potionListener->onTouchBegan = [this](Touch* touch, Event*) {
        if (!potionHandler_ || !isVisible() || settingsOverlay_) return false;
        const auto local = convertToNodeSpace(touch->getLocation());
        return std::any_of(hoverRegions_.begin(), hoverRegions_.end(),
            [local](const HoverRegion& region) {
                return region.potionIndex >= 0 && region.area.containsPoint(local);
            });
    };
    potionListener->onTouchEnded = [this](Touch* touch, Event*) {
        if (!potionHandler_ || !isVisible() || settingsOverlay_) return;
        const auto local = convertToNodeSpace(touch->getLocation());
        for (const auto& region : hoverRegions_) {
            if (region.potionIndex >= 0 && region.area.containsPoint(local)) {
                potionHandler_(static_cast<std::size_t>(region.potionIndex));
                return;
            }
        }
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(potionListener, this);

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
    if (relicIds.empty()) {
        return;
    }

    constexpr float spacing = 56.0f;
    constexpr float iconSize = 48.0f;
    constexpr float rowHeight = 52.0f;
    const int columns = std::max(
        1,
        static_cast<int>((getContentSize().width - 64.0f) / spacing));
    const float yStart = getContentSize().height - 104.0f;
    for (std::size_t index = 0; index < relicIds.size(); ++index) {
        const int row = static_cast<int>(index) / columns;
        const int column = static_cast<int>(index) % columns;
        const std::string path = AssetLibrary::relicArtwork(relicIds[index]);
        auto icon = AssetLibrary::createSprite(path, Size(iconSize, iconSize));
        if (!icon) {
            continue;
        }
        const Vec2 position(
            32.0f + static_cast<float>(column) * spacing,
            yStart - static_cast<float>(row) * rowHeight);
        icon->setPosition(position);
        relicLayer_->addChild(icon);
        hoverRegions_.push_back({
            Rect(
                position.x - iconSize * 0.5f,
                position.y - iconSize * 0.5f,
                iconSize,
                iconSize),
            relicDescription(relicIds[index]),
        });
    }
}

void BattleHud::rebuildPotions(
    const std::vector<std::string>& potionIds,
    int potionCapacity) {
    renderedPotionIds_ = potionIds;
    renderedPotionCapacity_ = potionCapacity;
    potionLayer_->removeAllChildren();

    constexpr float slotSize = 48.0f;
    constexpr float spacing = 54.0f;
    const float startX = 330.0f;
    const float y = getContentSize().height - 36.0f;
    const int slots = std::clamp(
        potionCapacity,
        0,
        std::max(0, static_cast<int>((545.0f - startX) / spacing)));
    for (int index = 0; index < slots; ++index) {
        const bool filled =
            index < static_cast<int>(potionIds.size());
        const Vec2 position(
            startX + static_cast<float>(index) * spacing, y);
        auto slot = AssetLibrary::createSprite(
            filled ? AssetLibrary::potionArtwork(
                         potionIds[static_cast<std::size_t>(index)])
                   : AssetLibrary::uiArtwork("potion_empty_slot"),
            Size(slotSize, slotSize));
        if (slot) {
            slot->setPosition(position);
            if (!filled) {
                slot->setColor(Color3B(132, 141, 136));
                slot->setOpacity(135);
            }
            potionLayer_->addChild(slot);
        } else if (filled) {
            auto* label = makeLabel("药", 20.0f, kHudGold);
            label->setPosition(position);
            potionLayer_->addChild(label);
        }
        hoverRegions_.push_back({
            Rect(
                position.x - slotSize * 0.5f,
                position.y - slotSize * 0.5f,
                slotSize,
                slotSize),
            filled ? potionDescription(
                         potionIds[static_cast<std::size_t>(index)])
                   : "空药水槽",
            filled ? index : -1,
        });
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

void BattleHud::openSettings() {
    if (settingsOverlay_) {
        return;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 center(
        visible.width * 0.5f, visible.height * 0.5f);

    settingsOverlay_ = Node::create();
    settingsOverlay_->setName("settings-overlay");
    settingsOverlay_->setContentSize(visible);
    addChild(settingsOverlay_, 50);

    settingsOverlay_->addChild(
        makeInputBlocker(visible), 0);
    auto shade = LayerColor::create(
        Color4B(3, 6, 7, 150),
        visible.width,
        visible.height);
    settingsOverlay_->addChild(shade, 1);
    auto blockTouches = EventListenerTouchOneByOne::create();
    blockTouches->setSwallowTouches(true);
    blockTouches->onTouchBegan =
        [](Touch*, Event*) { return true; };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        blockTouches, shade);

    auto plaque = DrawNode::create();
    const float left = center.x - 390.0f;
    const float right = center.x + 390.0f;
    const float bottom = center.y - 235.0f;
    const float top = center.y + 235.0f;
    std::vector<Vec2> outer{
        Vec2(left + 44.0f, bottom),
        Vec2(right - 44.0f, bottom),
        Vec2(right, bottom + 44.0f),
        Vec2(right, top - 44.0f),
        Vec2(right - 44.0f, top),
        Vec2(left + 44.0f, top),
        Vec2(left, top - 44.0f),
        Vec2(left, bottom + 44.0f),
    };
    plaque->drawPolygon(
        outer.data(),
        static_cast<int>(outer.size()),
        toColor4F(Color4B(49, 35, 25, 252)),
        4.0f,
        toColor4F(Color4B(190, 148, 78, 255)));
    std::vector<Vec2> inner;
    inner.reserve(outer.size());
    for (const auto& point : outer) {
        inner.push_back(
            center + (point - center) * 0.94f);
    }
    plaque->drawPolygon(
        inner.data(),
        static_cast<int>(inner.size()),
        toColor4F(Color4B(0, 0, 0, 0)),
        2.0f,
        toColor4F(Color4B(232, 207, 151, 180)));
    settingsOverlay_->addChild(plaque, 2);

    auto gear = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("top_bar_settings"),
        Size(58.0f, 58.0f));
    if (gear) {
        gear->setPosition(Vec2(center.x, center.y + 155.0f));
        settingsOverlay_->addChild(gear, 3);
    }
    auto title = makeLabel(
        "设置",
        38.0f,
        Color4B(242, 229, 199, 255),
        Size(360.0f, 58.0f));
    title->setHorizontalAlignment(TextHAlignment::CENTER);
    title->setPosition(Vec2(center.x, center.y + 91.0f));
    settingsOverlay_->addChild(title, 3);

    auto message = makeLabel(
        "退出游戏会立即关闭当前客户端。\n尚未完成的冒险不会从本页面保存。",
        19.0f,
        Color4B(214, 202, 179, 242),
        Size(620.0f, 76.0f));
    message->setHorizontalAlignment(TextHAlignment::CENTER);
    message->setVerticalAlignment(TextVAlignment::CENTER);
    message->setPosition(Vec2(center.x, center.y + 11.0f));
    settingsOverlay_->addChild(message, 3);

    auto separator = DrawNode::create();
    separator->drawLine(
        Vec2(center.x - 255.0f, center.y - 52.0f),
        Vec2(center.x + 255.0f, center.y - 52.0f),
        toColor4F(Color4B(142, 106, 61, 170)));
    settingsOverlay_->addChild(separator, 2);

    auto continueButton = makeMenuButton(
        "继续游戏",
        Vec2(center.x, center.y - 95.0f),
        [this] { closeSettings(); },
        24.0f);
    if (auto* label =
            dynamic_cast<Label*>(continueButton->getLabel())) {
        label->setTextColor(Color4B(248, 244, 231, 255));
        label->enableOutline(Color4B(15, 11, 8, 190), 1.5f);
    }
    auto mainMenuButton = makeMenuButton(
        "返回主界面",
        Vec2(center.x, center.y - 145.0f),
        [this] {
            auto handler = mainMenuHandler_;
            closeSettings();
            if (handler) {
                handler();
            }
        },
        24.0f);
    if (auto* label =
            dynamic_cast<Label*>(mainMenuButton->getLabel())) {
        label->setTextColor(Color4B(241, 232, 211, 255));
        label->enableOutline(Color4B(15, 11, 8, 190), 1.5f);
    }
    auto exitButton = makeMenuButton(
        "退出游戏",
        Vec2(center.x, center.y - 195.0f),
        [] { Director::getInstance()->end(); },
        24.0f);
    if (auto* label =
            dynamic_cast<Label*>(exitButton->getLabel())) {
        label->setTextColor(Color4B(210, 102, 85, 255));
    }
    auto menu = Menu::create(
        continueButton, mainMenuButton, exitButton, nullptr);
    menu->setPosition(Vec2::ZERO);
    settingsOverlay_->addChild(menu, 4);
}

void BattleHud::closeSettings() {
    if (settingsOverlay_) {
        settingsOverlay_->removeFromParent();
        settingsOverlay_ = nullptr;
    }
}

}  // namespace frontend::ui
