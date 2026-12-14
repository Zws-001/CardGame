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
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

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
    addressField_ = cocos2d::ui::TextField::create(
        "例如 192.168.1.20:7777",
        ui::fontPath(),
        22);
    addressField_->setMaxLengthEnabled(true);
    addressField_->setMaxLength(64);
    addressField_->setPlaceHolderColor(ui::inkMuted());
    addressField_->setTextColor(ui::ink());
    addressField_->setCursorEnabled(true);
    addressField_->setTextHorizontalAlignment(
        cocos2d::TextHAlignment::CENTER);
    addressField_->ignoreContentAdaptWithSize(false);
    addressField_->setContentSize(addressSize);
    addressField_->setPosition(addressPosition);
    addChild(addressField_, 3);

    auto menu = Menu::create(
        ui::makeMenuButton(
            "创建房间",
            Vec2(center.x, center.y + 55.0f),
            [this] { openRoom(true); },
            27.0f),
        ui::makeMenuButton(
            "加入房间",
            Vec2(center.x, center.y - 130.0f),
            [this] { openRoom(false); },
            27.0f),
        ui::makeMenuButton(
            "返回主菜单",
            Vec2(center.x, center.y - 205.0f),
            [this] { returnToMenu(); },
            21.0f),
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);
    hint_ = ui::makeLabel(
        "",
        17.0f,
        ui::inkMuted(),
        Size(640.0f, 44.0f));
    hint_->setHorizontalAlignment(cocos2d::TextHAlignment::CENTER);
    hint_->setPosition(Vec2(center.x, center.y - 265.0f));
    addChild(hint_, 3);
    return true;
}

void MultiplayerScene::openRoom(bool host) {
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
    if (text.empty()) {
        text = "127.0.0.1:7777";
    }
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
    ui::runtime::CoopNetworkRuntime::instance().leave();
    ui::SceneNavigator::replace(MainMenuScene::createScene());
}

}  // namespace frontend
