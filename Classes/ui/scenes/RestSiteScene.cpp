#include "ui/scenes/RestSiteScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/widgets/CardGridPanel.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/TeammatePanel.h"
#include "core/GameplayData.h"

USING_NS_CC;

namespace frontend {
namespace {

struct ForgeCardInfo {
    int cost = 1;
    std::string type;
    std::string currentEffect;
    std::string upgradedEffect;
};

ForgeCardInfo forgeCardInfo(const std::string& cardName) {
    if (cardName == "打击") {
        return {1, "攻击", "造成 6 点伤害", "造成 9 点伤害"};
    }
    if (cardName == "防御") {
        return {1, "技能", "获得 5 点格挡", "获得 8 点格挡"};
    }
    if (cardName == "痛击") {
        return {
            2,
            "攻击",
            "造成 8 点伤害，给予 2 层易伤",
            "造成 10 点伤害，给予 3 层易伤",
        };
    }
    if (cardName == "中和") {
        return {
            0,
            "攻击",
            "造成 3 点伤害，给予 1 层虚弱",
            "造成 4 点伤害，给予 2 层虚弱",
        };
    }
    if (cardName == "生存者") {
        return {1, "技能", "获得 8 点格挡", "获得 11 点格挡"};
    }
    return {1, "技能", "当前效果未知", "升级效果数值提高"};
}

std::string coreCardTypeName(CardType type) {
    if (type == CardType::Attack) {
        return "攻击";
    }
    if (type == CardType::Power) {
        return "能力";
    }
    return "技能";
}

std::string coreEffectText(
    const CardDefinition& card,
    bool upgraded) {
    std::string result;
    for (const auto& effect : card.effects) {
        int amount = effect.amount;
        if (upgraded) {
            switch (effect.type) {
                case EffectType::Damage:
                case EffectType::Block:
                    amount += 2;
                    break;
                case EffectType::Draw:
                case EffectType::Poison:
                case EffectType::Strength:
                    ++amount;
                    break;
                default:
                    break;
            }
        }
        std::string text;
        switch (effect.type) {
            case EffectType::Damage:
                text = "造成 " + std::to_string(amount) + " 点伤害";
                if (effect.hitCount > 1) {
                    text += " " + std::to_string(effect.hitCount) + " 次";
                }
                break;
            case EffectType::Block:
                text = "获得 " + std::to_string(amount) + " 点格挡";
                break;
            case EffectType::Draw:
                text = "抽 " + std::to_string(amount) + " 张牌";
                break;
            case EffectType::Discard:
                text = "弃 " + std::to_string(amount) + " 张牌";
                break;
            case EffectType::Poison:
                text = "施加 " + std::to_string(amount) + " 层中毒";
                break;
            case EffectType::Weak:
                text = "施加 " + std::to_string(amount) + " 层虚弱";
                break;
            case EffectType::Vulnerable:
                text = "施加 " + std::to_string(amount) + " 层易伤";
                break;
            case EffectType::Strength:
                text = "获得 " + std::to_string(amount) + " 点力量";
                break;
            case EffectType::Dexterity:
                text = "获得 " + std::to_string(amount) + " 点敏捷";
                break;
            case EffectType::MultiplyPoison:
                text = "使中毒层数变为 " +
                       std::to_string(amount) + " 倍";
                break;
            case EffectType::Metallicize:
                text = "获得 " + std::to_string(amount) +
                       " 层金属化：每回合结束获得格挡";
                break;
            case EffectType::Barricade:
                text = "格挡在回合开始时不再消失";
                break;
            case EffectType::NoxiousFumes:
                text = "每回合开始给予所有敌人 " +
                       std::to_string(amount) + " 层中毒";
                break;
            case EffectType::DoubleBlock:
                text = "将当前格挡翻倍";
                break;
            case EffectType::BlockDamage:
                text = "造成等同于当前格挡的伤害";
                break;
            case EffectType::ConditionalDamage:
                text = "若目标中毒，额外造成 " +
                       std::to_string(amount) + " 点伤害";
                break;
            default:
                text = "效果由 Core 结算";
                break;
        }
        if (!result.empty()) {
            result += "；";
        }
        result += text;
    }
    return result.empty() ? "无额外效果" : result;
}

}  // namespace

Scene* RestSiteScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) RestSiteScene();
    if (scene && scene->initWithOptions(multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool RestSiteScene::initWithOptions(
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
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    if (!multiplayer_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (runtime.active() &&
            runtime.adventure().phase == "REST") {
            return buildOriginalRestCore();
        }
    } else {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        if (network.active() && network.hasChapter()) {
            networkMode_ = true;
            return buildNetworkRest();
        }
        return buildOriginalRestCoop();
    }

    ui::addLabel(
        this, "营火", 44.0f, Vec2(center.x, origin.y + 930.0f));
    ui::addLabel(
        this,
        multiplayer_
            ? "双人合作营火：每人选择休息、锻造或为另一名玩家愈合。"
            : "单人营火：选择休息、锻造或愈合。",
        19.0f,
        Vec2(center.x, origin.y + 885.0f),
        ui::inkMuted());

    const auto& players = ui::demo::CoopRunSession::instance().players();
    for (int playerIndex = 0; playerIndex < 2; ++playerIndex) {
        const float x = center.x + (playerIndex == 0 ? -230.0f : 230.0f);
        playerPanels_[playerIndex] = ui::TeammatePanel::create({
            players[static_cast<std::size_t>(playerIndex)].name +
                (playerIndex == 0 ? "（你）" : ""),
            players[static_cast<std::size_t>(playerIndex)].character,
            players[static_cast<std::size_t>(playerIndex)].hp,
            players[static_cast<std::size_t>(playerIndex)].maxHp,
            0,
            static_cast<int>(
                players[static_cast<std::size_t>(playerIndex)].deck.size()),
            "等待选择",
            false,
        });
        playerPanels_[playerIndex]->setPosition(Vec2(x, origin.y + 480.0f));
        addChild(playerPanels_[playerIndex], 1);

        auto restArt = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterRest(
                players[static_cast<std::size_t>(playerIndex)].character ==
                        "静默猎手"
                    ? "silent"
                    : "ironclad"),
            Size(190.0f, 190.0f));
        if (restArt) {
            restArt->setPosition(Vec2(x, origin.y + 700.0f));
            addChild(restArt, 1);
        }

        actionStatus_[playerIndex] =
            ui::makeLabel("尚未选择", 17.0f, ui::inkMuted());
        actionStatus_[playerIndex]->setPosition(Vec2(x, origin.y + 395.0f));
        addChild(actionStatus_[playerIndex], 2);
    }

    auto player1Rest = ui::makeMenuButton(
        "休息",
        Vec2(center.x - 310.0f, origin.y + 315.0f),
        [this] { chooseAction(0, RestAction::Rest); },
        20.0f);
    auto player1Forge = ui::makeMenuButton(
        "锻造",
        Vec2(center.x - 310.0f, origin.y + 265.0f),
        [this] { chooseAction(0, RestAction::Forge); },
        20.0f);
    auto player1Mend = ui::makeMenuButton(
        "愈合",
        Vec2(center.x - 310.0f, origin.y + 215.0f),
        [this] { chooseAction(0, RestAction::Mend); },
        20.0f);
    auto player2Rest = ui::makeMenuButton(
        "休息",
        Vec2(center.x + 310.0f, origin.y + 315.0f),
        [this] { chooseAction(1, RestAction::Rest); },
        20.0f);
    auto player2Forge = ui::makeMenuButton(
        "锻造",
        Vec2(center.x + 310.0f, origin.y + 265.0f),
        [this] { chooseAction(1, RestAction::Forge); },
        20.0f);
    auto player2Mend = ui::makeMenuButton(
        "愈合",
        Vec2(center.x + 310.0f, origin.y + 215.0f),
        [this] { chooseAction(1, RestAction::Mend); },
        20.0f);
    actionButtons_[0] = {player1Rest, player1Forge, player1Mend};
    actionButtons_[1] = {player2Rest, player2Forge, player2Mend};

    auto p1RestIcon = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::restOptionArtwork("heal"), Size(54.0f, 38.0f));
    auto p1ForgeIcon = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::restOptionArtwork("smith"), Size(54.0f, 38.0f));
    auto p1MendIcon = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::restOptionArtwork("mend"), Size(54.0f, 38.0f));
    auto p2RestIcon = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::restOptionArtwork("heal"), Size(54.0f, 38.0f));
    auto p2ForgeIcon = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::restOptionArtwork("smith"), Size(54.0f, 38.0f));
    auto p2MendIcon = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::restOptionArtwork("mend"), Size(54.0f, 38.0f));
    for (auto* icon :
         {p1RestIcon, p1ForgeIcon, p1MendIcon,
          p2RestIcon, p2ForgeIcon, p2MendIcon}) {
        if (icon) {
            addChild(icon, 2);
        }
    }
    if (p1RestIcon) p1RestIcon->setPosition(Vec2(center.x - 365.0f, origin.y + 315.0f));
    if (p1ForgeIcon) p1ForgeIcon->setPosition(Vec2(center.x - 365.0f, origin.y + 265.0f));
    if (p1MendIcon) p1MendIcon->setPosition(Vec2(center.x - 365.0f, origin.y + 215.0f));
    if (p2RestIcon) p2RestIcon->setPosition(Vec2(center.x + 255.0f, origin.y + 315.0f));
    if (p2ForgeIcon) p2ForgeIcon->setPosition(Vec2(center.x + 255.0f, origin.y + 265.0f));
    if (p2MendIcon) p2MendIcon->setPosition(Vec2(center.x + 255.0f, origin.y + 215.0f));

    finishLabel_ = ui::makeLabel("等待两人选择", 22.0f, ui::inkMuted());
    finishButton_ =
        MenuItemLabel::create(finishLabel_, [this](Ref*) {
            if (resolved_) {
                returnToMap();
            } else {
                resolveRestSite();
            }
        });
    finishButton_->setPosition(Vec2(center.x, origin.y + 105.0f));
    finishButton_->setEnabled(false);

    auto menu = Menu::create(
        player1Rest,
        player1Forge,
        player1Mend,
        player2Rest,
        player2Forge,
        player2Mend,
        finishButton_,
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);
    if (!multiplayer_) {
        playerPanels_[0]->setPosition(Vec2(center.x, origin.y + 480.0f));
        actionStatus_[0]->setPosition(Vec2(center.x, origin.y + 395.0f));
        actionButtons_[0][0]->setPosition(
            Vec2(center.x, origin.y + 315.0f));
        actionButtons_[0][1]->setPosition(
            Vec2(center.x, origin.y + 265.0f));
        actionButtons_[0][2]->setVisible(false);
        if (p1RestIcon) p1RestIcon->setPosition(Vec2(center.x - 70.0f, origin.y + 315.0f));
        if (p1ForgeIcon) p1ForgeIcon->setPosition(Vec2(center.x - 70.0f, origin.y + 265.0f));
        if (p1MendIcon) p1MendIcon->setVisible(false);
        if (p2RestIcon) p2RestIcon->setVisible(false);
        if (p2ForgeIcon) p2ForgeIcon->setVisible(false);
        if (p2MendIcon) p2MendIcon->setVisible(false);
        playerPanels_[1]->setVisible(false);
        actionStatus_[1]->setVisible(false);
        for (auto* button : actionButtons_[1]) {
            button->setVisible(false);
        }
    }

    hint_ = ui::makeLabel(
        multiplayer_
            ? "休息恢复 30% 最大生命；锻造升级一张未升级牌；愈合为另一名玩家恢复 10 点生命。"
            : "休息恢复 30% 最大生命；锻造升级一张未升级牌。",
        17.0f,
        ui::inkMuted(),
        Size(900.0f, 52.0f));
    hint_->setPosition(Vec2(center.x, origin.y + 55.0f));
    hint_->setHorizontalAlignment(TextHAlignment::CENTER);
    addChild(hint_, 2);
    refreshUI();
    return true;
}

