#include "ui/scenes/RewardScene.h"

#include <algorithm>
#include <functional>
#include <memory>

#include "core/GameplayData.h"
#include "ui/CardPresentation.h"
#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/DemoData.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardView.h"

USING_NS_CC;

namespace frontend {
using ui::AssetLibrary;
namespace {

std::string relicName(const std::string& id) {
    if (id == "recovery_patch") return "修复补丁";
    if (id == "field_kit") return "现场工具包";
    if (id == "spare_pouch") return "备用袋";
    if (id == "shock_lining") return "缓冲内衬";
    if (id == "reserve_cell") return "备用电池";
    if (id == "precision_badge") return "精密徽章";
    if (id == "reinforced_brace") return "加固支架";
    if (id == "momentum_coil") return "动量线圈";
    if (id == "reserve_plating") return "备用装甲";
    return id;
}

std::string potionName(const std::string& id) {
    const auto& potions = gameplayData().potions;
    const auto potion = potions.find(id);
    return potion == potions.end() ? id : potion->second.name;
}

ui::BattleHudData rewardHudData() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const auto& adventure = runtime.adventure();
    ui::BattleHudData data;
    data.title = "战斗奖励";
    data.characterId = runtime.displayCharacterId();
    data.hp = adventure.hp;
    data.maxHp = adventure.maxHp;
    data.gold = adventure.gold;
    data.act = 1;
    data.floor =
        runtime.findNode(adventure.currentNodeId)
            ? runtime.findNode(adventure.currentNodeId)->floor + 1
            : 1;
    data.round = 0;
    data.deckCount =
        static_cast<int>(adventure.masterDeck.size());
    data.roomType = "map_monster";
    data.roomName = "战斗奖励";
    data.relicIds = adventure.relicIds;
    data.potionIds = adventure.potionIds;
    data.potionCapacity = adventure.potionCapacity;
    return data;
}

Node* makeLootRow(
    Node* parent,
    const Vec2& position,
    const std::string& iconPath,
    const std::string& text,
    const std::function<void()>& action) {
    auto row = Node::create();
    row->setPosition(position);
    parent->addChild(row, 4);

    auto background = DrawNode::create();
    background->drawSolidRect(
        Vec2(-255.0f, -33.0f),
        Vec2(255.0f, 33.0f),
        ui::toColor4F(Color4B(37, 116, 124, 245)));
    background->drawRect(
        Vec2(-255.0f, -33.0f),
        Vec2(255.0f, 33.0f),
        ui::toColor4F(Color4B(137, 206, 201, 220)));
    row->addChild(background);

    auto icon = AssetLibrary::createSprite(iconPath, Size(42.0f, 42.0f));
    if (icon) {
        icon->setPosition(Vec2(-215.0f, 0.0f));
        row->addChild(icon, 2);
    }
    auto label = ui::makeLabel(
        text, 22.0f, Color4B(239, 241, 220, 255));
    label->setPosition(Vec2(28.0f, 0.0f));
    row->addChild(label, 2);

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [row](Touch* touch, Event*) {
        if (!row->isVisible()) return false;
        const Vec2 local = row->convertToNodeSpace(touch->getLocation());
        return Rect(-255.0f, -33.0f, 510.0f, 66.0f)
            .containsPoint(local);
    };
    listener->onTouchEnded = [row, action](Touch* touch, Event*) {
        const Vec2 local = row->convertToNodeSpace(touch->getLocation());
        if (Rect(-255.0f, -33.0f, 510.0f, 66.0f)
                .containsPoint(local) &&
            action) {
            action();
        }
    };
    Director::getInstance()->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(listener, row);
    return row;
}

}  // namespace

Scene* RewardScene::createScene() {
    return RewardScene::create();
}

