#include "ui/scenes/RestSiteScene.h"

#include <cmath>
#include <string>

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/widgets/CardGridPanel.h"
#include "ui/widgets/TeammatePanel.h"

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

void RestSiteScene::chooseAction(int playerIndex, RestAction action) {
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
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(multiplayer_, localPlayerIsHost_));
}

void RestSiteScene::refreshUI(bool animateHealth) {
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

}  // namespace frontend
