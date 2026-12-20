#include "ui/scenes/RoomScene.h"

#include "ui/SceneNavigator.h"
#include "ui/AdventurePresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/MultiplayerScene.h"

#include <algorithm>

USING_NS_CC;

namespace frontend {

Scene* RoomScene::createScene(bool host) {
    return ui::makeNode(&RoomScene::initWithHost, host);
}

bool RoomScene::initWithHost(bool host) {
    if (!Scene::init()) {
        return false;
    }
    host_ = host;
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center = ui::visibleCenter();
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addLabel(
        this,
        host_ ? "房间 · 房主" : "房间 · 加入者",
        42.0f,
        Vec2(center.x, center.y + 250.0f));
    if (host_) {
        ui::addLabel(this, "队友加入时填写的 IPv4 和端口", 18.0f,
            Vec2(center.x, center.y + 210.0f), ui::inkMuted());
        hostAddressLabel_ = ui::addCenteredLabel(this, "正在获取房间地址……", 20, center + Vec2(0, 175),
                                                 ui::ink(), Size(1080, 52), 2, TextVAlignment::TOP);
    } else {
        ui::addLabel(this, "正在连接真实房主会话", 20.0f,
            Vec2(center.x, center.y + 205.0f), ui::inkMuted());
    }

    memberLayer_ = Node::create();
    addChild(memberLayer_, 3);

    auto* ironclad = ui::makeMenuButton("选择铁甲战士", center + Vec2(-130, -110),
                                        [this] { selectCharacter("ironclad"); }, 19);
    auto* silent = ui::makeMenuButton("选择静默猎手", center + Vec2(130, -110),
                                      [this] { selectCharacter("silent"); }, 19);
    readyButton_ = ui::makeMenuButton("准备", center + Vec2(-150, -220), [this] { toggleReady(); }, 23);
    startButton_ = ui::makeMenuButton(host_ ? "开始联机冒险" : "等待房主开始", center + Vec2(150, -220),
                                      [this] { startBattle(); }, 23);
    auto* leave = ui::makeMenuButton("断开并离开房间", origin + Vec2(120, 55), [this] { leaveRoom(); }, 19);
    ui::addMenu(this, 4, ironclad, silent, readyButton_, startButton_, leave);
    roomHint_ = ui::addCenteredLabel(this, "", 17, center + Vec2(0, -275), ui::inkMuted(),
                                     Size(760, 48), 4, TextVAlignment::TOP);
    scheduleUpdate();
    refreshStatus();
    return true;
}

void RoomScene::update(float) {
    if (Director::getInstance()->getRunningScene() != this) return;
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!ui::pumpCoopScene(this)) return;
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
    const auto& members = runtime.roomMembers();
    if (rows_.size() != members.size()) {
        memberLayer_->removeAllChildren();
        rows_.clear();
        for (std::size_t i = 0; i < members.size(); ++i) {
            auto* panel = ui::makePanel(Size(380, 116));
            memberLayer_->addChild(panel);
            rows_.push_back({panel, ui::addLabel(memberLayer_, "", 23, Vec2::ZERO),
                                    ui::addLabel(memberLayer_, "", 17, Vec2::ZERO)});
        }
    }

    const auto center = ui::visibleCenter();
    const ui::runtime::CoopRoomMember* local = nullptr;
    for (std::size_t i = 0; i < members.size(); ++i) {
        const auto& member = members[i];
        if (member.playerId == runtime.localPlayerId()) local = &member;
        const auto& row = rows_[i];
        const auto position = center + Vec2(members.size() == 1 ? 0 : (i == 0 ? -215 : 215), 80);
        if (row.panel->getPosition() != position) {
            row.panel->setPosition(position);
            row.name->setPosition(position + Vec2(0, 28));
            row.state->setPosition(position + Vec2(0, -24));
        }
        const auto name = (member.playerId == runtime.hostPlayerId() ? "房主 · " : "队友 · ") + member.nickname;
        const std::string character = !member.characterId ? "尚未选择角色" :
                                      *member.characterId == "silent" ? "静默猎手" : "铁甲战士";
        const auto state = character + (member.ready ? " · 已准备" : " · 未准备");
        if (row.name->getString() != name) row.name->setString(name);
        if (row.state->getString() != state) {
            row.state->setString(state);
            row.state->setTextColor(member.ready ? ui::accent() : ui::inkMuted());
        }
    }

    const bool ready = allMembersReady();
    if (!runtime.connected() && runtime.active()) {
        const auto error = runtime.localError();
        roomHint_->setString(error.empty() ? "正在连接房主……" : error);
    } else if (members.size() < 2) {
        roomHint_->setString(runtime.localError().empty() ? "等待另一名玩家加入房间。" : runtime.localError());
    } else if (!ready) {
        roomHint_->setString("选择角色并准备。");
    } else {
        roomHint_->setString(host_ ? "双方已准备，可以开始。" : "双方已准备，等待房主开始。");
    }
    startButton_->setEnabled(host_ && runtime.connected() && ready);
    readyButton_->setEnabled(runtime.connected() && local && local->characterId.has_value());
    static_cast<Label*>(readyButton_->getLabel())->setString(local && local->ready ? "取消准备" : "准备");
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
