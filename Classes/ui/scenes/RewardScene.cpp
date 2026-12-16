#include "ui/scenes/RewardScene.h"

#include <algorithm>
#include <functional>
#include <memory>

#include "ui/CardPresentation.h"
#include "ui/RelicPresentation.h"
#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/DemoData.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardGridPanel.h"
#include "ui/widgets/CardView.h"
#include "ui/widgets/RelicSelectionPanel.h"

USING_NS_CC;

namespace frontend {
using ui::AssetLibrary;
namespace {

std::string potionName(const std::string& id) {
    const auto found = gameplayData().potions.find(id);
    if (found != gameplayData().potions.end()) {
        return found->second.name;
    }
    if (id == "weak_potion") return "虚弱药水";
    if (id == "fire_potion") return "火焰药水";
    return id;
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

ui::BattleHudData demoRewardHudData() {
    const auto& players = ui::demo::CoopRunSession::instance().players();
    const auto& player = players.front();
    const auto& map = ui::demo::MultiplayerMapSession::instance();
    const auto* node = map.findNode(map.currentNodeId());
    ui::BattleHudData data;
    data.title = "战斗奖励";
    data.characterId =
        player.character == "静默猎手" ? "silent" : "ironclad";
    data.hp = player.hp;
    data.maxHp = player.maxHp;
    data.gold = player.gold;
    data.act = 1;
    data.floor = node ? node->row + 1 : 1;
    data.deckCount = static_cast<int>(player.deck.size());
    data.roomType = "map_monster";
    data.roomName = "战斗奖励";
    data.relicIds = player.relics;
    data.potionIds = player.potions;
    data.potionCapacity = player.potionCapacity;
    return data;
}

ui::BattleHudData networkRewardHudData() {
    const auto& chapter =
        ui::runtime::CoopNetworkRuntime::instance().chapter();
    ui::BattleHudData data;
    data.title = "战斗奖励";
    data.characterId =
        chapter.value("characterId", std::string{}) ==
                "pathfinder"
            ? "silent"
            : "ironclad";
    data.hp = chapter.value("hp", 0);
    data.maxHp = chapter.value("maxHp", 0);
    data.gold = chapter.value("gold", 0);
    data.act = 1;
    int floor = 1;
    const int currentId =
        chapter.value("currentNodeId", 0);
    for (const auto& node : chapter["map"]["nodes"]) {
        if (node.value("id", 0) == currentId) {
            floor = node.value("floor", 0) + 1;
            break;
        }
    }
    data.floor = floor;
    data.round = 0;
    data.deckCount =
        static_cast<int>(chapter["masterDeck"].size());
    data.roomType = "map_monster";
    data.roomName = "战斗奖励";
    for (const auto& relic : chapter["relicIds"]) {
        if (relic.is_string()) {
            data.relicIds.push_back(
                relic.get<std::string>());
        }
    }
    for (const auto& potion : chapter["potionIds"]) {
        if (potion.is_string()) {
            data.potionIds.push_back(
                potion.get<std::string>());
        }
    }
    data.potionCapacity =
        chapter.value("potionCapacity", 3);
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

float takeRewardRow(float& cursor) {
    constexpr float rowStep = 78.0f;
    const float y = cursor;
    cursor -= rowStep;
    return y;
}

}  // namespace

Scene* RewardScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) RewardScene();
    if (scene && scene->initWithOptions(
                     multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool RewardScene::initWithOptions(
    bool multiplayer,
    bool localPlayerIsHost) {
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(7, 12, 14, 255)));

    if (multiplayer_) {
        networkMode_ = true;
        return buildNetworkReward();
    }

    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const auto& adventure = runtime.adventure();
    const bool coreReward =
        runtime.active() &&
        (adventure.phase == "REWARD" ||
         adventure.phase == "RELIC_REWARD" ||
         adventure.phase == "POTION_REWARD");
    if (!coreReward) {
        return buildDemoReward();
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
        rewardHudData(),
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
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
        adventure.phase == "RELIC_REWARD"
            ? "精英战利品"
            : adventure.phase == "POTION_REWARD"
                  ? "药水奖励"
                  : "搜刮！",
        38.0f,
        Vec2(center.x, center.y + 315.0f),
        Color4B(58, 39, 27, 255));

    auto lootLayer = Node::create();
    addChild(lootLayer, 3);
    auto updateLootVisibility = std::make_shared<std::function<void()>>();
    const bool relicReward =
        adventure.phase == "RELIC_REWARD";
    const bool potionOnly =
        adventure.phase == "POTION_REWARD";
    const auto potionReward =
        runtime.controller().getPotionReward();
    const std::string pendingPotion =
        potionReward.present ? potionReward.potionId
                             : std::string{};
    float rowCursor = center.y + 185.0f;
    Node* goldRow = nullptr;
    if (!potionOnly) {
        goldRow = makeLootRow(
            lootLayer,
            Vec2(center.x, takeRewardRow(rowCursor)),
            AssetLibrary::uiArtwork("top_bar_gold"),
            "金币奖励已自动加入 · 当前 " +
                std::to_string(adventure.gold),
            {});
    }
    Node* potionRow = nullptr;
    if (!pendingPotion.empty()) {
        potionRow = makeLootRow(
            lootLayer,
            Vec2(center.x, takeRewardRow(rowCursor)),
            AssetLibrary::potionArtwork(pendingPotion),
            potionName(pendingPotion),
            [this] {
                auto& active =
                    ui::runtime::AdventureRuntime::instance();
                if (active.adventure().potionIds.size() >= std::size_t(active.adventure().potionCapacity)) {
                    showPotionChoices();
                    return;
                }
                const auto result =
                    active.controller().claimPotionReward();
                if (result != "OK") {
                    return;
                }
                if (active.adventure().phase == "MAP") {
                    ui::SceneNavigator::replace(
                        AdventureMapScene::createScene(false, true));
                } else {
                    ui::SceneNavigator::replace(
                        RewardScene::createScene(false, true));
                }
            });
    }
    Node* cardRow = nullptr;
    if (!potionOnly) {
        cardRow = makeLootRow(
            lootLayer,
            Vec2(center.x, takeRewardRow(rowCursor)),
            AssetLibrary::uiArtwork("top_bar_deck"),
            relicReward
                ? "选择一件遗物"
                : "将一张牌添加到你的牌组。",
            [this, relicReward, center] {
            if (relicReward) {
                std::vector<std::string> relics =
                    ui::runtime::AdventureRuntime::instance()
                        .controller()
                        .getRelicReward();
                std::vector<ui::RelicSelectionData> options;
                options.reserve(relics.size());
                for (const auto& id : relics) {
                    const auto presentation =
                        ui::relicPresentation(id);
                    options.push_back({
                        id,
                        presentation.name,
                        presentation.description,
                        presentation.iconId,
                        presentation.classification,
                    });
                }
                auto panel = ui::RelicSelectionPanel::create(
                    "选择一件遗物",
                    "遗物会永久加入当前冒险；点击遗物后立即领取");
                if (!panel) {
                    return;
                }
                panel->setRelics(options);
                panel->setSelectionHandler(
                    [this](const std::string& id) {
                        takeReward(id, true);
                    });
                panel->setCloseHandler([panel] {
                    panel->removeFromParent();
                });
                panel->setSkipHandler([this] {
                    skipReward();
                });
                addChild(panel, 15);
            } else {
                auto overlay = Node::create();
                addChild(overlay, 15);
                auto dark = LayerColor::create(
                    Color4B(5, 9, 10, 150),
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
                        cardCatalog().find(choices[index]);
                    if (definition == cardCatalog().end()) {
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
                    cardView->setCardScale(1.38f);
                    const float centerOffset =
                        (static_cast<float>(visibleChoices) - 1.0f) * 0.5f;
                    const Vec2 position(
                        (static_cast<float>(index) - centerOffset) * 360.0f,
                        -40.0f);
                    cardView->setPosition(position);
                    cardView->setClickHandler(
                        [this, id = choices[index]](const std::string&) {
                            takeReward(id, false);
                        });
                    selectionLayout->addChild(cardView);
                }
                auto skip = ui::makeRectangleButton(
                    "跳过",
                    Vec2(0.0f, -325.0f),
                    [this] { skipReward(); },
                    Size(208.0f, 53.0f),
                    22.0f);
                selectionLayout->addChild(skip, 3);
            }
            });
    }

    *updateLootVisibility = [goldRow, potionRow, cardRow, hud] {
        auto& active = ui::runtime::AdventureRuntime::instance();
        hud->refresh(rewardHudData());
        if (!potionRow ||
            !active.controller().getPotionReward().present) {
            if (potionRow) {
                potionRow->setVisible(false);
            }
        }
        (void)cardRow;
    };

    auto skip = ui::makeMenuButton(
        "跳过",
        Vec2(
            origin.x + visible.width - 150.0f,
            origin.y + 105.0f),
        [this] { skipReward(); },
        25.0f);
    auto menu = Menu::create(skip, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);
    if (potionOnly) showPotionChoices();
    return true;
}

void RewardScene::update(float) {
    if (!networkMode_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    syncNetworkReward();
}

bool RewardScene::buildNetworkReward() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return false;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (phase != "REWARD" &&
        phase != "RELIC_REWARD" &&
        phase != "POTION_REWARD") {
        if (phase == "MAP") {
            ui::SceneNavigator::replace(
                AdventureMapScene::createScene(
                    true, localPlayerIsHost_));
        }
        return phase == "MAP";
    }
    networkPhase_ = phase;

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    auto background = Sprite::create(
        AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width /
                background->getContentSize().width,
            visible.height /
                background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(90);
        addChild(background, -5);
    }
    auto shade = LayerColor::create(
        Color4B(4, 8, 9, 190), visible.width, visible.height);
    addChild(shade, -4);

    const bool silent =
        chapter.value("characterId", std::string{}) ==
        "pathfinder";
    auto character = AssetLibrary::createSprite(
        AssetLibrary::characterCombat(
            silent ? "silent" : "ironclad"),
        Size(330.0f, 330.0f));
    if (character) {
        character->setPosition(
            Vec2(origin.x + 225.0f, origin.y + 360.0f));
        character->setOpacity(90);
        addChild(character, -1);
    }

    auto* hud = ui::BattleHud::create(
        networkRewardHudData(),
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, 100);

    auto banner = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("reward_banner"),
        Size(720.0f, 175.0f));
    if (banner) {
        banner->setPosition(
            Vec2(center.x, center.y + 300.0f));
        addChild(banner, 2);
    }
    ui::addLabel(
        this,
        phase == "RELIC_REWARD"
            ? "精英战利品"
            : phase == "POTION_REWARD"
                  ? "药水奖励"
                  : "搜刮！",
        38.0f,
        Vec2(center.x, center.y + 302.0f),
        Color4B(58, 39, 27, 255));

    auto lootLayer = Node::create();
    addChild(lootLayer, 4);
    float rowCursor = center.y + 180.0f;

    const auto cardRewards = chapter["cardRewards"];
    const auto potionReward =
        chapter.value("potionReward", nlohmann::json::object());
    const bool potionPresent =
        potionReward.value("present", false);
    const std::string potionId =
        potionPresent
            ? potionReward.value("potionId", std::string{})
            : std::string{};
    const float goldY = takeRewardRow(rowCursor);
    auto goldIcon = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("top_bar_gold"),
        Size(34.0f, 34.0f));
    if (goldIcon) {
        goldIcon->setPosition(
            Vec2(center.x - 176.0f,
                 goldY));
        lootLayer->addChild(goldIcon, 5);
    }
    auto goldText = ui::makeLabel(
        "金币奖励已自动加入 · 当前 " +
            std::to_string(chapter.value("gold", 0)),
        20.0f,
        Color4B(241, 211, 120, 255),
        Size(520.0f, 36.0f));
    goldText->setHorizontalAlignment(TextHAlignment::CENTER);
    goldText->enableOutline(Color4B(6, 9, 10, 230), 2.0f);
    goldText->setPosition(
        Vec2(center.x, goldY));
    lootLayer->addChild(goldText, 5);
    networkPotionPresent_ = potionPresent;
    if (potionPresent) {
        makeLootRow(
            lootLayer,
            Vec2(center.x, takeRewardRow(rowCursor)),
            AssetLibrary::potionArtwork(potionId),
            potionName(potionId),
            [this] { submitNetworkReward("CLAIM_POTION_REWARD"); });
    }
    Node* cardRow = nullptr;
    if (phase != "POTION_REWARD") {
        cardRow = makeLootRow(
            lootLayer,
            Vec2(center.x, takeRewardRow(rowCursor)),
            AssetLibrary::uiArtwork("top_bar_deck"),
            cardRewards.empty()
                ? "本轮没有卡牌奖励"
                : "选择一张牌  ·  " +
                      std::to_string(cardRewards.size()) +
                      " 个选项",
            [this, cardRewards, center, silent] {
            if (networkActionPending_ || cardRewards.empty()) {
                return;
            }
            auto overlay = Node::create();
            addChild(overlay, 20);
            auto dark = LayerColor::create(
                Color4B(5, 9, 10, 150),
                Director::getInstance()
                    ->getVisibleSize()
                    .width,
                Director::getInstance()
                    ->getVisibleSize()
                    .height);
            overlay->addChild(dark);
            overlay->addChild(ui::makeInputBlocker(Director::getInstance()->getVisibleSize()));
            auto selectionLayout = Node::create();
            selectionLayout->setPosition(center);
            overlay->addChild(selectionLayout);
            auto selectionBanner =
                AssetLibrary::createSprite(
                    AssetLibrary::uiArtwork(
                        "reward_banner"),
                    Size(720.0f, 175.0f));
            if (selectionBanner) {
                selectionBanner->setPosition(
                    Vec2(0.0f, 300.0f));
                selectionLayout->addChild(
                    selectionBanner);
            }
            ui::addLabel(
                selectionLayout,
                "选择一张牌",
                34.0f,
                Vec2(0.0f, 323.0f),
                Color4B(67, 45, 29, 255));
            ui::addLabel(
                selectionLayout,
                "点击卡牌加入自己的牌组",
                18.0f,
                Vec2(0.0f, 230.0f),
                Color4B(226, 220, 200, 235));

            const std::size_t count =
                std::min<std::size_t>(
                    cardRewards.size(), 3);
            const float offset =
                (static_cast<float>(count) - 1.0f) *
                0.5f;
            for (std::size_t index = 0;
                 index < count;
                 ++index) {
                const auto id =
                    cardRewards[index].get<std::string>();
                const auto definition =
                    cardCatalog().find(id);
                if (definition ==
                    cardCatalog().end()) {
                    continue;
                }
                const auto& card = definition->second;
                ui::CardViewData view{
                    silent ? "silent" : "ironclad",
                    "network-reward-" +
                        std::to_string(index),
                    card.name,
                    ui::cardTypeName(card.type),
                    ui::cardDescription(card),
                    card.cost,
                    card.target ==
                        TargetType::SingleEnemy,
                    true,
                    id,
                    card.target ==
                            TargetType::SingleEnemy ||
                        card.target ==
                            TargetType::AllEnemies,
                };
                auto cardView =
                    ui::CardView::create(view);
                cardView->setCardScale(1.38f);
                cardView->setPosition(Vec2(
                    (static_cast<float>(index) -
                     offset) *
                        360.0f,
                    -35.0f));
                cardView->setClickHandler(
                    [this, id](const std::string&) {
                        takeReward(id, false);
                    });
                selectionLayout->addChild(cardView);
            }
            auto skip = ui::makeRectangleButton(
                "跳过卡牌",
                Vec2(0.0f, -330.0f),
                [this, overlay] {
                    skipReward();
                    overlay->removeFromParent();
                },
                Size(208.0f, 53.0f),
                22.0f);
            selectionLayout->addChild(skip, 3);
            });
    }