bool RestSiteScene::buildNetworkRest() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return false;
    }
    const auto& chapter = network.chapter();
    if (chapter.value("phase", std::string{}) != "REST") {
        if (chapter.value("phase", std::string{}) == "MAP") {
            scheduleUpdate();
            return true;
        }
        return false;
    }

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(5, 10, 8, 255)));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_bg"));
    if (background) {
        const float scale = std::max(
            visible.width /
                background->getContentSize().width,
            visible.height /
                background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        addChild(background, -5);
    }
    auto leftLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_log_left"),
        Size(285.0f, 185.0f));
    if (leftLog) {
        leftLog->setPosition(
            Vec2(center.x - 150.0f, center.y - 160.0f));
        addChild(leftLog, 0);
    }
    auto rightLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_log_right"),
        Size(285.0f, 180.0f));
    if (rightLog) {
        rightLog->setPosition(
            Vec2(center.x + 165.0f, center.y - 165.0f));
        addChild(rightLog, 0);
    }
    auto fire = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_fire"),
        Size(190.0f, 132.0f));
    if (fire) {
        fire->setPosition(
            Vec2(center.x, center.y - 190.0f));
        addChild(fire, 2);
    }
    auto flame = Sprite::create(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_flame"));
    if (flame) {
        flame->setScale(0.30f);
        flame->setPosition(
            Vec2(center.x, center.y - 145.0f));
        flame->setColor(Color3B(121, 232, 65));
        flame->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(flame, 4);
    }

    const bool silent =
        chapter.value("characterId", std::string{}) ==
        "pathfinder";
    auto character = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::characterRest(
            silent ? "silent" : "ironclad"),
        Size(235.0f, 235.0f));
    if (character) {
        character->setPosition(
            Vec2(center.x - 245.0f, center.y - 150.0f));
        addChild(character, 1);
    }

    auto prompt = ui::makeLabel(
        chapter.value("waitingForPartner", false)
            ? "正在等待队友完成营火选择。"
            : "我该做什么呢？",
        33.0f,
        Color4B(246, 236, 208, 255));
    prompt->enableOutline(
        Color4B(8, 14, 10, 230), 3.0f);
    prompt->setPosition(
        Vec2(center.x,
             origin.y + visible.height - 205.0f));
    addChild(prompt, 5);

    ui::BattleHudData hudData;
    hudData.title = "营火";
    hudData.characterId =
        silent ? "silent" : "ironclad";
    hudData.hp = chapter.value("hp", 0);
    hudData.maxHp = chapter.value("maxHp", 0);
    hudData.gold = chapter.value("gold", 0);
    hudData.act = 1;
    int floor = 1;
    const int currentId =
        chapter.value("currentNodeId", 0);
    for (const auto& node : chapter["map"]["nodes"]) {
        if (node.value("id", 0) == currentId) {
            floor = node.value("floor", 0) + 1;
            break;
        }
    }
    hudData.floor = floor;
    hudData.deckCount =
        static_cast<int>(chapter["masterDeck"].size());
    hudData.roomType = "map_rest";
    hudData.roomName = "营火";
    for (const auto& relic : chapter["relicIds"]) {
        if (relic.is_string()) {
            hudData.relicIds.push_back(
                relic.get<std::string>());
        }
    }
    hudData.potionCapacity = 3;
    auto* hud = ui::BattleHud::create(
        hudData,
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, 100);

    const auto makeRestOption = [&](const char* name, const char* artwork, float offset, RestAction action) {
        auto* label = ui::makeLabel(name, 19.0f, Color4B(246, 236, 208, 255));
        auto* button = MenuItemLabel::create(label, [this, action](Ref*) { chooseAction(0, action); });
        button->setContentSize(Size(150.0f, 104.0f));
        button->setPosition(Vec2(center.x + offset, origin.y + visible.height - 378.0f));
        label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
        label->setPosition(Vec2(75.0f, 25.0f));
        if (auto* icon = ui::AssetLibrary::createSprite(
                ui::AssetLibrary::restOptionArtwork(artwork), Size(82.0f, 56.0f))) {
            icon->setPosition(Vec2(75.0f, 75.0f));
            button->addChild(icon);
        }
        return button;
    };
    auto* rest = makeRestOption("休息", "heal", -95.0f, RestAction::Rest);
    auto* forge = makeRestOption("锻造", "smith", 95.0f, RestAction::Forge);
    actionButtons_[0] = {rest, forge, nullptr};
    auto menu = Menu::create(rest, forge, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 6);

    networkHint_ = ui::makeLabel(
        chapter.value("waitingForPartner", false)
            ? "你已处理完营火，正在等待队友。"
            : "休息恢复 30% 最大生命；锻造升级牌组中的一张牌。",
        18.0f,
        Color4B(241, 232, 205, 245),
        Size(900.0f, 54.0f));
    networkHint_->setHorizontalAlignment(
        TextHAlignment::CENTER);
    networkHint_->enableOutline(
        Color4B(8, 14, 10, 225), 2.0f);
    networkHint_->setPosition(
        Vec2(center.x, origin.y + 82.0f));
    addChild(networkHint_, 6);

    addChild(
        ui::makeRibbonBackButton(
            Vec2(origin.x + 90.0f, origin.y + 72.0f),
            [this] {
                if (networkHint_) {
                    networkHint_->setString(
                        "请先完成营火选择；双方完成后将返回地图。");
                }
            }),
        7);
    scheduleUpdate();
    return true;
}

