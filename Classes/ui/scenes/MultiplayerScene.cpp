#include "ui/scenes/MultiplayerScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/RoomScene.h"

USING_NS_CC;

namespace frontend {

Scene* MultiplayerScene::createScene() {
    return MultiplayerScene::create();
}

bool MultiplayerScene::init() {
    if (!Scene::init()) {
        return false;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));
    ui::demo::CoopRunSession::instance().reset();
    ui::demo::MultiplayerMapSession::instance().reset();

    ui::addLabel(
        this, "联机合作", 48.0f, Vec2(center.x, center.y + 180.0f));
    ui::addLabel(
        this,
        "创建房间或加入同一局域网中的房主",
        20.0f,
        Vec2(center.x, center.y + 130.0f),
        ui::inkMuted());

    auto menu = Menu::create(
        ui::makeMenuButton(
            "创建房间",
            Vec2(center.x, center.y + 30.0f),
            [this] { openRoom(true); },
            27.0f),
        ui::makeMenuButton(
            "加入房间",
            Vec2(center.x, center.y - 55.0f),
            [this] { openRoom(false); },
            27.0f),
        ui::makeMenuButton(
            "返回主菜单",
            Vec2(center.x, center.y - 145.0f),
            [this] { returnToMenu(); },
            21.0f),
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);
    return true;
}

void MultiplayerScene::openRoom(bool host) {
    ui::SceneNavigator::replace(RoomScene::createScene(host));
}

void MultiplayerScene::returnToMenu() {
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

}  // namespace frontend
