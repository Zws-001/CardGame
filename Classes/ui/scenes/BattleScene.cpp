#include "ui/scenes/BattleScene.h"
#include "ui/scenes/ReplayScene.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <utility>

#include "ui/SceneNavigator.h"
#include "ui/AdventurePresentation.h"
#include "ui/CardPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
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

std::vector<ui::CardViewData> cardViews(const std::vector<CardInstance>& cards,
                                        const std::string& character, const std::string& skip = {}) {
    std::vector<ui::CardViewData> result;
    result.reserve(cards.size());
    for (const auto& card : cards) {
        if (card.instanceId == skip) continue;
        const auto it = cardCatalog().find(card.definitionId);
        if (it != cardCatalog().end()) result.push_back(ui::battleCardData(it->second, character, card));
    }
    return result;
}

}  // namespace

Scene* BattleScene::createScene(bool multiplayer, bool localPlayerIsHost) {
    return ui::makeNode(&BattleScene::initWithOptions, multiplayer, localPlayerIsHost, nullptr);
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
    } else {
        if (multiplayer_) session_ = &ui::runtime::CoopNetworkRuntime::instance();
        else {
            auto& solo = ui::runtime::AdventureRuntime::instance();
            if (!solo.battleActive()) return false;
            session_ = &solo;
        }
        coreSnapshot_ = session_->battleSnapshot();
        if (coreSnapshot_.players.empty()) return false;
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

    const Size visible = ui::layoutBounds().size;
    const Vec2 origin = ui::layoutBounds().origin;
    const float centerX = origin.x + visible.width * 0.5f;
    const float top = origin.y + visible.height;
    const float stageOffset = std::max(0.f, visible.height - 1000.f) * .5f;
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    const std::string sceneId = boss ? "signal_summit" :
        hasEnemy("furnace-sentinel-101") ? "signal_forge" : "relay_hall";
    ui::addSceneBackground(this, sceneId);

    for (std::size_t index = 0; index < snapshotEnemies.size(); ++index) {
        const auto& source = snapshotEnemies[index];
        auto* panel = ui::CombatantDisplay::createEnemy(source, boss);
        combatants_[source.id] = panel;
        const float offset = (float(index) - .5f * (snapshotEnemies.size() - 1)) * 272.f;
        panel->setPosition(origin + Vec2(visible.width * .71f + offset, stageOffset + 515.f));
        addChild(panel, 2);
        if (replay_) continue;

        auto* listener = EventListenerTouchOneByOne::create();
        listener->setSwallowTouches(true);
        listener->onTouchBegan = [this, panel](Touch* touch, Event*) {
            return stateMachine_.state() == ui::BattleUiState::TargetSelecting &&
                   hitsPanel(panel, touch->getLocation());
        };
        listener->onTouchEnded = [this, id = source.id](Touch* touch, Event*) {
            if (hitsPanel(combatant(id), touch->getLocation())) chooseEnemyTarget(id);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, panel);
    }

    const auto& players = coreSnapshot_.players;
    for (std::size_t i = 0; i < players.size(); ++i) {
        const auto& player = players[i];
        const bool local = player.id == coreSnapshot_.selfPlayerId;
        auto* panel = ui::CombatantDisplay::createPlayer(player, local);
        combatants_[player.id] = panel;
        panel->setPosition(origin + (players.size() == 2 ? Vec2(visible.width * .1825f, stageOffset + (i ? 395.f : 675.f))
                                                        : Vec2(visible.width * .1875f, stageOffset + 515.f)));
        if (multiplayer_) panel->setScale(.78f);
        if (local) localPlayerDisplay_ = panel;
        addChild(panel, 2);
    }

    hud_ = ui::attachRoomHud(this, hudData, localPlayerIsHost_, "战斗", 20);
    if (!replay_) hud_->setPotionHandler([this](std::size_t index) { showPotionMenu(index); });

    const auto makePile = [&](Pile pile, float x) {
        auto* view = ui::PileView::create(pile == Pile::Draw ? "抽牌堆" : "弃牌堆", 0, characterId_);
        view->setPosition(origin + Vec2(x, 145));
        view->setClickHandler([this, pile] { showPileOverlay(pile); });
        addChild(view, replay_ ? ReplayScene::Piles : 3);
        return view;
    };
    drawPile_ = makePile(Pile::Draw, 104);
    discardPile_ = makePile(Pile::Discard, visible.width - 104);

    energyOrb_ = ui::EnergyOrb::create();
    energyOrb_->setPosition(Vec2(origin.x + 138.0f, origin.y + 282.0f));
    addChild(energyOrb_, 3);

    hand_ = ui::HandView::create();
    hand_->setPosition(Vec2(centerX, origin.y + 170.0f));
    addChild(hand_, 4);
    toast_ = ui::ToastView::create();
    toast_->setPosition(Vec2(centerX, origin.y + (replay_ ? 326.f : 74.f)));
    addChild(toast_, 8);
    if (replay_) return true;

    ui::bindBack(this, [this] {
        if (stateMachine_.state() == ui::BattleUiState::TargetSelecting ||
            stateMachine_.state() == ui::BattleUiState::CardSelected) cancelSelection();
    });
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
    ui::addMenu(this, 6, endTurnButton_);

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
    }
    session_->attachBattleUi(
        [this](Revision, const BattleSnapshot& state, const auto& events, std::uint64_t) {
            queueCoreFeedback(state, events);
        },
        [this](const CommandResponse& response) {
            if (coreFinishPending_ || session_->busy()) return;
            if (!response.success) {
                toast_->show(response.errorCode == "UNKNOWN_MESSAGE_TYPE" ? "房主版本暂不支持此操作" :
                             response.message.empty() ? "本次操作未生效" : response.message);
                if (multiplayer_) session_->requestBattleSnapshot();
            }
            applyCoreSnapshot(session_->battleSnapshot());
        },
        [this](const BattleSummary& summary) { finishCoreBattle(summary); });
    if (multiplayer_) session_->requestBattleSnapshot();
    if (!playingFeedback()) applyCoreSnapshot(session_->battleSnapshot());
}

