#include "ui/scenes/CharacterSelectScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "core/GameplayData.h"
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
    const Vec2 origin = ui::layoutBounds().origin;
    const Vec2 center = ui::visibleCenter();
    ui::bindBack(this, [this] { returnToMenu(); });
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addLabel(
        this, "选择角色", 46.0f, Vec2(center.x, center.y + 250.0f));
    ui::addLabel(
        this,
        "不同角色拥有独立初始牌组与机制",
        20.0f,
        Vec2(center.x, center.y + 205.0f),
        ui::inkMuted());

    const auto& characters = gameplayData().players;
    const float positions[] = {center.x - 215.0f, center.x + 215.0f};
    for (std::size_t index = 0; index < characters.size() && index < 2; ++index) {
        const auto& character = characters[index];
        const bool silent = character.characterId == "pathfinder";
        const std::string id = silent ? "silent" : "ironclad";
        auto panel = ui::makePanel(Size(380.0f, 300.0f));
        panel->setPosition(Vec2(positions[index], center.y - 20.0f));
        addChild(panel, 0);

        if (auto* portrait = ui::addSprite(this, ui::AssetLibrary::characterCombat(id), Size(340, 260),
                                            Vec2(positions[index], center.y - 12), 1))
            portrait->setOpacity(145);

        ui::addLabel(
            this,
            silent ? "静默猎手" : "铁甲战士",
            30.0f,
            Vec2(positions[index], center.y + 82.0f));
        ui::addLabel(
            this,
            std::to_string(character.maxHp) + " HP  ·  " + (silent ? "中毒与抽牌" : "格挡与力量"),
            20.0f,
            Vec2(positions[index], center.y + 36.0f),
            ui::accent());
        ui::addCenteredLabel(this, silent ? "利用中毒层数和快速循环击倒敌人。" : "初始牌组偏向直接攻击和保留格挡。",
                             18, Vec2(positions[index], center.y - 35), ui::inkMuted(), Size(310, 90), 2,
                             TextVAlignment::TOP);
        ui::addMenu(this, 3, ui::makeMenuButton("选择此角色", Vec2(positions[index], center.y - 130),
                                               [this, id] { chooseCharacter(id); }, 23));
    }
    ui::addMenu(this, 3, ui::makeMenuButton("返回主菜单", origin + Vec2(100, 55), [this] { returnToMenu(); }, 20));
    return true;
}

void CharacterSelectScene::chooseCharacter(const std::string& characterId) {
    if (!ui::runtime::AdventureRuntime::instance().start(characterId)) {
        return;
    }
    ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
}

void CharacterSelectScene::returnToMenu() {
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

}  // namespace frontend