    const auto relicRewards = chapter["relicRewards"];
    Node* relicRow = nullptr;
    if (!relicRewards.empty()) {
        relicRow = makeLootRow(
            lootLayer,
            Vec2(center.x, takeRewardRow(rowCursor)),
            AssetLibrary::uiArtwork("top_bar_relic"),
            "选择一件遗物",
            [this, relicRewards] {
                if (networkActionPending_) return;
                std::vector<ui::RelicSelectionData> options;
                options.reserve(relicRewards.size());
                for (const auto& item : relicRewards) {
                    const auto id = item.get<std::string>();
                    const auto presentation =
                        ui::relicPresentation(id);
                    options.push_back({
                        id,
                        presentation.name,
                        presentation.description,
                        presentation.iconId,
                        presentation.classification,
                    });
                }
                auto panel = ui::RelicSelectionPanel::create(
                    "选择一件遗物",
                    "每名玩家独立选择；点击后由后端加入自己的遗物列表");
                if (!panel) {
                    return;
                }
                panel->setRelics(options);
                panel->setSelectionHandler(
                    [this](const std::string& id) {
                        takeReward(id, true);
                    });
                panel->setCloseHandler([panel] {
                    panel->removeFromParent();
                });
                panel->setSkipHandler([this] {
                    skipReward();
                });
                addChild(panel, 20);
            });
    }

