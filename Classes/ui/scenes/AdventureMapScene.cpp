#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/ReplayScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/BattleScene.h"
#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/RewardScene.h"
#include "ui/scenes/ShopScene.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardGridPanel.h"
#include "core/GameplayData.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

USING_NS_CC;

namespace frontend {
namespace {

struct NodeAppearance {
    const char* artwork;
    const char* name;
};

NodeAppearance nodeAppearance(const std::string& type) {
    if (type == "BATTLE") return {"map_monster", "战斗"};
    if (type == "ELITE") return {"map_elite", "精英"};
    if (type == "BOSS") return {"map_chest_boss", "Boss"};
    if (type == "REST") return {"map_rest", "营火"};
    if (type == "SHOP") return {"map_shop", "商店"};
    return {"map_unknown", "起点"};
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

Scene* AdventureMapScene::createReplay(std::shared_ptr<const ui::runtime::ReplayTimeline> run, int previewNodeId) {
    auto* scene = new (std::nothrow) AdventureMapScene();
    if (!scene) return nullptr;
    scene->replay_ = std::move(run);
    scene->previewNodeId_ = previewNodeId;
    if (previewNodeId) scene->returnLabel_ = "返回复盘";
    if (!scene->init()) {
        delete scene;
        return nullptr;
    }
    scene->autorelease();
    return scene;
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
    if (!replay_ && returnLabel_.empty()) request_.bind(multiplayer_);
    const Size visible = ui::layoutBounds().size;
    const Vec2 origin = ui::layoutBounds().origin;
    addChild(ui::makeInputBlocker(visible, origin), -50);
    if (replay_) {
        std::vector<int> visited;
        for (const auto& room : replay_->rooms) {
            visited.push_back(room.node.id);
            if (room.node.id == previewNodeId_) break;
        }
        const int focus = previewNodeId_ ? previewNodeId_ : (visited.empty() ? 0 : visited.front());
        buildMap(replay_->nodes, visited, focus);
        return true;
    }
    if (!multiplayer_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (!runtime.active()) return false;
        const auto state = runtime.adventure();
        buildMap(runtime.map().nodes, state.availableNodeIds, state.currentNodeId);
        return true;
    }

    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) return false;
    const auto& chapter = network.chapter();
    buildMap(ui::runtime::chapterNodes(chapter), chapter.value("availableNodeIds", std::vector<int>{}), chapter.value("currentNodeId", 0));
    // The host may have entered a room while the other client left the lobby.
    networkPhase_ = returnLabel_.empty() ? "MAP" : chapter.value("phase", std::string{});
    networkRevision_ = chapter.value("revision", std::uint64_t{0});
    scheduleUpdate();
    return true;
}

void AdventureMapScene::buildMap(const std::vector<MapNode>& nodes,
                                 const std::vector<int>& availableIds, int currentId) {
    const Size visible = ui::layoutBounds().size;
    const Vec2 origin = ui::layoutBounds().origin;
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addSceneBackground(this, "overgrowth", -4);

    const float viewportHeight = visible.height - 220.f;
    const float viewportBottom = origin.y + 105.0f;
    const float mapWidth =
        std::min(1170.0f, visible.width - 400.0f);
    const float mapLeft = origin.x + 76.f + std::max(0.f, visible.width - 1600.f) * .5f;
    const std::string bottomPath =
        ui::AssetLibrary::sceneBackground("map_bottom_overgrowth");
    const std::string middlePath =
        ui::AssetLibrary::sceneBackground("map_middle_overgrowth");
    const std::string topPath =
        ui::AssetLibrary::sceneBackground("map_top_overgrowth");

    auto* canvas = Node::create();
    canvas->setAnchorPoint(Vec2(0.5f, 0.0f));
    canvas->setPosition(
        Vec2(mapLeft, viewportBottom));
    addChild(canvas, 0);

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
            canvas->addChild(segment, 0);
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

    const auto isAvailable = [&](int id) {
        return std::find(availableIds.begin(), availableIds.end(), id) != availableIds.end();
    };
    const bool canChoose = returnLabel_.empty() && (!multiplayer_ || localPlayerIsHost_);
    const MapNode* focusNode = nullptr;
    int focusFloor = 0;
    std::unordered_map<int, Vec2> positions;
    for (const auto& node : nodes) {
        if (node.id == currentId) focusNode = &node;
        if (isAvailable(node.id)) focusFloor = std::max(focusFloor, node.floor);
        positions[node.id] = Vec2(
            mapWidth * 0.5f +
                static_cast<float>(node.column - 2) * 146.0f,
            210.0f + static_cast<float>(node.floor) * 158.0f);
    }

    auto routes = DrawNode::create();
    for (const auto& node : nodes) {
        const auto from = positions.find(node.id);
        if (from == positions.end()) {
            continue;
        }
        for (const int nextId : node.next) {
            const auto to = positions.find(nextId);
            if (to == positions.end()) {
                continue;
            }
            const bool leadsToAvailable = isAvailable(nextId) && (!replay_ || isAvailable(node.id));
            drawDashedRoute(
                routes,
                from->second,
                to->second,
                leadsToAvailable
                    ? Color4B(142, 54, 36, 245)
                    : Color4B(82, 66, 48, 205));
        }
    }
    canvas->addChild(routes, 2);

    for (const auto& node : nodes) {
        const Vec2 position = positions[node.id];
        const bool available = isAvailable(node.id);
        const bool current = currentId == node.id;
        const bool returnToRoom = !returnLabel_.empty() && current;
        const bool visitedFloor = focusNode && node.floor < focusNode->floor;
        const auto appearance = nodeAppearance(node.type);
        const float side = available ? 72.f : 58.f;
        if (auto* icon = ui::addSprite(canvas, ui::AssetLibrary::mapNodeArtwork(appearance.artwork),
                                       Size(side, side), position, 4))
            icon->setOpacity(available || current ? 255 : (visitedFloor ? 125 : 88));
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
            canvas->addChild(glow, 3);
            const std::string prefix = previewNodeId_ && current ? "当前 · " : "";
            ui::addLabel(canvas, prefix + appearance.name, 15, position + Vec2(0, -43),
                         available ? ui::accent() : ui::inkMuted(), Size::ZERO, 5);
        }
        if ((available && canChoose) || returnToRoom) {
            auto* hitArea = Node::create();
            hitArea->setPosition(position);
            canvas->addChild(hitArea, 7);
            ui::bindTap(hitArea, [](Vec2 p) { return p.lengthSquared() <= 48.f * 48.f; },
                [this, id = node.id, returnToRoom] {
                    if (mapDragging_) return;
                    if (returnToRoom) ui::SceneNavigator::pop();
                    else if (replay_) ReplayScene::openRoom(replay_, id);
                    else chooseNode(id);
                });
        }
    }

