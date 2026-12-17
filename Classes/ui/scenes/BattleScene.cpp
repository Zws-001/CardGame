#include "ui/scenes/BattleScene.h"
#include "ui/scenes/ReplayScene.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <cmath>

#include "ui/SceneNavigator.h"
#include "ui/AdventurePresentation.h"
#include "ui/CardPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "application/RemoteBattleGateway.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/scenes/RewardScene.h"
#include "ui/widgets/EnergyOrb.h"
#include "ui/widgets/CardGridPanel.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CombatantDisplay.h"
#include "ui/widgets/HandView.h"
#include "ui/widgets/PileView.h"
#include "ui/widgets/ToastView.h"
#include "core/GameplayData.h"

USING_NS_CC;

namespace frontend {
namespace {

std::string statusDisplayName(const std::string& statusId) {
    if (statusId == "poison") return "中毒";
    if (statusId == "weak") return "虚弱";
    if (statusId == "vulnerable") return "易伤";
    if (statusId == "strength") return "力量";
    if (statusId == "dexterity") return "敏捷";
    if (statusId == "metallicize") return "金属化";
    if (statusId == "barricade") return "壁垒";
    if (statusId == "noxious_fumes") return "毒雾";
    return statusId;
}

void showFloatingText(
    Scene* scene,
    const Vec2& position,
    const std::string& text,
    const Color4B& color, float delay = 0.f) {
    auto label = ui::makeLabel(text, 28.0f, color);
    label->setVisible(delay == 0.f);
    label->enableOutline(Color4B(9, 16, 23, 230), 2);
    label->setPosition(position);
    scene->addChild(label, 9);
    label->runAction(Sequence::create(
        DelayTime::create(delay), Show::create(),
        Spawn::create(
            MoveBy::create(0.46f, Vec2(0.0f, 86.0f)),
            FadeOut::create(0.46f),
            nullptr),
        RemoveSelf::create(),
        nullptr));
}

constexpr float debuffTravel = .20f;

void launchDebuff(Scene* scene, const Vec2& from, const Vec2& to) {
    const Color4F violet(.76f, .46f, 1.f, .94f);
    for (int i = 0; i < 6; ++i) {
        auto* mote = DrawNode::create();
        mote->drawSolidCircle(Vec2::ZERO, 10.f - i, 0, 16, violet);
        mote->drawSolidCircle(Vec2::ZERO, 5.f - i * .6f, 0, 12, Color4F::WHITE);
        mote->setPosition(from);
        mote->setVisible(false);
        scene->addChild(mote, 7);
        mote->runAction(Sequence::create(DelayTime::create(i * .012f), Show::create(),
            JumpTo::create(debuffTravel, to, 65.f, 1), RemoveSelf::create(), nullptr));
    }
}

void showStatusPulse(Scene* scene, const Vec2& position, const std::string& artwork, bool hostile = false) {
    const auto tint = hostile ? Color4F(.76f, .46f, 1.f, .94f) : Color4F(.46f, 1.f, .74f, .95f);
    const float delay = hostile ? debuffTravel : 0.f;
    auto* wave = DrawNode::create();
    wave->drawCircle(Vec2::ZERO, 67, 0, 48, false, tint);
    for (int i = 0; i < 8; ++i) {
        const float angle = CC_DEGREES_TO_RADIANS(i * 45.f);
        const Vec2 direction(std::cos(angle), std::sin(angle));
        if (hostile) {
            wave->drawSegment(direction * 52, direction * 78, 2.5f, tint);
        } else {
            const auto p = direction * 55;
            wave->drawSegment(p - Vec2(6, 0), p + Vec2(6, 0), 2, Color4F::YELLOW);
            wave->drawSegment(p - Vec2(0, 6), p + Vec2(0, 6), 2, Color4F::YELLOW);
        }
    }
    wave->setPosition(position);
    wave->setScale(.35f);
    wave->setVisible(!hostile);
    scene->addChild(wave, 7);
    wave->runAction(Sequence::create(DelayTime::create(delay), Show::create(),
        Spawn::create(ScaleTo::create(.27f, 1.5f), FadeOut::create(.27f), nullptr),
        RemoveSelf::create(), nullptr));
    auto* icon = ui::AssetLibrary::createSprite(artwork, Size(58, 58));
    if (!icon) return;
    icon->setPosition(position);
    icon->setVisible(!hostile);
    scene->addChild(icon, 8);
    icon->runAction(Sequence::create(DelayTime::create(delay), Show::create(),
        ScaleBy::create(.1f, 1.22f),
        Spawn::create(MoveBy::create(.24f, Vec2(0, hostile ? -38 : 38)), FadeOut::create(.24f), nullptr),
        RemoveSelf::create(), nullptr));
}

const PlayerView* localPlayer(const BattleSnapshot& snapshot) {
    for (const auto& player : snapshot.players)
        if (player.id == snapshot.selfPlayerId) return &player;
    return nullptr;
}

bool localTurnActive(const BattleSnapshot& snapshot) {
    const auto* player = localPlayer(snapshot);
    return snapshot.phase == BattlePhase::Player && player && player->alive && !player->turnEnded;
}

bool hitsPanel(Node* panel, const Vec2& point) {
    if (!panel || !panel->isVisible()) return false;
    const auto size = panel->getContentSize();
    return Rect(-size.width / 2, -size.height / 2, size.width, size.height)
        .containsPoint(panel->convertToNodeSpace(point));
}

std::vector<Vec2> playerFormationPositions(
    std::size_t playerCount,
    const Vec2& center) {
    constexpr float horizontalGap = 270.0f;
    constexpr float verticalGap = 160.0f;
    if (playerCount <= 1) {
        return {center};
    }
    if (playerCount == 2) {
        return {
            center + Vec2(0.0f, 140.0f),
            center - Vec2(0.0f, 140.0f),
        };
    }
    if (playerCount == 3) {
        return {
            center + Vec2(-horizontalGap * 0.5f, verticalGap * 0.5f),
            center + Vec2(-horizontalGap * 0.5f, -verticalGap * 0.5f),
            center + Vec2(horizontalGap * 0.5f, 0.0f),
        };
    }

    std::vector<Vec2> positions;
    positions.reserve(playerCount);
    for (std::size_t index = 0; index < playerCount; ++index) {
        const std::size_t row = index / 2;
        const std::size_t column = index % 2;
        positions.push_back(
            center +
            Vec2(
                (static_cast<float>(column) - 0.5f) * horizontalGap,
                (0.5f - static_cast<float>(row)) * verticalGap));
    }
    return positions;
}

}  // namespace

Scene* BattleScene::createScene(bool multiplayer, bool localPlayerIsHost) {
    auto scene = new (std::nothrow) BattleScene();
    if (scene && scene->initWithOptions(multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool BattleScene::initWithOptions(bool multiplayer, bool localPlayerIsHost,
        std::shared_ptr<const ui::runtime::ReplayCursor> replay) {
    replay_ = std::move(replay);
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    if (replay_) {
        coreSnapshot_ = replay_->frame().battle.value();
    } else if (!multiplayer_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (!runtime.battleActive()) {
            return false;
        }
        coreSnapshot_ = runtime.battleSnapshot();
    } else {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        networkGateway_ = network.battleGateway();
        if (!networkGateway_) {
            return false;
        }
        coreSnapshot_ = network.latestBattleSnapshot();
    }
    const auto hudData = replay_ ? ui::replayHud(*replay_, {}, {}, &coreSnapshot_)
                                 : ui::battleHud(multiplayer_, coreSnapshot_);
    const auto& snapshotEnemies = coreSnapshot_.enemies;
    const auto hasEnemy = [&](const char* id) {
        return std::any_of(snapshotEnemies.begin(), snapshotEnemies.end(),
                           [id](const EnemyView& enemy) { return enemy.definitionId == id; });
    };
    const bool boss = hudData.roomType == "map_chest_boss" || hasEnemy("signal-tower-101");
    characterId_ = hudData.characterId;

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const float centerX = origin.x + visible.width * 0.5f;
    const float top = origin.y + visible.height;
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    const std::string sceneId = boss ? "signal_summit" :
        hasEnemy("furnace-sentinel-101") ? "signal_forge" : "relay_hall";
    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground(sceneId));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(centerX, origin.y + visible.height * 0.5f);
        addChild(background, -5);
    }

    for (std::size_t index = 0; index < snapshotEnemies.size(); ++index) {
        const auto& source = snapshotEnemies[index];
        EnemyDisplayState enemy;
        enemy.entityId = source.id;
        enemy.panel = ui::CombatantDisplay::createEnemy(source, boss);
        const float offset = (float(index) - .5f * (snapshotEnemies.size() - 1)) * 272.f;
        enemy.panel->setPosition(origin + Vec2(visible.width * .71f + offset, 515.f));
        addChild(enemy.panel, 2);

        enemy.highlight = DrawNode::create();
        std::vector<Vec2> groundGlow;
        for (int pointIndex = 0; pointIndex < 32; ++pointIndex) {
            const float angle =
                CC_DEGREES_TO_RADIANS(static_cast<float>(pointIndex) * 360.0f /
                                      32.0f);
            groundGlow.emplace_back(
                std::cos(angle) * 112.0f,
                -62.0f + std::sin(angle) * 18.0f);
        }
        enemy.highlight->drawPolygon(
            groundGlow.data(),
            static_cast<int>(groundGlow.size()),
            ui::toColor4F(Color4B(206, 166, 83, 46)),
            0.0f,
            ui::toColor4F(Color4B(206, 166, 83, 46)));
        enemy.highlight->drawLine(
            Vec2(-116.0f, -32.0f),
            Vec2(-116.0f, -5.0f),
            ui::toColor4F(Color4B(232, 190, 98, 235)));
        enemy.highlight->drawLine(
            Vec2(-116.0f, -5.0f),
            Vec2(-89.0f, -5.0f),
            ui::toColor4F(Color4B(232, 190, 98, 235)));
        enemy.highlight->drawLine(
            Vec2(116.0f, -32.0f),
            Vec2(116.0f, -5.0f),
            ui::toColor4F(Color4B(232, 190, 98, 235)));
        enemy.highlight->drawLine(
            Vec2(116.0f, -5.0f),
            Vec2(89.0f, -5.0f),
            ui::toColor4F(Color4B(232, 190, 98, 235)));
        enemy.highlight->setPosition(enemy.panel->getPosition());
        enemy.highlight->setVisible(false);
        addChild(enemy.highlight, 3);

        auto listener = EventListenerTouchOneByOne::create();
        listener->setSwallowTouches(true);
        listener->onTouchBegan = [this, panel = enemy.panel](Touch* touch, Event*) {
            return stateMachine_.state() == ui::BattleUiState::TargetSelecting &&
                   hitsPanel(panel, touch->getLocation());
        };
        const auto entityId = enemy.entityId;
        listener->onTouchEnded = [this, entityId](Touch*, Event*) {
            chooseEnemyTarget(entityId);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            listener, enemy.panel);
        enemies_.push_back(enemy);
    }

    const auto& players = coreSnapshot_.players;
    const auto positions = playerFormationPositions(players.size(),
        origin + (multiplayer_ ? Vec2(292.f, 535.f) : Vec2(300.f, 515.f)));
    for (std::size_t i = 0; i < players.size(); ++i) {
        const auto& player = players[i];
        const bool local = player.id == coreSnapshot_.selfPlayerId;
        auto* panel = ui::CombatantDisplay::createPlayer(player, local);
        players_[player.id] = panel;
        panel->setPosition(positions[i]);
        if (multiplayer_) panel->setScale(.78f);
        if (local) localPlayerDisplay_ = panel;
        addChild(panel, 2);
    }

    hud_ = replay_ ? ReplayScene::makeHud(this, hudData) : ui::BattleHud::create(
        hudData,
        [this] { returnToMap(); },
        [this] { showPileOverlay("牌组 · 当前牌组"); },
        [] {},
        [this] {
            if (multiplayer_) {
                ui::runtime::CoopNetworkRuntime::instance().leave();
            } else {
                ui::runtime::AdventureRuntime::instance().reset();
            }
            ui::SceneNavigator::replace(
                MainMenuScene::createScene());
        });
    addChild(hud_, replay_ ? ReplayScene::Hud : 100);
    if (!replay_) hud_->setPotionHandler([this](std::size_t index) { showPotionMenu(index); });

    drawPile_ = ui::PileView::create("抽牌堆", 0, characterId_);
    drawPile_->setPosition(Vec2(origin.x + 104.0f, origin.y + 145.0f));
    drawPile_->setClickHandler(
        [this] { showPileOverlay("抽牌堆"); });
    addChild(drawPile_, replay_ ? ReplayScene::Piles : 3);

    discardPile_ = ui::PileView::create(
        "弃牌堆", 0, characterId_);
    discardPile_->setPosition(
        Vec2(origin.x + visible.width - 104.0f, origin.y + 145.0f));
    discardPile_->setClickHandler(
        [this] { showPileOverlay("弃牌堆"); });
    addChild(discardPile_, replay_ ? ReplayScene::Piles : 3);

    energyOrb_ = ui::EnergyOrb::create();
    energyOrb_->setPosition(Vec2(origin.x + 138.0f, origin.y + 282.0f));
    addChild(energyOrb_, 3);

    hand_ = ui::HandView::create();
    hand_->setPosition(Vec2(centerX, origin.y + 170.0f));
    addChild(hand_, 4);
    if (replay_) {
        toast_ = ui::ToastView::create();
        toast_->setPosition(Vec2(centerX, origin.y + 326.f));
        addChild(toast_, 8);
        return true;
    }
    hand_->setSelectionHandler(
        [this](const std::string& id) { selectCard(id); });
    hand_->setDragHandler(
        [this](const std::string& id, const Vec2& position) {
            onCardDragged(id, position);
        });
    hintLabel_ = ui::makeLabel(
        "点击选牌 · 攻击牌点击敌人 · 能力牌再次点击释放",
        14.0f,
        Color4B(207, 205, 184, 220));
    hintLabel_->setPosition(Vec2(centerX, origin.y + 326.0f));
    addChild(hintLabel_, 3);

    toast_ = ui::ToastView::create();
    toast_->setPosition(Vec2(centerX, origin.y + 74.0f));
    addChild(toast_, 8);

    const Vec2 endTurnCenter(origin.x + visible.width - 127.f, origin.y + 249.f);
    auto* endTurnFrame = DrawNode::create();
    endTurnFrame->setPosition(endTurnCenter);
    const Vec2 border[] = {{-103, 0}, {-83, -32}, {83, -32}, {103, 0},
                           {83, 32}, {-83, 32}};
    endTurnFrame->drawPolygon(border, 6, Color4F(.07f, .18f, .21f, .97f),
                              1.6f, ui::toColor4F(ui::accent()));
    endTurnFrame->drawSegment(Vec2(-80, 26), Vec2(80, 26), 1, Color4F(.62f, .83f, .78f, .6f));
    for (float x : {-78.f, 78.f}) {
        endTurnFrame->drawSolidCircle(Vec2(x, 0), 5, 0, 4, ui::toColor4F(ui::accent()));
    }
    addChild(endTurnFrame, 5);
    auto* endTurnLabel = ui::makeLabel(
        "结束回合", 23.0f, Color4B(244, 232, 207, 255), Size(178, 60));
    endTurnLabel->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    endTurnButton_ = MenuItemLabel::create(
        endTurnLabel, [this](Ref*) { endTurn(); });
    endTurnButton_->setPosition(endTurnCenter);
    auto bottomMenu = Menu::create(endTurnButton_, nullptr);
    bottomMenu->setPosition(Vec2::ZERO);
    addChild(bottomMenu, 6);

    auto cancelLayer = Node::create();
    cancelLayer->setContentSize(visible);
    cancelLayer->setAnchorPoint(Vec2::ZERO);
    cancelLayer->setPosition(origin);
    addChild(cancelLayer, -100);
    auto cancelListener = EventListenerTouchOneByOne::create();
    cancelListener->onTouchBegan = [this](Touch*, Event*) {
        return stateMachine_.state() == ui::BattleUiState::CardSelected ||
               stateMachine_.state() == ui::BattleUiState::TargetSelecting;
    };
    cancelListener->onTouchEnded =
        [this](Touch*, Event*) { cancelSelection(); };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        cancelListener, cancelLayer);

    return true;
}

void BattleScene::playReplayStep() {
    if (!replay_ || playingFeedback()) return;
    const auto& frame = replay_->frame();
    queueCoreFeedback(frame.battle.value(), frame.events);
}

void BattleScene::onEnter() {
    Scene::onEnter();
    scheduleUpdate();
    if (replay_) {
        applyCoreSnapshot(coreSnapshot_);
        return;
    }
    if (multiplayer_) {
        auto& network = ui::runtime::CoopNetworkRuntime::instance();
        // The chapter may have advanced while the map covered this scene.
        if (network.hasChapter()) {
            const auto phase = network.chapter().value("phase", std::string{});
            if (phase != "BATTLE" && phase != "INITIALIZING") {
                coreFinishPending_ = true;
                return;
            }
        }
        networkGateway_ = network.battleGateway();
        if (!networkGateway_) return;
        attachBattleHandlers();
        const auto& snapshot = network.latestBattleSnapshot();
        if (!snapshot.players.empty()) applyCoreSnapshot(snapshot);
    } else {
        attachBattleHandlers();
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (runtime.battleActive() && !playingFeedback()) applyCoreSnapshot(runtime.battleSnapshot());
    }
}

void BattleScene::onExit() {
    unscheduleUpdate();
    if (replay_) return Scene::onExit();
    if (!multiplayer_) {
        ui::runtime::AdventureRuntime::instance().detachBattleUi();
    } else {
        feedback_ = {};
        pendingCard_.clear();
        potionRequest_.clear();
        closePotionMenu();
        if (networkGateway_) networkGateway_->clearHandlers();
        networkGateway_.reset();
    }
    Scene::onExit();
}

void BattleScene::update(float dt) {
    if (!replay_) {
        if (multiplayer_) ui::runtime::CoopNetworkRuntime::instance().pump();
        else ui::runtime::AdventureRuntime::instance().pumpBattle();
    }
    feedback_.advance(dt,
        [this](const BattleEvent& event) { playCoreEventFeedback(event); },
        [this](const auto& players, const auto& enemies) { refreshCombatants(players, enemies); });

    if (replay_ || !coreFinishPending_ || coreSummaryHandled_ || playingFeedback()) return;
    if (!multiplayer_) {
        coreSummaryHandled_ = true;
        navigateAfterCoreBattle();
        return;
    }
    const auto& network = ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) return;
    const auto phase = network.chapter().value("phase", std::string{});
    if (phase == "BATTLE" || phase == "INITIALIZING") return;