void RestSiteScene::update(float delta) {
    if (!networkMode_ || Director::getInstance()->getRunningScene() != this) {
        return;
    }
    ui::runtime::CoopNetworkRuntime::instance().pump();
    syncNetworkRest(delta);
}

void RestSiteScene::syncNetworkRest(float delta) {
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
    if (!networkActionRequestId_.empty()) {
        const auto response = network.takeChapterActionResult(networkActionRequestId_);
        if (response && !response->success) {
            networkActionRequestId_.clear();
            setNetworkActionsEnabled(true);
            if (response->errorCode == "STALE_STATE") {
                network.requestChapterSnapshot();
                networkHint_->setString("队友刚完成了选择。请重新选择休息或锻造。");
            } else {
                networkHint_->setString(response->message.empty()
                    ? "营火选择未生效，请重新选择。"
                    : response->message);
            }
            return;
        }
        networkActionElapsed_ += delta;
        if (networkActionElapsed_ >= 2.0f && !networkActionSyncRequested_) {
            networkActionSyncRequested_ = true;
            network.requestChapterSnapshot();
            networkHint_->setString("正在核对营火选择是否生效……");
        }
        if (networkActionElapsed_ >= 6.0f) {
            networkActionRequestId_.clear();
            setNetworkActionsEnabled(true);
            networkHint_->setString("未收到营火结果，请重新选择。");
        }
    }
}

bool RestSiteScene::submitNetworkRestAction(const char* action, std::size_t index) {
    if (!networkActionRequestId_.empty()) return false;
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    networkActionRequestId_ = network.chapterAction(action, {}, index, true);
    if (networkActionRequestId_.empty()) {
        networkHint_->setString(network.localError().empty() ? "无法提交营火选择。" : network.localError());
        return false;
    }
    networkActionElapsed_ = 0.0f;
    networkActionSyncRequested_ = false;
    setNetworkActionsEnabled(false);
    networkHint_->setString("已提交选择，等待房主确认……");
    return true;
}

void RestSiteScene::setNetworkActionsEnabled(bool enabled) {
    for (auto* button : actionButtons_[0]) {
        if (button) button->setEnabled(enabled);
    }
}

