#include "ui/scenes/AdventureMapScene.h"

#include "ui/SceneNavigator.h"
#include "ui/BattleRoomInfo.h"
#include "ui/CardPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/AdventureSession.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/BattleScene.h"
#include "ui/scenes/EventScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/RewardScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/scenes/ShopScene.h"
#include "ui/scenes/TreasureScene.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardGridPanel.h"
#include "application/RemoteBattleGateway.h"
#include "core/GameplayData.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

USING_NS_CC;

namespace frontend {
namespace {

std::string nodeTypeLabel(ui::demo::MapNodeType type) {
    using ui::demo::MapNodeType;
    switch (type) {
        case MapNodeType::Start:
            return "起点";
        case MapNodeType::Battle:
            return "战斗";
        case MapNodeType::Elite:
            return "精英";
        case MapNodeType::Shop:
            return "商店";
        case MapNodeType::Unknown:
            return "未知";
        case MapNodeType::Rest:
            return "营火";
        case MapNodeType::Treasure:
            return "宝箱";
        case MapNodeType::Boss:
            return "Boss";
    }
    return "节点";
}

std::string mapNodeAssetId(ui::demo::MapNodeType type) {
    using ui::demo::MapNodeType;
    switch (type) {
        case MapNodeType::Start:
            return "map_unknown";
        case MapNodeType::Battle:
            return "map_monster";
        case MapNodeType::Elite:
            return "map_elite";
        case MapNodeType::Shop:
            return "map_shop";
        case MapNodeType::Unknown:
            return "map_unknown";
        case MapNodeType::Rest:
            return "map_rest";
        case MapNodeType::Treasure:
            return "map_chest";
        case MapNodeType::Boss:
            return "map_chest_boss";
    }
    return "map_unknown";
}

}  // namespace

namespace {

std::string coreNodeAssetId(const std::string& type) {
    if (type == "BATTLE") {
        return "map_monster";
    }
    if (type == "ELITE") {
        return "map_elite";
    }
    if (type == "BOSS") {
        return "map_chest_boss";
    }
    if (type == "REST") {
        return "map_rest";
    }
    if (type == "SHOP") {
        return "map_shop";
    }
    return "map_unknown";
}

std::string coreNodeName(const std::string& type) {
    if (type == "BATTLE") {
        return "战斗";
    }
    if (type == "ELITE") {
        return "精英";
    }
    if (type == "BOSS") {
        return "Boss";
    }
    if (type == "REST") {
        return "营火";
    }
    if (type == "SHOP") {
        return "商店";
    }
    return "起点";
}

void drawDashedRoute(
    DrawNode* node,
    const Vec2& from,
    const Vec2& to,
    const Color4B& color) {
    const Vec2 delta = to - from;
    const float length = delta.length();
    if (length <= 0.01f) {
        return;
    }
    const Vec2 direction = delta / length;
    constexpr float dash = 10.0f;
    constexpr float gap = 8.0f;
    for (float cursor = 0.0f; cursor < length; cursor += dash + gap) {
        const float end = std::min(length, cursor + dash);
        node->drawLine(
            from + direction * cursor,
            from + direction * end,
            ui::toColor4F(color));
    }
}

}  // namespace

Scene* AdventureMapScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost,
    const std::string& returnLabel) {
    auto scene = new (std::nothrow) AdventureMapScene();
    if (scene) {
        scene->returnLabel_ = returnLabel;
    }
    if (scene &&
        scene->initWithOptions(multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool AdventureMapScene::init() {
    return initWithOptions(false, true);
}

bool AdventureMapScene::initWithOptions(
    bool multiplayer,
    bool localPlayerIsHost) {
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    addChild(ui::makeInputBlocker(visible, origin), -50);
    if (!multiplayer_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (runtime.active()) {
            return buildCoreMapScrollable();
        }
    }
    return buildMultiplayerMap();
}

bool AdventureMapScene::buildCoreMap() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const auto& adventure = runtime.adventure();
    const auto& map = runtime.map();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(5, 12, 14, 255)));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(92);
        addChild(background, -3);
    }

    auto parchment = DrawNode::create();
    parchment->drawSolidRect(
        Vec2(origin.x + 92.0f, origin.y + 112.0f),
        Vec2(origin.x + visible.width - 92.0f,
             origin.y + visible.height - 112.0f),
        ui::toColor4F(Color4B(227, 216, 191, 196)));
    parchment->drawRect(
        Vec2(origin.x + 92.0f, origin.y + 112.0f),
        Vec2(origin.x + visible.width - 92.0f,
             origin.y + visible.height - 112.0f),
        ui::toColor4F(Color4B(93, 73, 51, 230)));
    addChild(parchment, -1);

    ui::addLabel(
        this,
        "冒险地图 · 第一幕",
        36.0f,
        Vec2(center.x, origin.y + visible.height - 58.0f));
    ui::addLabel(
        this,
        "HP " + std::to_string(adventure.hp) + "/" +
            std::to_string(adventure.maxHp) +
            "    金币 " + std::to_string(adventure.gold) +
            "    遗物 " + std::to_string(adventure.relicIds.size()),
        18.0f,
        Vec2(center.x, origin.y + visible.height - 92.0f),
        ui::inkMuted());

    std::unordered_map<int, Vec2> positions;
    positions.reserve(map.nodes.size());
    for (const auto& node : map.nodes) {
        positions[node.id] = Vec2(
            center.x + static_cast<float>(node.column - 2) * 178.0f,
            origin.y + 160.0f + static_cast<float>(node.floor) * 54.0f);
    }

    auto routes = DrawNode::create();
    for (const auto& node : map.nodes) {
        const auto from = positions.find(node.id);
        if (from == positions.end()) {
            continue;
        }
        for (const int nextId : node.next) {
            const auto to = positions.find(nextId);
            if (to == positions.end()) {
                continue;
            }
            routes->drawLine(
                from->second,
                to->second,
                ui::toColor4F(Color4B(132, 108, 79, 120)));
        }
    }
    addChild(routes, 0);

    const auto isAvailable = [&](int nodeId) {
        return std::find(
                   adventure.availableNodeIds.begin(),
                   adventure.availableNodeIds.end(),
                   nodeId) != adventure.availableNodeIds.end();
    };
    for (const auto& node : map.nodes) {
        const Vec2 position = positions[node.id];
        const bool available = isAvailable(node.id);
        const bool current = adventure.currentNodeId == node.id;
        const bool returnToBattle =
            (!returnLabel_.empty()) && current;
        auto icon = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::mapNodeArtwork(coreNodeAssetId(node.type)),
            Size(available ? 66.0f : 52.0f, available ? 66.0f : 52.0f));
        if (icon) {
            icon->setPosition(position);
            icon->setOpacity(available || current ? 255 : 112);
            addChild(icon, 2);
        }

        if (available || current || node.floor == 0) {
            auto name = ui::makeLabel(
                coreNodeName(node.type),
                available ? 15.0f : 13.0f,
                available ? ui::accent() : ui::inkMuted());
            name->setPosition(position + Vec2(0.0f, -38.0f));
            addChild(name, 3);
        }

        if (available) {
            auto glow = DrawNode::create();
            glow->drawCircle(
                position,
                42.0f,
                0.0f,
                36,
                false,
                ui::toColor4F(Color4B(216, 177, 87, 230)));
            addChild(glow, 1);
            auto hitArea = Node::create();
            hitArea->setPosition(position);
            addChild(hitArea, 5);
            auto listener = EventListenerTouchOneByOne::create();
            listener->setSwallowTouches(true);
            listener->onTouchBegan =
                [hitArea](Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    return local.lengthSquared() <= 44.0f * 44.0f;
                };
            listener->onTouchEnded =
                [this, hitArea, id = node.id](Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    if (local.lengthSquared() <= 44.0f * 44.0f) {
                        chooseCoreNode(id);
                    }
                };
            _eventDispatcher->addEventListenerWithSceneGraphPriority(
                listener, hitArea);
        }
    }

    hint_ = ui::makeLabel(
        adventure.availableNodeIds.empty()
            ? "当前房间尚未完成。"
            : "点击高亮节点的整个圆圈进入房间。",
        17.0f,
        ui::inkMuted(),
        Size(650.0f, 44.0f));
    hint_->setPosition(Vec2(center.x, origin.y + 78.0f));
    addChild(hint_, 4);

    return true;
}