    coreSummaryHandled_ = true;
    if (ui::leaveChapterRoom(this, phase, localPlayerIsHost_)) return;
    if (RewardScene::acceptsPhase(phase)) {
        ui::SceneNavigator::replace(RewardScene::createScene(true, localPlayerIsHost_));
    } else {
        ui::SceneNavigator::replace(AdventureMapScene::createScene(true, localPlayerIsHost_));
    }
}

void BattleScene::attachBattleHandlers() {
    auto update = [this](Revision, const BattleSnapshot& snapshot,
                         const std::vector<BattleEvent>& events, std::uint64_t) {
        queueCoreFeedback(snapshot, events);
    };
    auto result = [this](const CommandResponse& response) { handleCommandResult(response); };
    auto finish = [this](const BattleSummary& summary) { finishCoreBattle(summary); };
    if (multiplayer_) {
        networkGateway_->setUpdateHandler(update);
        networkGateway_->setResultHandler(result);
        networkGateway_->setFinishHandler(finish);
        networkGateway_->requestSnapshot();
    } else {
        ui::runtime::AdventureRuntime::instance().attachBattleUi(update, result, finish);
    }
}

void BattleScene::handleCommandResult(const CommandResponse& response) {
    if (!potionRequest_.empty() && (response.requestId == potionRequest_ || response.requestId.empty())) {
        potionRequest_.clear();
        if (!response.success) {
            const bool unsupported = response.errorCode == "UNKNOWN_MESSAGE_TYPE";
            toast_->show(unsupported ? "房主版本暂不支持战斗中使用或丢弃药水"
                                     : "药水操作失败，请确认背包和回合状态");
            if (!unsupported && networkGateway_) networkGateway_->requestSnapshot();
        }
        return;
    }
    if (response.success || coreFinishPending_) return;
    toast_->show(response.message.empty() ? "本次操作未生效" : response.message);
    pendingCard_.clear();
    applyCoreSnapshot(coreSnapshot_);
}