bool RestSiteScene::buildOriginalRestCoop() {
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(5, 10, 8, 255)));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_bg"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        addChild(background, -5);
    }

    auto leftLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_log_left"),
        Size(285.0f, 185.0f));
    if (leftLog) {
        leftLog->setPosition(
            Vec2(center.x - 150.0f, center.y - 160.0f));
        addChild(leftLog, 0);
    }
    auto rightLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_log_right"),
        Size(285.0f, 180.0f));
    if (rightLog) {
        rightLog->setPosition(
            Vec2(center.x + 165.0f, center.y - 165.0f));
        addChild(rightLog, 0);
    }
    auto fire = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_fire"),
        Size(190.0f, 132.0f));
    if (fire) {
        fire->setPosition(
            Vec2(center.x, center.y - 190.0f));
        addChild(fire, 2);
    }
    auto flame = Sprite::create(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_flame"));
    if (flame) {
        flame->setScale(0.30f);
        flame->setPosition(
            Vec2(center.x, center.y - 145.0f));
        flame->setColor(Color3B(121, 232, 65));
        flame->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(flame, 4);
    }
    auto flameCore = Sprite::create(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_flame"));
    if (flameCore) {
        flameCore->setScale(0.22f);
        flameCore->setPosition(
            Vec2(center.x, center.y - 140.0f));
        flameCore->setColor(Color3B(230, 255, 132));
        flameCore->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(flameCore, 5);
    }

    auto& session = ui::demo::CoopRunSession::instance();
    const auto& players = session.players();
    for (int playerIndex = 0; playerIndex < 2; ++playerIndex) {
        const auto& player =
            players[static_cast<std::size_t>(playerIndex)];
        const float x = center.x + (playerIndex == 0 ? -245.0f : 245.0f);
        auto character = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterRest(
                player.character == "静默猎手"
                    ? "silent"
                    : "ironclad"),
            Size(235.0f, 235.0f));
        if (character) {
            character->setPosition(Vec2(x, center.y - 150.0f));
            addChild(character, 1);
        }

        playerPanels_[playerIndex] = ui::TeammatePanel::create({
            player.name + (playerIndex == 0 ? "（你）" : ""),
            player.character,
            player.hp,
            player.maxHp,
            0,
            static_cast<int>(player.deck.size()),
            "等待选择",
            false,
        });
        playerPanels_[playerIndex]->setPosition(
            Vec2(x, center.y - 270.0f));
        playerPanels_[playerIndex]->setScale(0.62f);
        playerPanels_[playerIndex]->setVisible(false);
        addChild(playerPanels_[playerIndex], 1);

        actionStatus_[playerIndex] =
            ui::makeLabel("尚未选择", 16.0f, ui::inkMuted());
        actionStatus_[playerIndex]->setPosition(
            Vec2(x, origin.y + visible.height - 495.0f));
        addChild(actionStatus_[playerIndex], 5);
    }

    auto prompt = ui::makeLabel(
        "我该做什么呢？",
        33.0f,
        Color4B(246, 236, 208, 255));
    prompt->enableOutline(Color4B(8, 14, 10, 230), 3.0f);
    prompt->setPosition(
        Vec2(center.x, origin.y + visible.height - 205.0f));
    addChild(prompt, 5);

    ui::BattleHudData hudData;
    const auto& local = players.front();
    hudData.title = "营火";
    hudData.characterId =
        local.character == "静默猎手" ? "silent" : "ironclad";
    hudData.hp = local.hp;
    hudData.maxHp = local.maxHp;
    hudData.gold = local.gold;
    hudData.act = 1;
    const auto& map = ui::demo::MultiplayerMapSession::instance();
    const auto* node = map.findNode(map.currentNodeId());
    hudData.floor = node ? node->row + 1 : 1;
    hudData.deckCount = static_cast<int>(local.deck.size());
    hudData.roomType = "map_rest";
    hudData.roomName = "营火";
    hudData.relicIds = local.relics;
    hudData.potionIds = local.potions;
    hudData.potionCapacity = local.potionCapacity;
    auto* hud = ui::BattleHud::create(
        hudData,
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, 100);

    struct Choice {
        RestAction action;
        const char* label;
        const char* artwork;
    };
    const std::array<Choice, 3> choices{{
        {RestAction::Rest, "休息", "heal"},
        {RestAction::Forge, "锻造", "smith"},
        {RestAction::Mend, "愈合", "mend"},
    }};
    auto* actionMenu = Menu::create();
    actionMenu->setPosition(Vec2::ZERO);
    addChild(actionMenu, 6);
    for (int playerIndex = 0; playerIndex < 2; ++playerIndex) {
        const float rowCenter =
            center.x + (playerIndex == 0 ? -255.0f : 255.0f);
        for (std::size_t option = 0; option < choices.size(); ++option) {
            const float x =
                rowCenter + (static_cast<float>(option) - 1.0f) * 88.0f;
            const float y = origin.y + visible.height - 355.0f;
            auto icon = ui::AssetLibrary::createSprite(
                ui::AssetLibrary::restOptionArtwork(
                    choices[option].artwork),
                Size(82.0f, 56.0f));
            if (icon) {
                icon->setPosition(Vec2(x, y));
                addChild(icon, 4);
            }
            auto* button = ui::makeMenuButton(
                choices[option].label,
                Vec2(x, y - 48.0f),
                [this, playerIndex, action = choices[option].action] {
                    chooseAction(playerIndex, action);
                },
                17.0f);
            actionButtons_[static_cast<std::size_t>(playerIndex)]
                          [option] = button;
            actionMenu->addChild(button);
        }
        auto owner = ui::makeLabel(
            players[static_cast<std::size_t>(playerIndex)].name +
                (playerIndex == 0 ? "（你）" : ""),
            18.0f,
            Color4B(241, 232, 205, 255));
        owner->enableOutline(Color4B(8, 14, 10, 225), 2.0f);
        owner->setPosition(Vec2(rowCenter, origin.y + visible.height - 315.0f));
        addChild(owner, 5);
    }

    finishLabel_ = ui::makeLabel("等待两人选择", 21.0f, ui::inkMuted());
    finishButton_ = MenuItemLabel::create(
        finishLabel_,
        [this](Ref*) {
            if (resolved_) {
                returnToMap();
            } else {
                resolveRestSite();
            }
        });
    finishButton_->setPosition(
        Vec2(center.x, origin.y + 78.0f));
    finishButton_->setEnabled(false);
    actionMenu->addChild(finishButton_);

    hint_ = ui::makeLabel(
        "休息恢复 30% 最大生命；锻造升级一张牌；愈合为队友恢复 10 点生命。",
        16.0f,
        Color4B(226, 217, 196, 235),
        Size(900.0f, 40.0f));
    hint_->setHorizontalAlignment(TextHAlignment::CENTER);
    hint_->setPosition(
        Vec2(center.x, origin.y + 122.0f));
    addChild(hint_, 5);

    addChild(
        ui::makeRibbonBackButton(
            Vec2(origin.x + 90.0f, origin.y + 72.0f),
            [this] { returnToMap(); }),
        110);
    refreshUI();
    return true;
}