bool AdventureMapScene::buildCoreMapScrollable() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const auto& adventure = runtime.adventure();
    const auto& map = runtime.map();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(255);
        addChild(background, -4);
    }

    coreMapViewportHeight_ = visible.height - 220.0f;
    const float viewportBottom = origin.y + 105.0f;
    const float mapWidth =
        std::min(1170.0f, visible.width - 400.0f);
    const float mapLeft = origin.x + 76.0f;
    const std::string bottomPath =
        ui::AssetLibrary::sceneBackground("map_bottom_overgrowth");
    const std::string middlePath =
        ui::AssetLibrary::sceneBackground("map_middle_overgrowth");
    const std::string topPath =
        ui::AssetLibrary::sceneBackground("map_top_overgrowth");

    coreMapCanvas_ = Node::create();
    coreMapCanvas_->setAnchorPoint(Vec2(0.5f, 0.0f));
    coreMapCanvas_->setPosition(
        Vec2(mapLeft, viewportBottom));
    addChild(coreMapCanvas_, 0);

    float segmentHeight = 0.0f;
    const auto addSegment =
        [&](const std::string& path, float y) {
            if (path.empty()) {
                return;
            }
            auto segment = Sprite::create(path);
            if (!segment) {
                return;
            }
            const float scale =
                mapWidth / segment->getContentSize().width;
            segment->setAnchorPoint(Vec2(0.5f, 0.0f));
            segment->setScale(scale);
            segment->setPosition(Vec2(mapWidth * 0.5f, y));
            coreMapCanvas_->addChild(segment, 0);
            segmentHeight =
                segment->getContentSize().height * scale;
        };
    addSegment(bottomPath, 0.0f);
    const float overlap = 5.0f;
    addSegment(middlePath, segmentHeight - overlap);
    const float middleY = segmentHeight - overlap;
    addSegment(topPath, middleY + segmentHeight - overlap);
    const float mapContentHeight =
        middleY + segmentHeight * 2.0f - overlap;

    std::unordered_map<int, Vec2> positions;
    positions.reserve(map.nodes.size());
    for (const auto& node : map.nodes) {
        positions[node.id] = Vec2(
            mapWidth * 0.5f +
                static_cast<float>(node.column - 2) * 146.0f,
            210.0f + static_cast<float>(node.floor) * 158.0f);
    }

    auto routes = DrawNode::create();
    for (const auto& node : map.nodes) {
        const auto from = positions.find(node.id);
        if (from == positions.end()) {
            continue;
        }
        for (const int nextId : node.next) {
            const auto to = positions.find(nextId);
            if (to == positions.end()) {
                continue;
            }
            const bool leadsToAvailable =
                std::find(
                    adventure.availableNodeIds.begin(),
                    adventure.availableNodeIds.end(),
                    nextId) != adventure.availableNodeIds.end();
            drawDashedRoute(
                routes,
                from->second,
                to->second,
                leadsToAvailable
                    ? Color4B(142, 54, 36, 245)
                    : Color4B(82, 66, 48, 205));
        }
    }
    coreMapCanvas_->addChild(routes, 2);

    const auto isAvailable = [&](int nodeId) {
        return std::find(
                   adventure.availableNodeIds.begin(),
                   adventure.availableNodeIds.end(),
                   nodeId) != adventure.availableNodeIds.end();
    };
    for (const auto& node : map.nodes) {
        const Vec2 position = positions[node.id];
        const bool available = isAvailable(node.id);
        const bool current = adventure.currentNodeId == node.id;
        const bool returnToBattle =
            (!returnLabel_.empty()) && current;
        const bool visitedFloor =
            node.floor <
            (runtime.findNode(adventure.currentNodeId)
                 ? runtime.findNode(adventure.currentNodeId)->floor
                 : 0);
        auto icon = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::mapNodeArtwork(
                coreNodeAssetId(node.type)),
            Size(available ? 72.0f : 58.0f,
                 available ? 72.0f : 58.0f));
        if (icon) {
            icon->setPosition(position);
            icon->setOpacity(
                available || current
                    ? 255
                    : (visitedFloor ? 125 : 88));
            coreMapCanvas_->addChild(icon, 4);
        }
        if (available || current) {
            auto glow = DrawNode::create();
            glow->drawCircle(
                position,
                available ? 46.0f : 42.0f,
                0.0f,
                40,
                false,
                ui::toColor4F(
                    available ? Color4B(216, 177, 87, 235)
                              : Color4B(102, 74, 48, 190)));
            coreMapCanvas_->addChild(glow, 3);
            auto label = ui::makeLabel(
                coreNodeName(node.type),
                15.0f,
                available ? ui::accent() : ui::inkMuted());
            label->setPosition(position + Vec2(0.0f, -43.0f));
            coreMapCanvas_->addChild(label, 5);
        }
        if (available || returnToBattle) {
            auto hitArea = Node::create();
            hitArea->setPosition(position);
            coreMapCanvas_->addChild(hitArea, 7);
            auto listener = EventListenerTouchOneByOne::create();
            listener->setSwallowTouches(true);
            listener->onTouchBegan =
                [hitArea](Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    return local.lengthSquared() <= 48.0f * 48.0f;
                };
            listener->onTouchEnded =
                [this, hitArea, id = node.id, returnToBattle]
                (Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    if (local.lengthSquared() <= 48.0f * 48.0f) {
                        if (returnToBattle) {
                            ui::SceneNavigator::pop();
                        } else {
                            chooseCoreNode(id);
                        }
                    }
                };
            _eventDispatcher->addEventListenerWithSceneGraphPriority(
                listener, hitArea);
        }
    }

    const float legendWidth =
        visible.width - mapWidth - 155.0f;
    if (legendWidth >= 180.0f) {
        const std::string paperPath =
            ui::AssetLibrary::uiArtwork("map_legend");
        if (!paperPath.empty()) {
            auto paper = Sprite::create(paperPath);
            if (paper) {
                const float paperScale = std::min(
                    legendWidth / paper->getContentSize().width,
                    550.0f / paper->getContentSize().height);
                paper->setScale(paperScale);
                paper->setPosition(Vec2(
                    mapLeft + mapWidth + 24.0f +
                        legendWidth * 0.5f,
                    origin.y + visible.height * 0.5f - 5.0f));
                addChild(paper, 8);
            }
        }
        const float legendX =
            mapLeft + mapWidth + 24.0f + legendWidth * 0.5f;
        auto legendTitle = ui::makeLabel(
            "图 例", 24.0f, Color4B(75, 53, 34, 255));
        legendTitle->setPosition(
            Vec2(legendX, origin.y + visible.height * 0.5f + 112.0f));
        addChild(legendTitle, 9);
        const std::vector<std::pair<std::string, std::string>> legend{
            {"map_shop", "商人"},
            {"map_chest", "宝箱"},
            {"map_rest", "休息"},
            {"map_monster", "敌人"},
            {"map_elite", "精英"},
        };
        for (std::size_t index = 0; index < legend.size(); ++index) {
            const float y =
                origin.y + visible.height * 0.5f + 67.0f -
                static_cast<float>(index) * 37.0f;
            auto icon = ui::AssetLibrary::createSprite(
                ui::AssetLibrary::mapNodeArtwork(legend[index].first),
                Size(27.0f, 27.0f));
            if (icon) {
                icon->setPosition(Vec2(legendX - 52.0f, y));
                addChild(icon, 9);
            }
            auto label = ui::makeLabel(
                legend[index].second,
                17.0f,
                Color4B(66, 47, 31, 255));
            label->setPosition(Vec2(legendX + 24.0f, y));
            addChild(label, 9);
        }
    }

    hint_ = ui::makeLabel(
        (!returnLabel_.empty())
            ? "点击当前战斗节点返回本轮战斗"
            : (adventure.availableNodeIds.empty()
                   ? "当前房间尚未完成。"
                   : "滚轮或按住地图上下拖动 · 点击高亮节点进入房间"),
        16.0f,
        Color4B(226, 217, 196, 235),
        Size(760.0f, 42.0f));
    hint_->enableOutline(Color4B(8, 11, 12, 230), 2.0f);
    hint_->setPosition(
        Vec2(origin.x + visible.width * 0.5f,
             origin.y + 56.0f));
    addChild(hint_, 9);

    const MapNode* focusNode =
        runtime.findNode(adventure.currentNodeId);
    ui::BattleHudData hudData;
    hudData.title = "冒险地图";
    hudData.characterId = runtime.displayCharacterId();
    hudData.hp = adventure.hp;
    hudData.maxHp = adventure.maxHp;
    hudData.gold = adventure.gold;
    hudData.act = 1;
    hudData.floor = focusNode ? focusNode->floor + 1 : 1;
    hudData.round = 0;
    hudData.deckCount =
        static_cast<int>(adventure.masterDeck.size());
    hudData.roomType =
        focusNode ? coreNodeAssetId(focusNode->type)
                  : "map_unknown";
    hudData.roomName = "冒险地图";
    hudData.relicIds = adventure.relicIds;
    hudData.potionIds = adventure.potionIds;
    hudData.potionCapacity = adventure.potionCapacity;
    auto* hud = ui::BattleHud::create(
        hudData,
        [] {},
        [this] { showCoreDeck(); },
        [] {},
        [this] {
            ui::runtime::AdventureRuntime::instance().reset();
            ui::SceneNavigator::replace(
                MainMenuScene::createScene());
        });
    addChild(hud, 100);

    coreMapScrollMax_ =
        std::max(0.0f, mapContentHeight - coreMapViewportHeight_);
    int focusFloor = 0;
    for (const int nodeId : adventure.availableNodeIds) {
        if (const MapNode* node = runtime.findNode(nodeId)) {
            focusFloor = std::max(focusFloor, node->floor);
        }
    }
    const float focusY =
        210.0f + static_cast<float>(focusFloor) * 158.0f;
    coreMapScroll_ = std::clamp(
        focusY - coreMapViewportHeight_ * 0.34f,
        0.0f,
        coreMapScrollMax_);
    updateCoreMapScroll();

    auto wheel = EventListenerMouse::create();
    wheel->onMouseScroll = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        setCoreMapScroll(
            coreMapScroll_ - mouse->getScrollY() * 82.0f);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        wheel, this);

    auto drag = EventListenerTouchOneByOne::create();
    drag->setSwallowTouches(false);
    drag->onTouchBegan = [this](Touch* touch, Event*) {
        coreMapDragStartY_ = touch->getLocation().y;
        coreMapDragLastY_ = coreMapDragStartY_;
        coreMapDragging_ = false;
        return true;
    };
    drag->onTouchMoved = [this](Touch* touch, Event*) {
        const float current = touch->getLocation().y;
        if (std::abs(current - coreMapDragStartY_) > 10.0f) {
            coreMapDragging_ = true;
        }
        if (!coreMapDragging_) {
            return;
        }
        setCoreMapScroll(
            coreMapScroll_ - (current - coreMapDragLastY_));
        coreMapDragLastY_ = current;
    };
    drag->onTouchEnded = [this](Touch*, Event*) {
        coreMapDragging_ = false;
    };
    drag->onTouchCancelled = [this](Touch*, Event*) {
        coreMapDragging_ = false;
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        drag, this);
    return true;
}