    auto skip = ui::makeMenuButton(
        "跳过剩余奖励",
        Vec2(
            origin.x + visible.width - 170.0f,
            origin.y + 105.0f),
        [this] {
            skipReward();
        },
        24.0f);
    auto menu = Menu::create(skip, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);

    networkHint_ = ui::makeLabel(
        chapter.value("waitingForPartner", false)
            ? "你已处理完奖励，正在等待队友。"
            : "选择要领取的奖励。",
        18.0f,
        Color4B(226, 220, 200, 235),
        Size(760.0f, 44.0f));
    networkHint_->setHorizontalAlignment(
        TextHAlignment::CENTER);
    networkHint_->setPosition(
        Vec2(center.x, origin.y + 82.0f));
    addChild(networkHint_, 6);

    (void)cardRow;
    (void)relicRow;
    scheduleUpdate();
    if (phase == "POTION_REWARD") showPotionChoices();
    syncNetworkReward();
    return true;
}

void RewardScene::submitNetworkReward(const std::string& action, const std::string& id) {
    if (networkActionPending_) return;
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    networkRewardError_.clear();
    if (action == "CLAIM_POTION_REWARD" && network.chapter().value("potionSlotsFree", 1) <= 0) {
        showPotionChoices();
        return;
    }
    network.clearError();
    networkActionPending_ = !network.chapterAction(action, id).empty();
    if (!networkActionPending_) networkRewardError_ = "无法发送奖励选择，请重试。";
}

void RewardScene::syncNetworkReward() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (phase == "MAP") {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    if (phase == "VICTORY" ||
        phase == "DEFEAT" ||
        phase == "ABORTED") {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            ResultScene::createScene(
                phase == "VICTORY",
                true,
                localPlayerIsHost_,
                phase == "VICTORY"));
        return;
    }
    if (phase != networkPhase_ &&
        phase != "REWARD" &&
        phase != "RELIC_REWARD" &&
        phase != "POTION_REWARD") {
        return;
    }
    const bool hasPotion = chapter.value("potionReward", nlohmann::json::object())
                               .value("present", false);
    // Claiming a potion before a card/relic changes the bag but not the phase.
    if (phase != networkPhase_ || hasPotion != networkPotionPresent_) {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            RewardScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    if (networkActionPending_ && !network.localError().empty()) {
        networkActionPending_ = false;
        networkRewardError_ = "奖励选择未成功，请重试。";
        network.clearError();
        network.requestChapterSnapshot();
    }
    if (networkHint_) {
        if (!networkRewardError_.empty()) {
            networkHint_->setString(networkRewardError_);
        } else if (chapter.value(
                "waitingForPartner", false)) {
            networkHint_->setString(
                "你已处理完奖励，正在等待队友。");
        } else if (!networkActionPending_) {
            networkHint_->setString(
                "选择要领取的奖励。");
        } else {
            networkHint_->setString(
                "已提交选择，正在等待房主确认。");
        }
    }
}

bool RewardScene::buildDemoReward() {
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);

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