bool RestSiteScene::buildCoreRest() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(95);
        addChild(background, -2);
    }
    auto restArt = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::characterRest(
            runtime.displayCharacterId()),
        Size(330.0f, 330.0f));
    if (restArt) {
        restArt->setPosition(Vec2(center.x, center.y + 105.0f));
        addChild(restArt, 1);
    }
    ui::addLabel(
        this,
        "营火",
        45.0f,
        Vec2(center.x, origin.y + visible.height - 92.0f));
    auto hpLabel = ui::makeLabel(
        "HP " + std::to_string(runtime.adventure().hp) + "/" +
            std::to_string(runtime.adventure().maxHp),
        23.0f,
        ui::accent());
    hpLabel->setPosition(Vec2(center.x, center.y - 80.0f));
    addChild(hpLabel, 2);

    auto menu = Menu::create(
        ui::makeMenuButton(
            "休息 · 恢复 30% 最大生命",
            Vec2(center.x - 210.0f, center.y - 180.0f),
            [this, &runtime, hpLabel] {
                const int before = runtime.adventure().hp;
                if (!runtime.rest()) {
                    return;
                }
                hpLabel->setString(
                    "HP " + std::to_string(runtime.adventure().hp) +
                    "/" +
                    std::to_string(runtime.adventure().maxHp) +
                    "  (+" +
                    std::to_string(runtime.adventure().hp - before) +
                    ")");
                runAction(Sequence::create(
                    DelayTime::create(0.9f),
                    CallFunc::create([] {
                        ui::SceneNavigator::replace(
                            AdventureMapScene::createScene(false, true));
                    }),
                    nullptr));
            },
            21.0f),
        ui::makeMenuButton(
            "锻造 · 升级一张牌",
            Vec2(center.x + 210.0f, center.y - 180.0f),
            [this, &runtime] {
                std::vector<ui::CardViewData> cards;
                const auto& deck = runtime.adventure().masterDeck;
                for (std::size_t index = 0;
                     index < deck.size();
                     ++index) {
                    const auto found =
                        gameplayData().cards.find(deck[index]);
                    if (found == gameplayData().cards.end()) {
                        continue;
                    }
                    const auto& card = found->second;
                    cards.push_back({
                        runtime.displayCharacterId(),
                        std::to_string(index),
                        card.name,
                        coreCardTypeName(card.type),
                        coreEffectText(card, false),
                        card.cost,
                        card.target == TargetType::SingleEnemy,
                        deck[index].empty() ||
                            deck[index].back() != '+',
                        deck[index],
                        card.target == TargetType::SingleEnemy ||
                            card.target == TargetType::AllEnemies,
                        coreEffectText(card, true),
                    });
                }
                auto panel = ui::CardGridPanel::create(
                    "锻造 · 当前牌组",
                    "点击一张未升级卡牌，由 Core 修改真实牌组。",
                    ui::CardGridPanel::Mode::Select);
                panel->setDetailProvider(
                    [&runtime](std::size_t index) {
                        const auto& deck =
                            runtime.adventure().masterDeck;
                        if (index >= deck.size()) {
                            return std::string("卡牌信息不可用");
                        }
                        const auto found =
                            gameplayData().cards.find(deck[index]);
                        if (found == gameplayData().cards.end()) {
                            return std::string("卡牌定义不可用");
                        }
                        const bool upgraded =
                            !deck[index].empty() &&
                            deck[index].back() == '+';
                        const auto& card = found->second;
                        return card.name +
                               (upgraded ? "（已升级）" : "") +
                               "\n\n当前：" +
                               coreEffectText(card, false) +
                               (upgraded
                                    ? ""
                                    : "\n\n升级后：" +
                                          coreEffectText(card, true) +
                                          "\n\n再次点击确认升级。");
                    });
                panel->setSelectionHandler(
                    [this, &runtime](std::size_t index) {
                        if (!runtime.controller().upgradeCard(index)) {
                            return;
                        }
                        ui::SceneNavigator::replace(
                            AdventureMapScene::createScene(false, true));
                    });
                panel->setCloseHandler(
                    [panel] { panel->removeFromParent(); });
                panel->setCards(cards);
                addChild(panel, 30);
            },
            21.0f),
        ui::makeMenuButton(
            "返回地图",
            Vec2(origin.x + 100.0f, origin.y + 55.0f),
            [this] {
                ui::SceneNavigator::replace(
                    AdventureMapScene::createScene(false, true));
            },
            18.0f),
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 4);
    return true;
}