void AdventureMapScene::showCoreDeck() {
    if (deckPanelOpen_) {
        return;
    }
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    std::vector<ui::CardViewData> cards;
    const auto adventure = runtime.adventure();
    const auto& deck = adventure.masterDeck;
    for (std::size_t index = 0; index < deck.size(); ++index) {
        const auto found = cardCatalog().find(deck[index]);
        if (found == cardCatalog().end()) {
            continue;
        }
        const auto& card = found->second;
        cards.push_back({
            runtime.displayCharacterId(),
            "map-deck-" + std::to_string(index),
            card.name,
            ui::cardTypeName(card.type),
            ui::cardDescription(card),
            card.cost,
            card.target == TargetType::SingleEnemy,
            true,
            deck[index],
            card.target == TargetType::SingleEnemy ||
                card.target == TargetType::AllEnemies,
        });
    }
    auto panel = ui::CardGridPanel::create(
        "牌组 · " + std::to_string(cards.size()) + " 张",
        "冒险地图牌组 · 点击卡牌查看详情",
        ui::CardGridPanel::Mode::Browse);
    deckPanelOpen_ = true;
    panel->setCloseHandler([this, panel] {
        if (!deckPanelOpen_) {
            return;
        }
        deckPanelOpen_ = false;
        panel->setVisible(false);
        panel->runAction(Sequence::create(
            DelayTime::create(0.02f),
            CallFunc::create([this, panel] {
                panel->removeFromParent();
            }),
            nullptr));
    });
    panel->setCards(cards);
    addChild(panel, 30);
}

