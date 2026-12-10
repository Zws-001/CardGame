#include "ui/scenes/MainMenuScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/scenes/CharacterSelectScene.h"
#include "ui/scenes/MultiplayerScene.h"

USING_NS_CC;

namespace frontend {

Scene* MainMenuScene::createScene() {
    return MainMenuScene::create();
}

bool MainMenuScene::init() {
    if (!Scene::init()) {
        return false;
    }

    const Size visibleSize = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visibleSize.width * 0.5f,
        origin.y + visibleSize.height * 0.5f);

    Director::getInstance()->setClearColor(
        ui::toColor4F(ui::background()));

    ui::addLabel(
        this,
        "SPIRE ADVENTURE",
        62.0f,
        Vec2(center.x, center.y + 190.0f),
        ui::ink());
    ui::addLabel(
        this,
        "联机卡组构筑冒险",
        25.0f,
        Vec2(center.x, center.y + 125.0f),
        ui::inkMuted());

    auto menu = Menu::create(
        ui::makeMenuButton(
            "单机冒险",
            Vec2(center.x, center.y + 55.0f),
            [this] { startSinglePlayer(); }),
        ui::makeMenuButton(
            "联机合作",
            Vec2(center.x, center.y - 10.0f),
            [this] { startMultiplayer(); }),
        ui::makeMenuButton(
            "退出游戏",
            Vec2(center.x, center.y - 78.0f),
            [this] { exitGame(); }),
        nullptr);
    for (auto* child : menu->getChildren()) {
        if (auto* item = dynamic_cast<MenuItemLabel*>(child)) {
            item->getLabel()->setPosition(0.0f, 0.0f);
        }
    }
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    ui::addLabel(
        this,
        "Cocos2d-x 4  ·  前端界面基础",
        17.0f,
        Vec2(center.x, origin.y + 56.0f),
        ui::inkMuted());

    return true;
}

void MainMenuScene::startSinglePlayer() {
    ui::SceneNavigator::replace(CharacterSelectScene::createScene(), 0.22f);
}

void MainMenuScene::startMultiplayer() {
    ui::SceneNavigator::replace(MultiplayerScene::createScene(), 0.22f);
}

void MainMenuScene::exitGame() {
    Director::getInstance()->end();
}

}  // namespace frontend