bool RestSiteScene::buildOriginalRestCore() {
    auto& runtime = ui::runtime::AdventureRuntime::instance();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(5, 10, 8, 255)));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_bg"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        addChild(background, -5);
    }

    auto leftLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_log_left"),
        Size(285.0f, 185.0f));
    if (leftLog) {
        leftLog->setPosition(
            Vec2(center.x - 150.0f, center.y - 160.0f));
        addChild(leftLog, 0);
    }
    auto rightLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_log_right"),
        Size(285.0f, 180.0f));
    if (rightLog) {
        rightLog->setPosition(
            Vec2(center.x + 165.0f, center.y - 165.0f));
        addChild(rightLog, 0);
    }
    auto flame = Sprite::create(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_flame"));
    if (flame) {
        flame->setScale(0.30f);
        flame->setPosition(
            Vec2(center.x, center.y - 145.0f));
        flame->setColor(Color3B(121, 232, 65));
        flame->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(flame, 4);
    }
    auto flameCore = Sprite::create(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_flame"));
    if (flameCore) {
        flameCore->setScale(0.22f);
        flameCore->setPosition(
            Vec2(center.x, center.y - 140.0f));
        flameCore->setColor(Color3B(230, 255, 132));
        flameCore->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(flameCore, 5);
    }
    auto fire = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground("rest_overgrowth_fire"),
        Size(190.0f, 132.0f));
    if (fire) {
        fire->setPosition(
            Vec2(center.x, center.y - 190.0f));
        addChild(fire, 2);
    }
    auto character = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::characterRest(
            runtime.displayCharacterId()),
        Size(240.0f, 240.0f));
    if (character) {
        character->setPosition(
            Vec2(center.x - 245.0f, center.y - 145.0f));
        addChild(character, 1);
    }

    auto prompt = ui::makeLabel(
        "我该做什么？", 34.0f, Color4B(246, 236, 208, 255));
    prompt->enableOutline(Color4B(8, 14, 10, 230), 3.0f);
    prompt->setPosition(
        Vec2(center.x, origin.y + visible.height - 205.0f));
    addChild(prompt, 5);

    auto hudData = [&runtime] {
        ui::BattleHudData data;
        const auto& adventure = runtime.adventure();
        data.title = "营火";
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
        data.roomType = "map_rest";
        data.roomName = "营火";
        data.relicIds = adventure.relicIds;
        data.potionIds = adventure.potionIds;
        data.potionCapacity = adventure.potionCapacity;
        return data;
    };
    auto* hud = ui::BattleHud::create(
        hudData(),
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, 100);

    struct Option {
        std::string id;
        std::string label;
        std::string hint;
        std::function<void()> action;
    };
    std::vector<Option> options;
    const auto adventure = runtime.adventure();
    const int restAmount = adventure.maxHp * 3 / 10;
    options.push_back({
        "heal",
        "休息",
        "回复最大生命值的30%（" +
            std::to_string(restAmount) + "）。",
        [this, hud] {
            auto& active = ui::runtime::AdventureRuntime::instance();
            const int before = active.adventure().hp;
            if (!active.rest()) {
                return;
            }
            const auto& adventure = active.adventure();
            const int healed = adventure.hp - before;
            auto heal = ui::makeLabel(
                "+" + std::to_string(healed) + " HP",
                28.0f,
                Color4B(104, 219, 122, 255));
            heal->setPosition(
                Vec2(
                    Director::getInstance()->getVisibleOrigin().x +
                        260.0f,
                    Director::getInstance()->getVisibleOrigin().y +
                        350.0f));
            addChild(heal, 26);
            heal->runAction(Sequence::create(
                Spawn::create(
                    MoveBy::create(0.8f, Vec2(0.0f, 55.0f)),
                    FadeOut::create(0.8f),
                    nullptr),
                RemoveSelf::create(),
                nullptr));
            runAction(Sequence::create(
                DelayTime::create(1.0f),
                CallFunc::create([] {
                    ui::SceneNavigator::replace(
                        AdventureMapScene::createScene(false, true));
                }),
                nullptr));
        }});
    options.push_back({
        "smith",
        "锻造",
        "升级牌组中的一张牌。",
        [this] {
            auto& active = ui::runtime::AdventureRuntime::instance();
            std::vector<ui::CardViewData> cards;
            const auto& deck = active.adventure().masterDeck;
            for (std::size_t index = 0; index < deck.size(); ++index) {
                const auto found = gameplayData().cards.find(deck[index]);
                if (found == gameplayData().cards.end()) {
                    continue;
                }
                const auto& card = found->second;
                cards.push_back({
                    active.displayCharacterId(),
                    std::to_string(index),
                    card.name,
                    coreCardTypeName(card.type),
                    coreEffectText(card, false),
                    card.cost,
                    card.target == TargetType::SingleEnemy,
                    deck[index].empty() || deck[index].back() != '+',
                    deck[index],
                    card.target == TargetType::SingleEnemy ||
                        card.target == TargetType::AllEnemies,
                    coreEffectText(card, true),
                });
            }
            auto panel = ui::CardGridPanel::create(
                "锻造",
                "选择一张牌查看升级前后效果，再次点击确认。",
                ui::CardGridPanel::Mode::Select);
            panel->setDetailProvider(
                [&active](std::size_t index) {
                    const auto& deck = active.adventure().masterDeck;
                    if (index >= deck.size()) {
                        return std::string("卡牌信息不可用");
                    }
                    const auto found =
                        gameplayData().cards.find(deck[index]);
                    if (found == gameplayData().cards.end()) {
                        return std::string("卡牌定义不可用");
                    }
                    return found->second.name +
                           "\n\n当前：" +
                           coreEffectText(found->second, false) +
                           "\n\n升级后：" +
                           coreEffectText(found->second, true) +
                           "\n\n再次点击确认升级。";
                });
            panel->setSelectionHandler(
                    [this, &active, panel](std::size_t index) {
                    if (!active.controller().upgradeCard(index)) {
                        return;
                    }
                        panel->playSelectionSuccess();
                    runAction(Sequence::create(
                        DelayTime::create(1.0f),
                        CallFunc::create([] {
                            ui::SceneNavigator::replace(
                                AdventureMapScene::createScene(
                                    false, true));
                        }),
                        nullptr));
                });
            panel->setCloseHandler(
                [panel] { panel->removeFromParent(); });
            panel->setCards(cards);
            addChild(panel, 30);
        }});

    const bool hasHatchRelic =
        std::any_of(
            adventure.relicIds.begin(),
            adventure.relicIds.end(),
            [](const std::string& id) {
                return id.find("egg") != std::string::npos ||
                       id.find("hatch") != std::string::npos;
            });
    if (hasHatchRelic) {
        options.push_back({
            "hatch",
            "孵化",
            "孵化当前遗物。",
            [this] {
                auto& active = ui::runtime::AdventureRuntime::instance();
                if (active.rest()) {
                    ui::SceneNavigator::replace(
                        AdventureMapScene::createScene(false, true));
                }
            }});
    }
    if (multiplayer_) {
        options.push_back({
            "mend",
            "愈合",
            "为队友恢复 10 点生命。",
            [this] {
                auto& active = ui::runtime::AdventureRuntime::instance();
                if (active.rest()) {
                    ui::SceneNavigator::replace(
                        AdventureMapScene::createScene(false, true));
                }
            }});
    }

    const float optionGap = 265.0f;
    const float startX =
        center.x -
        static_cast<float>(options.size() - 1) * optionGap * 0.5f;
    auto optionHint = ui::makeLabel(
        "",
        23.0f,
        Color4B(241, 232, 205, 255),
        Size(900.0f, 46.0f));
    optionHint->setHorizontalAlignment(TextHAlignment::CENTER);
    optionHint->setVerticalAlignment(TextVAlignment::CENTER);
    optionHint->enableOutline(Color4B(7, 12, 9, 235), 3.0f);
    optionHint->setPosition(
        Vec2(center.x, origin.y + visible.height - 500.0f));
    addChild(optionHint, 5);

    struct OptionHoverArea {
        Node* node = nullptr;
        std::string hint;
    };
    std::vector<OptionHoverArea> hoverAreas;
    for (std::size_t index = 0; index < options.size(); ++index) {
        const Vec2 position(
            startX + static_cast<float>(index) * optionGap,
            origin.y + visible.height - 355.0f);
        auto icon = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::restOptionArtwork(options[index].id),
            Size(225.0f, 145.0f));
        if (icon) {
            icon->setPosition(position);
            addChild(icon, 4);
        }
        auto label = ui::makeLabel(
            options[index].label,
            24.0f,
            Color4B(244, 233, 207, 255));
        label->enableOutline(Color4B(8, 12, 9, 235), 3.0f);
        label->setPosition(position + Vec2(0.0f, -96.0f));
        addChild(label, 5);

        auto hit = Node::create();
        hit->setPosition(position);
        addChild(hit, 6);
        hoverAreas.push_back({hit, options[index].hint});
        auto listener = EventListenerTouchOneByOne::create();
        listener->setSwallowTouches(true);
        listener->onTouchBegan = [hit](Touch* touch, Event*) {
            const Vec2 local =
                hit->convertToNodeSpace(touch->getLocation());
            return Rect(-112.5f, -72.5f, 225.0f, 145.0f)
                .containsPoint(local);
        };
        listener->onTouchEnded =
            [hit, action = options[index].action](Touch* touch, Event*) {
                const Vec2 local =
                    hit->convertToNodeSpace(touch->getLocation());
                if (Rect(-112.5f, -72.5f, 225.0f, 145.0f)
                        .containsPoint(local) &&
                    action) {
                    action();
                }
            };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            listener, hit);
    }

    auto hover = EventListenerMouse::create();
    hover->onMouseMove =
        [hoverAreas, optionHint](Event* event) {
            auto* mouse = dynamic_cast<EventMouse*>(event);
            if (!mouse) {
                return;
            }
            for (const auto& area : hoverAreas) {
                if (!area.node) {
                    continue;
                }
                const Vec2 local =
                    area.node->convertToNodeSpace(
                        mouse->getLocationInView());
                if (Rect(
                        -112.5f,
                        -72.5f,
                        225.0f,
                        145.0f)
                        .containsPoint(local)) {
                    optionHint->setString(area.hint);
                    return;
                }
            }
            optionHint->setString("");
        };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        hover, this);

    auto back = ui::makeMenuButton(
        "返回地图",
        Vec2(origin.x + 105.0f, origin.y + 48.0f),
        [this] {
            ui::SceneNavigator::replace(
                AdventureMapScene::createScene(false, true));
        },
        18.0f);
    auto menu = Menu::create(back, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 6);
    return true;
}