void AdventureMapScene::showNetworkDeck() {
    if (deckPanelOpen_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        updateHint("正在同步章节状态，暂时无法查看牌组。");
        return;
    }
    const auto& chapter = network.chapter();
    const std::string characterId =
        chapter.value("characterId", std::string{}) ==
                "pathfinder"
            ? "silent"
            : "ironclad";
    std::vector<ui::CardViewData> cards;
    std::size_t index = 0;
    for (const auto& item : chapter["masterDeck"]) {
        std::string definitionId;
        bool upgraded = false;
        if (item.is_string()) {
            definitionId = item.get<std::string>();
        } else if (item.is_object()) {
            definitionId =
                item.value("definitionId", std::string{});
            upgraded = item.value("upgraded", false);
        }
        if (!definitionId.empty() &&
            definitionId.back() == '+') {
            upgraded = true;
        }
        if (upgraded && !definitionId.empty() && definitionId.back() != '+') definitionId += '+';
        const auto found =
            cardCatalog().find(definitionId);
        if (found == cardCatalog().end()) {
            ++index;
            continue;
        }
        const auto& card = found->second;
        cards.push_back({
            characterId,
            "network-map-deck-" + std::to_string(index++),
            card.name,
            ui::cardTypeName(card.type),
            ui::cardDescription(card),
            card.cost,
            card.target == TargetType::SingleEnemy,
            true,
            definitionId,
            card.target == TargetType::SingleEnemy ||
                card.target == TargetType::AllEnemies,
        });
    }

    auto panel = ui::CardGridPanel::create(
        "牌组 · " + std::to_string(cards.size()) + " 张",
        "联机冒险牌组 · 点击卡牌查看详情",
        ui::CardGridPanel::Mode::Browse);
    if (!panel) {
        return;
    }
    deckPanelOpen_ = true;
    panel->setCloseHandler([this, panel] {
        if (!deckPanelOpen_) {
            return;
        }
        deckPanelOpen_ = false;
        panel->setVisible(false);
        panel->runAction(Sequence::create(
            DelayTime::create(0.02f),
            CallFunc::create([this, panel] {
                panel->removeFromParent();
            }),
            nullptr));
    });
    panel->setCards(cards);
    addChild(panel, 30);
}

void AdventureMapScene::setCoreMapScroll(float offset) {
    coreMapScroll_ = std::clamp(
        offset,
        0.0f,
        coreMapScrollMax_);
    updateCoreMapScroll();
}

void AdventureMapScene::updateCoreMapScroll() {
    if (!coreMapCanvas_) {
        return;
    }
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 current = coreMapCanvas_->getPosition();
    coreMapCanvas_->setPosition(
        Vec2(current.x, origin.y + 105.0f - coreMapScroll_));
}

bool AdventureMapScene::buildSinglePlayerMap() {
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(115);
        addChild(background, -2);
    }

    auto parchment = DrawNode::create();
    parchment->drawSolidRect(
        Vec2(center.x - 570.0f, origin.y + 130.0f),
        Vec2(center.x + 570.0f, origin.y + 875.0f),
        ui::toColor4F(Color4B(226, 216, 194, 205)));
    parchment->drawRect(
        Vec2(center.x - 570.0f, origin.y + 130.0f),
        Vec2(center.x + 570.0f, origin.y + 875.0f),
        ui::toColor4F(ui::border()));
    addChild(parchment, -1);
    const auto& session = ui::demo::AdventureSession::instance();
    const bool silent = session.characterId() == "silent";

    ui::addLabel(
        this, "冒险地图 · 第一层", 42.0f, Vec2(center.x, center.y + 250.0f));
    ui::addLabel(
        this,
        session.character().name +
            (silent ? "    HP 70 / 70    遗物：蛇之戒指"
                    : "    HP 72 / 80    遗物：燃烧之血"),
        20.0f,
        Vec2(center.x, center.y + 205.0f),
        ui::inkMuted());

    auto route = DrawNode::create();
    route->drawLine(
        Vec2(center.x - 360.0f, center.y),
        Vec2(center.x - 120.0f, center.y + 30.0f),
        ui::toColor4F(ui::border()));
    route->drawLine(
        Vec2(center.x - 120.0f, center.y + 30.0f),
        Vec2(center.x + 120.0f, center.y - 20.0f),
        ui::toColor4F(ui::border()));
    route->drawLine(
        Vec2(center.x + 120.0f, center.y - 20.0f),
        Vec2(center.x + 360.0f, center.y + 45.0f),
        ui::toColor4F(ui::border()));
    addChild(route, 0);

    const std::vector<std::pair<Vec2, std::string>> nodes = {
        {Vec2(center.x - 360.0f, center.y), "起点"},
        {Vec2(center.x - 120.0f, center.y + 30.0f), "普通战斗"},
        {Vec2(center.x + 120.0f, center.y - 20.0f), "分叉节点"},
        {Vec2(center.x + 360.0f, center.y + 45.0f), "Boss"},
    };
    for (const auto& [position, name] : nodes) {
        auto circle = DrawNode::create();
        circle->drawSolidCircle(
            position, 48.0f, 0.0f, 36,
            ui::toColor4F(ui::panelSecondary()));
        circle->drawCircle(
            position, 48.0f, 0.0f, 36, false, ui::toColor4F(ui::border()));
        addChild(circle, 1);
        ui::addLabel(this, name, 18.0f, position);
    }

    auto normalBattle = ui::makeMenuButton(
        "进入普通战斗",
        Vec2(center.x, center.y - 145.0f),
        [this] { openBattle(false); },
        23.0f);
    auto bossBattle = ui::makeMenuButton(
        "进入 Boss 战斗",
        Vec2(center.x, center.y - 205.0f),
        [this] { openBattle(true); },
        23.0f);
    auto menu = Menu::create(normalBattle, bossBattle, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);

    return true;
}

