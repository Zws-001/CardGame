#include "ui/scenes/MainMenuScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/scenes/CharacterSelectScene.h"
#include "ui/scenes/MultiplayerScene.h"
#include "ui/scenes/ReplayScene.h"

#include <algorithm>

USING_NS_CC;

namespace frontend {
namespace {

constexpr const char* kDeveloperNote = "已支持联机和种子复盘";

}  // namespace

Scene* MainMenuScene::createScene() {
    return MainMenuScene::create();
}

bool MainMenuScene::init() {
    if (!Scene::init()) {
        return false;
    }

    const Size visibleSize = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center = ui::visibleCenter();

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
            "种子复盘",
            Vec2(center.x, center.y - 75.0f),
            [] { ui::SceneNavigator::push(ReplayScene::create()); }),
        ui::makeMenuButton(
            "退出游戏",
            Vec2(center.x, center.y - 140.0f),
            [this] { exitGame(); }),
        nullptr);
    for (auto* child : menu->getChildren()) {
        if (auto* item = dynamic_cast<MenuItemLabel*>(child)) {
            item->getLabel()->setPosition(0.0f, 0.0f);
        }
    }
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    const float noteWidth = std::min(350.0f, visibleSize.width * 0.24f);
    const float noteHeight = 290.0f;
    const Vec2 noteCenter(
        origin.x + visibleSize.width - noteWidth * 0.5f - 48.0f,
        origin.y + visibleSize.height * 0.52f);
    const float bottom = noteCenter.y - noteHeight * 0.5f;
    const float top = noteCenter.y + noteHeight * 0.5f;

    auto notePaper = DrawNode::create();
    ui::drawCutPanel(notePaper, noteCenter, Size(noteWidth, noteHeight), 24, Color4B(238, 226, 200, 244),
                     {Color4B(105, 76, 47, 245), 2.5f}, .955f, {Color4B(160, 127, 79, 180), 1.5f});
    addChild(notePaper, 1);

    const float ruleY = top - 88.0f;
    auto* noteTitle = ui::addCenteredLabel(this, "开发者的话", 22, Vec2(noteCenter.x, ruleY + 14),
                                           Color4B(83, 56, 34, 255), Size(noteWidth - 48, 38), 2);
    noteTitle->setAnchorPoint(Vec2::ANCHOR_MIDDLE_BOTTOM);

    auto noteRule = DrawNode::create();
    noteRule->drawLine(
        Vec2(noteCenter.x - noteWidth * 0.30f, ruleY),
        Vec2(noteCenter.x + noteWidth * 0.30f, ruleY),
        ui::toColor4F(Color4B(135, 102, 63, 145)));
    addChild(noteRule, 2);

    const float textTop = ruleY - 22.0f;
    auto* noteText = ui::addCenteredLabel(this, kDeveloperNote, 17, Vec2(noteCenter.x, textTop),
        Color4B(73, 51, 34, 242), Size(noteWidth - 50, textTop - bottom - 34), 2, TextVAlignment::TOP);
    noteText->setAnchorPoint(Vec2::ANCHOR_MIDDLE_TOP);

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