void BattleScene::applyCoreSnapshot(const BattleSnapshot& snapshot) {
    // A teammate can act between selecting a card and choosing its target.
    const bool keepSelection = multiplayer_ && !replay_ && !coreFinishPending_ &&
        !stateMachine_.selectedCardId().empty() && stateMachine_.canAcceptInput() &&
        snapshot.round == coreSnapshot_.round && localTurnActive(snapshot) &&
        std::equal(snapshot.selfHand.begin(), snapshot.selfHand.end(),
                   coreSnapshot_.selfHand.begin(), coreSnapshot_.selfHand.end(),
                   [](const CardInstance& a, const CardInstance& b) {
                       return a.instanceId == b.instanceId && a.definitionId == b.definitionId &&
                              a.playable == b.playable && a.currentCost == b.currentCost;
                   });
    if (&snapshot != &coreSnapshot_) coreSnapshot_ = snapshot;
    if (keepSelection) {
        for (auto& enemy : enemies_) {
            if (!canTarget(enemy.entityId)) enemy.highlight->setVisible(false);
        }
        refreshResourceUI();
        return;
    }
    if (auto* picker = getChildByName("discard-picker")) {
        picker->removeFromParent();
        cancelSelection();
    }
    coreEndTurnPending_ = false;
    corePotionPending_ = false;
    for (auto& enemy : enemies_) enemy.highlight->setVisible(false);
    const bool active = !coreFinishPending_ && localTurnActive(snapshot) && pendingCard_.empty();
    hand_->setTurnEnded(!active);
    if (endTurnButton_) endTurnButton_->setEnabled(active);
    if (coreFinishPending_) {
        stateMachine_.finish();
    } else if (!pendingCard_.empty()) {
        updateHint("等待房主确认出牌");
    } else if (!active) {
        stateMachine_.endTurn();
        updateHint(snapshot.phase == BattlePhase::Enemy ? "敌人行动中，等待下一回合。"
                                                       : "已结束回合，等待战斗状态更新。");
    } else {
        stateMachine_.reset();
        updateHint(
            "第 " + std::to_string(snapshot.round) +
            " 回合：选择手牌，攻击牌指定敌人，自身牌再次点击释放。");
    }
    rebuildCoreHand();
    refreshResourceUI();
}

