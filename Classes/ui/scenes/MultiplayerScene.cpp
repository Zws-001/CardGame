#include "ui/scenes/MultiplayerScene.h"

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/RoomScene.h"

#include <charconv>

USING_NS_CC;

namespace frontend {

Scene* MultiplayerScene::createScene() {
    return MultiplayerScene::create();
}

bool MultiplayerScene::init() {
    if (!Scene::init()) {
        return false;
    }
    const Size visible = ui::layoutBounds().size;
    const Vec2 origin = ui::layoutBounds().origin;
    const Vec2 center = ui::visibleCenter();
    ui::bindBack(this, [this] { returnToMenu(); });
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));
    auto paper = LayerColor::create(ui::background(), visible.width, visible.height);
    paper->setPosition(origin);
    addChild(paper, -1);

    ui::addLabel(
        this, "联机合作", 48.0f, Vec2(center.x, center.y + 180.0f));
    ui::addLabel(
        this,
        "创建房间或加入同一局域网中的房主",
        20.0f,
        Vec2(center.x, center.y + 130.0f),
        ui::inkMuted());

    ui::addLabel(
        this,
        "房主 IPv4 地址和端口",
        18.0f,
        Vec2(center.x, center.y - 28.0f),
        ui::inkMuted());
    const Size addressSize(360.0f, 44.0f);
    const Vec2 addressPosition(center.x, center.y - 72.0f);
    auto* addressPanel = ui::makePanel(addressSize);
    addressPanel->setPosition(addressPosition);
    addChild(addressPanel, 2);
    addressField_ = ui::makeTextField("例如 192.168.1.20:7777", Size(460, 58), 64, TextHAlignment::CENTER);
    addressField_->setPosition(addressPosition);
    addChild(addressField_, 3);
    auto fieldFrame = ui::makePanel(Size(460,58), ui::panel(), ui::border());
    fieldFrame->setPosition(addressField_->getPosition());
    addChild(fieldFrame, 1);

    addChild(ui::makeRectangleButton(
            "创建房间",
            Vec2(center.x, center.y + 55.0f),
            [this] { openRoom(true); },
            Size(280,52), 27.0f), 3);
    addChild(ui::makeRectangleButton(
            "加入房间",
            Vec2(center.x, center.y - 130.0f),
            [this] { openRoom(false); },
            Size(280,52), 27.0f), 3);
    addChild(ui::makeRectangleButton(
            "返回主菜单",
            Vec2(center.x, center.y - 205.0f),
            [this] { returnToMenu(); },
            Size(230,46), 21.0f), 3);
    hint_ = ui::addCenteredLabel(this, "", 17, center + Vec2(0, -265), ui::inkMuted(),
                                 Size(640, 44), 3, TextVAlignment::TOP);
    return true;
}

void MultiplayerScene::openRoom(bool host) {
    if (addressField_) addressField_->didNotSelectSelf();
    auto& runtime =
        ui::runtime::CoopNetworkRuntime::instance();
    if (host) {
        runtime.startHost("房主", 7777);
        ui::SceneNavigator::replace(
            RoomScene::createScene(true));
        return;
    }

    std::string text =
        addressField_ ? addressField_->getString() : "";
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        hint_->setString("请输入房主的局域网 IPv4 地址。同机测试可填 127.0.0.1。");
        return;
    }
    text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    std::string address = text;
    std::uint16_t port = 7777;
    const auto colon = text.rfind(':');
    if (colon != std::string::npos) {
        address = text.substr(0, colon);
        unsigned parsedPort = 0;
        const char* const end = text.data() + text.size();
        const auto parsed = std::from_chars(text.data() + colon + 1, end, parsedPort);
        if (parsed.ec != std::errc{} || parsed.ptr != end || parsedPort == 0 || parsedPort > 65535) {
            hint_->setString("端口必须是 1 到 65535 之间的整数。");
            return;
        }
        port = static_cast<std::uint16_t>(parsedPort);
    }
    if (!runtime.joinHost(address, port, "队友")) {
        if (hint_) {
            hint_->setString(runtime.localError());
        }
        return;
    }
    ui::SceneNavigator::replace(RoomScene::createScene(false));
}

void MultiplayerScene::returnToMenu() {
    if (addressField_) addressField_->didNotSelectSelf();
    ui::runtime::CoopNetworkRuntime::instance().leave();
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

}  // namespace frontend