    auto& session = ui::demo::CoopRunSession::instance();
    const auto& player = session.players().front();
    auto character = AssetLibrary::createSprite(
        AssetLibrary::characterCombat(
            player.character == "静默猎手" ? "silent" : "ironclad"),
        Size(330.0f, 330.0f));
    if (character) {
        character->setPosition(Vec2(origin.x + 225.0f, origin.y + 360.0f));
        character->setOpacity(90);
        addChild(character, -1);
    }

    auto* hud = ui::BattleHud::create(
        demoRewardHudData(),
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, 100);

    const std::string bannerPath =
        AssetLibrary::uiArtwork("reward_banner");
    auto banner = AssetLibrary::createSprite(
        bannerPath, Size(700.0f, 170.0f));
    if (banner) {
        banner->setPosition(Vec2(center.x, center.y + 280.0f));
        addChild(banner, 2);
    }
    ui::addLabel(
        this,
        "搜刮！",
        38.0f,
        Vec2(center.x, center.y + 285.0f),
        Color4B(58, 39, 27, 255));

    auto goldRow = std::make_shared<Node*>(nullptr);
    *goldRow = makeLootRow(
        this,
        Vec2(center.x, center.y + 120.0f),
        AssetLibrary::uiArtwork("top_bar_gold"),
        "金币 +30",
        [&session, hud, goldRow] {
            session.players().front().gold += 30;
            hud->refresh(demoRewardHudData());
            if (*goldRow) {
                (*goldRow)->setVisible(false);
            }
        });
    auto potionRow = std::make_shared<Node*>(nullptr);
    *potionRow = makeLootRow(
        this,
        Vec2(center.x, center.y + 30.0f),
        AssetLibrary::potionArtwork("weak_potion"),
        "药水：虚弱药水",
        [&session, hud, potionRow] {
            auto& potions = session.players().front().potions;
            if (potions.size() <
                static_cast<std::size_t>(
                    session.players().front().potionCapacity)) {
                potions.push_back("weak_potion");
                hud->refresh(demoRewardHudData());
                if (*potionRow) {
                    (*potionRow)->setVisible(false);
                }
            }
        });

