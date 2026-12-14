#include "ui/scenes/CharacterSelectScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/AdventureSession.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/DemoData.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/MainMenuScene.h"

USING_NS_CC;

namespace frontend {

Scene* CharacterSelectScene::createScene() {
    return CharacterSelectScene::create();
}

bool CharacterSelectScene::init() {
    if (!Scene::init()) {
        return false;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));
    ui::demo::AdventureSession::instance().reset();

    ui::addLabel(
        this, "选择角色", 46.0f, Vec2(center.x, center.y + 250.0f));
    ui::addLabel(
        this,
        "不同角色拥有独立初始牌组与机制",
        20.0f,
        Vec2(center.x, center.y + 205.0f),
        ui::inkMuted());

    const auto& characters = ui::demo::characters();
    const float positions[] = {center.x - 215.0f, center.x + 215.0f};
    for (std::size_t index = 0; index < characters.size() && index < 2; ++index) {
        const auto& character = characters[index];
        auto panel = ui::makePanel(Size(380.0f, 300.0f));
        panel->setPosition(Vec2(positions[index], center.y - 20.0f));
        addChild(panel, 0);

        auto portrait = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterCombat(character.id),
            Size(340.0f, 260.0f));
        if (portrait) {
            portrait->setPosition(
                Vec2(positions[index], center.y - 12.0f));
            portrait->setOpacity(145);
            addChild(portrait, 1);
        }

        ui::addLabel(
            this,
            character.name,
            30.0f,
            Vec2(positions[index], center.y + 82.0f));
        ui::addLabel(
            this,
            character.hp + "  ·  " + character.mechanic,
            20.0f,
            Vec2(positions[index], center.y + 36.0f),
            ui::accent());
        auto description = ui::makeLabel(
            character.description,
            18.0f,
            ui::inkMuted(),
            Size(310.0f, 90.0f));
        description->setPosition(
            Vec2(positions[index], center.y - 35.0f));
        description->setVerticalAlignment(TextVAlignment::TOP);
        description->setHorizontalAlignment(TextHAlignment::CENTER);
        addChild(description, 2);

        auto button = ui::makeMenuButton(
            "选择此角色",
            Vec2(positions[index], center.y - 130.0f),
            [this, id = character.id] { chooseCharacter(id); },
            23.0f);
        auto menu = Menu::create(button, nullptr);
        menu->setPosition(Vec2::ZERO);
        addChild(menu, 3);
    }

    auto menu = Menu::create(
        ui::makeMenuButton(
            "返回主菜单",
            Vec2(origin.x + 100.0f, origin.y + 55.0f),
            [this] { returnToMenu(); },
            20.0f),
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);
    return true;
}

void CharacterSelectScene::chooseCharacter(const std::string& characterId) {
    ui::demo::AdventureSession::instance().selectCharacter(characterId);
    ui::demo::CoopRunSession::instance().configureSinglePlayer(characterId);
    if (!ui::runtime::AdventureRuntime::instance().start(characterId)) {
        return;
    }
    auto& map = ui::demo::MultiplayerMapSession::instance();
    map.reset();
    map.beginRunAtStart();
    ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
}

void CharacterSelectScene::returnToMenu() {
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

}  // namespace frontend