void BattleScene::queueCoreFeedback(
    const BattleSnapshot& snapshot,
    const std::vector<BattleEvent>& events) {
    if (!pendingCard_.empty() &&
        (std::none_of(snapshot.selfHand.begin(), snapshot.selfHand.end(),
                      [&](const auto& card) { return card.instanceId == pendingCard_; }) ||
         std::any_of(events.begin(), events.end(), [&](const auto& event) {
             return event.type == "CARD_PLAYED" && event.actor == snapshot.selfPlayerId;
         }))) pendingCard_.clear();

    feedback_.push(snapshot, events);
    applyCoreSnapshot(snapshot);
}

void BattleScene::playCoreEventFeedback(const BattleEvent& event) {
    if (event.type == "TURN_STARTED") {
        toast_->show("第 " + std::to_string(event.amount) + " 回合开始");
        return;
    }
    if (event.type == "CARD_EXHAUSTED") {
        hand_->shatterCard();
        return;
    }
    if (event.type == "RELIC_TRIGGERED") {
        toast_->show("遗物触发");
        return;
    }

    const auto findEnemy = [&](EntityId id) -> EnemyDisplayState* {
        for (auto& enemy : enemies_)
            if (enemy.entityId == id) return &enemy;
        return nullptr;
    };
    auto* sourceEnemy = findEnemy(event.actor);
    if (event.type == "ENEMY_INTENT_CHANGED") {
        if (sourceEnemy) sourceEnemy->panel->refreshIntent(event.intent);
        return;
    }
    auto* targetEnemy = findEnemy(event.target);
    const auto player = players_.find(event.target);
    if (!targetEnemy && player == players_.end()) return;
    auto* panel = targetEnemy ? targetEnemy->panel : player->second;
    const auto position = panel->getPosition();

    if (event.type == "DAMAGE_DEALT") {
        std::string text;
        Color4B color = ui::danger();
        if (event.damageType == "POISON") {
            text = "中毒 -" + std::to_string(event.hpDamage);
            color = Color4B(128, 207, 70, 255);
        } else {
            text = "-" + std::to_string(event.hpDamage) + " HP";
            if (event.blockedDamage > 0) {
                text = "格挡 " +
                       std::to_string(event.blockedDamage) +
                       " · " + text;
            }
        }
        showFloatingText(
            this,
            position + Vec2(0.0f, 42.0f),
            text,
            color);
        if (sourceEnemy && event.damageType != "POISON") {
            sourceEnemy->panel->stopAllActions();
            sourceEnemy->panel->runAction(Sequence::create(
                MoveBy::create(0.12f, Vec2(-26.0f, -3.0f)),
                MoveBy::create(0.16f, Vec2(26.0f, 3.0f)),
                nullptr));
        }
        if (targetEnemy) {
            playAttackFeedback(panel);
        } else {
            panel->stopAllActions();
            panel->runAction(Sequence::create(
                TintTo::create(0.07f, 255, 105, 86),
                TintTo::create(0.12f, 255, 255, 255),
                MoveBy::create(0.04f, Vec2(13.0f, 0.0f)),
                MoveBy::create(0.05f, Vec2(-26.0f, 0.0f)),
                MoveBy::create(0.04f, Vec2(13.0f, 0.0f)),
                nullptr));
        }
        panel->refreshVitals(event.newHp, event.newBlock);
        return;
    }

    if (event.type == "STATUS_APPLIED" || event.type == "STATUS_CHANGED" ||
        event.type == "STATUS_REMOVED") {
        panel->applyStatusEvent(event);
        const bool applied = event.type == "STATUS_APPLIED";
        const bool hostile = applied && sourceEnemy && !targetEnemy;
        const bool buff = applied && event.actor == event.target;
        if (hostile || buff) {
            const Vec2 impact = position + Vec2(0, 35);
            if (hostile) launchDebuff(this, sourceEnemy->panel->getPosition() + Vec2(0, 52), impact);
            auto artwork = ui::AssetLibrary::statusArtwork(event.statusId);
            if (artwork.empty()) artwork = ui::AssetLibrary::uiArtwork(hostile ? "intent_debuff" : "intent_buff");
            showStatusPulse(this, impact, artwork, hostile);
        }
        const int change = applied ? event.amount : event.newValue - event.oldValue;
        if (change || event.type == "STATUS_REMOVED") {
            const auto value = event.type == "STATUS_REMOVED" ? std::string(" 消失") :
                (change > 0 ? " +" : " ") + std::to_string(change);
            showFloatingText(this, position + Vec2(0, (hostile || buff) ? 96.f : 58.f),
                statusDisplayName(event.statusId) + value,
                hostile ? Color4B(232, 179, 255, 255) : change > 0 ?
                    Color4B(236, 199, 96, 255) : Color4B(189, 186, 172, 255),
                hostile ? debuffTravel : 0.f);
        }
        return;
    }
    if (event.type == "BLOCK_REMOVED") {
        panel->refreshBlock(event.newBlock);
        return;
    }
    if (event.type == "BLOCK_GAINED" || event.type == "HP_HEALED") {
        const bool heal = event.type == "HP_HEALED";
        if (heal) panel->refreshHealth(event.newHp);
        else panel->refreshBlock(event.newBlock);
        showStatusPulse(this, position + Vec2(0, 35),
                        ui::AssetLibrary::uiArtwork(heal ? "intent_heal" : "intent_defend"));
        showFloatingText(this, position + Vec2(0, 96), "+" + std::to_string(event.amount) + (heal ? " HP" : " 格挡"),
                         heal ? Color4B(91, 195, 111, 255) : Color4B(92, 177, 220, 255));
        return;
    }
    if (event.type == "ENTITY_DIED" && targetEnemy) animateEnemyDeath(*targetEnemy);
}

