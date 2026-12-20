#include "ui/scenes/ResultScene.h"

#include "ui/SceneNavigator.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/scenes/CharacterSelectScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/MultiplayerScene.h"
#include "ui/scenes/RoomScene.h"

USING_NS_CC;

namespace frontend {

Scene* ResultScene::createScene(
    bool victory,
    bool multiplayer,
    bool localPlayerIsHost,
    bool floorComplete) {
    return ui::makeNode(&ResultScene::initWithOptions, victory, multiplayer, localPlayerIsHost, floorComplete);
}

bool ResultScene::initWithOptions(
    bool victory,
    bool multiplayer,
    bool localPlayerIsHost,
    bool floorComplete) {
    if (!Scene::init()) {
        return false;
    }
    victory_ = victory;
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    floorComplete_ = floorComplete;
    const Vec2 center = ui::visibleCenter();
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addLabel(
        this,
        floorComplete_
            ? (multiplayer_ ? "联机第一层完成" : "第一层完成")
            : (multiplayer_
                   ? (victory_ ? "联机战斗胜利" : "联机战斗失败")
                   : (victory_ ? "冒险胜利" : "冒险失败")),
        52.0f,
        Vec2(center.x, center.y + 120.0f),
        victory_ ? ui::ink() : ui::accent());
    ui::addLabel(
        this,
        floorComplete_
            ? "首领已击败，本层流程暂时结束。第二层将在后续版本开放。"
            : (victory_
                   ? (multiplayer_
                          ? "本场战斗已结束，队伍保持在联机流程中。"
                          : "已击败首领，第一层探索完成。")
                   : (multiplayer_ ? "队伍已撤离本场战斗。"
                                   : "生命耗尽，下次尝试其他路线。")),
        21.0f,
        Vec2(center.x, center.y + 65.0f),
        ui::inkMuted());
    if (!multiplayer_ && ui::runtime::AdventureRuntime::instance().historySaveFailed())
        ui::addLabel(this, "本局复盘保存失败", 19.f, center, ui::accent());
    if (multiplayer_ && !floorComplete_) {
        ui::addLabel(this, "本场结束后可返回房间或联机大厅", 19.0f, center, ui::inkMuted());
    }

    const bool returnToLobby = multiplayer_ && floorComplete_;
    auto* primary = ui::makeMenuButton(!multiplayer_ ? "重新开始" : returnToLobby ? "返回联机大厅" : "返回联机房间",
        center + Vec2(0, -90), [this, returnToLobby] {
            if (!multiplayer_) restart();
            else if (returnToLobby) returnToMultiplayerLobby();
            else returnToRoom();
        }, 24);
    const bool showLobby = multiplayer_ && !floorComplete_;
    auto* secondary = ui::makeMenuButton(showLobby ? "返回联机大厅" : "返回主菜单", center + Vec2(0, -155),
        [this, showLobby] {
            if (showLobby) returnToMultiplayerLobby();
            else returnToMenu();
        }, 22);
    ui::addMenu(this, 3, primary, secondary);
    if (multiplayer_) schedule([this](float) { ui::pumpCoopScene(this); }, "result.connection");
    return true;
}

void ResultScene::restart() {
    ui::SceneNavigator::replace(CharacterSelectScene::createScene());
}

void ResultScene::returnToMenu() {
    if (multiplayer_) ui::runtime::CoopNetworkRuntime::instance().leave();
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

void ResultScene::returnToRoom() {
    ui::SceneNavigator::replace(RoomScene::createScene(localPlayerIsHost_));
}

void ResultScene::returnToMultiplayerLobby() {
    ui::runtime::CoopNetworkRuntime::instance().leave();
    ui::SceneNavigator::replace(MultiplayerScene::createScene());
}

}  // namespace frontend
