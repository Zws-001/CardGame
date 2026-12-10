#include "ui/scenes/EventScene.h"

#include <string>

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/widgets/TeammatePanel.h"

USING_NS_CC;

namespace frontend {

Scene* EventScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) EventScene();
    if (scene && scene->initWithOptions(multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool EventScene::initWithOptions(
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
        this,
        "Byrdonis Nest · 未知事件",
        40.0f,
        Vec2(center.x, origin.y + 650.0f));
    auto narrative = ui::makeLabel(
        "你看见一只巨大的蹒跚兽赶走了受伤的绿鸟。\n"
        "绿鸟逃进的壁龛里，只留下一枚无人看守的蛋。\n"
        "你的肚子咕咕作响……",
        20.0f,
        ui::ink(),
        Size(620.0f, 125.0f));
    narrative->setPosition(Vec2(origin.x + 390.0f, origin.y + 550.0f));
    narrative->setHorizontalAlignment(TextHAlignment::LEFT);
    narrative->setVerticalAlignment(TextVAlignment::CENTER);
    addChild(narrative, 2);

    auto illustrationPanel = ui::makePanel(Size(350.0f, 225.0f));
    illustrationPanel->setPosition(Vec2(origin.x + 970.0f, origin.y + 545.0f));
    addChild(illustrationPanel, 1);
    auto illustration = Node::create();
    illustration->setPosition(Vec2(origin.x + 970.0f, origin.y + 545.0f));
    addChild(illustration, 2);
    auto nest = DrawNode::create();
    nest->drawSolidCircle(
        Vec2::ZERO, 62.0f, 0.0f, 40, ui::toColor4F(Color4B(111, 73, 40, 255)));
    nest->drawCircle(
        Vec2::ZERO, 63.0f, 0.0f, 40, false, ui::toColor4F(ui::border()));
    nest->drawLine(
        Vec2(-75.0f, -16.0f),
        Vec2(75.0f, 18.0f),
        ui::toColor4F(Color4B(63, 42, 28, 255)));
    nest->drawLine(
        Vec2(-68.0f, 18.0f),
        Vec2(66.0f, -20.0f),
        ui::toColor4F(Color4B(145, 96, 51, 255)));
    illustration->addChild(nest);
    auto egg = DrawNode::create();
    egg->drawSolidCircle(
        Vec2::ZERO, 33.0f, 0.0f, 32, ui::toColor4F(Color4B(225, 207, 172, 255)));
    egg->drawCircle(
        Vec2::ZERO, 33.0f, 0.0f, 32, false, ui::toColor4F(ui::border()));
    egg->drawSolidCircle(
        Vec2(-13.0f, 8.0f), 4.0f, 0.0f, 16,
        ui::toColor4F(Color4B(156, 76, 69, 255)));
    egg->drawSolidCircle(
        Vec2(11.0f, -6.0f), 3.5f, 0.0f, 16,
        ui::toColor4F(Color4B(156, 76, 69, 255)));
    egg->setScaleY(1.18f);
    illustration->addChild(egg);

    const auto& players = ui::demo::CoopRunSession::instance().players();
    for (int playerIndex = 0; playerIndex < 2; ++playerIndex) {
        const float x = center.x + (playerIndex == 0 ? -230.0f : 230.0f);
        const auto& player = players[static_cast<std::size_t>(playerIndex)];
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
        playerPanels_[playerIndex]->setPosition(Vec2(x, origin.y + 365.0f));
        addChild(playerPanels_[playerIndex], 2);

        selectionLabels_[playerIndex] =
            ui::makeLabel("尚未选择", 17.0f, ui::inkMuted());
        selectionLabels_[playerIndex]->setPosition(Vec2(x, origin.y + 285.0f));
        addChild(selectionLabels_[playerIndex], 2);
    }

    auto p1Eat = ui::makeMenuButton(
        "吃掉鸟蛋\n最大生命 +7",
        Vec2(center.x - 310.0f, origin.y + 205.0f),
        [this] { chooseEggOption(0, 0); },
        18.0f);
    auto p1Take = ui::makeMenuButton(
        "带走鸟蛋\n加入任务牌",
        Vec2(center.x - 150.0f, origin.y + 205.0f),
        [this] { chooseEggOption(0, 1); },
        18.0f);
    auto p2Eat = ui::makeMenuButton(
        "吃掉鸟蛋\n最大生命 +7",
        Vec2(center.x + 150.0f, origin.y + 205.0f),
        [this] { chooseEggOption(1, 0); },
        18.0f);
    auto p2Take = ui::makeMenuButton(
        "带走鸟蛋\n加入任务牌",
        Vec2(center.x + 310.0f, origin.y + 205.0f),
        [this] { chooseEggOption(1, 1); },
        18.0f);
    optionButtons_[0] = {p1Eat, p1Take};
    optionButtons_[1] = {p2Eat, p2Take};

    exitLabel_ = ui::makeLabel("等待两人选择", 21.0f, ui::inkMuted());
    exitButton_ =
        MenuItemLabel::create(exitLabel_, [this](Ref*) { returnToMap(); });
    exitButton_->setPosition(Vec2(center.x, origin.y + 85.0f));
    exitButton_->setEnabled(false);

    auto menu = Menu::create(
        p1Eat, p1Take, p2Eat, p2Take, exitButton_, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 4);
    if (!multiplayer_) {
        playerPanels_[0]->setPosition(Vec2(center.x, origin.y + 365.0f));
        selectionLabels_[0]->setPosition(
            Vec2(center.x, origin.y + 285.0f));
        p1Eat->setPosition(Vec2(center.x - 90.0f, origin.y + 205.0f));
        p1Take->setPosition(Vec2(center.x + 90.0f, origin.y + 205.0f));
        playerPanels_[1]->setVisible(false);
        selectionLabels_[1]->setVisible(false);
        p2Eat->setVisible(false);
        p2Take->setVisible(false);
    }

    resultLabel_ = ui::makeLabel(
        "吃掉鸟蛋会永久提高最大生命；带走鸟蛋会将不可打出的任务牌加入牌组。",
        17.0f,
        ui::inkMuted(),
        Size(900.0f, 48.0f));
    resultLabel_->setPosition(Vec2(center.x, origin.y + 42.0f));
    resultLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    addChild(resultLabel_, 2);
    refreshUI();
    return true;
}

void EventScene::chooseEggOption(int playerIndex, int optionIndex) {
    const int activePlayers = multiplayer_ ? 2 : 1;
    if (playerIndex < 0 || playerIndex >= activePlayers ||
        choices_[static_cast<std::size_t>(playerIndex)] >= 0) {
        return;
    }
    auto& session = ui::demo::CoopRunSession::instance();
    if (optionIndex == 0) {
        session.gainMaxHp(playerIndex, 7);
    } else {
        session.addCard(playerIndex, "Byrdonis Egg");
    }
    choices_[static_cast<std::size_t>(playerIndex)] = optionIndex;

    if (choices_[0] >= 0 && (!multiplayer_ || choices_[1] >= 0) &&
        resultLabel_) {
        resultLabel_->setString(
            multiplayer_
                ? "事件选择已完成，两名玩家的模拟生命和牌组状态均已更新。"
                : "事件选择已完成，你的模拟生命和牌组状态已更新。");
    }
    refreshUI();
}

void EventScene::returnToMap() {
    if (choices_[0] < 0 || (multiplayer_ && choices_[1] < 0)) {
        return;
    }
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(multiplayer_, localPlayerIsHost_));
}