bool BattleScene::canTarget(EntityId id) const {
    return std::any_of(coreSnapshot_.enemies.begin(), coreSnapshot_.enemies.end(),
        [id](const auto& enemy) { return enemy.id == id && enemy.alive; });
}

void BattleScene::rebuildCoreHand() {
    std::vector<ui::CardViewData> views;
    for (const auto& card : coreSnapshot_.selfHand) {
        if (card.instanceId == pendingCard_) continue;
        const auto definition =
            cardCatalog().find(card.definitionId);
        if (definition == cardCatalog().end()) {
            continue;
        }
        views.push_back(ui::battleCardData(definition->second, characterId_, card));
    }
    hand_->setCards(views);
    if (localPlayerDisplay_) localPlayerDisplay_->setHandCount(hand_->cardCount());
}

void BattleScene::submitCoreCard(
    const std::string& cardInstanceId,
    std::vector<EntityId> targetIds, std::vector<CardInstanceId> discards) {
    if (getChildByName("discard-picker") || stateMachine_.selectedCardId() != cardInstanceId) return;
    const auto& cards = coreSnapshot_.selfHand;
    const auto played = std::find_if(cards.begin(), cards.end(),
        [&](const auto& c) { return c.instanceId == cardInstanceId; });
    if (played == cards.end()) return;
    std::size_t required = 0;
    for (const auto& effect : cardCatalog().at(played->definitionId).effects)
        if (effect.type == EffectType::Discard) required += effect.amount;
    if (discards.size() < std::min(required, cards.size() - 1)) {
        std::vector<ui::CardViewData> options;
        for (const auto& c : cards) {
            if (c.instanceId == cardInstanceId ||
                std::find(discards.begin(), discards.end(), c.instanceId) != discards.end()) continue;
            const auto& def = cardCatalog().at(c.definitionId);
            auto view = ui::battleCardData(def, characterId_, c);
            view.requiresTarget = false;
            view.playable = true;
            options.push_back(std::move(view));
        }
        auto* panel = ui::CardGridPanel::create("选择要弃置的手牌", "点击一张手牌弃置，或关闭以取消出牌",
                                                ui::CardGridPanel::Mode::Discard);
        panel->setName("discard-picker");
        auto blocker = EventListenerTouchOneByOne::create();
        blocker->setSwallowTouches(true);
        blocker->onTouchBegan = [](Touch*, Event*) { return true; };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(blocker, panel);
        panel->setCards(options);
        panel->setCloseHandler([this, panel] { panel->removeFromParent(); cancelSelection(); });
        panel->setSelectionHandler([this, panel, cardInstanceId, targetIds, discards, options](std::size_t i) {
            if (i >= options.size()) return;
            auto selected = discards;
            selected.push_back(options[i].instanceId);
            const auto playedId = cardInstanceId;
            const auto targets = targetIds;
            panel->removeFromParent();
            submitCoreCard(playedId, targets, std::move(selected));
        });
        addChild(panel, 1000);
        return;
    }
    if (!stateMachine_.beginCommand()) {
        return;
    }
    std::string request;
    if (multiplayer_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        const auto revision =
            network.latestBattle().value(
                "revision", std::uint64_t{0});
        PlayCardCommand command{
            coreSnapshot_.selfPlayerId,
            coreSnapshot_.round,
            cardInstanceId,
            std::move(targetIds),
            std::move(discards),
            revision,
        };
        request = networkGateway_
                      ? networkGateway_->playCard(command)
                      : std::string{};
    } else {
        auto& runtime =
            ui::runtime::AdventureRuntime::instance();
        request = runtime.playCard(
            cardInstanceId, std::move(targetIds), std::move(discards));
    }
    if (request.empty()) {
        stateMachine_.commandRejected();
        toast_->show(
            multiplayer_
                ? "联机服务器未接受出牌请求"
                : "无法提交出牌请求");
        return;
    }
    pendingCard_ = cardInstanceId;
    hand_->removeCard(pendingCard_);
    if (localPlayerDisplay_) localPlayerDisplay_->setHandCount(hand_->cardCount());
    if (endTurnButton_) endTurnButton_->setEnabled(false);
    updateHint("");
}