    const auto& sampleCards = ui::demo::battleCardsForCharacter(
        player.character == "静默猎手" ? "silent" : "ironclad");
    const std::string cardName =
        sampleCards.empty() ? "电弧脉冲" : sampleCards.front().name;
    auto cardRow = std::make_shared<Node*>(nullptr);
    *cardRow = makeLootRow(
        this,
        Vec2(center.x, center.y - 60.0f),
        AssetLibrary::cardArtwork(
            player.character == "静默猎手" ? "silent" : "ironclad",
            cardName),
        "卡牌：" + cardName,
        [&session, hud, cardRow, cardName] {
            session.addCard(0, cardName);
            hud->refresh(demoRewardHudData());
            if (*cardRow) {
                (*cardRow)->setVisible(false);
            }
        });

    auto skip = ui::makeMenuButton(
        "跳过奖励并返回地图",
        Vec2(center.x, center.y - 180.0f),
        [this] { leaveReward(); },
        23.0f);
    auto menu = Menu::create(skip, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);
    return true;
}

void RewardScene::takeReward(const std::string& id, bool relic) {
    if (networkMode_) {
        submitNetworkReward(relic ? "CHOOSE_RELIC" : "CHOOSE_CARD", id);
        return;
    }
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const bool accepted =
        relic ? runtime.chooseRelicReward(id)
              : runtime.chooseCardReward(id);
    if (!accepted) {
        return;
    }
    if (runtime.adventure().phase == "POTION_REWARD") {
        ui::SceneNavigator::replace(
            RewardScene::createScene(false, true));
        return;
    }
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(false, true));
}