bool RewardScene::init() {
    if (!Scene::init()) {
        return false;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(7, 12, 14, 255)));

    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const auto& adventure = runtime.adventure();
    const bool potionOnly = adventure.phase == "POTION_REWARD";
    const bool coreReward =
        runtime.active() &&
        (adventure.phase == "REWARD" ||
         adventure.phase == "RELIC_REWARD" || potionOnly);
    if (!coreReward) {
        ui::addLabel(
            this, "战斗胜利", 44.0f,
            Vec2(center.x, center.y + 150.0f));
        auto menu = Menu::create(
            ui::makeMenuButton(
                "返回地图",
                Vec2(center.x, center.y - 80.0f),
                [this] { leaveReward(); },
                22.0f),
            nullptr);
        menu->setPosition(Vec2::ZERO);
        addChild(menu);
        return true;
    }

    auto background = Sprite::create(
        AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(90);
        addChild(background, -5);
    }
    auto shade = LayerColor::create(
        Color4B(4, 8, 9, 205), visible.width, visible.height);
    addChild(shade, -4);

    auto character = AssetLibrary::createSprite(
        AssetLibrary::characterCombat(
            runtime.displayCharacterId()),
        Size(330.0f, 330.0f));
    if (character) {
        character->setPosition(
            Vec2(origin.x + 225.0f, origin.y + 360.0f));
        character->setOpacity(90);
        addChild(character, -1);
    }

    auto hud = ui::BattleHud::create(
        rewardHudData(), [] {}, [] {}, [] {});
    addChild(hud, 100);

    const std::string bannerPath =
        AssetLibrary::uiArtwork("reward_banner");
    auto banner = AssetLibrary::createSprite(
        bannerPath, Size(700.0f, 170.0f));
    if (banner) {
        banner->setPosition(
            Vec2(center.x, center.y + 310.0f));
        addChild(banner, 2);
    }
    ui::addLabel(
        this,
        adventure.phase == "RELIC_REWARD" ? "精英战利品" : "搜刮！",
        38.0f,
        Vec2(center.x, center.y + 315.0f),
        Color4B(58, 39, 27, 255));

    auto lootLayer = Node::create();
    addChild(lootLayer, 3);
    auto updateLootVisibility = std::make_shared<std::function<void()>>();
    auto goldRow = makeLootRow(
        lootLayer,
        Vec2(center.x, center.y + 185.0f),
        AssetLibrary::uiArtwork("top_bar_gold"),
        "金币  " + std::to_string(
            runtime.controller().getPendingGoldReward()),
        [this, updateLootVisibility] {
            auto& active = ui::runtime::AdventureRuntime::instance();
            if (active.controller().claimGoldReward()) {
                (*updateLootVisibility)();
            }
        });
    const std::string pendingPotion =
        runtime.controller().getPotionReward().potionId;
    Node* potionRow = nullptr;
    if (!pendingPotion.empty()) {
        potionRow = makeLootRow(
            lootLayer,
            Vec2(center.x, center.y + 102.0f),
            AssetLibrary::potionArtwork(pendingPotion),
            potionName(pendingPotion) +
                (adventure.potionIds.size() >= static_cast<std::size_t>(adventure.potionCapacity)
                    ? " · 药水栏已满" : ""),
            [potionOnly, updateLootVisibility] {
                auto& active =
                    ui::runtime::AdventureRuntime::instance();
                if (active.controller().claimPotionReward() == "OK") {
                    if (potionOnly) {
                        ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
                        return;
                    }
                    (*updateLootVisibility)();
                }
            });
    }
    const bool relicReward =
        adventure.phase == "RELIC_REWARD";
    auto cardRow = makeLootRow(
        lootLayer,
        Vec2(center.x, center.y + (potionRow ? 19.0f : 102.0f)),
        relicReward
            ? AssetLibrary::uiArtwork("top_bar_deck")
            : AssetLibrary::uiArtwork("top_bar_deck"),
        relicReward
            ? "选择一件遗物"
            : "将一张牌添加到你的牌组。",
        [this, relicReward, center] {
            if (relicReward) {
                std::vector<std::string> relics =
                    ui::runtime::AdventureRuntime::instance()
                        .controller()
                        .getRelicReward();
                auto overlay = Node::create();
                overlay->setName("reward-overlay");
                addChild(overlay, 15);
                auto dark = LayerColor::create(
                    Color4B(5, 9, 10, 225),
                    Director::getInstance()->getVisibleSize().width,
                    Director::getInstance()->getVisibleSize().height);
                overlay->addChild(dark);
                const Size visible =
                    Director::getInstance()->getVisibleSize();
                const Vec2 origin =
                    Director::getInstance()->getVisibleOrigin();
                const Vec2 center(
                    origin.x + visible.width * 0.5f,
                    origin.y + visible.height * 0.5f);
                auto relicBanner =
                    AssetLibrary::createSprite(
                        AssetLibrary::uiArtwork("reward_banner"),
                        Size(640.0f, 155.0f));
                if (relicBanner) {
                    relicBanner->setPosition(
                        Vec2(center.x, center.y + 260.0f));
                    overlay->addChild(relicBanner);
                }
                ui::addLabel(
                    overlay,
                    "选择一件遗物",
                    34.0f,
                    Vec2(center.x, center.y + 260.0f),
                    Color4B(67, 45, 29, 255));
                for (std::size_t index = 0; index < relics.size(); ++index) {
                    const Vec2 position(
                        center.x + (static_cast<float>(index) - 1.0f) *
                            280.0f,
                        center.y + 40.0f);
                    auto icon = AssetLibrary::createSprite(
                        AssetLibrary::relicArtwork(relics[index]),
                        Size(140.0f, 140.0f));
                    if (icon) {
                        icon->setPosition(position + Vec2(0.0f, 45.0f));
                        overlay->addChild(icon);
                    }
                    auto button = ui::makeMenuButton(
                        relicName(relics[index]),
                        position - Vec2(0.0f, 70.0f),
                        [this, id = relics[index]] {
                            takeReward(id, true);
                        },
                        20.0f);
                    auto menu = Menu::create(button, nullptr);
                    menu->setPosition(Vec2::ZERO);
                    overlay->addChild(menu);
                }
                auto back = ui::makeMenuButton(
                    "返回",
                    Vec2(center.x, center.y - 210.0f),
                    [overlay] { overlay->removeFromParent(); },
                    20.0f);
                auto menu = Menu::create(back, nullptr);
                menu->setPosition(Vec2::ZERO);
                overlay->addChild(menu);
            } else {
                auto overlay = Node::create();
                addChild(overlay, 15);
                auto dark = LayerColor::create(
                    Color4B(5, 9, 10, 225),
                    Director::getInstance()->getVisibleSize().width,
                    Director::getInstance()->getVisibleSize().height);
                overlay->addChild(dark);
                const auto choices =
                    ui::runtime::AdventureRuntime::instance()
                        .controller()
                        .getReward()
                        .choices;
                auto selectionLayout = Node::create();
                selectionLayout->setPosition(center);
                overlay->addChild(selectionLayout);
                auto selectionBanner =
                    AssetLibrary::createSprite(
                        AssetLibrary::uiArtwork("reward_banner"),
                        Size(720.0f, 175.0f));
                if (selectionBanner) {
                    selectionBanner->setPosition(Vec2(0.0f, 300.0f));
                    selectionLayout->addChild(selectionBanner);
                }
                ui::addLabel(
                    selectionLayout,
                    "选择一张牌",
                    34.0f,
                    Vec2(0.0f, 323.0f),
                    Color4B(67, 45, 29, 255));
                ui::addLabel(
                    selectionLayout,
                    "点击一张卡牌加入牌组",
                    18.0f,
                    Vec2(0.0f, 230.0f),
                    Color4B(226, 220, 200, 235));
                const std::size_t visibleChoices =
                    std::min<std::size_t>(choices.size(), 3);
                for (std::size_t index = 0;
                     index < choices.size() && index < 3;
                     ++index) {
                    const auto definition =
                        gameplayData().cards.find(choices[index]);
                    if (definition == gameplayData().cards.end()) {
                        continue;
                    }
                    const auto& card = definition->second;
                    ui::CardViewData view{
                        ui::runtime::AdventureRuntime::instance()
                            .displayCharacterId(),
                        "reward-card-" + std::to_string(index),
                        card.name,
                        ui::cardTypeName(card.type),
                        ui::cardDescription(card),
                        card.cost,
                        card.target == TargetType::SingleEnemy,
                        true,
                        choices[index],
                        card.target == TargetType::SingleEnemy ||
                            card.target == TargetType::AllEnemies,
                    };
                    auto cardView = ui::CardView::create(view);
                    cardView->setScale(2.2f);
                    const float centerOffset =
                        (static_cast<float>(visibleChoices) - 1.0f) * 0.5f;
                    const Vec2 position(
                        (static_cast<float>(index) - centerOffset) * 450.0f,
                        -40.0f);
                    cardView->setPosition(position);
                    cardView->setClickHandler(
                        [this, id = choices[index]](const std::string&) {
                            takeReward(id, false);
                        });
                    selectionLayout->addChild(cardView);
                }
                auto skipBanner =
                    AssetLibrary::createSprite(
                        AssetLibrary::uiArtwork("reward_banner"),
                        Size(300.0f, 78.0f));
                if (skipBanner) {
                    skipBanner->setPosition(Vec2(0.0f, -340.0f));
                    selectionLayout->addChild(skipBanner);
                }
                auto skip = ui::makeMenuButton(
                    "跳过",
                    Vec2(0.0f, -340.0f),
                    [this] { skipReward(); },
                    22.0f);
                auto menu = Menu::create(skip, nullptr);
                menu->setPosition(Vec2::ZERO);
                selectionLayout->addChild(menu);
            }
        });

    cardRow->setVisible(!potionOnly);
    *updateLootVisibility = [goldRow, potionRow, hud] {
        auto& active = ui::runtime::AdventureRuntime::instance();
        hud->refresh(rewardHudData());
        if (active.controller().getPendingGoldReward() <= 0) {
            goldRow->setVisible(false);
        }
        if (!potionRow ||
            !active.controller().getPotionReward().present) {
            if (potionRow) {
                potionRow->setVisible(false);
            }
        }
    };
    (*updateLootVisibility)();

    auto skip = ui::makeMenuButton(
        potionOnly ? "放弃药水" : "跳过",
        Vec2(
            origin.x + visible.width - 150.0f,
            origin.y + 105.0f),
        [this] { skipReward(); },
        25.0f);
    auto menu = Menu::create(skip, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);
    return true;
}

void RewardScene::takeReward(const std::string& id, bool relic) {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const bool accepted =
        relic ? runtime.chooseRelicReward(id)
              : runtime.chooseCardReward(id);
    if (!accepted) {
        return;
    }
    if (runtime.adventure().phase == "POTION_REWARD") {
        ui::SceneNavigator::replace(RewardScene::createScene());
        return;
    }
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(false, true));
}

void RewardScene::skipReward() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const bool potionOnly = runtime.adventure().phase == "POTION_REWARD";
    if (!(potionOnly ? runtime.controller().skipPotionReward() : runtime.skipReward())) {
        return;
    }
    if (runtime.adventure().phase == "POTION_REWARD") {
        ui::SceneNavigator::replace(RewardScene::createScene());
        return;
    }
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(false, true));
}

void RewardScene::leaveReward() {
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(false, true));
}

}  // namespace frontend