void BattleScene::finishCoreBattle(const BattleSummary& summary) {
    closePotionMenu();
    battleResult_ = summary.result;
    coreFinishPending_ = true;
    coreSummaryHandled_ = false;
    stateMachine_.finish();
    hand_->setTurnEnded(true);
    if (endTurnButton_) {
        endTurnButton_->setEnabled(false);
    }
    if (summary.result == BattlePhase::Victory) {
        updateHint("战斗胜利，正在结算冒险进度。");
    } else if (summary.result == BattlePhase::Defeat) {
        updateHint("生命耗尽，冒险结束。");
    } else {
        updateHint("战斗已终止。");
    }
}

void BattleScene::navigateAfterCoreBattle() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const std::string phase = runtime.adventure().phase;
    const BattlePhase result = battleResult_;
    runAction(Sequence::create(
        DelayTime::create(0.8f),
        CallFunc::create([phase, result] {
            ui::runtime::AdventureRuntime::instance().stopBattle();
            if (result == BattlePhase::Victory &&
                phase != "VICTORY") {
                ui::SceneNavigator::replace(
                    RewardScene::createScene());
                return;
            }
            ui::SceneNavigator::replace(ResultScene::createScene(
                result == BattlePhase::Victory &&
                    phase == "VICTORY",
                false,
                true,
                phase == "VICTORY"));
        }),
        nullptr));
}

const CardDefinition* BattleScene::playableCard(const std::string& instanceId) const {
    if (corePotionPending_ || !potionRequest_.empty() || !stateMachine_.canAcceptInput()) return nullptr;
    const auto& hand = coreSnapshot_.selfHand;
    const auto card = std::find_if(hand.begin(), hand.end(),
        [&](const auto& item) { return item.instanceId == instanceId; });
    if (card == hand.end()) return nullptr;
    if (!card->playable) {
        toast_->show(card->unplayableReason.value_or("这张牌当前无法打出"));
        return nullptr;
    }
    const auto definition = cardCatalog().find(card->definitionId);
    if (definition != cardCatalog().end()) return &definition->second;
    toast_->show("核心返回了未知卡牌");
    return nullptr;
}

void BattleScene::selectCard(const std::string& cardInstanceId) {
    const auto* card = playableCard(cardInstanceId);
    if (!card) return;
    const bool requiresTarget = card->target == TargetType::SingleEnemy;
    if (!requiresTarget &&
        stateMachine_.state() == ui::BattleUiState::CardSelected &&
        stateMachine_.selectedCardId() == cardInstanceId) {
        submitCoreCard(cardInstanceId, {});
        return;
    }
    if (!stateMachine_.selectCard(
            cardInstanceId, requiresTarget, true)) {
        cancelSelection();
        return;
    }
    hand_->select(cardInstanceId);
    for (auto& enemy : enemies_)
        enemy.highlight->setVisible(requiresTarget && canTarget(enemy.entityId));
    if (requiresTarget) {
        updateHint("选择敌人目标，或把牌拖到敌人身上。");
    } else {
        updateHint(
            "再次点击「" + card->name +
            "」，或拖到自己身上释放。");
    }
}

void BattleScene::onCardDragged(
    const std::string& cardInstanceId,
    const Vec2& worldPosition) {
    const auto* card = playableCard(cardInstanceId);
    if (!card) return;
    const auto target = card->target;
    const auto play = [&](std::vector<EntityId> targets) {
        stateMachine_.reset();
        stateMachine_.selectCard(cardInstanceId, !targets.empty(), true);
        hand_->select(cardInstanceId);
        submitCoreCard(cardInstanceId, std::move(targets));
    };
    const bool aboveHand = worldPosition.y > Director::getInstance()->getVisibleOrigin().y + 350.f;
    if (target == TargetType::SingleEnemy || target == TargetType::AllEnemies) {
        for (const auto& enemy : enemies_) {
            if (!canTarget(enemy.entityId) || !hitsPanel(enemy.panel, worldPosition)) continue;
            if (target == TargetType::SingleEnemy) return play({enemy.entityId});
            return play({});
        }
        if (target == TargetType::AllEnemies && aboveHand) return play({});
    } else if (localPlayerDisplay_ && (aboveHand || hitsPanel(localPlayerDisplay_, worldPosition))) {
        return play({});
    }
    cancelSelection();
}