void RestSiteScene::chooseAction(int playerIndex, RestAction action) {
    if (networkMode_) {
        if (playerIndex != 0 ||
            !networkActionRequestId_.empty() ||
            action == RestAction::Mend) {
            return;
        }
        if (action == RestAction::Forge) {
            selections_[0] = RestAction::Forge;
            openForgeOverlay(0);
            return;
        }
        submitNetworkRestAction("REST");
        return;
    }
    const int activePlayers = multiplayer_ ? 2 : 1;
    if (resolved_ || playerIndex < 0 || playerIndex >= activePlayers ||
        actionCommitted_[static_cast<std::size_t>(playerIndex)]) {
        return;
    }
    if (action == RestAction::Forge &&
        forgeResults_[static_cast<std::size_t>(playerIndex)].empty()) {
        selections_[static_cast<std::size_t>(playerIndex)] = action;
        refreshUI();
        openForgeOverlay(playerIndex);
        return;
    }

    selections_[static_cast<std::size_t>(playerIndex)] = action;
    auto& session = ui::demo::CoopRunSession::instance();
    if (action == RestAction::Rest) {
        const int amount = static_cast<int>(std::ceil(
            static_cast<float>(
                session.players()[static_cast<std::size_t>(playerIndex)].maxHp) *
            0.30f));
        restHealAmounts_[static_cast<std::size_t>(playerIndex)] =
            session.heal(playerIndex, amount);
        actionCommitted_[static_cast<std::size_t>(playerIndex)] = true;
        refreshUI(true);
        return;
    }
    if (action == RestAction::Mend) {
        const int targetIndex = 1 - playerIndex;
        restHealAmounts_[static_cast<std::size_t>(targetIndex)] =
            session.heal(targetIndex, 10);
        actionCommitted_[static_cast<std::size_t>(playerIndex)] = true;
        refreshUI(true);
        return;
    }
    refreshUI();
}

void RestSiteScene::openForgeOverlay(int playerIndex) {
    if (forgePanel_ || forgePlayerIndex_ >= 0) {
        return;
    }
    if (networkMode_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        if (!network.hasChapter() || playerIndex != 0) {
            return;
        }
        std::vector<std::string> deck;
        const auto& rawDeck =
            network.chapter()["masterDeck"];
        for (const auto& item : rawDeck) {
            deck.push_back(
                item.is_string()
                    ? item.get<std::string>()
                    : item.value(
                          "definitionId",
                          std::string{}));
        }
        std::vector<ui::CardViewData> cards;
        std::vector<std::size_t> deckSlots;
        const bool silent =
            network.chapter().value(
                "characterId", std::string{}) ==
            "pathfinder";
        const std::string characterId =
            silent ? "silent" : "ironclad";
        for (std::size_t index = 0;
             index < deck.size();
             ++index) {
            std::string id = deck[index];
            const bool upgraded =
                !id.empty() && id.back() == '+';
            if (upgraded) {
                id.pop_back();
            }
            const auto definition =
                gameplayData().cards.find(id);
            if (definition == gameplayData().cards.end()) {
                continue;
            }
            const auto& card = definition->second;
            deckSlots.push_back(index);
            cards.push_back({
                characterId,
                std::to_string(index),
                card.name +
                    (upgraded ? "+" : ""),
                coreCardTypeName(card.type),
                coreEffectText(card, upgraded),
                card.cost,
                card.target == TargetType::SingleEnemy,
                !upgraded,
                id,
                card.target == TargetType::SingleEnemy ||
                    card.target == TargetType::AllEnemies,
                coreEffectText(card, true),
            });
        }
        if (std::none_of(cards.begin(), cards.end(), [](const auto& card) { return card.playable; })) {
            selections_[0] = RestAction::None;
            networkHint_->setString("牌组中没有可锻造的卡牌，可以选择休息。");
            return;
        }
        forgePlayerIndex_ = 0;
        forgePanel_ = ui::CardGridPanel::create(
            "锻造",
            "点击一张未升级的牌，确认后由后端升级。",
            ui::CardGridPanel::Mode::Select);
        forgePanel_->setDetailProvider(
            [deck, deckSlots](std::size_t index) {
                if (index >= deckSlots.size()) {
                    return std::string(
                        "卡牌信息不可用");
                }
                std::string id = deck[deckSlots[index]];
                const bool upgraded =
                    !id.empty() && id.back() == '+';
                if (upgraded) {
                    id.pop_back();
                }
                const auto definition =
                    gameplayData().cards.find(id);
                if (definition ==
                    gameplayData().cards.end()) {
                    return std::string(
                        "卡牌信息不可用");
                }
                const auto& card = definition->second;
                return card.name +
                       (upgraded ? "\n已升级"
                                 : "\n尚未升级") +
                       "\n\n费用 " +
                       std::to_string(card.cost) +
                       " · " +
                       coreCardTypeName(card.type) +
                       "\n\n当前：" +
                       coreEffectText(card, upgraded) +
                       (upgraded
                            ? ""
                            : "\n\n升级后：" +
                                  coreEffectText(card, true) +
                                  "\n\n再次点击确认升级。");
            });
        forgePanel_->setCloseHandler(
            [this] { closeForgeOverlay(true); });
        forgePanel_->setSelectionHandler(
            [this, deckSlots](std::size_t index) {
                if (index < deckSlots.size() && submitNetworkRestAction("UPGRADE_CARD", deckSlots[index])) {
                    closeForgeOverlay(false);
                }
            });
        forgePanel_->setCards(cards);
        addChild(forgePanel_, 30);
        return;
    }
    forgePlayerIndex_ = playerIndex;
    const auto& players = ui::demo::CoopRunSession::instance().players();
    const auto& player = players[static_cast<std::size_t>(playerIndex)];
    forgePanel_ = ui::CardGridPanel::create(
        player.name + " · 锻造",
        "第一次点击查看升级效果，再次点击同一张牌确认。",
        ui::CardGridPanel::Mode::Select);

    std::vector<ui::CardViewData> cardData;
    const std::string characterId =
        player.character == "静默猎手" ? "silent" : "ironclad";
    for (std::size_t index = 0; index < player.deck.size(); ++index) {
        std::string cardName = player.deck[index];
        const bool upgraded =
            !cardName.empty() && cardName.back() == '+';
        if (upgraded) {
            cardName.pop_back();
        }
        const ForgeCardInfo info = forgeCardInfo(cardName);
        cardData.push_back({
            characterId,
            std::to_string(index),
            cardName,
            info.type,
            info.currentEffect,
            info.cost,
            false,
            !upgraded,
            "",
            false,
            info.upgradedEffect,
        });
    }
    forgePanel_->setDetailProvider([this](std::size_t index) {
        const auto& deck =
            ui::demo::CoopRunSession::instance()
                .players()[static_cast<std::size_t>(forgePlayerIndex_)]
                .deck;
        if (index >= deck.size()) {
            return std::string("卡牌信息不可用");
        }
        std::string cardName = deck[index];
        const bool upgraded = !cardName.empty() && cardName.back() == '+';
        if (upgraded) {
            cardName.pop_back();
        }
        const ForgeCardInfo info = forgeCardInfo(cardName);
        return cardName +
               (upgraded ? "\n已升级" : "\n尚未升级") +
               "\n\n费用 " + std::to_string(info.cost) + " · " + info.type +
               "\n\n当前：" + info.currentEffect +
               "\n\n升级后：" + info.upgradedEffect +
               (upgraded ? "" : "\n\n再次点击确认升级。");
    });
    forgePanel_->setCloseHandler([this] { closeForgeOverlay(true); });
    forgePanel_->setSelectionHandler([this](std::size_t index) {
        if (forgePlayerIndex_ < 0) {
            return;
        }
        auto& session = ui::demo::CoopRunSession::instance();
        const auto& deck =
            session.players()[static_cast<std::size_t>(forgePlayerIndex_)].deck;
        if (index >= deck.size()) {
            return;
        }
        const std::string upgradedName =
            deck[index] + "+";
        if (session.upgradeCardAt(forgePlayerIndex_, static_cast<int>(index))) {
            forgeResults_[static_cast<std::size_t>(forgePlayerIndex_)] =
                upgradedName;
            actionCommitted_[static_cast<std::size_t>(forgePlayerIndex_)] =
                true;
            selections_[static_cast<std::size_t>(forgePlayerIndex_)] =
                RestAction::Forge;
            closeForgeOverlay(false);
        }
    });
    forgePanel_->setCards(cardData);
    addChild(forgePanel_, 30);

    for (auto& playerButtons : actionButtons_) {
        for (auto* button : playerButtons) {
            button->setEnabled(false);
        }
    }
    finishButton_->setEnabled(false);
}

