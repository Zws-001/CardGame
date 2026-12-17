#include "ui/scenes/MainMenuScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/scenes/CharacterSelectScene.h"
#include "ui/scenes/MultiplayerScene.h"
#include "ui/scenes/ReplayScene.h"

#include <algorithm>
#include <vector>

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
    const float left = noteCenter.x - noteWidth * 0.5f;
    const float right = noteCenter.x + noteWidth * 0.5f;
    const float bottom = noteCenter.y - noteHeight * 0.5f;
    const float top = noteCenter.y + noteHeight * 0.5f;

    auto notePaper = DrawNode::create();
    std::vector<Vec2> noteOutline{
        Vec2(left + 24.0f, bottom),
        Vec2(right - 24.0f, bottom),
        Vec2(right, bottom + 24.0f),
        Vec2(right, top - 24.0f),
        Vec2(right - 24.0f, top),
        Vec2(left + 24.0f, top),
        Vec2(left, top - 24.0f),
        Vec2(left, bottom + 24.0f),
    };
    notePaper->drawPolygon(
        noteOutline.data(),
        static_cast<int>(noteOutline.size()),
        ui::toColor4F(Color4B(238, 226, 200, 244)),
        2.5f,
        ui::toColor4F(Color4B(105, 76, 47, 245)));
    std::vector<Vec2> noteInner;
    noteInner.reserve(noteOutline.size());
    for (const auto& point : noteOutline) {
        noteInner.push_back(
            noteCenter + (point - noteCenter) * 0.955f);
    }
    notePaper->drawPolygon(
        noteInner.data(),
        static_cast<int>(noteInner.size()),
        ui::toColor4F(Color4B(0, 0, 0, 0)),
        1.5f,
        ui::toColor4F(Color4B(160, 127, 79, 180)));
    addChild(notePaper, 1);

    const float ruleY = top - 88.0f;
    auto noteTitle = ui::makeLabel(
        "开发者的话",
        22.0f,
        Color4B(83, 56, 34, 255),
        Size(noteWidth - 48.0f, 38.0f));
    noteTitle->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    noteTitle->setAnchorPoint(Vec2::ANCHOR_MIDDLE_BOTTOM);
    noteTitle->setPosition(noteCenter.x, ruleY + 14.0f);
    addChild(noteTitle, 2);

    auto noteRule = DrawNode::create();
    noteRule->drawLine(
        Vec2(noteCenter.x - noteWidth * 0.30f, ruleY),
        Vec2(noteCenter.x + noteWidth * 0.30f, ruleY),
        ui::toColor4F(Color4B(135, 102, 63, 145)));
    addChild(noteRule, 2);

    const float textTop = ruleY - 22.0f;
    auto noteText = ui::makeLabel(
        kDeveloperNote,
        17.0f,
        Color4B(73, 51, 34, 242),
        Size(noteWidth - 50.0f, textTop - bottom - 34.0f));
    noteText->setAlignment(TextHAlignment::CENTER, TextVAlignment::TOP);
    noteText->setAnchorPoint(Vec2::ANCHOR_MIDDLE_TOP);
    noteText->setPosition(noteCenter.x, textTop);
    addChild(noteText, 2);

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