void RewardScene::showPotionChoices() {
    if (getChildByName("potion-choices")) return;
    std::vector<std::string> bag;
    int capacity;
    std::string reward;
    if (networkMode_) {
        const auto& chapter = ui::runtime::CoopNetworkRuntime::instance().chapter();
        bag = chapter.at("potionIds").get<std::vector<std::string>>();
        capacity = chapter.at("potionCapacity");
        reward = chapter.at("potionReward").value("potionId", std::string{});
    } else {
        auto state = ui::runtime::AdventureRuntime::instance().adventure();
        bag = state.potionIds;
        capacity = state.potionCapacity;
        reward = state.potionReward;
    }
    if (reward.empty()) return;
    auto* panel = LayerColor::create(Color4B(18, 20, 24, 245));
    panel->setName("potion-choices");
    addChild(panel, 200);
    auto block = EventListenerTouchOneByOne::create();
    block->setSwallowTouches(true);
    block->onTouchBegan = [](Touch*, Event*) { return true; };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(block, panel);
    auto director = Director::getInstance();
    const auto size = director->getVisibleSize();
    const auto center = director->getVisibleOrigin() + Vec2(size.width/2, size.height/2);
    auto label = ui::makeLabel("药水奖励 · " + potionName(reward), 34, Color4B(242,231,206,255));
    label->setPosition(center + Vec2(0, size.height*0.34f));
    panel->addChild(label,1);
    auto choose = [this,label](const std::string& action, std::size_t slot) {
        if (networkMode_) {
            auto& net = ui::runtime::CoopNetworkRuntime::instance();
            auto id = net.chapterAction(action, {}, slot);
            label->setString(id.empty() ? "请求未发送，请重试" : "等待房主确认");
            return;
        }
        auto& game = ui::runtime::AdventureRuntime::instance().controller();
        const bool ok = action=="SKIP_POTION_REWARD" ? game.skipPotionReward() :
            action=="REPLACE_POTION_REWARD" ? game.replacePotionReward(slot)=="OK" : game.claimPotionReward()=="OK";
        if (!ok) { label->setString("奖励状态已变化，请重新选择"); return; }
        if (game.getSnapshot().phase=="MAP")
            ui::SceneNavigator::replace(AdventureMapScene::createScene(false,true));
        else ui::SceneNavigator::replace(RewardScene::createScene(false,true));
    };
    const bool full = static_cast<int>(bag.size()) >= capacity;
    if (full) {
        const int cols = bag.size()>4 ? 4 : 1;
        const int rows = (static_cast<int>(bag.size()) + cols - 1)/cols;
        for (std::size_t i=0; i<bag.size(); ++i) {
            Vec2 pos = center + Vec2((int(i)%cols - (cols-1)*0.5f)*size.width*0.22f,
                ((rows-1)*0.5f-int(i)/cols)*size.height*0.095f);
            panel->addChild(ui::makeRectangleButton("替换 "+std::to_string(i+1)+" · "+potionName(bag[i]),
                pos,[choose,i]{choose("REPLACE_POTION_REWARD",i);},Size(size.width*0.21f,54),20),2);
        }
    } else {
        panel->addChild(ui::makeRectangleButton("领取药水",center,[choose]{choose("CLAIM_POTION_REWARD",0);}),2);
    }
    panel->addChild(ui::makeRectangleButton("跳过，保留现有药水",center-Vec2(0,size.height*0.32f),
        [choose]{choose("SKIP_POTION_REWARD",0);}),2);
}