void BattleScene::chooseEnemyTarget(EntityId entityId) {
    if (!canTarget(entityId) || stateMachine_.state() != ui::BattleUiState::TargetSelecting) return;
    const std::string cardId = stateMachine_.selectedCardId();
    for (auto& enemy : enemies_) enemy.highlight->setVisible(false);
    submitCoreCard(cardId, {entityId});
}

void BattleScene::cancelSelection() {
    stateMachine_.cancelSelection();
    hand_->clearSelection();
    for (auto& enemy : enemies_) {
        enemy.highlight->setVisible(false);
    }
    updateHint("已取消选择。");
}

void BattleScene::refreshResourceUI() {
    const auto& snapshot = coreSnapshot_;
    for (const auto& player : snapshot.players) {
        if (player.id != snapshot.selfPlayerId) continue;
        energyOrb_->setEnergy(player.energy, player.maxEnergy);
        energyOrb_->setHighlighted(player.energy == 0);
        drawPile_->setCount(static_cast<int>(player.drawCount));
        discardPile_->setCount(static_cast<int>(player.discardCount));
        hand_->setEnergyAvailable(player.energy);
    }

    hud_->refresh(replay_ ? ui::replayHud(*replay_, {}, {}, &snapshot) : ui::battleHud(multiplayer_, snapshot));
    if (!playingFeedback()) refreshCombatants(snapshot.players, snapshot.enemies);
    if (pileOverlay_ && (pileTitle_ == "抽牌堆" || pileTitle_ == "弃牌堆")) {
        const auto title = pileTitle_;
        showPileOverlay(title);
    }
}

void BattleScene::refreshCombatants(const std::vector<PlayerView>& players,
                                    const std::vector<EnemyView>& enemies) {
    for (const auto& player : players) {
        const auto found = players_.find(player.id);
        if (found != players_.end()) found->second->refresh(player);
    }
    for (auto& display : enemies_) {
        const auto enemy = std::find_if(enemies.begin(), enemies.end(),
            [&](const EnemyView& item) { return item.id == display.entityId; });
        if (enemy == enemies.end()) continue;
        display.panel->refresh(*enemy);
        display.panel->setVisible(enemy->alive);
    }
}

void BattleScene::playAttackFeedback(ui::CombatantDisplay* enemyDisplay) {
    if (!enemyDisplay) {
        return;
    }
    auto slash = DrawNode::create();
    slash->drawLine(
        Vec2(-50.0f, 55.0f),
        Vec2(50.0f, -55.0f),
        ui::toColor4F(ui::danger()));
    slash->drawLine(
        Vec2(-38.0f, 62.0f),
        Vec2(62.0f, -42.0f),
        ui::toColor4F(ui::accent()));
    slash->setPosition(enemyDisplay->getPosition());
    addChild(slash, 7);
    slash->runAction(Sequence::create(
        FadeOut::create(0.22f),
        RemoveSelf::create(),
        nullptr));

    enemyDisplay->runAction(Sequence::create(
        MoveBy::create(0.04f, Vec2(12.0f, 0.0f)),
        MoveBy::create(0.04f, Vec2(-24.0f, 0.0f)),
        MoveBy::create(0.04f, Vec2(12.0f, 0.0f)),
        nullptr));
}

void BattleScene::animateEnemyDeath(EnemyDisplayState& enemy) {
    if (enemy.deathAnimated || !enemy.panel) {
        return;
    }
    enemy.deathAnimated = true;
    enemy.highlight->setVisible(false);

    auto burst = DrawNode::create();
    for (int index = 0; index < 12; ++index) {
        const float angle =
            CC_DEGREES_TO_RADIANS(static_cast<float>(index) * 30.0f);
        const float inner = 25.0f + static_cast<float>(index % 3) * 7.0f;
        const float outer = 54.0f + static_cast<float>(index % 4) * 9.0f;
        burst->drawLine(
            Vec2(std::cos(angle) * inner, std::sin(angle) * inner),
            Vec2(std::cos(angle) * outer, std::sin(angle) * outer),
            ui::toColor4F(
                index % 2 == 0 ? ui::accent() : ui::danger()));
    }
    burst->setPosition(enemy.panel->getPosition() + Vec2(0.0f, 15.0f));
    addChild(burst, 8);
    burst->runAction(Sequence::create(
        Spawn::create(
            ScaleTo::create(0.38f, 1.8f),
            FadeOut::create(0.38f),
            RotateBy::create(0.38f, 36.0f),
            nullptr),
        RemoveSelf::create(),
        nullptr));

    enemy.panel->stopAllActions();
    enemy.panel->setVisible(true);
    enemy.panel->setOpacity(255);
    enemy.panel->setColor(Color3B::WHITE);
    enemy.panel->runAction(Sequence::create(
        Spawn::create(
            MoveBy::create(0.42f, Vec2(0.0f, -20.0f)),
            ScaleTo::create(0.42f, 0.84f),
            FadeTo::create(0.42f, 0),
            nullptr),
        Hide::create(),
        nullptr));
    showFloatingText(
        this,
        enemy.panel->getPosition() + Vec2(0.0f, -38.0f),
        "击败",
        ui::accent());
}

void BattleScene::showPileOverlay(const std::string& title) {
    closePileOverlay();
    pileTitle_ = title;
    std::vector<ui::CardViewData> pileCards;
    if (title == "抽牌堆" || title == "弃牌堆") {
        const auto& cards = title == "抽牌堆" ? coreSnapshot_.selfDrawPile : coreSnapshot_.selfDiscardPile;
        const auto* self = localPlayer(coreSnapshot_);
        for (const auto& instance : cards) {
            const auto definition = cardCatalog().find(instance.definitionId);
            if (definition == cardCatalog().end()) continue;
            auto view = ui::battleCardData(definition->second, characterId_, instance);
            view.playable = true;
            pileCards.push_back(std::move(view));
        }
        std::string summary = cards.empty() ? "牌堆为空" : "浏览模式 · 点击卡牌查看详情";
        if (self) {
            summary = "手牌 " + std::to_string(self->handCount) +
                " · 抽牌堆 " + std::to_string(self->drawCount) +
                " · 弃牌堆 " + std::to_string(self->discardCount) +
                " · 已消耗 " + std::to_string(self->exhaustCount) +
                " · 能力区 " + std::to_string(self->powerCount) +
                " · 合计 " + std::to_string(self->handCount + self->drawCount +
                    self->discardCount + self->exhaustCount + self->powerCount);
        }
        auto panel = ui::CardGridPanel::create(
            title + " · " + std::to_string(cards.size()) + " 张",
            summary,
            ui::CardGridPanel::Mode::Browse);
        if (!panel) return;
        panel->setCards(pileCards);
        if (replay_) return ReplayScene::showCards(this, panel);
        panel->setCloseHandler([this] { closePileOverlay(); });
        pileOverlay_ = panel;
        addChild(pileOverlay_, 20);
        return;
    }
    if (replay_) return;
    auto* panel = ui::deckBrowser(multiplayer_, "浏览模式 · 点击卡牌查看详情");
    if (!panel) return;
    panel->setCloseHandler([this] { closePileOverlay(); });
    pileOverlay_ = panel;
    addChild(pileOverlay_, 20);
}