bool AdventureMapScene::buildMultiplayerMap() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return false;
    }
    const auto& chapter = network.chapter();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    auto background = Sprite::create(ui::AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        addChild(background, -4);
    }
    coreMapViewportHeight_ = visible.height - 220.0f;
    const float viewportBottom = origin.y + 105.0f;
    const float mapWidth =
        std::min(1170.0f, visible.width - 400.0f);
    const float mapLeft = origin.x + 76.0f;
    coreMapCanvas_ = Node::create();
    coreMapCanvas_->setAnchorPoint(Vec2(0.5f, 0.0f));
    coreMapCanvas_->setPosition(Vec2(mapLeft, viewportBottom));
    addChild(coreMapCanvas_, 0);

    float segmentHeight = 0.0f;
    const auto addSegment = [&](const std::string& path, float y) {
        auto segment = Sprite::create(path);
        if (!segment) {
            return;
        }
        const float scale = mapWidth / segment->getContentSize().width;
        segment->setAnchorPoint(Vec2(0.5f, 0.0f));
        segment->setScale(scale);
        segment->setPosition(Vec2(mapWidth * 0.5f, y));
        coreMapCanvas_->addChild(segment, 0);
        segmentHeight = segment->getContentSize().height * scale;
    };
    addSegment(
        ui::AssetLibrary::sceneBackground("map_bottom_overgrowth"),
        0.0f);
    const float overlap = 5.0f;
    addSegment(
        ui::AssetLibrary::sceneBackground("map_middle_overgrowth"),
        segmentHeight - overlap);
    const float middleY = segmentHeight - overlap;
    addSegment(
        ui::AssetLibrary::sceneBackground("map_top_overgrowth"),
        middleY + segmentHeight - overlap);
    const float mapContentHeight =
        middleY + segmentHeight * 2.0f - overlap;

    std::vector<MapNode> nodes;
    const auto& rawNodes = chapter["map"]["nodes"];
    for (const auto& item : rawNodes) {
        MapNode node;
        node.id = item.value("id", 0);
        node.type = item.value("type", std::string("BATTLE"));
        node.floor = item.value("floor", 0);
        node.column = item.value("column", 2);
        for (const auto& next : item["next"]) {
            node.next.push_back(next.get<int>());
        }
        nodes.push_back(std::move(node));
    }
    const int currentNodeId =
        chapter.value("currentNodeId", 0);
    std::vector<int> available;
    for (const auto& value : chapter["availableNodeIds"]) {
        available.push_back(value.get<int>());
    }
    const auto isAvailable = [&](int nodeId) {
        return std::find(
                   available.begin(), available.end(), nodeId) !=
               available.end();
    };

    std::unordered_map<int, Vec2> positions;
    for (const auto& node : nodes) {
        positions[node.id] = Vec2(
            mapWidth * 0.5f +
                static_cast<float>(node.column - 2) * 146.0f,
            210.0f + static_cast<float>(node.floor) * 158.0f);
    }

    auto routes = DrawNode::create();
    for (const auto& node : nodes) {
        for (const int nextId : node.next) {
            const auto from = positions.find(node.id);
            const auto to = positions.find(nextId);
            if (from == positions.end() || to == positions.end()) {
                continue;
            }
            drawDashedRoute(
                routes,
                from->second,
                to->second,
                isAvailable(nextId)
                    ? Color4B(142, 54, 36, 245)
                    : Color4B(82, 66, 48, 205));
        }
    }
    coreMapCanvas_->addChild(routes, 2);

    for (const auto& node : nodes) {
        const Vec2 position = positions[node.id];
        const bool current = node.id == currentNodeId;
        const bool nodeAvailable = isAvailable(node.id);
        const bool returnToBattle =
            (!returnLabel_.empty()) && current;
        auto icon = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::mapNodeArtwork(
                coreNodeAssetId(node.type)),
            Size(nodeAvailable ? 72.0f : 58.0f,
                 nodeAvailable ? 72.0f : 58.0f));
        if (icon) {
            icon->setPosition(position);
            icon->setOpacity(
                nodeAvailable || current ? 255 : 110);
            coreMapCanvas_->addChild(icon, current ? 5 : 4);
        }
        if (current || nodeAvailable) {
            auto glow = DrawNode::create();
            glow->drawCircle(
                position,
                nodeAvailable ? 46.0f : 42.0f,
                0.0f,
                40,
                false,
                ui::toColor4F(
                    nodeAvailable ? Color4B(216, 177, 87, 235)
                                  : Color4B(102, 74, 48, 190)));
            coreMapCanvas_->addChild(glow, 3);
        }
        if (returnToBattle ||
            (nodeAvailable && network.isHost() && returnLabel_.empty())) {
            auto hit = Node::create();
            hit->setPosition(position);
            coreMapCanvas_->addChild(hit, 7);
            auto listener = EventListenerTouchOneByOne::create();
            listener->setSwallowTouches(true);
            listener->onTouchBegan =
                [hit](Touch* touch, Event*) {
                    return hit->convertToNodeSpace(
                               touch->getLocation())
                               .lengthSquared() <= 48.0f * 48.0f;
                };
            listener->onTouchEnded =
                [this, hit, nodeId = node.id, returnToBattle]
                (Touch* touch, Event*) {
                    if (hit->convertToNodeSpace(touch->getLocation())
                            .lengthSquared() <= 48.0f * 48.0f) {
                        if (returnToBattle) {
                            ui::SceneNavigator::pop();
                        } else {
                            chooseNetworkNode(nodeId);
                        }
                    }
                };
            _eventDispatcher->addEventListenerWithSceneGraphPriority(
                listener, hit);
        }
    }

    const float legendWidth =
        visible.width - mapWidth - 155.0f;
    if (legendWidth >= 180.0f) {
        auto legend = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::uiArtwork("map_legend"),
            Size(legendWidth, 500.0f));
        if (legend) {
            legend->setPosition(
                Vec2(mapLeft + mapWidth + 24.0f +
                         legendWidth * 0.5f,
                     origin.y + visible.height * 0.5f));
            addChild(legend, 8);
        }
    }

    hint_ = ui::makeLabel(
        (!returnLabel_.empty())
            ? "点击当前节点返回"
            : (network.isHost()
                   ? "选择高亮节点，全队将一起前进。"
                   : "等待房主选择下一节点。"),
        16.0f,
        Color4B(226, 217, 196, 235),
        Size(760.0f, 42.0f));
    hint_->enableOutline(Color4B(8, 11, 12, 230), 2.0f);
    hint_->setPosition(Vec2(center.x, origin.y + 56.0f));
    addChild(hint_, 9);

    const int currentNodeFloor = [&] {
        for (const auto& node : nodes) {
            if (node.id == currentNodeId) {
                return node.floor;
            }
        }
        return 0;
    }();
    ui::BattleHudData hudData;
    hudData.title = "冒险地图";
    hudData.characterId =
        chapter.value("characterId", std::string("engineer")) ==
                "pathfinder"
            ? "silent"
            : "ironclad";
    hudData.hp = chapter.value("hp", 0);
    hudData.maxHp = chapter.value("maxHp", 0);
    hudData.gold = chapter.value("gold", 0);
    hudData.act = 1;
    hudData.floor = currentNodeFloor + 1;
    hudData.round = 0;
    hudData.deckCount =
        static_cast<int>(chapter["masterDeck"].size());
    hudData.roomType = "map_monster";
    hudData.roomName = "冒险地图";
    hudData.potionCapacity = chapter.value("potionCapacity", 3);
    hudData.potionIds = chapter.value("potionIds", std::vector<std::string>{});
    const auto& battle = network.latestBattleSnapshot();
    if ((!returnLabel_.empty()) && !battle.players.empty()) {
        hudData.potionIds = battle.selfPotions;
        for (const auto& player : battle.players) {
            if (player.id != battle.selfPlayerId) continue;
            hudData.hp = player.hp;
            hudData.maxHp = player.maxHp;
            hudData.block = player.block;
        }
    }
    for (const auto& relic : chapter["relicIds"]) {
        hudData.relicIds.push_back(relic.get<std::string>());
    }
    auto* hud = ui::BattleHud::create(
        hudData,
        [this] {
            if (!returnLabel_.empty()) ui::SceneNavigator::pop();
        },
        [this] { showNetworkDeck(); },
        [] {},
        [this] {
            ui::runtime::CoopNetworkRuntime::instance().leave();
            ui::SceneNavigator::replace(
                MainMenuScene::createScene());
        });
    addChild(hud, 100);

    coreMapScrollMax_ =
        std::max(0.0f, mapContentHeight - coreMapViewportHeight_);
    coreMapScroll_ = std::clamp(
        210.0f + static_cast<float>(currentNodeFloor) * 158.0f -
            coreMapViewportHeight_ * 0.34f,
        0.0f,
        coreMapScrollMax_);
    updateCoreMapScroll();

    auto wheel = EventListenerMouse::create();
    wheel->onMouseScroll = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (mouse) {
            setCoreMapScroll(
                coreMapScroll_ - mouse->getScrollY() * 82.0f);
        }
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        wheel, this);

    auto drag = EventListenerTouchOneByOne::create();
    drag->setSwallowTouches(false);
    drag->onTouchBegan = [this](Touch* touch, Event*) {
        coreMapDragStartY_ = touch->getLocation().y;
        coreMapDragLastY_ = coreMapDragStartY_;
        coreMapDragging_ = false;
        return true;
    };
    drag->onTouchMoved = [this](Touch* touch, Event*) {
        const float current = touch->getLocation().y;
        if (std::abs(current - coreMapDragStartY_) > 10.0f) {
            coreMapDragging_ = true;
        }
        if (coreMapDragging_) {
            setCoreMapScroll(
                coreMapScroll_ -
                (current - coreMapDragLastY_));
            coreMapDragLastY_ = current;
        }
    };
    drag->onTouchEnded = [this](Touch*, Event*) {
        coreMapDragging_ = false;
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        drag, this);
    // This scene has only presented the map. The host may already have
    // selected a room while the other client was leaving the lobby.
    networkPhase_ = (!returnLabel_.empty()) ? chapter.value("phase", std::string{}) : "MAP";
    networkRevision_ = static_cast<std::uint64_t>(
        chapter.value(
            "revision", static_cast<std::uint64_t>(0)));
    scheduleUpdate();
    return true;
}