    addLegend(mapLeft, mapWidth);

    std::string hint = availableIds.empty() ? "当前房间尚未完成。" : (ui::touchLayout ? "上下滑动地图 · 点击高亮节点进入房间" : "滚轮或按住地图上下拖动 · 点击高亮节点进入房间");
    if (multiplayer_) {
        const auto& chapter = ui::runtime::CoopNetworkRuntime::instance().chapter();
        hint = chapter.value("waitingForPartner", false) ? "你已处理完当前房间，等待队友完成。"
             : localPlayerIsHost_ ? "选择高亮节点，全队将一起前进。" : "等待房主选择下一节点。";
    }
    if (replay_) hint = availableIds.empty() ? "这局没有进入任何关卡。" : "点击任意高亮关卡查看复盘 · 上下滑动地图";
    if (!returnLabel_.empty()) hint = "点击当前节点" + returnLabel_;
    hint_ = ui::makeLabel(hint,
        16.0f,
        Color4B(226, 217, 196, 235),
        Size(760.0f, 42.0f));
    hint_->enableOutline(Color4B(8, 11, 12, 230), 2.0f);
    hint_->setPosition(
        Vec2(origin.x + visible.width * 0.5f,
             origin.y + 56.0f));
    addChild(hint_, 9);

    if (replay_ || !returnLabel_.empty()) ui::bindBack(this, [] { ui::SceneNavigator::pop(); });
    if (replay_) {
        const float y = origin.y + visible.height - 39.f;
        auto* bar = ui::makePanel(Size(visible.width, 78.f));
        bar->setPosition(origin.x + visible.width / 2, y);
        addChild(bar, 100);
        bar->addChild(ui::makeRectangleButton(previewNodeId_ ? returnLabel_ : "返回记录", Vec2(100.f - visible.width / 2, 0),
            [] { ui::SceneNavigator::pop(); }, Size(152, 46), 20.f));
        auto* title = ui::addLabel(bar, "种子复盘  ·  " + replay_->entry.name, 24.f, Vec2::ZERO, ui::accent(),
                                   Size(visible.width - 520.f, 50.f));
        title->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
        title->setOverflow(Label::Overflow::SHRINK);
        ui::addLabel(bar, "种子 " + std::to_string(replay_->entry.seed), 17.f, Vec2(visible.width / 2 - 125.f, 0));
    } else {
        const BattleSnapshot* battle = nullptr;
        if (!returnLabel_.empty()) {
            if (multiplayer_) {
                const auto& network = ui::runtime::CoopNetworkRuntime::instance();
                if (network.chapter().value("phase", std::string{}) == "BATTLE")
                    battle = &network.battleSnapshot();
            } else {
                auto& runtime = ui::runtime::AdventureRuntime::instance();
                if (runtime.battleActive()) battle = &runtime.battleSnapshot();
            }
        }
        const auto hudData = ui::adventureHud(multiplayer_, "冒险地图",
            focusNode ? nodeAppearance(focusNode->type).artwork : "map_unknown", battle);
        auto* hud = ui::BattleHud::create(
            hudData,
            [this] { if (!returnLabel_.empty()) ui::SceneNavigator::pop(); },
            [this] {
                if (multiplayer_ && !ui::runtime::CoopNetworkRuntime::instance().hasChapter())
                    return updateHint("正在同步章节状态，暂时无法查看牌组。");
                ui::showAdventureDeck(this, multiplayer_, "冒险地图", 30);
            });
        addChild(hud, 100);
    }

