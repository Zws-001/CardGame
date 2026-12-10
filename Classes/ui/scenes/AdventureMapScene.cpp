#include "ui/scenes/AdventureMapScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/AdventureSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/BattleScene.h"
#include "ui/scenes/EventScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/MultiplayerScene.h"
#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/TreasureScene.h"

#include <algorithm>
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

Scene* AdventureMapScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost,
    bool returnToBattle) {
    auto scene = new (std::nothrow) AdventureMapScene();
    if (scene) {
        scene->returnToBattle_ = returnToBattle;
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
    return buildMultiplayerMap();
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

    auto backMenu = Menu::create(
        ui::makeMenuButton(
            returnToBattle_ ? "返回战斗" : "返回主菜单",
            Vec2(origin.x + 100.0f, origin.y + 55.0f),
            [this] { returnToMenu(); },
            20.0f),
        nullptr);
    backMenu->setPosition(Vec2::ZERO);
    addChild(backMenu, 3);
    return true;
}

bool AdventureMapScene::buildMultiplayerMap() {
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    const auto& state = ui::demo::MultiplayerMapSession::instance();
    ui::addLabel(
        this,
        multiplayer_ ? "双人联机冒险地图 · 第一幕"
                     : "冒险地图 · 第一幕",
        38.0f,
        Vec2(center.x, origin.y + visible.height - 42.0f));
    ui::addLabel(
        this,
        multiplayer_
            ? "双人共享路线  ·  点击节点放上你的头像  ·  两人选择同一节点后进入"
            : "点击高亮节点的任意位置直接进入；所有选择由本地玩家决定",
        18.0f,
        Vec2(center.x, origin.y + visible.height - 80.0f),
        ui::inkMuted());

    std::unordered_map<std::string, Vec2> positions;
    for (const auto& node : state.nodes()) {
        const Vec2 position(
            center.x + static_cast<float>(node.column - 3) * 165.0f,
            origin.y + 225.0f + static_cast<float>(node.row) * 145.0f);
        positions[node.id] = position;
        nodePositions_.push_back(position);
    }

    auto routes = DrawNode::create();
    for (const auto& node : state.nodes()) {
        const auto from = positions.find(node.id);
        if (from == positions.end()) {
            continue;
        }
        for (const auto& nextId : node.nextNodeIds) {
            const auto to = positions.find(nextId);
            if (to == positions.end()) {
                continue;
            }
            Color4F color = ui::toColor4F(Color4B(151, 132, 108, 130));
            float width = 3.0f;
            if (state.isCompleted(node.id) && state.isCompleted(nextId)) {
                color = ui::toColor4F(Color4B(82, 58, 43, 255));
                width = 5.0f;
            } else if (state.isAvailable(nextId)) {
                color = ui::toColor4F(ui::accent());
                width = 4.0f;
            }
            routes->drawLine(from->second, to->second, color);
            if (width > 4.0f) {
                routes->drawLine(
                    from->second + Vec2(0.0f, 1.0f),
                    to->second + Vec2(0.0f, 1.0f),
                    color);
            }
        }
    }
    addChild(routes, 0);

    for (const auto& node : state.nodes()) {
        const Vec2 position = positions[node.id];
        const bool current = state.currentNodeId() == node.id;
        const bool completed = state.isCompleted(node.id);
        const bool available = state.isAvailable(node.id);
        const Color4B fill = current
                                 ? Color4B(224, 201, 155, 255)
                                 : (available ? ui::panelSecondary()
                                              : ui::panel());
        const Color4B outline = current || available
                                    ? ui::accent()
                                    : ui::border();

        const std::string iconPath =
            ui::AssetLibrary::mapNodeArtwork(mapNodeAssetId(node.type));
        auto icon = ui::AssetLibrary::createSprite(iconPath, Size(86.0f, 86.0f));
        if (icon) {
            icon->setPosition(position);
            icon->setOpacity(completed || current || available ? 255 : 100);
            addChild(icon, 1);
        } else {
            auto token = DrawNode::create();
            token->drawSolidCircle(
                position, 38.0f, 0.0f, 32, ui::toColor4F(fill));
            token->drawCircle(
                position,
                current ? 42.0f : 38.0f,
                0.0f,
                32,
                false,
                ui::toColor4F(outline));
            addChild(token, 1);
        }

        const std::string display = node.name;
        auto label = ui::makeLabel(
            display, 14.0f, current ? ui::ink() : ui::inkMuted());
        label->setPosition(position + Vec2(0.0f, -58.0f));
        label->setOpacity(completed || current || available ? 255 : 120);
        addChild(label, 2);

        if (available) {
            auto hitArea = Node::create();
            hitArea->setPosition(position);
            addChild(hitArea, 5);
            auto listener = EventListenerTouchOneByOne::create();
            listener->setSwallowTouches(true);
            listener->onTouchBegan =
                [hitArea](Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    return local.lengthSquared() <= 42.0f * 42.0f;
                };
            listener->onTouchEnded =
                [this, hitArea, nodeId = node.id](Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    if (local.lengthSquared() <= 42.0f * 42.0f) {
                        chooseMapNode(nodeId);
                    }
                };
            _eventDispatcher->addEventListenerWithSceneGraphPriority(
                listener, hitArea);
        }

        if (current) {
            auto marker = ui::makeLabel("当前", 14.0f, ui::accent());
            marker->setPosition(position + Vec2(0.0f, -80.0f));
            addChild(marker, 3);
        }
    }

    routeMarkerLayer_ = Node::create();
    addChild(routeMarkerLayer_, 4);

    hint_ = ui::makeLabel(
        state.availableNodes().empty()
            ? ((state.findNode(state.currentNodeId()) &&
                state.findNode(state.currentNodeId())->type ==
                    ui::demo::MapNodeType::Boss &&
                state.isCompleted(state.currentNodeId()))
                   ? "第一层已完成；第二层将在后续版本开放。"
                   : "当前节点尚未完成；完成房间后返回地图继续。")
            : (multiplayer_
                   ? "可前往节点已高亮。选择相同节点后，全队才能继续。"
                   : "可前往节点已高亮；点击圆圈任意位置直接进入。"),
        17.0f,
        ui::inkMuted(),
        Size(620.0f, 46.0f));
    hint_->setPosition(Vec2(center.x - 90.0f, origin.y + 95.0f));
    addChild(hint_, 4);

    consensusLabel_ = ui::makeLabel("等待两名玩家选择", 17.0f, ui::inkMuted());
    consensusLabel_->setPosition(Vec2(center.x - 90.0f, origin.y + 58.0f));
    addChild(consensusLabel_, 4);

    if (multiplayer_) {
        auto simulateButton = ui::makeMenuButton(
            "模拟队友选择",
            Vec2(center.x + 365.0f, origin.y + 96.0f),
            [this] { simulateTeammateSelection(); },
            17.0f);
        auto routeMenu = Menu::create(simulateButton, nullptr);
        routeMenu->setPosition(Vec2::ZERO);
        addChild(routeMenu, 5);
    }

    auto backMenu = Menu::create(
        ui::makeMenuButton(
            returnToBattle_ ? "返回战斗" : "返回联机大厅",
            Vec2(origin.x + 110.0f, origin.y + 45.0f),
            [this] { returnToMenu(); },
            18.0f),
        nullptr);
    backMenu->setPosition(Vec2::ZERO);
    addChild(backMenu, 4);
    refreshRouteMarkers();
    return true;
}

void AdventureMapScene::openBattle(bool boss) {
    ui::SceneNavigator::replace(
        BattleScene::createScene(boss, multiplayer_, localPlayerIsHost_));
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

void AdventureMapScene::returnToMenu() {
    if (returnToBattle_) {
        ui::SceneNavigator::pop();
        return;
    }
    ui::SceneNavigator::replace(
        multiplayer_ ? MultiplayerScene::createScene()
                     : MainMenuScene::createScene());
}

void AdventureMapScene::updateHint(const std::string& text) {
    if (hint_) {
        hint_->setString(text);
    }
}

}  // namespace frontend