void AdventureMapScene::openBattle(bool boss) {
    ui::SceneNavigator::replace(
        BattleScene::createScene(boss, multiplayer_, localPlayerIsHost_));
}

void AdventureMapScene::chooseCoreNode(int nodeId) {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    if (!runtime.selectNode(nodeId)) {
        updateHint("该节点现在无法进入。");
        return;
    }
    enterCoreNode(nodeId);
}

void AdventureMapScene::enterCoreNode(int nodeId) {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const MapNode* node = runtime.findNode(nodeId);
    if (!node) {
        return;
    }
    if (node->type == "BATTLE" || node->type == "ELITE" ||
        node->type == "BOSS") {
        if (runtime.beginBattle()) {
            ui::SceneNavigator::replace(BattleScene::createCoreScene());
        }
        return;
    }
    if (node->type == "REST") {
        ui::SceneNavigator::replace(RestSiteScene::createScene(false, true));
        return;
    }
    if (node->type == "SHOP") {
        ui::SceneNavigator::replace(
            ShopScene::createScene(false, true));
        return;
    }
    updateHint("该房间类型尚未接入核心流程。");
}

void AdventureMapScene::showCoreShop() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    auto overlay = Node::create();
    addChild(overlay, 30);
    auto shade = DrawNode::create();
    shade->drawSolidRect(
        origin,
        Vec2(origin.x + visible.width, origin.y + visible.height),
        ui::toColor4F(Color4B(14, 18, 17, 205)));
    overlay->addChild(shade);
    auto panel = ui::makePanel(Size(720.0f, 590.0f));
    panel->setPosition(center);
    overlay->addChild(panel, 1);
    ui::addLabel(
        overlay,
        "商店",
        38.0f,
        Vec2(center.x, center.y + 235.0f));
    auto gold = ui::makeLabel(
        "金币 " + std::to_string(runtime.adventure().gold),
        20.0f,
        ui::accent());
    gold->setPosition(Vec2(center.x, center.y + 195.0f));
    overlay->addChild(gold);
    auto status = ui::makeLabel(
        "商品与价格由 Core 生成。",
        16.0f,
        ui::inkMuted());
    status->setPosition(Vec2(center.x, center.y - 185.0f));
    overlay->addChild(status);

    const auto items = runtime.controller().getShop();
    auto menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    overlay->addChild(menu, 3);
    for (std::size_t index = 0; index < items.size(); ++index) {
        const auto& item = items[index];
        std::string name = item.id;
        if (item.type == "CARD") {
            const auto card = cardCatalog().find(item.id);
            if (card != cardCatalog().end()) {
                name = card->second.name + "（卡牌）";
            }
        } else if (item.type == "RELIC") {
            name += "（遗物）";
        } else if (item.type == "POTION") {
            const auto& potions = gameplayData().potions;
            const auto potion = potions.find(item.id);
            if (potion != potions.end()) name = potion->second.name;
            name += "（药水）";
        }
        const Vec2 position(
            center.x + (index % 2 == 0 ? -215.0f : 215.0f),
            center.y + 120.0f -
                static_cast<float>(index / 2) * 53.0f);
        auto button = ui::makeMenuButton(
            name + " · " + std::to_string(item.price) + " 金币",
            position,
            [gold, status, menu, index] {
                auto& active =
                    ui::runtime::AdventureRuntime::instance();
                const auto result = active.controller().tryBuyShopItem(index);
                if (result == "POTION_SLOTS_FULL") {
                    status->setString("药水栏已满。");
                    return;
                }
                if (result != "OK") {
                    status->setString("金币不足、商品已售出或请求无效。");
                    return;
                }
                auto* item = static_cast<MenuItem*>(menu->getChildByTag(static_cast<int>(index + 1)));
                item->setEnabled(false);
                gold->setString(
                    "金币 " +
                    std::to_string(active.adventure().gold));
                status->setString("购买成功，奖励已写入 Core 状态。");
            },
            19.0f);
        button->setTag(static_cast<int>(index + 1));
        if (item.sold) {
            button->setEnabled(false);
        }
        menu->addChild(button);
    }
    auto leave = ui::makeMenuButton(
        "离开商店",
        Vec2(center.x, center.y - 235.0f),
        [this] {
            auto& active = ui::runtime::AdventureRuntime::instance();
            if (active.controller().leaveShop()) {
                ui::SceneNavigator::replace(
                    AdventureMapScene::createScene(false, true));
            }
        },
        20.0f);
    menu->addChild(leave);
}

