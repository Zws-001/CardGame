#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/ReplayScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/BattleScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/RewardScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/scenes/ShopScene.h"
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
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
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
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(origin + Vec2(visible.width / 2, visible.height / 2));
        background->setOpacity(255);
        addChild(background, -4);
    }

    mapViewportHeight_ = visible.height - 220.0f;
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

    mapCanvas_ = Node::create();
    mapCanvas_->setAnchorPoint(Vec2(0.5f, 0.0f));
    mapCanvas_->setPosition(
        Vec2(mapLeft, viewportBottom));
    addChild(mapCanvas_, 0);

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
            mapCanvas_->addChild(segment, 0);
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
    mapCanvas_->addChild(routes, 2);

    for (const auto& node : nodes) {
        const Vec2 position = positions[node.id];
        const bool available = isAvailable(node.id);
        const bool current = currentId == node.id;
        const bool returnToRoom = !returnLabel_.empty() && current;
        const bool visitedFloor = focusNode && node.floor < focusNode->floor;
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
            mapCanvas_->addChild(icon, 4);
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
            mapCanvas_->addChild(glow, 3);
            auto label = ui::makeLabel(
                (previewNodeId_ && current ? std::string("当前 · ") : std::string{}) + coreNodeName(node.type),
                15.0f,
                available ? ui::accent() : ui::inkMuted());
            label->setPosition(position + Vec2(0.0f, -43.0f));
            mapCanvas_->addChild(label, 5);
        }
        if ((available && canChoose) || returnToRoom) {
            auto hitArea = Node::create();
            hitArea->setPosition(position);
            mapCanvas_->addChild(hitArea, 7);
            auto listener = EventListenerTouchOneByOne::create();
            listener->setSwallowTouches(true);
            listener->onTouchBegan =
                [hitArea](Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    return local.lengthSquared() <= 48.0f * 48.0f;
                };
            listener->onTouchEnded =
                [this, hitArea, id = node.id, returnToRoom]
                (Touch* touch, Event*) {
                    const Vec2 local =
                        hitArea->convertToNodeSpace(touch->getLocation());
                    if (local.lengthSquared() <= 48.0f * 48.0f) {
                        if (returnToRoom) {
                            ui::SceneNavigator::pop();
                        } else if (replay_) {
                            ReplayScene::openRoom(replay_, id);
                        } else if (multiplayer_) {
                            chooseNetworkNode(id);
                        } else {
                            chooseCoreNode(id);
                        }
                    }
                };
            _eventDispatcher->addEventListenerWithSceneGraphPriority(
                listener, hitArea);
        }
    }

    addLegend(mapLeft, mapWidth);

    std::string hint = availableIds.empty() ? "当前房间尚未完成。" : "滚轮或按住地图上下拖动 · 点击高亮节点进入房间";
    if (multiplayer_) hint = localPlayerIsHost_ ? "选择高亮节点，全队将一起前进。" : "等待房主选择下一节点。";
    if (replay_) hint = availableIds.empty() ? "这局没有进入任何关卡。" : "点击任意高亮关卡查看复盘 · 滚轮或拖动地图";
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
                    battle = &network.latestBattleSnapshot();
            } else {
                auto& runtime = ui::runtime::AdventureRuntime::instance();
                if (runtime.battleActive()) battle = &runtime.battleSnapshot();
            }
        }
        const auto hudData = ui::adventureHud(multiplayer_, "冒险地图",
            focusNode ? coreNodeAssetId(focusNode->type) : "map_unknown", battle);
        auto* hud = ui::BattleHud::create(
            hudData,
            [this] { if (!returnLabel_.empty()) ui::SceneNavigator::pop(); },
            [this] { showDeck(); },
            [] {},
            [this] {
                if (multiplayer_) ui::runtime::CoopNetworkRuntime::instance().leave();
                else ui::runtime::AdventureRuntime::instance().reset();
                ui::SceneNavigator::replace(
                    MainMenuScene::createScene());
            });
        addChild(hud, 100);
    }

    mapScrollMax_ =
        std::max(0.0f, mapContentHeight - mapViewportHeight_);
    if (focusNode && (replay_ || multiplayer_ || !returnLabel_.empty() || availableIds.empty()))
        focusFloor = focusNode->floor;
    const float focusY =
        210.0f + static_cast<float>(focusFloor) * 158.0f;
    mapScroll_ = std::clamp(
        focusY - mapViewportHeight_ * 0.34f,
        0.0f,
        mapScrollMax_);
    updateMapScroll();

    enableMapScroll();
}

void AdventureMapScene::addLegend(float mapLeft, float mapWidth) {
    const auto visible = Director::getInstance()->getVisibleSize();
    const auto origin = Director::getInstance()->getVisibleOrigin();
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
}

void AdventureMapScene::enableMapScroll() {
    auto wheel = EventListenerMouse::create();
    wheel->onMouseScroll = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        setMapScroll(
            mapScroll_ - mouse->getScrollY() * 82.0f);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        wheel, this);

    auto drag = EventListenerTouchOneByOne::create();
    drag->setSwallowTouches(false);
    drag->onTouchBegan = [this](Touch* touch, Event*) {
        mapDragStartY_ = touch->getLocation().y;
        mapDragLastY_ = mapDragStartY_;
        mapDragging_ = false;
        return true;
    };
    drag->onTouchMoved = [this](Touch* touch, Event*) {
        const float current = touch->getLocation().y;
        if (std::abs(current - mapDragStartY_) > 10.0f) {
            mapDragging_ = true;
        }
        if (!mapDragging_) {
            return;
        }
        setMapScroll(
            mapScroll_ - (current - mapDragLastY_));
        mapDragLastY_ = current;
    };
    drag->onTouchEnded = [this](Touch*, Event*) {
        mapDragging_ = false;
    };
    drag->onTouchCancelled = [this](Touch*, Event*) {
        mapDragging_ = false;
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        drag, this);
}

void AdventureMapScene::showDeck() {
    if (deckPanelOpen_) return;
    if (multiplayer_ && !ui::runtime::CoopNetworkRuntime::instance().hasChapter()) {
        updateHint("正在同步章节状态，暂时无法查看牌组。");
        return;
    }
    auto* panel = ui::deckBrowser(multiplayer_, "冒险地图牌组 · 点击卡牌查看详情");
    if (!panel) return;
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
    addChild(panel, 30);
}

void AdventureMapScene::setMapScroll(float offset) {
    mapScroll_ = std::clamp(
        offset,
        0.0f,
        mapScrollMax_);
    updateMapScroll();
}

void AdventureMapScene::updateMapScroll() {
    if (!mapCanvas_) {
        return;
    }
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 current = mapCanvas_->getPosition();
    mapCanvas_->setPosition(
        Vec2(current.x, origin.y + 105.0f - mapScroll_));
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
            ui::SceneNavigator::replace(BattleScene::createScene());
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
        auto scene = BattleScene::createScene(true, localPlayerIsHost_);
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

void AdventureMapScene::updateHint(const std::string& text) {
    if (hint_) {
        hint_->setString(text);
    }
}

}  // namespace frontend