    const float maxScroll = std::max(0.f, mapContentHeight - viewportHeight);
    if (focusNode && (replay_ || multiplayer_ || !returnLabel_.empty() || availableIds.empty()))
        focusFloor = focusNode->floor;
    const float focusY = 210.f + static_cast<float>(focusFloor) * 158.f;
    canvas->setPositionY(viewportBottom - std::clamp(focusY - viewportHeight * 0.34f, 0.f, maxScroll));
    // Listen above node hit areas, below deck and HUD overlays.
    auto* scrollLayer = Node::create();
    addChild(scrollLayer, 10);
    ui::bindVerticalScroll(scrollLayer, mapDragging_, 82.f,
        [maxScroll](Vec2) { return maxScroll > 0.f; },
        [canvas, viewportBottom, maxScroll](float delta) {
            canvas->setPositionY(std::clamp(canvas->getPositionY() + delta, viewportBottom - maxScroll, viewportBottom));
        });
}

void AdventureMapScene::addLegend(float mapLeft, float mapWidth) {
    const auto visible = ui::layoutBounds().size;
    const auto origin = ui::layoutBounds().origin;
    const float width = std::min(visible.width, 1600.f) - mapWidth - 155.f;
    if (width < 180.f) return;
    const Vec2 center(mapLeft + mapWidth + 24.f + width * .5f, origin.y + visible.height * .5f);
    ui::addSprite(this, ui::AssetLibrary::uiArtwork("map_legend"), Size(width, 550), center + Vec2(0, -5), 8);
    ui::addLabel(this, "图 例", 24, center + Vec2(0, 112), Color4B(75, 53, 34, 255), Size::ZERO, 9);
    const NodeAppearance legend[] = {
        {"map_shop", "商人"}, {"map_chest", "宝箱"}, {"map_rest", "休息"},
        {"map_monster", "敌人"}, {"map_elite", "精英"}
    };
    float y = center.y + 67;
    for (const auto& row : legend) {
        ui::addSprite(this, ui::AssetLibrary::mapNodeArtwork(row.artwork), Size(27, 27), Vec2(center.x - 52, y), 9);
        ui::addLabel(this, row.name, 17, Vec2(center.x + 24, y), Color4B(66, 47, 31, 255), Size::ZERO, 9);
        y -= 37;
    }
}

void AdventureMapScene::chooseNode(int nodeId) {
    if (replay_ || !returnLabel_.empty() || request_.pending()) return;
    if (multiplayer_ && !localPlayerIsHost_) return updateHint("下一节点由房主选择。");
    if (!request_.selectNode(nodeId))
        return updateHint(multiplayer_ ? "无法提交节点选择。" : "该节点现在无法进入。");
    if (request_.pending()) return updateHint("已提交路线，正在等待整章状态同步……");
    enterRoom(ui::runtime::AdventureRuntime::instance().adventure().phase);
}

void AdventureMapScene::enterRoom(const std::string& phase) {
    Scene* room = nullptr;
    if (phase == "BATTLE" || phase == "INITIALIZING") {
        if (!multiplayer_ && !ui::runtime::AdventureRuntime::instance().beginBattle())
            return updateHint("无法开始战斗。");
        room = BattleScene::createScene(multiplayer_, localPlayerIsHost_);
    } else if (phase == "REST") {
        room = RestSiteScene::createScene(multiplayer_, localPlayerIsHost_);
    } else if (phase == "SHOP") {
        room = ShopScene::createScene(multiplayer_, localPlayerIsHost_);
    } else if (RewardScene::acceptsPhase(phase)) {
        room = RewardScene::createScene(multiplayer_, localPlayerIsHost_);
    } else if (multiplayer_ && ui::leaveChapterRoom(this, phase, localPlayerIsHost_)) {
        return;
    }
    if (!room) return updateHint("当前房间暂时无法进入。");
    unscheduleUpdate();
    ui::SceneNavigator::replace(room);
}

void AdventureMapScene::update(float delta) {
    // Cocos starts scheduling the incoming scene before its fade completes.
    // A replacement during that fade can be overwritten by the original transition.
    if (!multiplayer_ || Director::getInstance()->getRunningScene() != this) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!ui::pumpCoopScene(this, !returnLabel_.empty())) return;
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
    if (!returnLabel_.empty()) {
        // The scene underneath (battle, reward, shop...) owns navigation.
        if (phase != networkPhase_ && phase != "BATTLE" && phase != "INITIALIZING") {
            ui::SceneNavigator::pop();
        }
        return;
    }
    const bool battle = phase == "BATTLE" || phase == "INITIALIZING";
    const bool haveSnapshot = network.hasCurrentChapterBattleSnapshot();
    // Chapter and private battle state can arrive in either order.
    if ((phase == "MAP" && haveSnapshot) || (battle && !haveSnapshot)) {
        networkBattleWaitElapsed_ += delta;
        const float retry = battle ? (networkBattleSnapshotRequested_ ? 5.f : 0.8f)
                                   : (networkBattleSnapshotRequested_ ? 2.f : 0.f);
        if (networkBattleWaitElapsed_ >= retry) {
            network.requestChapterSnapshot();
            if (battle) network.requestBattleSnapshot();
            networkBattleSnapshotRequested_ = true;
            networkBattleWaitElapsed_ = 0.f;
        }
        updateHint(battle ? "战斗已开始，正在同步本端战斗快照……" : "已收到战斗，正在同步房主选择的节点……");
        return;
    }
    networkBattleWaitElapsed_ = 0.f;
    networkBattleSnapshotRequested_ = false;
    if (phase != "MAP") {
        request_.clear();
        enterRoom(phase);
        return;
    }
    if (!network.isHost() && network.connected()) {
        guestMapSyncElapsed_ += delta;
        if (guestMapSyncElapsed_ >= 2.f) {
            guestMapSyncElapsed_ = 0.f;
            network.requestChapterSnapshot();
        }
    }
    if (request_.pending()) {
        // A refresh of the same map does not confirm a route choice.
        if (const auto error = request_.poll(delta))
            updateHint("节点选择失败：" + error->message);
        return;
    }
    if (chapter.value("revision", std::uint64_t{}) != networkRevision_) {
        unscheduleUpdate();
        ui::SceneNavigator::replace(AdventureMapScene::createScene(true, localPlayerIsHost_));
    }
}

void AdventureMapScene::updateHint(const std::string& text) {
    if (hint_) {
        hint_->setString(text);
    }
}

}  // namespace frontend