void BattleScene::closePileOverlay() {
    pileTitle_.clear();
    if (pileOverlay_) {
        pileOverlay_->removeFromParent();
        pileOverlay_ = nullptr;
    }
}

bool BattleScene::canUsePotion(std::size_t index) const {
    if ((multiplayer_ && !networkGateway_) || corePotionPending_ ||
        !potionRequest_.empty() || pileOverlay_ || getChildByName("discard-picker") ||
        coreEndTurnPending_ || coreFinishPending_ || playingFeedback() ||
        !stateMachine_.canAcceptInput() || index >= coreSnapshot_.selfPotions.size()) return false;
    return localTurnActive(coreSnapshot_);
}

void BattleScene::closePotionMenu() {
    if (potionMenu_) {
        potionMenu_->removeFromParent();
        potionMenu_ = nullptr;
    }
}

void BattleScene::showPotionMenu(std::size_t index) {
    if (potionMenu_ || pileOverlay_) return;
    if (!canUsePotion(index)) {
        toast_->show("请在自己的行动阶段操作药水");
        return;
    }
    cancelSelection();
    const auto id = coreSnapshot_.selfPotions[index];
    const auto round = coreSnapshot_.round;
    const auto submit = [this, index, id, round](bool discard) {
        closePotionMenu();
        if (!canUsePotion(index) || coreSnapshot_.round != round ||
            coreSnapshot_.selfPotions[index] != id) {
            toast_->show("战斗状态已变化，请重新选择药水");
            return;
        }
        if (multiplayer_) {
            const auto& network = ui::runtime::CoopNetworkRuntime::instance();
            potionRequest_ = networkGateway_->usePotion({
                coreSnapshot_.selfPlayerId, round, index,
                network.latestBattle().value("revision", Revision{}), discard});
            if (potionRequest_.empty()) toast_->show("无法发送药水操作");
        } else {
            corePotionPending_ = !ui::runtime::AdventureRuntime::instance().usePotion(index, discard).empty();
            if (!corePotionPending_) toast_->show("无法使用或丢弃药水");
        }
    };

    auto director = Director::getInstance();
    const Size size = director->getVisibleSize();
    const Vec2 center(size.width / 2, size.height / 2);
    potionMenu_ = Node::create();
    potionMenu_->setPosition(director->getVisibleOrigin());
    addChild(potionMenu_, 120);
    potionMenu_->addChild(LayerColor::create(Color4B(0, 0, 0, 150), size.width, size.height));
    potionMenu_->addChild(ui::makeInputBlocker(size), 1);
    auto panel = ui::makePanel(Size(540, 232), Color4B(24, 32, 32, 255),
                               Color4B(196, 159, 92, 255));
    panel->setPosition(center);
    potionMenu_->addChild(panel, 2);
    const auto found = gameplayData().potions.find(id);
    const bool known = found != gameplayData().potions.end();
    auto name = ui::makeLabel(known ? found->second.name : id, 28, Color4B(230, 192, 112, 255));
    name->setPosition(Vec2(0, 72));
    panel->addChild(name);
    auto description = ui::makeLabel(known ? found->second.description : "", 19,
                                     Color4B(241, 232, 211, 255), Size(490, 74));
    description->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    description->setPosition(Vec2(0, 9));
    panel->addChild(description);
    panel->addChild(ui::makeRectangleButton("使用", Vec2(-165, -65),
        [submit] { submit(false); }, Size(140, 54)));
    panel->addChild(ui::makeRectangleButton("丢弃", Vec2(0, -65),
        [submit] { submit(true); }, Size(140, 54)));
    panel->addChild(ui::makeRectangleButton("取消", Vec2(165, -65),
        [this] { closePotionMenu(); }, Size(140, 54)));
}

void BattleScene::endTurn() {
    if (!localTurnActive(coreSnapshot_) || coreEndTurnPending_ ||
        !stateMachine_.canAcceptInput() || getChildByName("discard-picker")) return;
    if (corePotionPending_ || !potionRequest_.empty()) return;
    stateMachine_.reset();
    hand_->clearSelection();
    for (auto& enemy : enemies_) {
        enemy.highlight->setVisible(false);
    }

    std::string request;
    if (multiplayer_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        EndTurnCommand command{
            coreSnapshot_.selfPlayerId,
            coreSnapshot_.round,
            network.latestBattle().value(
                "revision", std::uint64_t{0}),
        };
        request = networkGateway_
                      ? networkGateway_->endTurn(command)
                      : std::string{};
    } else {
        request =
            ui::runtime::AdventureRuntime::instance()
                .endTurn();
    }
    if (request.empty()) {
        toast_->show(
            multiplayer_
                ? "联机服务器未接受结束回合请求"
                : "无法提交结束回合请求");
        return;
    }
    coreEndTurnPending_ = true;
    stateMachine_.endTurn();
    hand_->setTurnEnded(true);
    if (endTurnButton_) {
        endTurnButton_->setEnabled(false);
    }
    updateHint(
        multiplayer_
            ? "已结束回合，等待联机服务器返回行动结果。"
            : "已结束回合，等待核心返回敌人行动结果。");
}

void BattleScene::updateHint(const std::string& text) {
    if (hintLabel_) {
        hintLabel_->setString(text);
    }
}

void BattleScene::returnToMap() {
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(multiplayer_, localPlayerIsHost_, "返回战斗"));
}

}  // namespace frontend