void RewardScene::skipReward() {
    if (networkMode_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        const auto action =
            network.chapter().value(
                "phase", std::string{}) ==
                    "POTION_REWARD"
                ? "SKIP_POTION_REWARD"
                : "SKIP_REWARD";
        submitNetworkReward(action);
        return;
    }
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    if (runtime.adventure().phase == "POTION_REWARD") {
        if (runtime.controller().skipPotionReward()) {
            ui::SceneNavigator::replace(
                AdventureMapScene::createScene(false, true));
        }
        return;
    }
    if (!runtime.skipReward()) {
        return;
    }
    if (runtime.adventure().phase == "POTION_REWARD") {
        ui::SceneNavigator::replace(
            RewardScene::createScene(false, true));
        return;
    }
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(false, true));
}

void RewardScene::leaveReward() {
    if (multiplayer_) {
        ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(true, localPlayerIsHost_));
        return;
    }
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(false, true));
}

void RewardScene::openHudMap() {
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(
            multiplayer_, localPlayerIsHost_, "返回奖励"));
}

void RewardScene::showHudDeck() {
    std::string characterId = "ironclad";
    std::vector<std::string> deck;
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (network.active() && network.hasChapter()) {
        const auto& chapter = network.chapter();
        characterId =
            chapter.value("characterId", std::string{}) ==
                    "pathfinder"
                ? "silent"
                : "ironclad";
        for (const auto& item : chapter["masterDeck"]) {
            deck.push_back(
                item.is_string()
                    ? item.get<std::string>()
                    : item.value(
                          "definitionId",
                          std::string{}));
        }
    } else {
        auto& runtime =
            ui::runtime::AdventureRuntime::instance();
        if (runtime.active()) {
            const auto adventure = runtime.adventure();
            characterId = runtime.displayCharacterId();
            deck = adventure.masterDeck;
        } else {
            const auto& players =
                ui::demo::CoopRunSession::instance().players();
            if (!players.empty()) {
                characterId =
                    players.front().character == "静默猎手"
                        ? "silent"
                        : "ironclad";
                deck = players.front().deck;
            }
        }
    }

    std::vector<ui::CardViewData> cards;
    for (std::size_t index = 0; index < deck.size(); ++index) {
        std::string id = deck[index];
        const auto found = cardCatalog().find(id);
        if (found == cardCatalog().end()) {
            continue;
        }
        const auto& card = found->second;
        cards.push_back({
            characterId,
            "reward-deck-" + std::to_string(index),
            card.name,
            ui::cardTypeName(card.type),
            ui::cardDescription(card),
            card.cost,
            card.target == TargetType::SingleEnemy,
            true,
            id,
            card.target == TargetType::SingleEnemy ||
                card.target == TargetType::AllEnemies,
        });
    }
    auto panel = ui::CardGridPanel::create(
        "牌组 · " + std::to_string(cards.size()) + " 张",
        "奖励牌组 · 点击卡牌查看详情",
        ui::CardGridPanel::Mode::Browse);
    panel->setCloseHandler([panel] {
        panel->removeFromParent();
    });
    panel->setCards(cards);
    addChild(panel, 120);
}

}  // namespace frontend
