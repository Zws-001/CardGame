#include "ui/scenes/RoomScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/MultiplayerScene.h"

#include <algorithm>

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
        Vec2(center.x, center.y + 250.0f));
    if (host_) {
        ui::addLabel(this, "队友加入时填写的 IPv4 和端口", 18.0f,
            Vec2(center.x, center.y + 210.0f), ui::inkMuted());
        hostAddressLabel_ = ui::addLabel(this, "正在获取房间地址……", 20.0f,
            Vec2(center.x, center.y + 175.0f), ui::ink(), Size(1080.0f, 52.0f));
        hostAddressLabel_->setHorizontalAlignment(TextHAlignment::CENTER);
    } else {
        ui::addLabel(this, "正在连接真实房主会话", 20.0f,
            Vec2(center.x, center.y + 205.0f), ui::inkMuted());
    }

    memberLayer_ = Node::create();
    addChild(memberLayer_, 3);

    auto ironclad = ui::makeMenuButton(
        "选择铁甲战士",
        Vec2(center.x - 130.0f, center.y - 110.0f),
        [this] { selectCharacter("ironclad"); },
        19.0f);
    auto silent = ui::makeMenuButton(
        "选择静默猎手",
        Vec2(center.x + 130.0f, center.y - 110.0f),
        [this] { selectCharacter("silent"); },
        19.0f);
    readyButton_ = ui::makeMenuButton(
        "准备",
        Vec2(center.x - 150.0f, center.y - 220.0f),
        [this] { toggleReady(); },
        23.0f);
    startButton_ = ui::makeMenuButton(
        host_ ? "开始联机冒险" : "等待房主开始",
        Vec2(center.x + 150.0f, center.y - 220.0f),
        [this] { startBattle(); },
        23.0f);
    auto leaveButton = ui::makeMenuButton(
        "断开并离开房间",
        Vec2(origin.x + 120.0f, origin.y + 55.0f),
        [this] { leaveRoom(); },
        19.0f);
    auto menu = Menu::create(
        ironclad,
        silent,
        readyButton_,
        startButton_,
        leaveButton,
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 4);

    roomHint_ = ui::makeLabel(
        "", 17.0f, ui::inkMuted(), Size(760.0f, 48.0f));
    roomHint_->setHorizontalAlignment(TextHAlignment::CENTER);
    roomHint_->setPosition(
        Vec2(center.x, center.y - 275.0f));
    addChild(roomHint_, 4);
    scheduleUpdate();
    refreshStatus();
    return true;
}

void RoomScene::update(float) {
    if (Director::getInstance()->getRunningScene() != this) return;
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    runtime.pump();
    refreshStatus();
    if (!enteredChapter_ &&
        runtime.hasChapter() &&
        runtime.connected()) {
        enteredChapter_ = true;
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(true, host_));
    }
}

void RoomScene::toggleReady() {
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    const auto id = runtime.localPlayerId();
    const auto found = std::find_if(
        runtime.roomMembers().begin(),
        runtime.roomMembers().end(),
        [id](const ui::runtime::CoopRoomMember& member) {
            return member.playerId == id;
        });
    if (found == runtime.roomMembers().end() ||
        !found->characterId.has_value()) {
        if (roomHint_) {
            roomHint_->setString("请先选择角色。");
        }
        return;
    }
    runtime.setReady(!found->ready);
}

void RoomScene::selectCharacter(const std::string& characterId) {
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!runtime.connected()) {
        if (roomHint_) {
            roomHint_->setString("正在连接房主，请稍候。");
        }
        return;
    }
    runtime.selectCharacter(characterId);
}

void RoomScene::startBattle() {
    if (!host_) {
        return;
    }
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!allMembersReady()) {
        if (roomHint_) {
            roomHint_->setString("两名玩家都选择角色并准备后才能开始。");
        }
        return;
    }
    runtime.startChapter();
    if (roomHint_) {
        roomHint_->setString("正在请求后端创建整章冒险……");
    }
}

void RoomScene::leaveRoom() {
    ui::runtime::CoopNetworkRuntime::instance().leave();
    ui::SceneNavigator::replace(MultiplayerScene::createScene());
}

void RoomScene::refreshStatus() {
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    if (hostAddressLabel_) {
        const auto addresses = runtime.hostJoinAddresses();
        const auto addressText = !addresses.empty() ? addresses
            : (runtime.active() ? "正在获取房间地址……" : "房间未启动");
        if (hostAddressLabel_->getString() != addressText) {
            hostAddressLabel_->setString(addressText);
        }
    }
    if (memberLayer_) {
        memberLayer_->removeAllChildren();
    }
    const auto& members = runtime.roomMembers();
    const float visibleWidth =
        Director::getInstance()->getVisibleSize().width;
    const Vec2 origin =
        Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visibleWidth * 0.5f,
        origin.y +
            Director::getInstance()->getVisibleSize().height * 0.5f);
    for (std::size_t index = 0; index < members.size(); ++index) {
        const auto& member = members[index];
        const float x =
            center.x + (members.size() == 1
                            ? 0.0f
                            : (index == 0 ? -215.0f : 215.0f));
        const Vec2 position(x, center.y + 80.0f);
        auto panel = ui::makePanel(Size(380.0f, 116.0f));
        panel->setPosition(position);
        memberLayer_->addChild(panel);

        const std::string role =
            member.playerId == runtime.hostPlayerId()
                ? "房主"
                : "队友";
        const std::string character =
            member.characterId.has_value()
                ? (*member.characterId == "silent"
                       ? "静默猎手"
                       : "铁甲战士")
                : "尚未选择角色";
        auto name = ui::makeLabel(
            role + " · " + member.nickname,
            23.0f,
            ui::ink());
        name->setPosition(position + Vec2(0.0f, 28.0f));
        memberLayer_->addChild(name, 2);
        auto state = ui::makeLabel(
            character + (member.ready ? " · 已准备" : " · 未准备"),
            17.0f,
            member.ready ? ui::accent() : ui::inkMuted());
        state->setPosition(position + Vec2(0.0f, -24.0f));
        memberLayer_->addChild(state, 2);
    }

    if (!runtime.connected() && runtime.active()) {
        if (roomHint_) {
            roomHint_->setString(
                runtime.localError().empty()
                    ? "正在连接房主……"
                    : runtime.localError());
        }
    } else if (roomHint_) {
        roomHint_->setString(
            members.size() < 2
                ? "等待另一名玩家加入房间。"
                : (allMembersReady()
                       ? (host_
                              ? "双方已准备，可以开始。"
                              : "双方已准备，等待房主开始。")
                       : "选择角色并准备。"));
    }

    if (startButton_) {
        startButton_->setEnabled(
            host_ && runtime.connected() && allMembersReady());
    }

    auto local = std::find_if(
        members.begin(),
        members.end(),
        [&runtime](const auto& member) {
            return member.playerId == runtime.localPlayerId();
        });
    if (readyButton_) {
        readyButton_->setEnabled(
            runtime.connected() &&
            local != members.end() &&
            local->characterId.has_value());
        if (auto* label = dynamic_cast<Label*>(
                readyButton_->getLabel())) {
            label->setString(
                local != members.end() && local->ready
                    ? "取消准备"
                    : "准备");
        }
    }
}

bool RoomScene::allMembersReady() const {
    const auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    const auto& members = runtime.roomMembers();
    return members.size() == 2 &&
           std::all_of(
               members.begin(),
               members.end(),
               [](const ui::runtime::CoopRoomMember& member) {
                   return member.connected && member.ready &&
                          member.characterId.has_value();
               });
}

}  // namespace frontend