void AdventureMapScene::selectMultiplayerNode(const std::string& nodeId) {
    auto& state = ui::demo::MultiplayerMapSession::instance();
    const auto* node = state.findNode(nodeId);
    if (!node || !state.isAvailable(nodeId)) {
        return;
    }

    using ui::demo::MapNodeType;
    if (node->type == MapNodeType::Battle ||
        node->type == MapNodeType::Elite) {
        state.selectNode(nodeId);
        openBattle(false);
    } else if (node->type == MapNodeType::Boss) {
        state.selectNode(nodeId);
        openBattle(true);
    } else if (node->type == MapNodeType::Rest) {
        state.selectNode(nodeId);
        ui::SceneNavigator::replace(
            RestSiteScene::createScene(multiplayer_, localPlayerIsHost_));
    } else if (node->type == MapNodeType::Treasure) {
        state.selectNode(nodeId);
        ui::SceneNavigator::replace(
            TreasureScene::createScene(multiplayer_, localPlayerIsHost_));
    } else if (node->type == MapNodeType::Unknown) {
        state.selectNode(nodeId);
        ui::SceneNavigator::replace(
            EventScene::createScene(multiplayer_, localPlayerIsHost_));
    }
}

void AdventureMapScene::update(float delta) {
    // Cocos starts scheduling the incoming scene before its fade completes.
    // A replacement during that fade can be overwritten by the original transition.
    if (!multiplayer_ || Director::getInstance()->getRunningScene() != this) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    if (!network.hasChapter()) {
        if (hint_ && network.active()) {
            hint_->setString(
                network.localError().empty()
                    ? "正在同步章节状态……"
                    : network.localError());
        }
        return;
    }

    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if ((!returnLabel_.empty())) {
        // The scene underneath (battle, reward, shop...) owns navigation.
        if (phase != networkPhase_ && phase != "BATTLE" && phase != "INITIALIZING") {
            ui::SceneNavigator::pop();
        }
        return;
    }
    const auto revision = static_cast<std::uint64_t>(
        chapter.value(
            "revision", static_cast<std::uint64_t>(0)));
    const bool chapterChanged = network.chapterChanged();
    const bool hasBattleSnapshot = network.hasCurrentChapterBattleSnapshot();
    const bool waitingForBattleChapter =
        phase == "MAP" && hasBattleSnapshot;
    if (waitingForBattleChapter) {
        networkBattleWaitElapsed_ += delta;
        if (!networkBattleSnapshotRequested_ || networkBattleWaitElapsed_ >= 2.0f) {
            network.requestChapterSnapshot();
            networkBattleSnapshotRequested_ = true;
            networkBattleWaitElapsed_ = 0.0f;
        }
        updateHint("已收到战斗，正在同步房主选择的节点……");
        return;
    }
    if (!network.isHost() && phase == "MAP" && network.connected()) {
        guestMapSyncElapsed_ += delta;
        if (guestMapSyncElapsed_ >= 2.0f) {
            guestMapSyncElapsed_ = 0.0f;
            network.requestChapterSnapshot();
        }
    } else {
        guestMapSyncElapsed_ = 0.0f;
    }
    const bool waitingForBattleSnapshot =
        (phase == "BATTLE" || phase == "INITIALIZING") &&
        !hasBattleSnapshot;
    if (waitingForBattleSnapshot) {
        // The chapter already accepted the node, even if BATTLE_START
        // arrives in a later frame than CHAPTER_STATE.
        chapterNavigationLocked_ = false;
        networkBattleWaitElapsed_ += delta;
        if (networkBattleWaitElapsed_ >= 0.8f &&
            !networkBattleSnapshotRequested_) {
            networkBattleSnapshotRequested_ = true;
            network.requestChapterSnapshot();
            if (auto gateway = network.battleGateway()) {
                gateway->requestSnapshot();
            }
            updateHint("战斗已开始，正在补取本端战斗快照……");
        }
        if (networkBattleWaitElapsed_ >= 5.0f) {
            if (networkBattleSnapshotRequested_) {
                network.requestChapterSnapshot();
                if (auto gateway = network.battleGateway()) {
                    gateway->requestSnapshot();
                }
            }
            networkBattleWaitElapsed_ = 0.0f;
            updateHint(
                "尚未收到本端战斗快照，正在继续重试；请检查另一端连接。");
        }
        return;
    } else {
        networkBattleWaitElapsed_ = 0.0f;
        networkBattleSnapshotRequested_ = false;
    }
    if (chapterNavigationLocked_) {
        const auto error = network.localError();
        if (!error.empty()) {
            chapterNavigationLocked_ = false;
            networkRequestElapsed_ = 0.0f;
            networkSnapshotRequested_ = false;
            updateHint("节点选择失败：" + error);
            network.clearError();
            return;
        }
        if (chapterChanged) {
            chapterNavigationLocked_ = false;
            networkRequestElapsed_ = 0.0f;
            networkSnapshotRequested_ = false;
        } else {
            networkRequestElapsed_ += delta;
            if (networkRequestElapsed_ >= 1.5f &&
                !networkSnapshotRequested_) {
                networkSnapshotRequested_ = true;
                updateHint("正在重新同步章节状态……");
                network.requestChapterSnapshot();
            }
            if (networkRequestElapsed_ >= 5.0f) {
                chapterNavigationLocked_ = false;
                networkRequestElapsed_ = 0.0f;
                networkSnapshotRequested_ = false;
                updateHint(
                    "节点选择未得到响应，已经解除锁定，请重试。");
                return;
            }
            return;
        }
    }
    if (chapterChanged &&
        phase == "MAP" &&
        revision != networkRevision_) {
        networkRevision_ = revision;
        networkPhase_ = phase;
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    networkRevision_ = revision;
    syncNetworkChapter();
}

void AdventureMapScene::chooseNetworkNode(int nodeId) {
    if (chapterNavigationLocked_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.isHost()) {
        updateHint("下一节点由房主选择。");
        return;
    }
    chapterNavigationLocked_ = true;
    networkRequestElapsed_ = 0.0f;
    networkSnapshotRequested_ = false;
    const auto request = network.selectChapterNode(nodeId);
    if (request.empty()) {
        chapterNavigationLocked_ = false;
        updateHint(
            network.localError().empty()
                ? "无法提交节点选择。"
                : network.localError());
        return;
    }
    network.clearError();
    updateHint("已提交路线，正在等待整章状态同步……");
}

void AdventureMapScene::syncNetworkChapter() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (phase == "MAP") {
        chapterNavigationLocked_ = false;
        if (hint_) {
            if (chapter.value(
                    "waitingForPartner", false)) {
                hint_->setString(
                    "你已处理完当前房间，等待队友完成。");
            } else {
                hint_->setString(
                    network.isHost()
                        ? "选择高亮节点，全队将一起前进。"
                        : "等待房主选择下一节点。");
            }
        }
        return;
    }
    if (phase == networkPhase_) {
        return;
    }
    if (phase == "BATTLE" ||
        phase == "INITIALIZING") {
        if (!network.hasCurrentChapterBattleSnapshot()) {
            return;
        }
        auto scene = BattleScene::createNetworkScene(
            false, localPlayerIsHost_);
        if (scene) {
            networkPhase_ = phase;
            ui::SceneNavigator::replace(scene);
        } else {
            updateHint("战斗场景无法读取后端快照。");
        }
        return;
    }
    networkPhase_ = phase;
    if (phase == "REWARD" ||
        phase == "RELIC_REWARD" || phase == "POTION_REWARD") {
        ui::SceneNavigator::replace(
            RewardScene::createScene(true, localPlayerIsHost_));
        return;
    }
    if (phase == "REST") {
        ui::SceneNavigator::replace(
            RestSiteScene::createScene(true, localPlayerIsHost_));
        return;
    }
    if (phase == "VICTORY" ||
        phase == "DEFEAT" ||
        phase == "ABORTED") {
        ui::SceneNavigator::replace(
            ResultScene::createScene(
                phase == "VICTORY",
                true,
                localPlayerIsHost_,
                phase == "VICTORY"));
        return;
    }
    if (phase == "SHOP") {
        ui::SceneNavigator::replace(
            ShopScene::createScene(true, localPlayerIsHost_));
        return;
    }
    if (phase == "TREASURE") {
        updateHint("宝箱页面尚未接入，等待后端宝箱流程。");
        return;
    }
    updateHint("等待后端章节状态……");
}