void RestSiteScene::closeForgeOverlay(bool cancelSelection) {
    if (forgePanel_) {
        forgePanel_->removeFromParent();
        forgePanel_ = nullptr;
    }
    if (cancelSelection && forgePlayerIndex_ >= 0) {
        selections_[static_cast<std::size_t>(forgePlayerIndex_)] =
            RestAction::None;
        actionCommitted_[static_cast<std::size_t>(forgePlayerIndex_)] = false;
    }
    forgePlayerIndex_ = -1;
    refreshUI();
}

void RestSiteScene::resolveRestSite() {
    const int activePlayers = multiplayer_ ? 2 : 1;
    if (resolved_ || selections_[0] == RestAction::None ||
        (multiplayer_ && selections_[1] == RestAction::None)) {
        return;
    }

    const auto& session = ui::demo::CoopRunSession::instance();
    std::string summary;
    for (int playerIndex = 0; playerIndex < activePlayers; ++playerIndex) {
        if (selections_[static_cast<std::size_t>(playerIndex)] ==
            RestAction::Forge) {
            const auto& forgeResult =
                forgeResults_[static_cast<std::size_t>(playerIndex)];
            summary +=
                session.players()[static_cast<std::size_t>(playerIndex)].name +
                (forgeResult.empty()
                     ? "未完成锻造"
                     : "锻造升级了「" + forgeResult + "」");
        } else {
            const auto action =
                selections_[static_cast<std::size_t>(playerIndex)];
            const int targetIndex =
                action == RestAction::Mend ? 1 - playerIndex : playerIndex;
            summary +=
                session.players()[static_cast<std::size_t>(playerIndex)].name +
                (action == RestAction::Mend ? "为队友恢复了 "
                                            : "恢复了 ") +
                std::to_string(
                    restHealAmounts_[static_cast<std::size_t>(targetIndex)]) +
                " 点生命";
        }
        if (playerIndex == 0) {
            summary += "；";
        }
    }

    resolved_ = true;
    if (hint_) {
        hint_->setString(summary + "。变更使用本地模拟状态。");
    }
    refreshUI();
}

void RestSiteScene::returnToMap() {
    if (networkMode_) {
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(multiplayer_, localPlayerIsHost_));
}

void RestSiteScene::refreshUI(bool animateHealth) {
    if (networkMode_) {
        return;
    }
    const auto& players = ui::demo::CoopRunSession::instance().players();
    const int activePlayers = multiplayer_ ? 2 : 1;
    for (int playerIndex = 0; playerIndex < activePlayers; ++playerIndex) {
        const auto& player = players[static_cast<std::size_t>(playerIndex)];
        const ui::TeammatePanelData panelData{
            player.name + (playerIndex == 0 ? "（你）" : ""),
            player.character,
            player.hp,
            player.maxHp,
            0,
            static_cast<int>(player.deck.size()),
            resolved_ ? "营火结算完成" : "营火",
            false,
        };
        if (animateHealth) {
            playerPanels_[playerIndex]->refreshAnimated(panelData);
        } else {
            playerPanels_[playerIndex]->refresh(panelData);
        }

        const auto action = selections_[static_cast<std::size_t>(playerIndex)];
        std::string text = "尚未选择";
        if (action == RestAction::Rest) {
            text = "已选择：休息 · +" +
                   std::to_string(
                       restHealAmounts_[static_cast<std::size_t>(playerIndex)]) +
                   " HP";
        } else if (action == RestAction::Forge) {
            const auto& forged =
                forgeResults_[static_cast<std::size_t>(playerIndex)];
            text = forged.empty() ? "锻造：请选择要升级的牌"
                                  : "已选择：锻造 · " + forged;
        } else if (action == RestAction::Mend) {
            text = "已选择：为队友愈合 +" +
                   std::to_string(
                       restHealAmounts_[static_cast<std::size_t>(1 - playerIndex)]) +
                   " HP";
        }
        actionStatus_[playerIndex]->setString(text);
        actionStatus_[playerIndex]->setTextColor(
            action == RestAction::None ? ui::inkMuted() : ui::accent());

        for (auto* button : actionButtons_[static_cast<std::size_t>(playerIndex)]) {
            if (button) {
                button->setEnabled(
                    !resolved_ &&
                    !actionCommitted_[static_cast<std::size_t>(playerIndex)] &&
                    forgeResults_[static_cast<std::size_t>(playerIndex)]
                        .empty());
            }
        }

    }

    const bool ready = selections_[0] != RestAction::None &&
                       (!multiplayer_ ||
                        selections_[1] != RestAction::None);
    finishLabel_->setString(
        resolved_ ? "返回地图"
                  : (ready ? "完成营火"
                           : (multiplayer_ ? "等待两人选择"
                                           : "请选择营火行动")));
    finishLabel_->setTextColor(ready || resolved_ ? ui::ink() : ui::inkMuted());
    finishButton_->setEnabled(ready || resolved_);
}

void RestSiteScene::openHudMap() {
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(
            multiplayer_, localPlayerIsHost_, "返回营火"));
}

void RestSiteScene::showHudDeck() {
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
        const bool upgraded =
            !id.empty() && id.back() == '+';
        if (upgraded) id.pop_back();
        const auto found = gameplayData().cards.find(id);
        if (found == gameplayData().cards.end()) {
            continue;
        }
        const auto& card = found->second;
        cards.push_back({
            characterId,
            "rest-deck-" + std::to_string(index),
            card.name + (upgraded ? "+" : ""),
            coreCardTypeName(card.type),
            coreEffectText(card, upgraded),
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
        "营火牌组 · 点击卡牌查看详情",
        ui::CardGridPanel::Mode::Browse);
    panel->setCloseHandler([panel] {
        panel->removeFromParent();
    });
    panel->setCards(cards);
    addChild(panel, 30);
}

}  // namespace frontend