void BattleScene::onExit() {
    unscheduleUpdate();
    if (session_) session_->detachBattleUi();
    if (multiplayer_ && !replay_) {
        feedback_ = {};
        closePotionMenu();
    }
    Scene::onExit();
}

void BattleScene::update(float dt) {
    if (!replay_) {
        if (multiplayer_) {
            if (!ui::pumpCoopScene(this)) return;
        }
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

void BattleScene::applyCoreSnapshot(const BattleSnapshot& snapshot) {
    // A teammate can act between selecting a card and choosing its target.
    const bool pending = session_ && session_->busy();
    const bool keepSelection = multiplayer_ && !replay_ && !pending && !coreFinishPending_ &&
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
        highlightTargets(stateMachine_.state() == ui::BattleUiState::TargetSelecting);
        refreshResourceUI();
        return;
    }
    if (auto* picker = getChildByName("discard-picker")) {
        picker->removeFromParent();
        cancelSelection();
    }
    highlightTargets(false);
    const bool active = !coreFinishPending_ && localTurnActive(snapshot) && !pending;
    hand_->setTurnEnded(!active);
    if (endTurnButton_) endTurnButton_->setEnabled(active);
    if (coreFinishPending_) {
        stateMachine_.finish();
    } else if (pending) {
        updateHint("等待操作确认");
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
    hand_->setCards(cardViews(snapshot.selfHand, characterId_, pending ? session_->pendingCard() : ""));
    if (localPlayerDisplay_) localPlayerDisplay_->setHandCount(hand_->cardCount());
    refreshResourceUI();
}

void BattleScene::queueCoreFeedback(
    const BattleSnapshot& snapshot,
    const std::vector<BattleEvent>& events) {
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

    auto* source = combatant(event.actor);
    if (event.type == "ENEMY_INTENT_CHANGED") {
        if (source) source->refreshIntent(event.intent);
    } else if (auto* target = combatant(event.target)) {
        target->playEvent(event, source);
    }
}

ui::CombatantDisplay* BattleScene::combatant(EntityId id) const {
    const auto found = combatants_.find(id);
    return found == combatants_.end() ? nullptr : found->second;
}

void BattleScene::highlightTargets(bool enabled) {
    for (const auto& enemy : coreSnapshot_.enemies)
        if (auto* panel = combatant(enemy.id)) panel->setTargeted(enabled && enemy.alive);
}

bool BattleScene::canTarget(EntityId id) const {
    return std::any_of(coreSnapshot_.enemies.begin(), coreSnapshot_.enemies.end(),
        [id](const auto& enemy) { return enemy.id == id && enemy.alive; });
}

void BattleScene::submitCoreCard(
    const std::string& cardInstanceId,
    std::vector<EntityId> targetIds, std::vector<CardInstanceId> discards) {
    if (!canAct() || stateMachine_.selectedCardId() != cardInstanceId) return;
    const auto& cards = coreSnapshot_.selfHand;
    const auto played = std::find_if(cards.begin(), cards.end(),
        [&](const auto& c) { return c.instanceId == cardInstanceId; });
    if (played == cards.end()) return;
    std::size_t required = 0;
    for (const auto& effect : cardCatalog().at(played->definitionId).effects)
        if (effect.type == EffectType::Discard) required += effect.amount;
    if (discards.size() < std::min(required, cards.size() - 1)) {
        auto options = cardViews(cards, characterId_, cardInstanceId);
        options.erase(std::remove_if(options.begin(), options.end(), [&](const auto& c) {
            return std::find(discards.begin(), discards.end(), c.instanceId) != discards.end();
        }), options.end());
        for (auto& option : options) option.playable = true;
        auto* panel = ui::CardGridPanel::create("选择要弃置的手牌", "点击一张手牌弃置，或关闭以取消出牌",
                                                ui::CardGridPanel::Mode::Discard);
        panel->setName("discard-picker");
        panel->setCards(options);
        panel->setCloseHandler([this, panel] { panel->removeFromParent(); cancelSelection(); });
        panel->setSelectionHandler([this, panel, cardInstanceId, targetIds, discards](std::size_t i) mutable {
            discards.push_back(panel->cardId(i));
            panel->removeFromParent();
            submitCoreCard(cardInstanceId, std::move(targetIds), std::move(discards));
        });
        addChild(panel, 1000);
        return;
    }
    if (!stateMachine_.beginCommand()) return;
    if (session_->playCard(cardInstanceId, std::move(targetIds), std::move(discards)).empty()) {
        stateMachine_.commandRejected();
        cancelSelection();
        toast_->show("无法提交出牌请求");
        return;
    }
    hand_->removeCard(cardInstanceId);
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

bool BattleScene::canAct() const {
    return session_ && !session_->busy() && !coreFinishPending_ && localTurnActive(coreSnapshot_) &&
        stateMachine_.canAcceptInput() && !pileOverlay_ && !potionMenu_ &&
        !getChildByName("deck-browser") && !getChildByName("discard-picker") && !hud_->settingsOpen();
}

const CardDefinition* BattleScene::playableCard(const std::string& instanceId) const {
    if (!canAct()) return nullptr;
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
    highlightTargets(requiresTarget);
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
    const auto bounds = ui::layoutBounds();
    if (hand_->inReturnZone(worldPosition) || !bounds.containsPoint(worldPosition) ||
        worldPosition.y >= bounds.getMaxY() - 78.f) return cancelSelection();
    if (target != TargetType::SingleEnemy) return play({});
    for (const auto& enemy : coreSnapshot_.enemies)
        if (enemy.alive && hitsPanel(combatant(enemy.id), worldPosition)) return play({enemy.id});
    cancelSelection();
}

void BattleScene::chooseEnemyTarget(EntityId entityId) {
    if (!canAct() || !canTarget(entityId) || stateMachine_.state() != ui::BattleUiState::TargetSelecting) return;
    const std::string cardId = stateMachine_.selectedCardId();
    highlightTargets(false);
    submitCoreCard(cardId, {entityId});
}

void BattleScene::cancelSelection() {
    stateMachine_.cancelSelection();
    hand_->clearSelection();
    highlightTargets(false);
    updateHint("已取消选择。");
}

void BattleScene::refreshResourceUI() {
    const auto& snapshot = coreSnapshot_;
    if (const auto* player = localPlayer(snapshot)) {
        energyOrb_->setEnergy(player->energy, player->maxEnergy);
        drawPile_->setCount(static_cast<int>(player->drawCount));
        discardPile_->setCount(static_cast<int>(player->discardCount));
        hand_->setEnergyAvailable(player->energy);
    }

    hud_->refresh(replay_ ? ui::replayHud(*replay_, {}, {}, &snapshot) : ui::battleHud(multiplayer_, snapshot));
    if (!playingFeedback()) refreshCombatants(snapshot.players, snapshot.enemies);
    if (pileOverlay_) refreshPile();
}

void BattleScene::refreshCombatants(const std::vector<PlayerView>& players,
                                    const std::vector<EnemyView>& enemies) {
    for (const auto& player : players)
        if (auto* panel = combatant(player.id)) panel->refresh(player);
    for (const auto& enemy : enemies) {
        if (auto* panel = combatant(enemy.id)) {
            panel->refresh(enemy);
            panel->setVisible(enemy.alive);
        }
    }
}

void BattleScene::showPileOverlay(Pile pile) {
    if (pileOverlay_) return;
    pile_ = pile;
    pileOverlay_ = ui::CardGridPanel::create("", "", ui::CardGridPanel::Mode::Browse);
    if (!pileOverlay_) return;
    refreshPile();
    if (replay_) {
        ReplayScene::showCards(this, std::exchange(pileOverlay_, nullptr));
        return;
    }
    pileOverlay_->setCloseHandler([this] {
        std::exchange(pileOverlay_, nullptr)->removeFromParent();
    });
    addChild(pileOverlay_, 20, "pile-browser");
}

void BattleScene::refreshPile() {
    const bool draw = pile_ == Pile::Draw;
    const auto& cards = draw ? coreSnapshot_.selfDrawPile : coreSnapshot_.selfDiscardPile;
    std::string summary;
    if (const auto* self = localPlayer(coreSnapshot_)) {
        summary = "手牌 " + std::to_string(self->handCount) +
            " · 抽牌堆 " + std::to_string(self->drawCount) +
            " · 弃牌堆 " + std::to_string(self->discardCount) +
            " · 已消耗 " + std::to_string(self->exhaustCount) +
            " · 能力区 " + std::to_string(self->powerCount) +
            " · 合计 " + std::to_string(self->handCount + self->drawCount +
                self->discardCount + self->exhaustCount + self->powerCount);
    }
    pileOverlay_->refreshBrowse((draw ? "抽牌堆 · " : "弃牌堆 · ") + std::to_string(cards.size()) + " 张",
                                summary, cardViews(cards, characterId_));
}

bool BattleScene::canUsePotion(std::size_t index) const {
    return canAct() && !playingFeedback() && index < coreSnapshot_.selfPotions.size();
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
        if (session_->usePotion(index, discard).empty()) toast_->show("无法使用或丢弃药水");
        else endTurnButton_->setEnabled(false);
    };

    const Size size = ui::layoutBounds().size;
    const Vec2 center(size.width / 2, size.height / 2);
    potionMenu_ = Node::create();
    potionMenu_->setPosition(ui::layoutBounds().origin);
    addChild(potionMenu_, 120);
    potionMenu_->addChild(LayerColor::create(Color4B(0, 0, 0, 150), size.width, size.height));
    potionMenu_->addChild(ui::makeInputBlocker(size), 1);
    auto panel = ui::makePanel(Size(540, 232), Color4B(24, 32, 32, 255),
                               Color4B(196, 159, 92, 255));
    panel->setPosition(center);
    potionMenu_->addChild(panel, 2);
    ui::bindBack(panel, [this] { closePotionMenu(); });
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
    if (!canAct()) return;
    if (session_->endTurn().empty()) {
        toast_->show("无法提交结束回合请求");
        return;
    }
    stateMachine_.endTurn();
    highlightTargets(false);
    hand_->setTurnEnded(true);
    endTurnButton_->setEnabled(false);
    updateHint(multiplayer_ ? "已结束回合，等待房主确认。" : "已结束回合，等待敌人行动。");
}

void BattleScene::updateHint(const std::string& text) {
    if (hintLabel_) {
        hintLabel_->setString(text);
    }
}

}  // namespace frontend