void AdventureMapScene::chooseMapNode(const std::string& nodeId) {
    auto& state = ui::demo::MultiplayerMapSession::instance();
    if (state.selectNodeForPlayer(0, nodeId)) {
        refreshRouteMarkers();
        if (!multiplayer_) {
            selectMultiplayerNode(nodeId);
        }
    }
}

void AdventureMapScene::simulateTeammateSelection() {
    auto& state = ui::demo::MultiplayerMapSession::instance();
    const auto& localSelection = state.selectionForPlayer(0);
    if (!localSelection.empty() &&
        state.selectNodeForPlayer(1, localSelection)) {
        refreshRouteMarkers();
        if (state.hasConsensus()) {
            enterSelectedNode();
        }
    }
}

void AdventureMapScene::enterSelectedNode() {
    const auto& state = ui::demo::MultiplayerMapSession::instance();
    if (!state.hasConsensus()) {
        return;
    }
    selectMultiplayerNode(state.consensusNodeId());
}

void AdventureMapScene::refreshRouteMarkers() {
    if (!routeMarkerLayer_) {
        return;
    }
    routeMarkerLayer_->removeAllChildren();
    const auto& state = ui::demo::MultiplayerMapSession::instance();
    const auto& nodes = state.nodes();
    for (std::size_t index = 0;
         index < nodes.size() && index < nodePositions_.size();
         ++index) {
        const Vec2 position = nodePositions_[index];
        if (state.selectionForPlayer(0) == nodes[index].id) {
            auto marker = DrawNode::create();
            marker->drawSolidCircle(
                position + Vec2(-20.0f, -78.0f),
                18.0f,
                0.0f,
                24,
                ui::toColor4F(Color4B(174, 55, 49, 255)));
            routeMarkerLayer_->addChild(marker, 1);
            auto label = ui::makeLabel("你", 13.0f, ui::ink());
            label->setPosition(position + Vec2(-20.0f, -78.0f));
            routeMarkerLayer_->addChild(label, 2);
        }
        if (state.selectionForPlayer(1) == nodes[index].id) {
            auto marker = DrawNode::create();
            marker->drawSolidCircle(
                position + Vec2(20.0f, -78.0f),
                18.0f,
                0.0f,
                24,
                ui::toColor4F(Color4B(67, 126, 176, 255)));
            routeMarkerLayer_->addChild(marker, 1);
            auto label = ui::makeLabel("队", 13.0f, ui::ink());
            label->setPosition(position + Vec2(20.0f, -78.0f));
            routeMarkerLayer_->addChild(label, 2);
        }
    }

    const bool consensus = state.hasConsensus();
    if (consensus) {
        const auto* node = state.findNode(state.consensusNodeId());
        consensusLabel_->setString(
            "已达成一致：" + (node ? node->name : state.consensusNodeId()));
        consensusLabel_->setTextColor(ui::accent());
    } else if (
        !state.selectionForPlayer(0).empty() &&
        state.selectionForPlayer(1).empty()) {
        consensusLabel_->setString("等待队友选择同一节点。");
        consensusLabel_->setTextColor(ui::inkMuted());
    } else if (!state.selectionForPlayer(0).empty()) {
        consensusLabel_->setString("两名玩家选择了不同节点。");
        consensusLabel_->setTextColor(ui::danger());
    } else {
        consensusLabel_->setString(
            multiplayer_ ? "等待两名玩家选择"
                         : "点击高亮节点直接进入");
        consensusLabel_->setTextColor(ui::inkMuted());
    }
}

void AdventureMapScene::updateHint(const std::string& text) {
    if (hint_) {
        hint_->setString(text);
    }
}

}  // namespace frontend
