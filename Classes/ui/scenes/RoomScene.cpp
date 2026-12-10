#include "ui/scenes/RoomScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/demo/DemoData.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/BattleScene.h"
#include "ui/scenes/MultiplayerScene.h"

USING_NS_CC;

namespace frontend {

Scene* RoomScene::createScene(bool host) {
    auto scene = new (std::nothrow) RoomScene();
    if (scene && scene->initWithHost(host)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool RoomScene::initWithHost(bool host) {
    if (!Scene::init()) {
        return false;
    }
    host_ = host;
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addLabel(
        this,
        host_ ? "房间 · 房主" : "房间 · 加入者",
        42.0f,
        Vec2(center.x, center.y + 230.0f));
    ui::addLabel(
        this,
        host_ ? "双人合作  ·  房间号 4281  ·  端口 7777"
              : "双人合作  ·  已加入房间 4281",
        20.0f,
        Vec2(center.x, center.y + 185.0f),
        ui::inkMuted());

    const auto& members = ui::demo::roomMembers();
    localMemberIndex_ = 0;
    for (std::size_t index = 0; index < members.size(); ++index) {
        if (members[index].host == host_) {
            localMemberIndex_ = index;
            break;
        }
    }
    ready_ = host_;

    constexpr float cardWidth = 380.0f;
    constexpr float cardHeight = 108.0f;
    constexpr float columnGap = 420.0f;
    constexpr float rowGap = 126.0f;
    const std::size_t columnCount = members.size() <= 1 ? 1 : 2;
    const std::size_t rowCount =
        members.empty() ? 0 : (members.size() + 1) / 2;
    const float gridTop = center.y + 88.0f;
    memberStatusLabels_.reserve(members.size());

    for (std::size_t index = 0; index < members.size(); ++index) {
        const std::size_t row = index / columnCount;
        const std::size_t itemsInRow =
            std::min(columnCount, members.size() - row * columnCount);
        const std::size_t column = index % columnCount;
        const float rowWidth =
            (static_cast<float>(itemsInRow) - 1.0f) * columnGap;
        const Vec2 cardPosition(
            center.x - rowWidth * 0.5f +
                static_cast<float>(column) * columnGap,
            gridTop - static_cast<float>(row) * rowGap);

        auto panel = ui::makePanel(Size(cardWidth, cardHeight));
        panel->setPosition(cardPosition);
        addChild(panel, 0);

        const std::string role =
            members[index].host ? "房主" : "队友";
        ui::addLabel(
            this,
            role + " · " + members[index].character,
            23.0f,
            cardPosition + Vec2(0.0f, 24.0f));
        auto status = ui::makeLabel("", 18.0f, ui::inkMuted());
        status->setPosition(cardPosition + Vec2(0.0f, -25.0f));
        addChild(status, 2);
        memberStatusLabels_.push_back(status);
    }

    if (rowCount > 2) {
        ui::addLabel(
            this,
            "房间成员较多，成员卡片按两列继续向下排列",
            15.0f,
            Vec2(center.x, center.y - 158.0f),
            ui::inkMuted());
    }

    readyButton_ = ui::makeMenuButton(
        "准备",
        Vec2(center.x - 150.0f, center.y - 220.0f),
        [this] { toggleReady(); },
        23.0f);
    startButton_ = ui::makeMenuButton(
        host_ ? "开始战斗" : "模拟房主开始",
        Vec2(center.x + 150.0f, center.y - 220.0f),
        [this] { startBattle(); },
        23.0f);
    auto leaveButton = ui::makeMenuButton(
        "离开房间",
        Vec2(origin.x + 100.0f, origin.y + 55.0f),
        [this] { leaveRoom(); },
        20.0f);
    auto menu = Menu::create(
        readyButton_, startButton_, leaveButton, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);

    roomHint_ = ui::makeLabel(
        "", 17.0f, ui::inkMuted());
    roomHint_->setPosition(
        Vec2(center.x, center.y - 270.0f));
    addChild(roomHint_, 3);
    refreshStatus();
    return true;
}

void RoomScene::toggleReady() {
    ready_ = !ready_;
    refreshStatus();
}

void RoomScene::startBattle() {
    if (!allMembersReady()) {
        if (roomHint_) {
            roomHint_->setString("仍有成员未准备，暂不能开始。");
        }
        return;
    }
    auto& map = ui::demo::MultiplayerMapSession::instance();
    if (map.hasStarted()) {
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(true, host_));
        return;
    }
    map.beginRunAtStart();
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(true, host_));
}

void RoomScene::leaveRoom() {
    ui::SceneNavigator::replace(MultiplayerScene::createScene());
}

void RoomScene::refreshStatus() {
    const auto& members = ui::demo::roomMembers();
    for (std::size_t index = 0;
         index < memberStatusLabels_.size() && index < members.size();
         ++index) {
        const bool memberReady =
            index == localMemberIndex_ ? ready_ : members[index].ready;
        memberStatusLabels_[index]->setString(
            memberReady ? "已准备" : "未准备");
        memberStatusLabels_[index]->setTextColor(
            memberReady ? ui::accent() : ui::inkMuted());
    }
    if (readyButton_) {
        if (auto* label =
                dynamic_cast<Label*>(readyButton_->getLabel())) {
            label->setString(ready_ ? "取消准备" : "准备");
        }
    }
    const bool canStart = allMembersReady();
    if (startButton_) {
        startButton_->setEnabled(canStart);
    }
    if (roomHint_) {
        if (canStart) {
            roomHint_->setString(
                host_
                    ? "全员已准备，可以开始战斗。"
                    : "全员已准备，可模拟房主开始战斗。");
        } else {
            roomHint_->setString("所有成员准备后才能开始战斗。");
        }
    }
}

bool RoomScene::allMembersReady() const {
    const auto& members = ui::demo::roomMembers();
    for (std::size_t index = 0; index < members.size(); ++index) {
        const bool memberReady =
            index == localMemberIndex_ ? ready_ : members[index].ready;
        if (!memberReady) {
            return false;
        }
    }
    return !members.empty();
}

}  // namespace frontend