void EventScene::refreshUI() {
    const auto& players = ui::demo::CoopRunSession::instance().players();
    const int activePlayers = multiplayer_ ? 2 : 1;
    for (int playerIndex = 0; playerIndex < activePlayers; ++playerIndex) {
        const auto& player = players[static_cast<std::size_t>(playerIndex)];
        const int choice = choices_[static_cast<std::size_t>(playerIndex)];
        playerPanels_[playerIndex]->refresh({
            player.name + (playerIndex == 0 ? "（你）" : ""),
            player.character,
            player.hp,
            player.maxHp,
            0,
            static_cast<int>(player.deck.size()),
            choice < 0 ? "等待选择" : "已完成事件选择",
            false,
        });
        selectionLabels_[playerIndex]->setString(
            choice < 0 ? "尚未选择"
                       : (choice == 0 ? "吃掉鸟蛋：最大生命 +7"
                                      : "带走鸟蛋：任务牌已加入牌组"));
        selectionLabels_[playerIndex]->setTextColor(
            choice < 0 ? ui::inkMuted() : ui::accent());
        for (auto* button :
             optionButtons_[static_cast<std::size_t>(playerIndex)]) {
            button->setEnabled(choice < 0);
        }
    }

    const bool ready =
        choices_[0] >= 0 && (!multiplayer_ || choices_[1] >= 0);
    exitLabel_->setString(
        ready ? "返回地图"
              : (multiplayer_ ? "等待两人选择" : "请选择事件结果"));
    exitLabel_->setTextColor(ready ? ui::ink() : ui::inkMuted());
    exitButton_->setEnabled(ready);
}

}  // namespace frontend
