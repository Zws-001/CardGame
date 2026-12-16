#include "ui/scenes/BattleScene.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <cstdlib>

#include "ui/SceneNavigator.h"
#include "ui/BattleRoomInfo.h"
#include "ui/CardPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/AdventureSession.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/DemoData.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "application/RemoteBattleGateway.h"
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
#include "core/GameplayData.h"

USING_NS_CC;

namespace frontend {
namespace {

std::string coreStatusText(const std::map<EffectType, int>& statuses) {
    std::string result;
    const auto add = [&](EffectType type, const char* name) {
        const auto found = statuses.find(type);
        if (found == statuses.end() || found->second <= 0) {
            return;
        }
        if (!result.empty()) {
            result += ";";
        }
        result += std::string(name) + ":" + std::to_string(found->second);
    };
    add(EffectType::Poison, "中毒");
    add(EffectType::Weak, "虚弱");
    add(EffectType::Vulnerable, "易伤");
    add(EffectType::Strength, "力量");
    add(EffectType::Dexterity, "敏捷");
    return result;
}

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

std::string coreIntentText(const std::optional<IntentView>& intent) {
    if (!intent) {
        return "";
    }
    if (intent->type == "ATTACK") {
        if (intent->hitCount > 1) {
            return "攻击 " + std::to_string(intent->damage) + "×" +
                   std::to_string(intent->hitCount);
        }
        return "攻击 " + std::to_string(intent->damage);
    }
    if (intent->type == "BLOCK" || intent->block > 0) {
        return "防御 " +
               std::to_string(
                   intent->block > 0 ? intent->block : intent->damage);
    }
    if (intent->type == "BUFF") {
        return "强化：自身获得 2 层力量";
    }
    if (intent->type == "DEBUFF") {
        return "削弱：对目标施加 1 层虚弱";
    }
    return intent->description.empty() ? "特殊行动" : intent->description;
}

std::string coreMonsterArtwork(
    const EnemyView& enemy,
    bool boss) {
    if (boss || enemy.name.find("仪式") != std::string::npos ||
        enemy.name.find("塔") != std::string::npos) {
        return "ceremonial_beast";
    }
    if (enemy.name.find("无人机") != std::string::npos) {
        return "byrdonis";
    }
    if (enemy.name.find("守卫") != std::string::npos) {
        return "frog_knight";
    }
    return enemy.id % 2 == 0 ? "byrdonis" : "frog_knight";
}

std::string coreCardType(CardType type) {
    switch (type) {
        case CardType::Attack:
            return "攻击";
        case CardType::Power:
            return "能力";
        default:
            return "技能";
    }
}

std::string coreCardDescription(const CardDefinition& card) {
    return ui::cardDescription(card);
}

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

Scene* BattleScene::createCoreScene() {
    auto scene = new (std::nothrow) BattleScene();
    if (scene) {
        scene->coreMode_ = true;
    }
    if (scene && scene->initWithOptions(false, false, true)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

Scene* BattleScene::createNetworkScene(
    bool boss,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) BattleScene();
    if (scene) {
        scene->networkMode_ = true;
    }
    if (scene &&
        scene->initWithOptions(
            boss, true, localPlayerIsHost)) {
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
    if (coreMode_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (!runtime.battleActive()) {
            return false;
        }
        coreSnapshot_ = runtime.battleSnapshot();
        if (const MapNode* node =
                runtime.findNode(runtime.adventure().currentNodeId)) {
            boss_ = node->type == "BOSS";
        }
    }
    if (networkMode_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        networkGateway_ = network.battleGateway();
        if (!networkGateway_) {
            return false;
        }
        coreSnapshot_ = network.latestBattleSnapshot();
        if (network.hasChapter()) {
            const int currentNode =
                network.chapter().value("currentNodeId", 0);
            const auto& nodes =
                network.chapter()["map"]["nodes"];
            for (const auto& item : nodes) {
                if (item.value("id", 0) == currentNode) {
                    boss_ = item.value(
                                "type", std::string{}) ==
                            "BOSS";
                    break;
                }
            }
        }
    }

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const float centerX = origin.x + visible.width * 0.5f;
    const float top = origin.y + visible.height;
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    const auto& session = ui::demo::AdventureSession::instance();
    const bool silent =
        networkMode_
            ? ui::runtime::CoopNetworkRuntime::instance()
                      .chapter()
                      .value("characterId", std::string{}) ==
                  "pathfinder"
            : (coreMode_
                   ? ui::runtime::AdventureRuntime::instance()
                             .displayCharacterId() == "silent"
                   : session.characterId() == "silent");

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

    std::vector<Vec2> enemyPositions;
    std::vector<std::string> enemyIds;
    std::vector<std::string> enemyNames;
    std::vector<std::string> enemyArtIds;
    std::vector<int> enemyHp;
    std::vector<int> enemyMaxHp;
    std::vector<std::string> enemyIntents;
    std::vector<int> enemyBlock;
    std::vector<std::string> enemyStatuses;
    if (coreMode_ || networkMode_) {
        const auto& snapshotEnemies = coreSnapshot_.enemies;
        const std::size_t count = std::max<std::size_t>(
            1,
            snapshotEnemies.size());
        for (std::size_t index = 0; index < snapshotEnemies.size(); ++index) {
            const auto& enemy = snapshotEnemies[index];
            const float startX =
                origin.x + 1100.0f -
                (static_cast<float>(count) - 1.0f) * 155.0f;
            enemyPositions.push_back(
                Vec2(startX + static_cast<float>(index) * 155.0f,
                     origin.y + (boss_ ? 510.0f : 515.0f)));
            enemyIds.push_back(std::to_string(enemy.id));
            enemyNames.push_back(enemy.name);
            enemyArtIds.push_back(coreMonsterArtwork(enemy, boss_));
            enemyHp.push_back(enemy.hp);
            enemyMaxHp.push_back(enemy.maxHp);
            enemyIntents.push_back(coreIntentText(enemy.intent));
            enemyBlock.push_back(enemy.block);
            enemyStatuses.push_back(coreStatusText(enemy.statuses));
        }
    } else {
        enemyPositions = boss_
            ? std::vector<Vec2>{
                  Vec2(origin.x + 1160.0f, origin.y + 510.0f)}
            : std::vector<Vec2>{
                  Vec2(origin.x + 1050.0f, origin.y + 515.0f),
                  Vec2(origin.x + 1365.0f, origin.y + 500.0f)};
        enemyIds = boss_
            ? std::vector<std::string>{"boss-guardian"}
            : std::vector<std::string>{"enemy-cultist", "enemy-louse"};
        enemyNames = boss_
            ? std::vector<std::string>{"仪式兽"}
            : std::vector<std::string>{"蛙骑士", "伯多尼斯"};
        enemyArtIds = boss_
            ? std::vector<std::string>{"ceremonial_beast"}
            : std::vector<std::string>{"frog_knight", "byrdonis"};
        enemyHp = boss_ ? std::vector<int>{80}
                        : std::vector<int>{42, 15};
        enemyMaxHp = boss_ ? std::vector<int>{80}
                           : std::vector<int>{50, 20};
        enemyIntents = boss_
            ? std::vector<std::string>{"攻击 20"}
            : std::vector<std::string>{"攻击 8", "攻击 3×2;削弱 1"};
        enemyBlock = std::vector<int>(enemyIds.size(), 0);
        enemyStatuses = {"易伤:2;虚弱:1", "中毒:4"};
    }

    for (std::size_t index = 0; index < enemyIds.size(); ++index) {
        EnemyDemoState enemy;
        enemy.entityId = enemyIds[index];
        enemy.monsterId = enemyArtIds[index];
        enemy.name = enemyNames[index];
        enemy.hp = enemyHp[index];
        enemy.maxHp = enemyMaxHp[index];
        enemy.block = enemyBlock[index];
        enemy.intent = enemyIntents[index];
        enemy.status = enemyStatuses[index];
        enemy.panel = ui::EnemyDisplay::create({
            enemyArtIds[index],
            enemy.name,
            enemy.hp,
            enemy.maxHp,
            enemy.block,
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
        std::string playerStatus = "状态：无";
        int handCount = 5;
        if (coreMode_ || networkMode_) {
            const auto self = std::find_if(
                coreSnapshot_.players.begin(),
                coreSnapshot_.players.end(),
                [this](const PlayerView& player) {
                    return player.id == coreSnapshot_.selfPlayerId;
                });
            if (self != coreSnapshot_.players.end()) {
                playerHp_ = self->hp;
                playerMaxHp_ = self->maxHp;
                playerBlock_ = self->block;
                energy_ = self->energy;
                maxEnergy_ = self->maxEnergy;
                drawCount_ = static_cast<int>(self->drawCount);
                discardCount_ = static_cast<int>(self->discardCount);
                handCount = static_cast<int>(self->handCount);
                const auto statuses = coreStatusText(self->statuses);
                if (!statuses.empty()) {
                    playerStatus = "状态：" + statuses;
                }
            }
        } else {
            const auto& runPlayers =
                ui::demo::CoopRunSession::instance().players();
            if (!runPlayers.empty()) {
                playerHp_ = runPlayers.front().hp;
                playerMaxHp_ = runPlayers.front().maxHp;
            } else {
                playerHp_ = silent ? 70 : 72;
                playerMaxHp_ = silent ? 70 : 80;
            }
        }
        localPlayerDisplay_ = ui::PlayerDisplay::create({
            (coreMode_ || networkMode_) ? (silent ? "静默猎手" : "铁甲战士")
                      : session.character().name,
            silent ? "silent" : "ironclad",
            playerHp_,
            playerMaxHp_,
            playerBlock_,
            handCount,
            playerStatus,
            false,
            true,
        });
        localPlayerDisplay_->setPosition(
            Vec2(origin.x + 300.0f, origin.y + 515.0f));
        addChild(localPlayerDisplay_, 2);
        playerTarget_ = localPlayerDisplay_;
    } else if (networkMode_) {
        const auto& players = coreSnapshot_.players;
        const auto positions = playerFormationPositions(
            players.size(),
            Vec2(origin.x + 292.0f, origin.y + 535.0f));
        for (std::size_t index = 0; index < players.size(); ++index) {
            const auto& player = players[index];
            const bool local =
                player.id == coreSnapshot_.selfPlayerId;
            const bool playerIsSilent =
                player.characterId == "pathfinder" ||
                player.characterId == "silent";
            const std::string character =
                playerIsSilent ? "静默猎手" : "铁甲战士";
            const std::string artwork =
                playerIsSilent ? "silent" : "ironclad";
            const std::string statusText =
                coreStatusText(player.statuses);
            const std::string status =
                statusText.empty()
                    ? "状态：无"
                    : "状态：" + statusText;
            if (local) {
                localDisplayName_ = player.nickname;
                localCharacter_ = character;
                playerHp_ = player.hp;
                playerMaxHp_ = player.maxHp;
                playerBlock_ = player.block;
                energy_ = player.energy;
                maxEnergy_ = player.maxEnergy;
                drawCount_ =
                    static_cast<int>(player.drawCount);
                discardCount_ =
                    static_cast<int>(player.discardCount);
                localPlayerDisplay_ = ui::PlayerDisplay::create({
                    character,
                    artwork,
                    player.hp,
                    player.maxHp,
                    player.block,
                    static_cast<int>(player.handCount),
                    status,
                    player.turnEnded,
                    true,
                });
                if (index < positions.size()) {
                    localPlayerDisplay_->setPosition(
                        positions[index]);
                }
                localPlayerDisplay_->setScale(0.78f);
                addChild(localPlayerDisplay_, 2);
                playerTarget_ = localPlayerDisplay_;
                continue;
            }

            TeammateDemoState teammate;
            teammate.name = player.nickname;
            teammate.character = character;
            teammate.hp = player.hp;
            teammate.maxHp = player.maxHp;
            teammate.block = player.block;
            teammate.handCount =
                static_cast<int>(player.handCount);
            teammate.status = status;
            teammate.turnEnded = player.turnEnded;
            teammate.panel = ui::PlayerDisplay::create({
                teammate.name,
                artwork,
                teammate.hp,
                teammate.maxHp,
                teammate.block,
                teammate.handCount,
                teammate.status,
                teammate.turnEnded,
                false,
            });
            if (index < positions.size()) {
                teammate.panel->setPosition(positions[index]);
            }
            teammate.panel->setScale(0.78f);
            addChild(teammate.panel, 2);
            teammates_.push_back(teammate);
        }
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
    std::string coreRoomType = boss_ ? "BOSS" : "BATTLE";
    std::string coreRoomName = boss_ ? "Boss" : "普通战斗";
    if (coreMode_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (const MapNode* node =
                runtime.findNode(runtime.adventure().currentNodeId)) {
            coreRoomType = node->type;
            coreRoomName =
                node->type == "ELITE"
                    ? "精英"
                    : node->type == "BOSS"
                          ? "Boss"
                          : node->type == "REST"
                                ? "营火"
                                : node->type == "SHOP"
                                      ? "商店"
                                      : "普通战斗";
            mapFloor = node->floor + 1;
        }
    } else if (networkMode_) {
        const auto& chapter =
            ui::runtime::CoopNetworkRuntime::instance().chapter();
        const int currentId =
            chapter.value("currentNodeId", 0);
        for (const auto& item : chapter["map"]["nodes"]) {
            if (item.value("id", 0) != currentId) {
                continue;
            }
            coreRoomType =
                item.value("type", std::string("BATTLE"));
            coreRoomName =
                coreRoomType == "ELITE"
                    ? "精英"
                    : coreRoomType == "BOSS"
                          ? "Boss"
                          : "普通战斗";
            mapFloor = item.value("floor", 0) + 1;
            break;
        }
    } else {
        const auto& mapState =
            ui::demo::MultiplayerMapSession::instance();
        const auto* currentNode =
            mapState.findNode(mapState.currentNodeId());
        if (currentNode) {
            roomType = currentNode->type;
            mapFloor = currentNode->row + 1;
        }
        if (boss_) {
            roomType = ui::demo::MapNodeType::Boss;
        }
    }
    ui::BattleHudData hudData;
    hudData.title =
        boss_ ? "Boss 战" : (multiplayer_ ? "双人战斗" : "战斗");
    hudData.characterId = silent ? "silent" : "ironclad";
    hudData.hp = playerHp_;
    hudData.maxHp = playerMaxHp_;
    hudData.block = playerBlock_;
    int deckCount = 0;
    if (coreMode_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        const auto adventure = runtime.adventure();
        hudData.gold = adventure.gold;
        hudData.potionIds = coreSnapshot_.selfPotions;
        hudData.potionCapacity = adventure.potionCapacity;
        deckCount =
            static_cast<int>(adventure.masterDeck.size());
        hudData.deckCount = deckCount;
        const auto self = std::find_if(
            coreSnapshot_.players.begin(),
            coreSnapshot_.players.end(),
            [this](const PlayerView& player) {
                return player.id == coreSnapshot_.selfPlayerId;
            });
        if (self != coreSnapshot_.players.end()) {
            for (const auto& relic : self->relics) {
                hudData.relicIds.push_back(relic.relicId);
            }
        }
    } else if (networkMode_) {
        const auto& chapter =
            ui::runtime::CoopNetworkRuntime::instance().chapter();
        hudData.gold = chapter.value("gold", 0);
        hudData.potionIds = coreSnapshot_.selfPotions;
        hudData.potionCapacity =
            chapter.value("potionCapacity", 3);
        deckCount =
            static_cast<int>(chapter["masterDeck"].size());
        hudData.deckCount = deckCount;
        for (const auto& relic : chapter["relicIds"]) {
            if (relic.is_string()) {
                hudData.relicIds.push_back(
                    relic.get<std::string>());
            }
        }
    } else {
        const auto& coopPlayers =
            ui::demo::CoopRunSession::instance().players();
        hudData.gold =
            coopPlayers.empty() ? 0 : coopPlayers.front().gold;
        if (!coopPlayers.empty()) {
            for (const auto& relic : coopPlayers.front().relics) {
                hudData.relicIds.push_back(relicAssetId(relic));
            }
            hudData.potionIds = coopPlayers.front().potions;
            hudData.potionCapacity =
                coopPlayers.front().potionCapacity;
            deckCount =
                static_cast<int>(coopPlayers.front().deck.size());
            hudData.deckCount = deckCount;
        }
    }
    hudData.act = 1;
    hudData.floor = mapFloor;
    hudData.round = round_;
    if (coreMode_ || networkMode_) {
        hudData.roomType =
            coreRoomType == "ELITE"
                ? "map_elite"
                : coreRoomType == "BOSS"
                      ? "map_chest_boss"
                      : coreRoomType == "REST"
                            ? "map_rest"
                            : coreRoomType == "SHOP"
                                  ? "map_shop"
                                  : "map_monster";
        hudData.roomName = coreRoomName;
    } else {
        const auto roomPresentation =
            ui::battleRoomPresentation(roomType);
        hudData.roomType = roomPresentation.assetId;
        hudData.roomName = roomPresentation.displayName;
    }
    hud_ = ui::BattleHud::create(
        hudData,
        [this] { returnToMap(); },
        [this, deckCount] {
            showPileOverlay("牌组 · 当前牌组", deckCount);
        },
        [] {},
        [this] {
            if (networkMode_) {
                ui::runtime::CoopNetworkRuntime::instance().leave();
            } else if (coreMode_) {
                ui::runtime::AdventureRuntime::instance().reset();
            }
            ui::SceneNavigator::replace(
                MainMenuScene::createScene());
        });
    addChild(hud_, 100);
    if (coreMode_ || networkMode_) {
        hud_->setPotionHandler([this](std::size_t index) { showPotionMenu(index); });
    }

    const std::string pileCharacter = silent ? "silent" : "ironclad";
    drawPile_ = ui::PileView::create("抽牌堆", drawCount_, pileCharacter);
    drawPile_->setPosition(Vec2(origin.x + 104.0f, origin.y + 145.0f));
    drawPile_->setClickHandler(
        [this] { showPileOverlay("抽牌堆", drawCount_); });
    addChild(drawPile_, 3);

    discardPile_ = ui::PileView::create(
        "弃牌堆", discardCount_, pileCharacter);
    discardPile_->setPosition(
        Vec2(origin.x + visible.width - 104.0f, origin.y + 145.0f));
    discardPile_->setClickHandler(
        [this] { showPileOverlay("弃牌堆", discardCount_); });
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
    if (multiplayer_ && !networkMode_) {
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
    MenuItemLabel* demoVictory = nullptr;
    if (!coreMode_ && !networkMode_) {
        demoVictory = ui::makeMenuButton(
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
        if (auto* label =
                dynamic_cast<Label*>(demoVictory->getLabel())) {
            label->setTextColor(Color4B(191, 190, 171, 190));
        }
    }
    auto bottomMenu = multiplayer_ && !networkMode_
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

    if (coreMode_ || networkMode_) {
        rebuildCoreHand();
        refreshResourceUI();
    } else {
        rebuildDemoHand();
        refreshResourceUI();
    }
    return true;
}

void BattleScene::onEnter() {
    Scene::onEnter();
    if (coreMode_) {
        attachCoreHandlers();
        scheduleUpdate();
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (runtime.battleActive() && !coreFeedbackPlaying_) {
            coreSnapshot_ = runtime.battleSnapshot();
            applyCoreSnapshot(coreSnapshot_);
        }
    } else if (networkMode_) {
        const auto& network = ui::runtime::CoopNetworkRuntime::instance();
        const auto phase = network.chapter().value("phase", std::string{});
        // While the map was open, the gateway had no battle UI callbacks.
        if (network.hasChapter() && phase != "BATTLE" && phase != "INITIALIZING") {
            coreFinishPending_ = true;
            scheduleUpdate();
            return;
        }
        if (!network.latestBattleSnapshot().players.empty()) {
            coreSnapshot_ = network.latestBattleSnapshot();
        }
        attachNetworkHandlers();
        scheduleUpdate();
        if (!coreSnapshot_.players.empty()) {
            applyCoreSnapshot(coreSnapshot_);
        }
    }
}

void BattleScene::onExit() {
    if (coreMode_) {
        unscheduleUpdate();
        detachCoreHandlers();
    } else if (networkMode_) {
        unscheduleUpdate();
        // A map preview pauses actions. Invalidate old animation callbacks
        // before resuming with the current snapshot in onEnter().
        ++coreFeedbackGeneration_;
        coreFeedbackPlaying_ = false;
        hasPendingCoreSnapshot_ = false;
        pendingTurnStartRound_ = 0;
        potionRequest_.clear();
        closePotionMenu();
        detachNetworkHandlers();
    }
    Scene::onExit();
}

void BattleScene::update(float delta) {
    if (networkMode_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        network.pump();
        if (!coreFinishPending_ && coreSnapshot_.players.empty()) {
            const auto& latest =
                network.latestBattleSnapshot();
            if (!latest.players.empty()) {
                ui::SceneNavigator::replace(
                    BattleScene::createNetworkScene(
                        false, localPlayerIsHost_));
                return;
            }
            networkSnapshotRetryElapsed_ += delta;
            if (networkSnapshotRetryElapsed_ >= 0.6f) {
                networkSnapshotRetryElapsed_ = 0.0f;
                if (networkGateway_) {
                    networkGateway_->requestSnapshot();
                }
            }
        } else {
            networkSnapshotRetryElapsed_ = 0.0f;
        }
        if (coreFinishPending_ &&
            !coreSummaryHandled_ &&
            !coreFeedbackPlaying_) {
            if (!network.hasChapter()) {
                return;
            }
            const auto phase =
                network.chapter().value(
                    "phase", std::string{});
            if (phase == "BATTLE" ||
                phase == "INITIALIZING") {
                return;
            }
            coreSummaryHandled_ = true;
            if (phase == "REWARD" ||
                phase == "RELIC_REWARD" || phase == "POTION_REWARD") {
                ui::SceneNavigator::replace(
                    RewardScene::createScene(
                        true, localPlayerIsHost_));
            } else if (phase == "VICTORY" ||
                       phase == "DEFEAT" ||
                       phase == "ABORTED") {
                ui::SceneNavigator::replace(
                    ResultScene::createScene(
                        phase == "VICTORY",
                        true,
                        localPlayerIsHost_,
                        phase == "VICTORY"));
            } else {
                ui::SceneNavigator::replace(
                    AdventureMapScene::createScene(
                        true, localPlayerIsHost_));
            }
        }
        return;
    }
    if (!coreMode_) {
        return;
    }
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    runtime.pumpBattle();
    if (coreFinishPending_ && !coreSummaryHandled_ &&
        !coreFeedbackPlaying_) {
        coreSummaryHandled_ = true;
        navigateAfterCoreBattle();
    }
}

void BattleScene::attachNetworkHandlers() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    networkGateway_ = network.battleGateway();
    if (!networkGateway_) {
        return;
    }
    networkGateway_->setUpdateHandler(
        [this]
        (Revision,
         const BattleSnapshot& snapshot,
         const std::vector<BattleEvent>& events,
         std::uint64_t) { queueCoreFeedback(snapshot, events); });
    networkGateway_->setResultHandler(
        [this](const CommandResponse& response) {
            if (!potionRequest_.empty() &&
                (response.requestId == potionRequest_ || response.requestId.empty())) {
                potionRequest_.clear();
                if (!response.success) {
                    const bool unsupported = response.errorCode == "UNKNOWN_MESSAGE_TYPE";
                    toast_->show(unsupported ? "房主版本暂不支持战斗中使用或丢弃药水"
                                             : "药水操作失败，请确认背包和回合状态");
                    if (!unsupported && networkGateway_) networkGateway_->requestSnapshot();
                }
                if (!response.requestId.empty()) return;
            }
            if (response.success) {
                return;
            }
            coreEndTurnPending_ = false;
            corePotionPending_ = false;
            stateMachine_.commandRejected();
            if (hand_) {
                hand_->clearSelection();
                hand_->setTurnEnded(false);
            }
            if (endTurnButton_) {
                endTurnButton_->setEnabled(true);
            }
            if (toast_) {
                toast_->show(
                    response.message.empty()
                        ? "联机服务器拒绝了本次操作"
                        : response.message);
            }
            rebuildCoreHand();
            refreshResourceUI();
        });
    networkGateway_->setFinishHandler(
        [this](const BattleSummary& summary) {
            finishCoreBattle(summary);
        });
    networkGateway_->requestSnapshot();
}

void BattleScene::detachNetworkHandlers() {
    if (networkGateway_) {
        networkGateway_->clearHandlers();
        networkGateway_.reset();
    }
}

void BattleScene::attachCoreHandlers() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    runtime.attachBattleUi(
        [this]
        (Revision,
         const BattleSnapshot& snapshot,
         const std::vector<BattleEvent>& events,
         std::uint64_t) { queueCoreFeedback(snapshot, events); },
        [this](const CommandResponse& response) {
            if (response.success) {
                return;
            }
            coreEndTurnPending_ = false;
            corePotionPending_ = false;
            stateMachine_.commandRejected();
            hand_->clearSelection();
            rebuildCoreHand();
            if (endTurnButton_) {
                endTurnButton_->setEnabled(true);
            }
            if (hand_) {
                hand_->setTurnEnded(false);
            }
            toast_->show(
                response.message.empty()
                    ? "核心拒绝了本次操作"
                    : response.message);
            updateHint("操作未生效，已恢复当前核心状态。");
        },
        [this](const BattleSummary& summary) {
            finishCoreBattle(summary);
        });
}

void BattleScene::detachCoreHandlers() {
    ui::runtime::AdventureRuntime::instance().detachBattleUi();
}

void BattleScene::applyCoreSnapshot(const BattleSnapshot& snapshot) {
    if (auto* picker = getChildByName("discard-picker")) {
        picker->removeFromParent();
        cancelSelection();
    }
    coreSnapshot_ = snapshot;
    coreEndTurnPending_ = false;
    corePotionPending_ = false;
    round_ = snapshot.round;
    stateMachine_.commandRejected();

    const auto self = std::find_if(
        snapshot.players.begin(),
        snapshot.players.end(),
        [&snapshot](const PlayerView& player) {
            return player.id == snapshot.selfPlayerId;
        });
    if (self != snapshot.players.end()) {
        playerHp_ = self->hp;
        playerMaxHp_ = self->maxHp;
        playerBlock_ = self->block;
        energy_ = self->energy;
        maxEnergy_ = self->maxEnergy;
        drawCount_ = static_cast<int>(self->drawCount);
        discardCount_ = static_cast<int>(self->discardCount);
    }

    const bool turnEnded = snapshot.phase != BattlePhase::Player || self == snapshot.players.end() ||
                           !self->alive || self->turnEnded;
    hand_->setTurnEnded(turnEnded);
    if (endTurnButton_) {
        endTurnButton_->setEnabled(!turnEnded);
    }
    if (turnEnded) {
        stateMachine_.endTurn();
    } else {
        stateMachine_.reset();
    }
    if (turnEnded) {
        updateHint("已结束回合，等待敌人行动。");
    } else if (snapshot.phase == BattlePhase::Enemy) {
        updateHint("敌人行动中，等待下一回合快照。");
    } else if (snapshot.phase == BattlePhase::Player) {
        updateHint(
            "第 " + std::to_string(snapshot.round) +
            " 回合：选择手牌，攻击牌指定敌人，自身牌再次点击释放。");
    }
    rebuildCoreHand();
    refreshResourceUI();
    if (pileOverlay_ && (pileTitle_ == "抽牌堆" || pileTitle_ == "弃牌堆")) {
        const auto title = pileTitle_;
        showPileOverlay(title, title == "抽牌堆" ? drawCount_ : discardCount_);
    }
}

void BattleScene::queueCoreFeedback(
    const BattleSnapshot& snapshot,
    const std::vector<BattleEvent>& events) {
    const auto isFeedbackEvent = [](const BattleEvent& event) {
        return event.type == "DAMAGE_DEALT" ||
               event.type == "STATUS_APPLIED" ||
               event.type == "STATUS_CHANGED" ||
               event.type == "STATUS_REMOVED" ||
               event.type == "BLOCK_GAINED" ||
               event.type == "HP_HEALED" ||
               event.type == "ENTITY_DIED" ||
               event.type == "TURN_STARTED" ||
               event.type == "PHASE_CHANGED" ||
               event.type == "RELIC_TRIGGERED";
    };

    std::vector<BattleEvent> feedback;
    for (const auto& event : events) {
        if (event.type == "CARD_EXHAUSTED" && event.actor == snapshot.selfPlayerId) {
            for (const auto& id : event.cards) hand_->shatterCard(id);
        }
        if (isFeedbackEvent(event)) {
            feedback.push_back(event);
        }
    }
    if (feedback.empty()) {
        // A sync or a later action can arrive before the animation ends.
        // Never let the previous animation restore an older hand or bag.
        if (networkMode_ && coreFeedbackPlaying_) {
            pendingCoreSnapshot_ = snapshot;
            return;
        }
        applyCoreSnapshot(snapshot);
        return;
    }

    pendingCoreSnapshot_ = snapshot;
    hasPendingCoreSnapshot_ = true;
    coreFeedbackPlaying_ = true;
    const std::uint64_t generation = ++coreFeedbackGeneration_;
    stateMachine_.disconnect();
    if (endTurnButton_) {
        endTurnButton_->setEnabled(false);
    }
    updateHint("正在逐步结算战斗事件……");

    float delay = 0.32f;
    for (const auto& event : feedback) {
        runAction(Sequence::create(
            DelayTime::create(delay),
            CallFunc::create([this, generation, event] {
                if (generation != coreFeedbackGeneration_) {
                    return;
                }
                playCoreEventFeedback(event);
            }),
            nullptr));
        delay += event.type == "DAMAGE_DEALT" ? 0.76f : 0.46f;
    }
    runAction(Sequence::create(
        DelayTime::create(delay + 0.28f),
        CallFunc::create([this, generation] {
            if (generation == coreFeedbackGeneration_) {
                finishCoreFeedback();
            }
        }),
        nullptr));
}

void BattleScene::playCoreEventFeedback(const BattleEvent& event) {
    Vec2 position = playerTarget_
                        ? playerTarget_->getPosition()
                        : Vec2::ZERO;
    ui::EnemyDisplay* targetDisplay = nullptr;
    for (auto& enemy : enemies_) {
        if (enemy.entityId ==
            std::to_string(event.target)) {
            targetDisplay = enemy.panel;
            position = enemy.panel->getPosition();
            break;
        }
    }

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
        if (event.damageType != "POISON" &&
            event.actor >= 100) {
            for (auto& enemy : enemies_) {
                if (enemy.entityId !=
                    std::to_string(event.actor)) {
                    continue;
                }
                enemy.panel->stopAllActions();
                enemy.panel->runAction(Sequence::create(
                    MoveBy::create(0.12f, Vec2(-26.0f, -3.0f)),
                    MoveBy::create(0.16f, Vec2(26.0f, 3.0f)),
                    nullptr));
                break;
            }
        }
        if (targetDisplay) {
            playAttackFeedback(targetDisplay);
        } else if (localPlayerDisplay_) {
            localPlayerDisplay_->stopAllActions();
            localPlayerDisplay_->runAction(Sequence::create(
                TintTo::create(0.07f, 255, 105, 86),
                TintTo::create(0.12f, 255, 255, 255),
                MoveBy::create(0.04f, Vec2(13.0f, 0.0f)),
                MoveBy::create(0.05f, Vec2(-26.0f, 0.0f)),
                MoveBy::create(0.04f, Vec2(13.0f, 0.0f)),
                nullptr));
        }
        const BattleEvent stagedEvent = event;
        runAction(Sequence::create(
            DelayTime::create(0.24f),
            CallFunc::create([this, stagedEvent] {
                applyStagedVitals(stagedEvent, true);
            }),
            nullptr));
        return;
    }

    if (event.type == "STATUS_APPLIED") {
        showFloatingText(
            this,
            position + Vec2(0.0f, 58.0f),
            "+" + std::to_string(event.amount) + " " +
                statusDisplayName(event.statusId),
            Color4B(202, 178, 90, 255));
        return;
    }
    if (event.type == "STATUS_CHANGED" ||
        event.type == "STATUS_REMOVED") {
        const int difference = event.newValue - event.oldValue;
        if (difference != 0) {
            showFloatingText(
                this,
                position + Vec2(0.0f, 58.0f),
                statusDisplayName(event.statusId) + " " +
                    (difference > 0 ? "+" : "") +
                    std::to_string(difference),
                difference > 0
                    ? Color4B(205, 177, 84, 255)
                    : Color4B(170, 166, 152, 255));
        }
        return;
    }
    if (event.type == "BLOCK_GAINED") {
        applyStagedVitals(event, false);
        showFloatingText(
            this,
            position + Vec2(0.0f, 48.0f),
            "+" + std::to_string(event.amount) + " 格挡",
            Color4B(92, 177, 220, 255));
        return;
    }
    if (event.type == "HP_HEALED") {
        applyStagedVitals(event, true);
        showFloatingText(
            this,
            position + Vec2(0.0f, 48.0f),
            "+" + std::to_string(event.amount) + " HP",
            Color4B(91, 195, 111, 255));
        return;
    }
    if (event.type == "ENTITY_DIED") {
        for (auto& enemy : enemies_) {
            if (enemy.entityId ==
                std::to_string(event.target)) {
                animateEnemyDeath(enemy);
                break;
            }
        }
        return;
    }
    if (event.type == "TURN_STARTED") {
        pendingTurnStartRound_ = event.amount;
        return;
    }
    if (event.type == "PHASE_CHANGED") {
        updateHint("敌人行动阶段……");
        return;
    }
    if (event.type == "RELIC_TRIGGERED") {
        toast_->show("遗物触发");
    }
}

void BattleScene::applyStagedVitals(
    const BattleEvent& event,
    bool updateHp) {
    for (auto& enemy : enemies_) {
        if (enemy.entityId !=
            std::to_string(event.target)) {
            continue;
        }
        if (updateHp) {
            enemy.hp = event.newHp;
        }
        enemy.block = event.newBlock;
        enemy.panel->refresh({
            enemy.monsterId,
            enemy.name,
            enemy.hp,
            enemy.maxHp,
            enemy.block,
            enemy.intent,
            enemy.status,
            boss_,
        });
        return;
    }

    if (event.target != coreSnapshot_.selfPlayerId) {
        return;
    }
    if (updateHp) {
        playerHp_ = event.newHp;
    }
    playerBlock_ = event.newBlock;
    if (!localPlayerDisplay_) {
        return;
    }
    const auto self = std::find_if(
        coreSnapshot_.players.begin(),
        coreSnapshot_.players.end(),
        [this](const PlayerView& player) {
            return player.id == coreSnapshot_.selfPlayerId;
        });
    std::string status = "状态：无";
    if (self != coreSnapshot_.players.end()) {
        const std::string statusText =
            coreStatusText(self->statuses);
        if (!statusText.empty()) {
            status = "状态：" + statusText;
        }
    }
    const std::string characterId =
        networkMode_
            ? (localCharacter_ == "静默猎手"
                   ? "silent"
                   : "ironclad")
            : ui::runtime::AdventureRuntime::instance()
                  .displayCharacterId();
    localPlayerDisplay_->refresh({
        characterId == "silent" ? "静默猎手" : "铁甲战士",
        characterId,
        playerHp_,
        playerMaxHp_,
        playerBlock_,
        static_cast<int>(hand_->getChildrenCount()),
        status,
        false,
        true,
    });
}

void BattleScene::finishCoreFeedback() {
    if (hasPendingCoreSnapshot_) {
        suppressCoreSnapshotFeedback_ = true;
        applyCoreSnapshot(pendingCoreSnapshot_);
        suppressCoreSnapshotFeedback_ = false;
        hasPendingCoreSnapshot_ = false;
        pendingCoreSnapshot_ = {};
    }
    coreFeedbackPlaying_ = false;
    if (pendingTurnStartRound_ > 0) {
        const int startedRound = pendingTurnStartRound_;
        pendingTurnStartRound_ = 0;
        toast_->show(
            "第 " + std::to_string(startedRound) + " 回合开始");
        updateHint(
            "第 " + std::to_string(startedRound) +
            " 回合开始，能量与手牌已刷新。");
    }
    if (coreFinishPending_) {
        return;
    }
    const auto self = std::find_if(
        coreSnapshot_.players.begin(),
        coreSnapshot_.players.end(),
        [this](const PlayerView& player) {
            return player.id == coreSnapshot_.selfPlayerId;
        });
    const bool turnEnded = coreSnapshot_.phase != BattlePhase::Player || self == coreSnapshot_.players.end() ||
                           !self->alive || self->turnEnded;
    if (turnEnded) stateMachine_.endTurn();
    else stateMachine_.reset();
    if (endTurnButton_) {
        endTurnButton_->setEnabled(!turnEnded);
    }
    if (turnEnded) {
        updateHint("当前无法出牌，等待战斗状态更新。");
        return;
    }
    updateHint(
        "第 " + std::to_string(coreSnapshot_.round) +
        " 回合：可以继续选择手牌。");
}

void BattleScene::rebuildCoreHand() {
    std::vector<ui::CardViewData> views;
    std::string characterId;
    if (networkMode_) {
        const auto self = std::find_if(
            coreSnapshot_.players.begin(),
            coreSnapshot_.players.end(),
            [this](const PlayerView& player) {
                return player.id == coreSnapshot_.selfPlayerId;
            });
        characterId =
            self != coreSnapshot_.players.end() &&
                    (self->characterId == "pathfinder" ||
                     self->characterId == "silent")
                ? "silent"
                : "ironclad";
    } else {
        characterId =
            ui::runtime::AdventureRuntime::instance()
                .displayCharacterId();
    }
    for (const auto& card : coreSnapshot_.selfHand) {
        const auto definition =
            cardCatalog().find(card.definitionId);
        if (definition == cardCatalog().end()) {
            continue;
        }
        const auto& data = definition->second;
        views.push_back({
            characterId,
            card.instanceId,
            data.name,
            coreCardType(data.type),
            coreCardDescription(data),
            card.currentCost,
            data.target == TargetType::SingleEnemy,
            card.playable,
            card.definitionId,
            data.target == TargetType::SingleEnemy ||
                data.target == TargetType::AllEnemies,
        });
    }
    hand_->setCards(views);
    hand_->setEnergyAvailable(energy_);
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
            options.push_back({def.characterId, c.instanceId, def.name, coreCardType(def.type),
                coreCardDescription(def), c.currentCost, false, true, c.definitionId});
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
    if (networkMode_) {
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
            networkMode_
                ? "联机服务器未接受出牌请求"
                : "无法提交出牌请求");
        return;
    }
    // Keep the card in place until the authoritative exhaust event arrives.
    if (cardCatalog().at(played->definitionId).destination != Destination::Exhaust)
        hand_->removeCard(cardInstanceId);
    updateHint(
        networkMode_
            ? "等待联机服务器结算并返回新快照。"
            : "等待核心结算并返回新快照。");
}

void BattleScene::finishCoreBattle(const BattleSummary& summary) {
    closePotionMenu();
    coreSummary_ = summary;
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
    const BattlePhase result = coreSummary_.result;
    runAction(Sequence::create(
        DelayTime::create(0.8f),
        CallFunc::create([this, phase, result] {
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

void BattleScene::selectCard(const std::string& cardInstanceId) {
    if (corePotionPending_ || !stateMachine_.canAcceptInput()) {
        return;
    }
    if (coreMode_ || networkMode_) {
        const auto card = std::find_if(
            coreSnapshot_.selfHand.begin(),
            coreSnapshot_.selfHand.end(),
            [&cardInstanceId](const CardInstance& item) {
                return item.instanceId == cardInstanceId;
            });
        if (card == coreSnapshot_.selfHand.end()) {
            return;
        }
        const auto definition =
            cardCatalog().find(card->definitionId);
        if (definition == cardCatalog().end()) {
            toast_->show("核心返回了未知卡牌");
            return;
        }
        if (!card->playable) {
            toast_->show(
                card->unplayableReason.value_or(
                    "这张牌当前无法打出"));
            return;
        }
        const bool requiresTarget =
            definition->second.target == TargetType::SingleEnemy;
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
        if (requiresTarget) {
            updateHint("选择敌人目标，或把牌拖到敌人身上。");
            for (auto& enemy : enemies_) {
                enemy.highlight->setVisible(true);
            }
        } else {
            updateHint(
                "再次点击「" + definition->second.name +
                "」，或拖到自己身上释放。");
        }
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
    if (corePotionPending_ || coreFeedbackPlaying_ ||
        !stateMachine_.canAcceptInput()) {
        return;
    }
    if (coreMode_ || networkMode_) {
        const auto card = std::find_if(
            coreSnapshot_.selfHand.begin(),
            coreSnapshot_.selfHand.end(),
            [&cardInstanceId](const CardInstance& item) {
                return item.instanceId == cardInstanceId;
            });
        if (card == coreSnapshot_.selfHand.end() || !card->playable) {
            cancelSelection();
            return;
        }
        const auto definition =
            cardCatalog().find(card->definitionId);
        if (definition == cardCatalog().end()) {
            cancelSelection();
            return;
        }
        if (definition->second.target == TargetType::SingleEnemy ||
            definition->second.target == TargetType::AllEnemies) {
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
                    stateMachine_.selectCard(
                        cardInstanceId, true, true);
                    hand_->select(cardInstanceId);
                    submitCoreCard(
                        cardInstanceId,
                        definition->second.target ==
                                TargetType::SingleEnemy
                            ? std::vector<EntityId>{
                                  static_cast<EntityId>(
                                      std::strtoul(
                                          enemy.entityId.c_str(),
                                          nullptr,
                                          10))}
                            : std::vector<EntityId>{});
                    return;
                }
            }
            if (definition->second.target == TargetType::AllEnemies) {
                const Vec2 origin =
                    Director::getInstance()->getVisibleOrigin();
                if (worldPosition.y > origin.y + 350.0f) {
                    stateMachine_.reset();
                    stateMachine_.selectCard(
                        cardInstanceId, false, true);
                    hand_->select(cardInstanceId);
                    submitCoreCard(cardInstanceId, {});
                    return;
                }
            }
        } else if (playerTarget_) {
            const Vec2 local =
                playerTarget_->convertToNodeSpace(worldPosition);
            if (Rect(
                    -playerTarget_->getContentSize().width * 0.5f,
                    -playerTarget_->getContentSize().height * 0.5f,
                    playerTarget_->getContentSize().width,
                    playerTarget_->getContentSize().height)
                    .containsPoint(local)) {
                stateMachine_.reset();
                stateMachine_.selectCard(
                    cardInstanceId, false, true);
                hand_->select(cardInstanceId);
                submitCoreCard(cardInstanceId, {});
                return;
            }
            const Vec2 origin =
                Director::getInstance()->getVisibleOrigin();
            if (worldPosition.y > origin.y + 350.0f) {
                stateMachine_.reset();
                stateMachine_.selectCard(
                    cardInstanceId, false, true);
                hand_->select(cardInstanceId);
                submitCoreCard(cardInstanceId, {});
                return;
            }
        }
        cancelSelection();
        return;
    }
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
    if (coreMode_ || networkMode_) {
        submitCoreCard(cardInstanceId, {});
        return;
    }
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
    if (!stateMachine_.chooseTarget(entityId)) return;
    const std::string cardId = stateMachine_.selectedCardId();
    if (coreMode_ || networkMode_) {
        for (auto& enemy : enemies_) enemy.highlight->setVisible(false);
        submitCoreCard(cardId, {static_cast<EntityId>(std::strtoul(entityId.c_str(), nullptr, 10))});
        return;
    }
    if (!stateMachine_.beginCommand()) return;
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
    if (enemy->hp <= 0) {
        animateEnemyDeath(*enemy);
    }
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
    if (networkMode_) {
        const auto& snapshot = coreSnapshot_;
        const auto& chapter =
            ui::runtime::CoopNetworkRuntime::instance().chapter();
        const auto self = std::find_if(
            snapshot.players.begin(),
            snapshot.players.end(),
            [&snapshot](const PlayerView& player) {
                return player.id == snapshot.selfPlayerId;
            });
        if (self != snapshot.players.end()) {
            playerHp_ = self->hp;
            playerMaxHp_ = self->maxHp;
            playerBlock_ = self->block;
            energy_ = self->energy;
            maxEnergy_ = self->maxEnergy;
            drawCount_ = static_cast<int>(self->drawCount);
            discardCount_ = static_cast<int>(self->discardCount);
        }
        energyOrb_->setEnergy(energy_, maxEnergy_);
        energyOrb_->setHighlighted(energy_ == 0);
        drawPile_->setCount(drawCount_);
        discardPile_->setCount(discardCount_);
        hand_->setEnergyAvailable(energy_);
        handCountLabel_->setString(
            "手牌 " +
            std::to_string(snapshot.selfHand.size()) + "/10");

        std::size_t teammateIndex = 0;
        for (const auto& player : snapshot.players) {
            const bool local = player.id == snapshot.selfPlayerId;
            const bool isSilent =
                player.characterId == "pathfinder" ||
                player.characterId == "silent";
            const std::string artwork =
                isSilent ? "silent" : "ironclad";
            const std::string character =
                isSilent ? "静默猎手" : "铁甲战士";
            std::string status = "状态：无";
            const std::string statusText =
                coreStatusText(player.statuses);
            if (!statusText.empty()) {
                status = "状态：" + statusText;
            }
            if (local) {
                if (localPlayerDisplay_) {
                    localPlayerDisplay_->refresh({
                        character,
                        artwork,
                        player.hp,
                        player.maxHp,
                        player.block,
                        static_cast<int>(player.handCount),
                        status,
                        player.turnEnded,
                        true,
                    });
                }
            } else if (teammateIndex < teammates_.size()) {
                auto& teammate = teammates_[teammateIndex++];
                teammate.hp = player.hp;
                teammate.maxHp = player.maxHp;
                teammate.block = player.block;
                teammate.handCount =
                    static_cast<int>(player.handCount);
                teammate.status = status;
                teammate.turnEnded = player.turnEnded;
                teammate.panel->refresh({
                    player.nickname,
                    artwork,
                    player.hp,
                    player.maxHp,
                    player.block,
                    teammate.handCount,
                    status,
                    player.turnEnded,
                    false,
                });
            }
        }

        for (auto& display : enemies_) {
            const EntityId id = static_cast<EntityId>(
                std::strtoul(
                    display.entityId.c_str(), nullptr, 10));
            const auto enemy = std::find_if(
                snapshot.enemies.begin(),
                snapshot.enemies.end(),
                [id](const EnemyView& item) {
                    return item.id == id;
                });
            if (enemy == snapshot.enemies.end()) {
                continue;
            }
            const int previousHp = display.hp;
            display.hp = enemy->hp;
            display.maxHp = enemy->maxHp;
            display.block = enemy->block;
            display.intent = coreIntentText(enemy->intent);
            display.status = coreStatusText(enemy->statuses);
            display.panel->refresh({
                display.monsterId,
                enemy->name,
                enemy->hp,
                enemy->maxHp,
                enemy->block,
                display.intent,
                display.status,
                boss_,
            });
            display.panel->setVisible(enemy->alive);
            if (!suppressCoreSnapshotFeedback_ &&
                previousHp > 0 &&
                display.hp < previousHp) {
                playAttackFeedback(display.panel);
            }
            if (!suppressCoreSnapshotFeedback_ &&
                previousHp > 0 && display.hp <= 0) {
                animateEnemyDeath(display);
            }
        }

        int floor = 1;
        std::string roomAsset =
            boss_ ? "map_chest_boss" : "map_monster";
        std::string roomName =
            boss_ ? "Boss" : "普通战斗";
        const int currentNodeId =
            chapter.value("currentNodeId", 0);
        for (const auto& node : chapter["map"]["nodes"]) {
            if (node.value("id", 0) != currentNodeId) {
                continue;
            }
            const std::string type =
                node.value("type", std::string("BATTLE"));
            floor = node.value("floor", 0) + 1;
            roomAsset =
                type == "ELITE"
                    ? "map_elite"
                    : type == "BOSS"
                          ? "map_chest_boss"
                          : type == "REST"
                                ? "map_rest"
                                : type == "SHOP"
                                      ? "map_shop"
                                      : type == "TREASURE"
                                            ? "map_chest"
                                            : "map_monster";
            roomName =
                type == "ELITE"
                    ? "精英"
                    : type == "BOSS"
                          ? "Boss"
                          : type == "REST"
                                ? "营火"
                                : type == "SHOP"
                                      ? "商店"
                                      : type == "TREASURE"
                                            ? "宝箱"
                                            : "普通战斗";
            break;
        }

        if (hud_) {
            hud_->refresh({
                boss_ ? "Boss 战" : "双人战斗",
                self != snapshot.players.end() &&
                        (self->characterId == "pathfinder" ||
                         self->characterId == "silent")
                    ? "silent"
                    : "ironclad",
                playerHp_,
                playerMaxHp_,
                playerBlock_,
                chapter.value("gold", 0),
                1,
                floor,
                round_,
                static_cast<int>(
                    chapter["masterDeck"].size()),
                roomAsset,
                roomName,
                [&chapter] {
                    std::vector<std::string> relics;
                    for (const auto& relic : chapter["relicIds"]) {
                        if (relic.is_string()) {
                            relics.push_back(
                                relic.get<std::string>());
                        }
                    }
                    return relics;
                }(),
                snapshot.selfPotions,
                chapter.value("potionCapacity", 3),
            });
        }
        return;
    }
    if (coreMode_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        const auto& snapshot = coreSnapshot_;
        const auto self = std::find_if(
            snapshot.players.begin(),
            snapshot.players.end(),
            [&snapshot](const PlayerView& player) {
                return player.id == snapshot.selfPlayerId;
            });
        if (self != snapshot.players.end()) {
            playerHp_ = self->hp;
            playerMaxHp_ = self->maxHp;
            playerBlock_ = self->block;
            energy_ = self->energy;
            maxEnergy_ = self->maxEnergy;
            drawCount_ = static_cast<int>(self->drawCount);
            discardCount_ = static_cast<int>(self->discardCount);
        }
        energyOrb_->setEnergy(energy_, maxEnergy_);
        energyOrb_->setHighlighted(energy_ == 0);
        drawPile_->setCount(drawCount_);
        discardPile_->setCount(discardCount_);
        hand_->setEnergyAvailable(energy_);
        handCountLabel_->setString(
            "手牌 " + std::to_string(snapshot.selfHand.size()) +
            "/10");

        if (localPlayerDisplay_) {
            std::string status = "状态：无";
            const std::string statusText =
                self == snapshot.players.end()
                    ? ""
                    : coreStatusText(self->statuses);
            if (!statusText.empty()) {
                status = "状态：" + statusText;
            }
            localPlayerDisplay_->refresh({
                runtime.displayCharacterId() == "silent"
                    ? "静默猎手"
                    : "铁甲战士",
                runtime.displayCharacterId(),
                playerHp_,
                playerMaxHp_,
                playerBlock_,
                static_cast<int>(snapshot.selfHand.size()),
                status,
                self != snapshot.players.end() && self->turnEnded,
                true,
            });
        }

        for (auto& display : enemies_) {
            const EntityId id = static_cast<EntityId>(
                std::strtoul(display.entityId.c_str(), nullptr, 10));
            const auto enemy = std::find_if(
                snapshot.enemies.begin(),
                snapshot.enemies.end(),
                [id](const EnemyView& item) { return item.id == id; });
            if (enemy == snapshot.enemies.end()) {
                continue;
            }
            const int previousHp = display.hp;
            display.hp = enemy->hp;
            display.maxHp = enemy->maxHp;
            display.block = enemy->block;
            display.intent = coreIntentText(enemy->intent);
            display.status = coreStatusText(enemy->statuses);
            display.panel->refresh({
                display.monsterId,
                enemy->name,
                enemy->hp,
                enemy->maxHp,
                enemy->block,
                display.intent,
                display.status,
                boss_,
            });
            if (!suppressCoreSnapshotFeedback_ &&
                display.hp < previousHp) {
                playAttackFeedback(display.panel);
                showFloatingText(
                    this,
                    display.panel->getPosition() +
                        Vec2(0.0f, 35.0f),
                    "-" + std::to_string(previousHp - display.hp),
                    ui::danger());
            }
            if (!suppressCoreSnapshotFeedback_ &&
                display.hp <= 0) {
                animateEnemyDeath(display);
            }
        }

        int floor = 1;
        std::string roomAsset = boss_ ? "map_chest_boss" : "map_monster";
        std::string roomName = boss_ ? "Boss" : "普通战斗";
        if (const MapNode* node =
                runtime.findNode(runtime.adventure().currentNodeId)) {
            floor = node->floor + 1;
            roomName =
                node->type == "ELITE"
                    ? "精英"
                    : node->type == "BOSS"
                          ? "Boss"
                          : node->type == "REST"
                                ? "营火"
                                : node->type == "SHOP"
                                      ? "商店"
                                      : "普通战斗";
            roomAsset =
                node->type == "ELITE"
                    ? "map_elite"
                    : node->type == "BOSS"
                          ? "map_chest_boss"
                          : node->type == "REST"
                                ? "map_rest"
                                : node->type == "SHOP"
                                      ? "map_shop"
                                      : "map_monster";
        }
        std::vector<std::string> relicIds;
        if (self != snapshot.players.end()) {
            for (const auto& relic : self->relics) {
                relicIds.push_back(relic.relicId);
            }
        }
        hud_->refresh({
            boss_ ? "Boss 战" : "战斗",
            runtime.displayCharacterId(),
            playerHp_,
            playerMaxHp_,
            playerBlock_,
            runtime.adventure().gold,
            1,
            floor,
            round_,
            static_cast<int>(runtime.adventure().masterDeck.size()),
            roomAsset,
            roomName,
            relicIds,
            snapshot.selfPotions,
            runtime.adventure().potionCapacity,
        });
        return;
    }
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

void BattleScene::animateEnemyDeath(EnemyDemoState& enemy) {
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

void BattleScene::showPileOverlay(const std::string& title, int count) {
    closePileOverlay();
    pileTitle_ = title;
    std::vector<ui::CardViewData> pileCards;
    if ((coreMode_ || networkMode_) && (title == "抽牌堆" || title == "弃牌堆")) {
        const auto& cards = title == "抽牌堆" ? coreSnapshot_.selfDrawPile : coreSnapshot_.selfDiscardPile;
        const auto self = std::find_if(coreSnapshot_.players.begin(), coreSnapshot_.players.end(),
            [this](const PlayerView& player) { return player.id == coreSnapshot_.selfPlayerId; });
        const auto character = self != coreSnapshot_.players.end() &&
            (self->characterId == "pathfinder" || self->characterId == "silent") ? "silent" : "ironclad";
        for (const auto& instance : cards) {
            const auto definition = cardCatalog().find(instance.definitionId);
            if (definition == cardCatalog().end()) continue;
            const auto& card = definition->second;
            pileCards.push_back({character, instance.instanceId, card.name, coreCardType(card.type),
                coreCardDescription(card), instance.currentCost,
                card.target == TargetType::SingleEnemy, true, instance.definitionId,
                card.target == TargetType::SingleEnemy || card.target == TargetType::AllEnemies});
        }
        std::string summary = cards.empty() ? "牌堆为空" : "浏览模式 · 点击卡牌查看详情";
        if (self != coreSnapshot_.players.end()) {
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
        panel->setCloseHandler([this] { closePileOverlay(); });
        panel->setCards(pileCards);
        pileOverlay_ = panel;
        addChild(pileOverlay_, 20);
        return;
    }
    if (networkMode_) {
        const auto& chapter =
            ui::runtime::CoopNetworkRuntime::instance().chapter();
        if (title.find("牌组") != std::string::npos) {
            std::string characterId = "ironclad";
            if (coreSnapshot_.selfPlayerId != 0) {
                const auto self = std::find_if(
                    coreSnapshot_.players.begin(),
                    coreSnapshot_.players.end(),
                    [this](const PlayerView& player) {
                        return player.id ==
                               coreSnapshot_.selfPlayerId;
                    });
                if (self != coreSnapshot_.players.end() &&
                    (self->characterId == "pathfinder" ||
                     self->characterId == "silent")) {
                    characterId = "silent";
                }
            }
            std::size_t index = 0;
            for (const auto& item : chapter["masterDeck"]) {
                std::string definitionId;
                if (item.is_string()) {
                    definitionId = item.get<std::string>();
                } else if (item.is_object()) {
                    definitionId = item.value(
                        "definitionId", std::string{});
                    if (item.value("upgraded", false) && !definitionId.empty() &&
                        definitionId.back() != '+') definitionId += '+';
                }
                const auto definition =
                    cardCatalog().find(definitionId);
                if (definition == cardCatalog().end()) {
                    ++index;
                    continue;
                }
                const auto& card = definition->second;
                pileCards.push_back({
                    characterId,
                    "network-deck-" + std::to_string(index++),
                    card.name,
                    coreCardType(card.type),
                    coreCardDescription(card),
                    card.cost,
                    card.target == TargetType::SingleEnemy,
                    true,
                    definitionId,
                    card.target == TargetType::SingleEnemy ||
                        card.target == TargetType::AllEnemies,
                });
            }
            auto panel = ui::CardGridPanel::create(
                "牌组 · " +
                    std::to_string(pileCards.size()) + " 张",
                "浏览模式 · 点击卡牌查看详情",
                ui::CardGridPanel::Mode::Browse);
            panel->setCloseHandler([this] { closePileOverlay(); });
            panel->setCards(pileCards);
            pileOverlay_ = panel;
            addChild(pileOverlay_, 20);
            return;
        }
        auto panel = ui::CardGridPanel::create(
            title + " · " + std::to_string(count) + " 张",
            "后端当前只公开牌堆数量，牌堆顺序需由章节快照补充。",
            ui::CardGridPanel::Mode::Browse);
        panel->setCloseHandler([this] { closePileOverlay(); });
        panel->setCards({});
        pileOverlay_ = panel;
        addChild(pileOverlay_, 20);
        return;
    }
    if (coreMode_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (title.find("牌组") != std::string::npos) {
            const auto snapshot = runtime.adventure();
            for (std::size_t index = 0; index < snapshot.masterDeck.size(); ++index) {
                const auto& definitionId = snapshot.masterDeck[index];
                const auto definition =
                    cardCatalog().find(definitionId);
                if (definition == cardCatalog().end()) {
                    continue;
                }
                const auto& card = definition->second;
                pileCards.push_back({
                    runtime.displayCharacterId(),
                    "deck-" + std::to_string(index),
                    card.name,
                    coreCardType(card.type),
                    coreCardDescription(card),
                    card.cost,
                    card.target == TargetType::SingleEnemy,
                    true,
                    definitionId,
                    card.target == TargetType::SingleEnemy ||
                        card.target == TargetType::AllEnemies,
                });
            }
            auto panel = ui::CardGridPanel::create(
                "牌组 · " + std::to_string(pileCards.size()) + " 张",
                "浏览模式 · 点击卡牌查看详情",
                ui::CardGridPanel::Mode::Browse);
            panel->setCloseHandler([this] { closePileOverlay(); });
            panel->setCards(pileCards);
            pileOverlay_ = panel;
            addChild(pileOverlay_, 20);
            return;
        }
        auto panel = ui::CardGridPanel::create(
            title + " · " + std::to_string(count) + " 张",
            "Core 当前只提供牌堆数量，牌面顺序需由后端快照补齐。",
            ui::CardGridPanel::Mode::Browse);
        panel->setCloseHandler([this] { closePileOverlay(); });
        panel->setCards({});
        pileOverlay_ = panel;
        addChild(pileOverlay_, 20);
        return;
    }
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
    pileTitle_.clear();
    if (pileOverlay_) {
        pileOverlay_->removeFromParent();
        pileOverlay_ = nullptr;
    }
}

bool BattleScene::canUsePotion(std::size_t index) const {
    if ((networkMode_ && !networkGateway_) || corePotionPending_ ||
        !potionRequest_.empty() || pileOverlay_ || getChildByName("discard-picker") ||
        coreEndTurnPending_ || coreFinishPending_ || coreFeedbackPlaying_ ||
        !stateMachine_.canAcceptInput() || coreSnapshot_.phase != BattlePhase::Player ||
        index >= coreSnapshot_.selfPotions.size()) return false;
    return std::any_of(coreSnapshot_.players.begin(), coreSnapshot_.players.end(),
        [this](const PlayerView& player) {
            return player.id == coreSnapshot_.selfPlayerId && player.alive && !player.turnEnded;
        });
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
        if (networkMode_) {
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
    if (coreMode_ || networkMode_) {
        const auto self = std::find_if(coreSnapshot_.players.begin(), coreSnapshot_.players.end(),
            [this](const auto& player) { return player.id == coreSnapshot_.selfPlayerId; });
        if (coreSnapshot_.phase != BattlePhase::Player || self == coreSnapshot_.players.end() ||
            !self->alive || self->turnEnded || coreEndTurnPending_ || coreFeedbackPlaying_ ||
            !stateMachine_.canAcceptInput() || getChildByName("discard-picker")) return;
    }
    if (corePotionPending_) return;
    stateMachine_.reset();
    hand_->clearSelection();
    for (auto& enemy : enemies_) {
        enemy.highlight->setVisible(false);
    }

    if (coreMode_ || networkMode_) {
        std::string request;
        if (networkMode_) {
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
                networkMode_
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
            networkMode_
                ? "已结束回合，等待联机服务器返回行动结果。"
                : "已结束回合，等待核心返回敌人行动结果。");
        return;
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
    ui::SceneNavigator::replace(
        RewardScene::createScene(multiplayer_, localPlayerIsHost_));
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
        ui::SceneNavigator::push(
            AdventureMapScene::createScene(true, localPlayerIsHost_, "返回战斗"));
        return;
    }
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(false, true, "返回战斗"));
}

}  // namespace frontend
