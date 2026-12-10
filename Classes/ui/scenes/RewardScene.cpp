#include "ui/scenes/RewardScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/demo/DemoData.h"
#include "ui/scenes/AdventureMapScene.h"

USING_NS_CC;

namespace frontend {

Scene* RewardScene::createScene() {
    return RewardScene::create();
}

bool RewardScene::init() {
    if (!Scene::init()) {
        return false;
    }
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addLabel(
        this, "战斗胜利", 46.0f, Vec2(center.x, center.y + 245.0f));
    ui::addLabel(
        this,
        "选择一张牌加入本次冒险的牌组",
        20.0f,
        Vec2(center.x, center.y + 200.0f),
        ui::inkMuted());
    ui::addLabel(
        this,
        "其他奖励：金币 25    遗物：锚",
        19.0f,
        Vec2(center.x, center.y + 165.0f),
        ui::accent());

    const auto& rewards = ui::demo::rewards();
    const float xs[] = {
        center.x - 330.0f,
        center.x,
        center.x + 330.0f,
    };
    for (std::size_t index = 0; index < rewards.size() && index < 3; ++index) {
        auto panel = ui::makePanel(Size(280.0f, 230.0f));
        panel->setPosition(Vec2(xs[index], center.y));
        addChild(panel, 0);
        ui::addLabel(
            this, rewards[index].name, 25.0f, Vec2(xs[index], center.y + 55.0f));
        auto description = ui::makeLabel(
            rewards[index].description,
            17.0f,
            ui::inkMuted(),
            Size(230.0f, 90.0f));
        description->setPosition(Vec2(xs[index], center.y - 25.0f));
        description->setHorizontalAlignment(TextHAlignment::CENTER);
        description->setVerticalAlignment(TextVAlignment::TOP);
        addChild(description, 2);
        auto button = ui::makeMenuButton(
            "选择",
            Vec2(xs[index], center.y - 90.0f),
            [this] { takeReward(); },
            22.0f);
        auto menu = Menu::create(button, nullptr);
        menu->setPosition(Vec2::ZERO);
        addChild(menu, 3);
    }

    auto menu = Menu::create(
        ui::makeMenuButton(
            "跳过奖励",
            Vec2(center.x, center.y - 205.0f),
            [this] { skipReward(); },
            21.0f),
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);
    return true;
}

void RewardScene::takeReward() {
    ui::SceneNavigator::replace(AdventureMapScene::createScene());
}

void RewardScene::skipReward() {
    ui::SceneNavigator::replace(AdventureMapScene::createScene());
}

}  // namespace frontend
