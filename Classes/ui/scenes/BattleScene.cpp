#include "ui/scenes/BattleScene.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <cstdlib>

#include "ui/SceneNavigator.h"
#include "ui/BattleRoomInfo.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/AdventureSession.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/DemoData.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/MultiplayerScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/scenes/RewardScene.h"
#include "ui/widgets/EnergyOrb.h"
#include "ui/widgets/CardGridPanel.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/EnemyDisplay.h"
#include "ui/widgets/HandView.h"
#include "ui/widgets/PileView.h"
#include "ui/widgets/PlayerDisplay.h"
#include "ui/widgets/ToastView.h"

USING_NS_CC;

namespace frontend {
namespace {

int demoDamage(const std::string& instanceId) {
    if (instanceId.find("neutralize") != std::string::npos) {
        return 3;
    }
    if (instanceId.find("silent-strike") != std::string::npos) {
        return 6;
    }
    return 8;
}

std::string relicAssetId(const std::string& relicName) {
    if (relicName == "燃烧之血") {
        return "burning_blood";
    }
    if (relicName == "蛇之戒指") {
        return "ring_of_the_snake";
    }
    if (relicName == "锚") {
        return "anchor";
    }
    if (relicName == "灯笼") {
        return "lantern";
    }
    return relicName;
}

std::string addStatusStacks(
    const std::string& status,
    const std::string& statusName,
    int stacks) {
    std::vector<std::pair<std::string, int>> entries;
    std::size_t start = 0;
    while (start < status.size()) {
        const std::size_t end = status.find(';', start);
        const std::string token =
            status.substr(start, end == std::string::npos
                                      ? std::string::npos
                                      : end - start);
        const std::size_t separator = token.find(':');
        if (separator != std::string::npos) {
            entries.emplace_back(
                token.substr(0, separator),
                std::max(0, std::atoi(token.c_str() + separator + 1)));
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    bool updated = false;
    for (auto& entry : entries) {
        if (entry.first == statusName) {
            entry.second += stacks;
            updated = true;
            break;
        }
    }
    if (!updated) {
        entries.emplace_back(statusName, stacks);
    }

    std::string result;
    for (const auto& entry : entries) {
        if (entry.second <= 0) {
            continue;
        }
        if (!result.empty()) {
            result += ";";
        }
        result += entry.first + ":" + std::to_string(entry.second);
    }
    return result;
}

void showFloatingText(
    Scene* scene,
    const Vec2& position,
    const std::string& text,
    const Color4B& color) {
    auto label = ui::makeLabel(text, 28.0f, color);
    label->setPosition(position);
    scene->addChild(label, 9);
    label->runAction(Sequence::create(
        Spawn::create(
            MoveBy::create(0.55f, Vec2(0.0f, 55.0f)),
            FadeOut::create(0.55f),
            nullptr),
        RemoveSelf::create(),
        nullptr));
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

Scene* BattleScene::createScene(
    bool boss,
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) BattleScene();
    if (scene &&
        scene->initWithOptions(boss, multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool BattleScene::initWithOptions(
    bool boss,
    bool multiplayer,
    bool localPlayerIsHost) {
    if (!Scene::init()) {
        return false;
    }
    boss_ = boss;
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const float centerX = origin.x + visible.width * 0.5f;
    const float top = origin.y + visible.height;
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    const auto& session = ui::demo::AdventureSession::instance();
    const bool silent = session.characterId() == "silent";

    const std::string sceneId = boss_ ? "ceremonial_beast_boss" : "overgrowth";
    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground(sceneId));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(centerX, origin.y + visible.height * 0.5f);
        background->setOpacity(215);
        addChild(background, -5);
    }

    auto vignette = DrawNode::create();
    vignette->drawSolidRect(
        Vec2(origin.x, origin.y),
        Vec2(origin.x + 120.0f, origin.y + visible.height),
        ui::toColor4F(Color4B(11, 20, 20, 45)));
    vignette->drawSolidRect(
        Vec2(origin.x + visible.width - 120.0f, origin.y),
        Vec2(origin.x + visible.width, origin.y + visible.height),
        ui::toColor4F(Color4B(11, 20, 20, 45)));
    vignette->drawSolidRect(
        Vec2(origin.x, origin.y),
        Vec2(origin.x + visible.width, origin.y + 145.0f),
        ui::toColor4F(Color4B(12, 19, 18, 70)));
    addChild(vignette, -4);

    auto handShade = DrawNode::create();
    handShade->drawSolidRect(
        Vec2(origin.x, origin.y),
        Vec2(origin.x + visible.width, origin.y + 315.0f),
        ui::toColor4F(Color4B(19, 26, 25, 82)));
    addChild(handShade, 0);

    const std::vector<Vec2> enemyPositions = boss_
        ? std::vector<Vec2>{Vec2(origin.x + 1160.0f, origin.y + 510.0f)}
        : std::vector<Vec2>{
              Vec2(origin.x + 1050.0f, origin.y + 515.0f),
              Vec2(origin.x + 1365.0f, origin.y + 500.0f)};
    const std::vector<std::string> enemyIds =
        boss_ ? std::vector<std::string>{"boss-guardian"}
               : std::vector<std::string>{"enemy-cultist", "enemy-louse"};
    const std::vector<std::string> enemyNames =
        boss_ ? std::vector<std::string>{"仪式兽"}
               : std::vector<std::string>{"蛙骑士", "伯多尼斯"};
    const std::vector<std::string> enemyArtIds =
        boss_ ? std::vector<std::string>{"ceremonial_beast"}
               : std::vector<std::string>{"frog_knight", "byrdonis"};
    const std::vector<int> enemyHp = boss_ ? std::vector<int>{80}
                                          : std::vector<int>{42, 15};
    const std::vector<int> enemyMaxHp = boss_ ? std::vector<int>{80}
                                              : std::vector<int>{50, 20};
    const std::vector<std::string> enemyIntents =
        boss_ ? std::vector<std::string>{"攻击 20"}
               : std::vector<std::string>{
                     "攻击 8",
                     "攻击 3×2;削弱 1"};

    for (std::size_t index = 0; index < enemyIds.size(); ++index) {
        EnemyDemoState enemy;
        enemy.entityId = enemyIds[index];
        enemy.monsterId = enemyArtIds[index];
        enemy.name = enemyNames[index];
        enemy.hp = enemyHp[index];
        enemy.maxHp = enemyMaxHp[index];
        enemy.intent = enemyIntents[index];
        enemy.status =
            index == 0 ? "易伤:2;虚弱:1" : "中毒:4";
        enemy.panel = ui::EnemyDisplay::create({
            enemyArtIds[index],
            enemy.name,
            enemy.hp,
            enemy.maxHp,
            0,
            enemy.intent,
            enemy.status,
            boss_,
        });
        enemy.panel->setPosition(enemyPositions[index]);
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
        listener->onTouchBegan = [this, panel = enemy.panel](Touch* touch, Event*) {
            if (stateMachine_.state() != ui::BattleUiState::TargetSelecting) {
                return false;
            }
            const Vec2 local =
                panel->convertToNodeSpace(touch->getLocation());
            return Rect(
                       -panel->getContentSize().width * 0.5f,
                       -panel->getContentSize().height * 0.5f,
                       panel->getContentSize().width,
                       panel->getContentSize().height)
                .containsPoint(local);
        };
        const std::string entityId = enemy.entityId;
        listener->onTouchEnded = [this, entityId](Touch*, Event*) {
            chooseEnemyTarget(entityId);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            listener, enemy.panel);
        enemies_.push_back(enemy);
    }

    if (!multiplayer_) {
        const auto& runPlayers =
            ui::demo::CoopRunSession::instance().players();
        if (!runPlayers.empty()) {
            playerHp_ = runPlayers.front().hp;
            playerMaxHp_ = runPlayers.front().maxHp;
        } else {
            playerHp_ = silent ? 70 : 72;
            playerMaxHp_ = silent ? 70 : 80;
        }
        localPlayerDisplay_ = ui::PlayerDisplay::create({
            session.character().name,
            session.characterId(),
            playerHp_,
            playerMaxHp_,
            playerBlock_,
            5,
            "状态：无",
            false,
            true,
        });
        localPlayerDisplay_->setPosition(
            Vec2(origin.x + 300.0f, origin.y + 515.0f));
        addChild(localPlayerDisplay_, 2);
        playerTarget_ = localPlayerDisplay_;
    } else {
        const auto& members = ui::demo::roomMembers();
        std::size_t localMemberIndex = 0;
        for (std::size_t index = 0; index < members.size(); ++index) {
            if (members[index].host == localPlayerIsHost_) {
                localMemberIndex = index;
                break;
            }
        }

        const auto positions = playerFormationPositions(
            members.size(), Vec2(origin.x + 292.0f, origin.y + 535.0f));
        for (std::size_t index = 0; index < members.size(); ++index) {
            const auto& member = members[index];
            const bool local = index == localMemberIndex;
            const int maxHp = member.character == "静默猎手" ? 70 : 80;
            if (local) {
                localDisplayName_ = member.name;
                localCharacter_ = member.character;
                playerHp_ = maxHp;
                playerMaxHp_ = maxHp;
                localPlayerDisplay_ = ui::PlayerDisplay::create({
                    localDisplayName_,
                    member.character == "静默猎手" ? "silent" : "ironclad",
                    playerHp_,
                    playerMaxHp_,
                    playerBlock_,
                    5,
                    "状态：无",
                    localTurnEnded_,
                    true,
                });
                localPlayerDisplay_->setPosition(positions[index]);
                localPlayerDisplay_->setScale(0.78f);
                addChild(localPlayerDisplay_, 2);
                playerTarget_ = localPlayerDisplay_;
                continue;
            }

            TeammateDemoState teammate;
            teammate.name = member.name;
            teammate.character = member.character;
            teammate.maxHp = maxHp;
            teammate.hp = maxHp;
            teammate.handCount = 5;
            teammate.status = "状态：无";

            teammate.panel = ui::PlayerDisplay::create({
                teammate.name,
                teammate.character == "静默猎手" ? "silent" : "ironclad",
                teammate.hp,
                teammate.maxHp,
                teammate.block,
                teammate.handCount,
                teammate.status,
                teammate.turnEnded,
                false,
            });
            teammate.panel->setPosition(positions[index]);
            teammate.panel->setScale(0.78f);
            addChild(teammate.panel, 2);
            teammates_.push_back(teammate);
        }
    }

    int mapFloor = 1;
    ui::demo::MapNodeType roomType =
        boss_ ? ui::demo::MapNodeType::Boss
              : ui::demo::MapNodeType::Battle;
    const auto& mapState = ui::demo::MultiplayerMapSession::instance();
    const auto* currentNode =
        mapState.findNode(mapState.currentNodeId());
    if (currentNode) {
        roomType = currentNode->type;
        mapFloor = currentNode->row + 1;
    }
    if (boss_) {
        roomType = ui::demo::MapNodeType::Boss;
    }
    ui::BattleHudData hudData;
    hudData.title =
        boss_ ? "Boss 战" : (multiplayer_ ? "双人战斗" : "战斗");
    hudData.characterId = silent ? "silent" : "ironclad";
    hudData.hp = playerHp_;
    hudData.maxHp = playerMaxHp_;
    hudData.block = playerBlock_;
    const auto& coopPlayers =
        ui::demo::CoopRunSession::instance().players();
    hudData.gold = coopPlayers.empty() ? 0 : coopPlayers.front().gold;
    int deckCount = 0;
    if (!coopPlayers.empty()) {
        for (const auto& relic : coopPlayers.front().relics) {
            hudData.relicIds.push_back(relicAssetId(relic));
        }
        hudData.potionIds = coopPlayers.front().potions;
        hudData.potionCapacity =
            coopPlayers.front().potionCapacity;
        deckCount = static_cast<int>(coopPlayers.front().deck.size());
        hudData.deckCount = deckCount;
    }
    hudData.act = 1;
    hudData.floor = mapFloor;
    hudData.round = round_;
    const auto roomPresentation =
        ui::battleRoomPresentation(roomType);
    hudData.roomType = roomPresentation.assetId;
    hudData.roomName = roomPresentation.displayName;
    hud_ = ui::BattleHud::create(
        hudData,
        [this] { returnToMap(); },
        [this, deckCount] {
            showPileOverlay("牌组 · 当前牌组", deckCount);
        },
        [this] { toast_->show("设置功能暂未接入"); });
    addChild(hud_, 10);

    const std::string pileCharacter = silent ? "silent" : "ironclad";
    drawPile_ = ui::PileView::create("抽牌堆", drawCount_, pileCharacter);
    drawPile_->setPosition(Vec2(origin.x + 104.0f, origin.y + 145.0f));
    drawPile_->setClickHandler(
        [this] { showPileOverlay("抽牌堆 · 演示牌序", drawCount_); });
    addChild(drawPile_, 3);

    discardPile_ = ui::PileView::create(
        "弃牌堆", discardCount_, pileCharacter);
    discardPile_->setPosition(
        Vec2(origin.x + visible.width - 104.0f, origin.y + 145.0f));
    discardPile_->setClickHandler(
        [this] { showPileOverlay("弃牌堆 · 演示牌序", discardCount_); });
    addChild(discardPile_, 3);

    energyOrb_ = ui::EnergyOrb::create();
    energyOrb_->setPosition(Vec2(origin.x + 138.0f, origin.y + 282.0f));
    addChild(energyOrb_, 3);

    hand_ = ui::HandView::create();
    hand_->setPosition(Vec2(centerX, origin.y + 170.0f));
    hand_->setSelectionHandler(
        [this](const std::string& id) { selectCard(id); });
    hand_->setDragHandler(
        [this](const std::string& id, const Vec2& position) {
            onCardDragged(id, position);
        });
    addChild(hand_, 4);

    handCountLabel_ = ui::makeLabel(
        "手牌 5/10", 14.0f, Color4B(212, 207, 186, 230));
    handCountLabel_->setPosition(Vec2(centerX - 230.0f, origin.y + 333.0f));
    addChild(handCountLabel_, 3);

    hintLabel_ = ui::makeLabel(
        "点击选牌 · 攻击牌点击敌人 · 能力牌再次点击释放",
        14.0f,
        Color4B(207, 205, 184, 220));
    hintLabel_->setPosition(Vec2(centerX, origin.y + 326.0f));
    addChild(hintLabel_, 3);

    toast_ = ui::ToastView::create();
    toast_->setPosition(Vec2(centerX, origin.y + 74.0f));
    addChild(toast_, 8);

    auto endTurnFrame = DrawNode::create();
    endTurnFrame->drawSolidRect(
        Vec2(origin.x + visible.width - 226.0f, origin.y + 220.0f),
        Vec2(origin.x + visible.width - 28.0f, origin.y + 278.0f),
        ui::toColor4F(Color4B(20, 36, 36, 225)));
    endTurnFrame->drawRect(
        Vec2(origin.x + visible.width - 226.0f, origin.y + 220.0f),
        Vec2(origin.x + visible.width - 28.0f, origin.y + 278.0f),
        ui::toColor4F(Color4B(201, 169, 102, 225)));
    addChild(endTurnFrame, 5);
    endTurnLabel_ = ui::makeLabel(
        "结束回合", 23.0f, Color4B(244, 232, 207, 255));
    endTurnButton_ = MenuItemLabel::create(
        endTurnLabel_, [this](Ref*) { endTurn(); });
    endTurnButton_->setPosition(
        Vec2(origin.x + visible.width - 127.0f, origin.y + 249.0f));
    if (multiplayer_) {
        simulateTeammateLabel_ =
            ui::makeLabel(
                "模拟队友结束回合", 15.0f,
                Color4B(201, 199, 178, 220));
        simulateTeammateButton_ = MenuItemLabel::create(
            simulateTeammateLabel_,
            [this](Ref*) { simulateTeammateEndTurn(); });
        simulateTeammateButton_->setPosition(
            Vec2(origin.x + visible.width - 137.0f, origin.y + 306.0f));
    }
    auto demoVictory = ui::makeMenuButton(
        boss_ ? "演示 Boss 胜利" : "演示普通胜利",
        Vec2(origin.x + visible.width - 125.0f, origin.y + 184.0f),
        [this] {
            if (boss_) {
                if (multiplayer_) {
                    openMultiplayerBossResult();
                } else {
                    openBossResult();
                }
            } else if (multiplayer_) {
                returnToMultiplayerMapAfterBattle();
            } else {
                openReward();
            }
        },
        14.0f);
    if (auto* label = dynamic_cast<Label*>(demoVictory->getLabel())) {
        label->setTextColor(Color4B(191, 190, 171, 190));
    }
    auto bottomMenu = multiplayer_
                          ? Menu::create(
                                endTurnButton_,
                                simulateTeammateButton_,
                                demoVictory,
                                nullptr)
                          : Menu::create(
                                endTurnButton_, demoVictory, nullptr);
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

    rebuildDemoHand();
    refreshResourceUI();
    return true;
}

void BattleScene::selectCard(const std::string& cardInstanceId) {
    if (!stateMachine_.canAcceptInput()) {
        return;
    }
    const auto& cards = ui::demo::battleCardsForCharacter(
        ui::demo::AdventureSession::instance().characterId());
    auto card = std::find_if(
        cards.begin(), cards.end(), [&cardInstanceId](const auto& item) {
            return item.instanceId == cardInstanceId;
        });
    if (card == cards.end()) {
        return;
    }
    if (!card->playable || card->cost > energy_) {
        toast_->show("费用不足或卡牌当前不可用");
        return;
    }
    if (!card->requiresTarget &&
        stateMachine_.state() == ui::BattleUiState::CardSelected &&
        stateMachine_.selectedCardId() == cardInstanceId) {
        playNoTargetCard(cardInstanceId);
        return;
    }
    if (!stateMachine_.selectCard(
            cardInstanceId, card->requiresTarget, true)) {
        cancelSelection();
        return;
    }

    hand_->select(cardInstanceId);
    if (card->requiresTarget) {
        updateHint("选择敌人目标，或把牌拖到敌人身上。");
        for (auto& enemy : enemies_) {
            enemy.highlight->setVisible(true);
        }
    } else {
        updateHint("再次点击「" + card->name + "」，或拖到自己身上释放。");
    }
}

void BattleScene::onCardDragged(
    const std::string& cardInstanceId,
    const Vec2& worldPosition) {
    const auto& cards = ui::demo::battleCardsForCharacter(
        ui::demo::AdventureSession::instance().characterId());
    auto card = std::find_if(
        cards.begin(), cards.end(), [&cardInstanceId](const auto& item) {
            return item.instanceId == cardInstanceId;
        });
    if (card == cards.end() || card->cost > energy_) {
        cancelSelection();
        return;
    }

    if (card->requiresTarget) {
        for (const auto& enemy : enemies_) {
            const Vec2 local =
                enemy.panel->convertToNodeSpace(worldPosition);
            if (Rect(
                    -enemy.panel->getContentSize().width * 0.5f,
                    -enemy.panel->getContentSize().height * 0.5f,
                    enemy.panel->getContentSize().width,
                    enemy.panel->getContentSize().height)
                    .containsPoint(local)) {
                stateMachine_.reset();
                stateMachine_.selectCard(cardInstanceId, true, true);
                hand_->select(cardInstanceId);
                chooseEnemyTarget(enemy.entityId);
                return;
            }
        }
    } else {
        const Vec2 local =
            playerTarget_->convertToNodeSpace(worldPosition);
        if (Rect(
                -playerTarget_->getContentSize().width * 0.5f,
                -playerTarget_->getContentSize().height * 0.5f,
                playerTarget_->getContentSize().width,
                playerTarget_->getContentSize().height)
                .containsPoint(local)) {
            stateMachine_.reset();
            stateMachine_.selectCard(cardInstanceId, false, true);
            hand_->select(cardInstanceId);
            playNoTargetCard(cardInstanceId);
            return;
        }
    }

    cancelSelection();
}

void BattleScene::playNoTargetCard(const std::string& cardInstanceId) {
    const auto& cards = ui::demo::battleCardsForCharacter(
        ui::demo::AdventureSession::instance().characterId());
    auto card = std::find_if(
        cards.begin(), cards.end(), [&cardInstanceId](const auto& item) {
            return item.instanceId == cardInstanceId;
        });
    if (card == cards.end() || card->cost > energy_ ||
        !stateMachine_.beginCommand()) {
        return;
    }

    energy_ -= card->cost;
    if (card->instanceId.find("defend") != std::string::npos ||
        card->instanceId.find("survivor") != std::string::npos) {
        const int block = card->name == "生存者" ? 8 : 5;
        playerBlock_ += block;
        showFloatingText(
            this,
            playerTarget_->getPosition() + Vec2(0.0f, 45.0f),
            "+" + std::to_string(block) + " 格挡",
            Color4B(67, 126, 176, 255));
    }
    ++discardCount_;
    hand_->removeCard(cardInstanceId);
    stateMachine_.commandRejected();
    refreshResourceUI();
    toast_->show("已对自己释放：" + card->name);
}

void BattleScene::chooseEnemyTarget(const std::string& entityId) {
    if (!stateMachine_.chooseTarget(entityId) ||
        !stateMachine_.beginCommand()) {
        return;
    }
    const std::string cardId = stateMachine_.selectedCardId();
    const auto& cards = ui::demo::battleCardsForCharacter(
        ui::demo::AdventureSession::instance().characterId());
    auto card = std::find_if(
        cards.begin(), cards.end(), [&cardId](const auto& item) {
            return item.instanceId == cardId;
        });
    auto enemy = std::find_if(
        enemies_.begin(), enemies_.end(), [&entityId](const auto& item) {
            return item.entityId == entityId;
        });
    if (card == cards.end() || enemy == enemies_.end() ||
        card->cost > energy_ || enemy->hp <= 0) {
        cancelSelection();
        return;
    }

    const int damage = demoDamage(card->instanceId);
    energy_ -= card->cost;
    enemy->hp = std::max(0, enemy->hp - damage);
    if (card->name == "痛击") {
        enemy->status = addStatusStacks(
            enemy->status, "易伤", 2);
    } else if (card->name == "中和") {
        enemy->status = addStatusStacks(
            enemy->status, "虚弱", 1);
    }
    ++discardCount_;
    hand_->removeCard(cardId);
    stateMachine_.commandRejected();
    for (auto& item : enemies_) {
        item.highlight->setVisible(false);
    }
    refreshResourceUI();
    playAttackFeedback(enemy->panel);
    showFloatingText(
        this,
        enemy->panel->getPosition() + Vec2(0.0f, 30.0f),
        "-" + std::to_string(damage),
        ui::danger());
    toast_->show("对" + enemy->name + "造成 " + std::to_string(damage) +
                 " 点伤害");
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
    energyOrb_->setEnergy(energy_, maxEnergy_);
    energyOrb_->setHighlighted(energy_ == 0);
    if (endTurnLabel_) {
        endTurnLabel_->setTextColor(Color4B(244, 232, 207, 255));
    }
    drawPile_->setCount(drawCount_);
    discardPile_->setCount(discardCount_);
    hand_->setEnergyAvailable(energy_);
    if (handCountLabel_) {
        handCountLabel_->setString(
            "手牌 " +
            std::to_string(hand_->getChildrenCount()) + "/10");
    }
    if (simulateTeammateLabel_ && simulateTeammateButton_) {
        const auto endedCount = std::count_if(
            teammates_.begin(),
            teammates_.end(),
            [](const auto& teammate) { return teammate.turnEnded; });
        simulateTeammateLabel_->setString(
            "模拟队友结束回合 (" + std::to_string(endedCount) + "/" +
            std::to_string(teammates_.size()) + ")");
        simulateTeammateButton_->setEnabled(
            endedCount < static_cast<std::ptrdiff_t>(teammates_.size()));
    }

    const auto& session = ui::demo::AdventureSession::instance();
    const bool silent = session.characterId() == "silent";
    if (localPlayerDisplay_) {
        const std::string localCharacterId =
            localCharacter_ == "静默猎手" || session.characterId() == "silent"
                ? "silent"
                : "ironclad";
        localPlayerDisplay_->refresh({
            multiplayer_ ? localDisplayName_ : session.character().name,
            localCharacterId,
            playerHp_,
            playerMaxHp_,
            playerBlock_,
            static_cast<int>(hand_->getChildrenCount()),
            "状态：无",
            localTurnEnded_,
            true,
        });
    }
    for (const auto& enemy : enemies_) {
        enemy.panel->refresh({
            enemy.monsterId,
            enemy.name,
            enemy.hp,
            enemy.maxHp,
            enemy.block,
            enemy.intent,
            enemy.hp <= 0 ? "死亡" : enemy.status,
            boss_,
        });
    }
    for (const auto& teammate : teammates_) {
        teammate.panel->refresh({
            teammate.name,
            teammate.character == "静默猎手" ? "silent" : "ironclad",
            teammate.hp,
            teammate.maxHp,
            teammate.block,
            teammate.handCount,
            teammate.status,
            teammate.turnEnded,
            false,
        });
    }
    if (hud_) {
        int mapFloor = 1;
        int gold = 0;
        int deckCount = 0;
        std::vector<std::string> relicIds;
        std::vector<std::string> potionIds;
        int potionCapacity = 3;
        ui::demo::MapNodeType roomType =
            boss_ ? ui::demo::MapNodeType::Boss
                  : ui::demo::MapNodeType::Battle;
        const auto& mapState = ui::demo::MultiplayerMapSession::instance();
        if (const auto* node =
                mapState.findNode(mapState.currentNodeId())) {
            mapFloor = node->row + 1;
            roomType = node->type;
        }
        if (boss_) {
            roomType = ui::demo::MapNodeType::Boss;
        }
        const auto& players = ui::demo::CoopRunSession::instance().players();
        if (!players.empty()) {
            gold = players.front().gold;
            deckCount = static_cast<int>(players.front().deck.size());
            potionIds = players.front().potions;
            potionCapacity = players.front().potionCapacity;
            for (const auto& relic : players.front().relics) {
                relicIds.push_back(relicAssetId(relic));
            }
        }
        const auto roomPresentation =
            ui::battleRoomPresentation(roomType);
        hud_->refresh({
            boss_ ? "Boss 战" : (multiplayer_ ? "双人战斗" : "战斗"),
            silent ? "silent" : "ironclad",
            playerHp_,
            playerMaxHp_,
            playerBlock_,
            gold,
            1,
            mapFloor,
            round_,
            deckCount,
            roomPresentation.assetId,
            roomPresentation.displayName,
            relicIds,
            potionIds,
            potionCapacity,
        });
    }
}

void BattleScene::playAttackFeedback(ui::EnemyDisplay* enemyDisplay) {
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
    runAction(Sequence::create(
        MoveBy::create(0.03f, Vec2(4.0f, 0.0f)),
        MoveBy::create(0.03f, Vec2(-8.0f, 0.0f)),
        MoveBy::create(0.03f, Vec2(4.0f, 0.0f)),
        nullptr));
}

void BattleScene::showPileOverlay(const std::string& title, int count) {
    closePileOverlay();
    std::vector<ui::CardViewData> pileCards;
    const auto& cards = ui::demo::battleCardsForCharacter(
        ui::demo::AdventureSession::instance().characterId());
    const auto& characterId =
        ui::demo::AdventureSession::instance().characterId();
    for (int index = 0; index < count; ++index) {
        if (cards.empty()) {
            break;
        }
        const auto& card =
            cards[static_cast<std::size_t>(index) % cards.size()];
        pileCards.push_back({
            characterId,
            card.instanceId + "-pile-" + std::to_string(index),
            card.name,
            card.type,
            card.description,
            card.cost,
            card.requiresTarget,
            true,
        });
    }
    auto panel = ui::CardGridPanel::create(
        title,
        "浏览模式 · 点击卡牌查看详情",
        ui::CardGridPanel::Mode::Browse);
    panel->setCloseHandler([this] { closePileOverlay(); });
    panel->setCards(pileCards);
    pileOverlay_ = panel;
    addChild(pileOverlay_, 20);
}

void BattleScene::closePileOverlay() {
    if (pileOverlay_) {
        pileOverlay_->removeFromParent();
        pileOverlay_ = nullptr;
    }
}

void BattleScene::endTurn() {
    stateMachine_.reset();
    hand_->clearSelection();
    for (auto& enemy : enemies_) {
        enemy.highlight->setVisible(false);
    }

    if (multiplayer_) {
        stateMachine_.endTurn();
        hand_->setTurnEnded(true);
        localTurnEnded_ = true;
        if (endTurnButton_) {
            endTurnButton_->setEnabled(false);
        }
        if (endTurnLabel_) {
            endTurnLabel_->setTextColor(ui::inkMuted());
        }
        if (!advanceMultiplayerRoundIfReady()) {
            updateHint("等待队友结束回合。");
            toast_->show("你已结束回合，等待队友");
        }
        return;
    }

    const int discardedCards =
        static_cast<int>(hand_->getChildrenCount());
    discardCount_ += discardedCards;
    ++round_;
    energy_ = maxEnergy_;
    playerBlock_ = 0;
    drawCount_ = std::max(0, drawCount_ - 5);
    rebuildDemoHand();
    if (endTurnButton_) {
        endTurnButton_->setEnabled(true);
    }
    updateHint("第 " + std::to_string(round_) + " 回合开始。");
    toast_->show("敌人行动结束，抽牌并恢复能量");
}

void BattleScene::simulateTeammateEndTurn() {
    if (!multiplayer_) {
        return;
    }
    auto next = std::find_if(
        teammates_.begin(),
        teammates_.end(),
        [](const auto& teammate) { return !teammate.turnEnded; });
    if (next == teammates_.end()) {
        return;
    }

    next->turnEnded = true;
    refreshResourceUI();
    toast_->show(next->name + " 已结束回合");
    if (!advanceMultiplayerRoundIfReady()) {
        updateHint(
            localTurnEnded_
                ? "等待剩余队友结束回合。"
                : "已完成一名队友的结束回合模拟。");
    }
}

bool BattleScene::advanceMultiplayerRoundIfReady() {
    if (!multiplayer_ || !localTurnEnded_) {
        return false;
    }
    const bool allTeammatesEnded = std::all_of(
        teammates_.begin(),
        teammates_.end(),
        [](const auto& teammate) { return teammate.turnEnded; });
    if (!allTeammatesEnded) {
        return false;
    }

    stateMachine_.reset();
    const int discardedCards =
        static_cast<int>(hand_->getChildrenCount());
    discardCount_ += discardedCards;
    ++round_;
    energy_ = maxEnergy_;
    playerBlock_ = 0;
    drawCount_ = std::max(0, drawCount_ - 5);
    localTurnEnded_ = false;
    for (auto& teammate : teammates_) {
        teammate.turnEnded = false;
        teammate.handCount = 5;
    }
    rebuildDemoHand();
    if (endTurnButton_) {
        endTurnButton_->setEnabled(true);
    }
    updateHint("全员结束回合，敌方行动后进入下一轮。");
    toast_->show("全员结束回合，抽牌并恢复能量");
    return true;
}

void BattleScene::rebuildDemoHand() {
    std::vector<ui::CardViewData> cards;
    const auto& characterId =
        ui::demo::AdventureSession::instance().characterId();
    for (const auto& card : ui::demo::battleCardsForCharacter(
             ui::demo::AdventureSession::instance().characterId())) {
        cards.push_back({
            characterId,
            card.instanceId,
            card.name,
            card.type,
            card.description,
            card.cost,
            card.requiresTarget,
            card.playable,
        });
    }
    hand_->setTurnEnded(false);
    hand_->setCards(cards);
    hand_->setEnergyAvailable(energy_);
    refreshResourceUI();
}

void BattleScene::openReward() {
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(RewardScene::createScene());
}

void BattleScene::openBossResult() {
    stateMachine_.finish();
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(ResultScene::createScene(true, false, true, true));
}

void BattleScene::openMultiplayerBossResult() {
    stateMachine_.finish();
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(
        ResultScene::createScene(true, true, localPlayerIsHost_, true));
}

void BattleScene::returnToMultiplayerMapAfterBattle() {
    stateMachine_.finish();
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(true, localPlayerIsHost_));
}

void BattleScene::updateHint(const std::string& text) {
    if (hintLabel_) {
        hintLabel_->setString(text);
    }
}

void BattleScene::returnToMenu() {
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

void BattleScene::returnToMap() {
    if (multiplayer_) {
        ui::SceneNavigator::replace(MultiplayerScene::createScene());
        return;
    }
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(false, true, true));
}

}  // namespace frontend
