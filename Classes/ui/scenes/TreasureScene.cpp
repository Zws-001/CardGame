#include "ui/scenes/TreasureScene.h"

#include <array>
#include <string>

#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/demo/CoopRunSession.h"
#include "ui/demo/MultiplayerMapSession.h"
#include "ui/scenes/AdventureMapScene.h"

USING_NS_CC;

namespace frontend {
namespace {

const std::array<std::string, 3> kRelicNames = {
    "锚",
    "灯笼",
    "蛇之戒指",
};

const std::array<std::string, 3> kRelicDescriptions = {
    "战斗开始时获得 10 点格挡。",
    "每场战斗第一回合获得 1 点额外能量。",
    "每场战斗第一回合额外抽 2 张牌。",
};

}  // namespace

Scene* TreasureScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) TreasureScene();
    if (scene && scene->initWithOptions(multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool TreasureScene::initWithOptions(
    bool multiplayer,
    bool localPlayerIsHost) {
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));

    ui::addLabel(
        this, "宝箱", 44.0f, Vec2(center.x, origin.y + 650.0f));
    ui::addLabel(
        this,
        multiplayer_
            ? "两名玩家必须选择不同遗物；头像显示在所选选项下方。"
            : "选择一件遗物；由本地玩家直接决定。",
        19.0f,
        Vec2(center.x, origin.y + 605.0f),
        ui::inkMuted());

    const float xs[] = {
        center.x - 330.0f,
        center.x,
        center.x + 330.0f,
    };
    std::vector<MenuItemLabel*> selectButtons;
    const std::array<std::string, 3> relicAssetIds = {
        "anchor",
        "lantern",
        "ring_of_the_snake",
    };
    for (int index = 0; index < 3; ++index) {
        const Vec2 cardPosition(xs[index], origin.y + 425.0f);
        relicPositions_.push_back(
            Vec2(cardPosition.x, cardPosition.y - 175.0f));

        auto panel = ui::makePanel(Size(280.0f, 230.0f));
        panel->setPosition(cardPosition);
        addChild(panel, 0);
        auto relicIcon = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::relicArtwork(
                relicAssetIds[static_cast<std::size_t>(index)]),
            Size(128.0f, 128.0f));
        if (relicIcon) {
            relicIcon->setPosition(cardPosition + Vec2(0.0f, 48.0f));
            addChild(relicIcon, 2);
        }
        ui::addLabel(
            this,
            kRelicNames[static_cast<std::size_t>(index)],
            27.0f,
            cardPosition + Vec2(0.0f, -42.0f));
        auto description = ui::makeLabel(
            kRelicDescriptions[static_cast<std::size_t>(index)],
            17.0f,
            ui::inkMuted(),
            Size(230.0f, 80.0f));
        description->setPosition(cardPosition + Vec2(0.0f, -86.0f));
        description->setHorizontalAlignment(TextHAlignment::CENTER);
        description->setVerticalAlignment(TextVAlignment::CENTER);
        addChild(description, 2);

        auto button = ui::makeMenuButton(
            "选择",
            cardPosition + Vec2(0.0f, -119.0f),
            [this, index] { selectRelic(index); },
            20.0f);
        selectButtons.push_back(button);
    }

    markerLayer_ = Node::create();
    addChild(markerLayer_, 4);

    teammateLabel_ = ui::makeLabel(
        "模拟队友选择：未选择", 18.0f, ui::inkMuted());
    teammateLabel_->setPosition(Vec2(center.x - 250.0f, origin.y + 135.0f));
    addChild(teammateLabel_, 3);
    auto simulateButton = ui::makeMenuButton(
        "切换队友选择",
        Vec2(center.x + 35.0f, origin.y + 135.0f),
        [this] { cycleTeammateSelection(); },
        18.0f);

    claimLabel_ = ui::makeLabel("等待两人选择同一遗物", 21.0f, ui::inkMuted());
    claimButton_ =
        MenuItemLabel::create(claimLabel_, [this](Ref*) {
            if (claimed_) {
                returnToMap();
            } else {
                claimRelic();
            }
        });
    claimButton_->setPosition(Vec2(center.x + 300.0f, origin.y + 85.0f));
    claimButton_->setEnabled(false);

    auto menu = Menu::create(
        selectButtons[0],
        selectButtons[1],
        selectButtons[2],
        simulateButton,
        claimButton_,
        nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);
    if (!multiplayer_) {
        teammateLabel_->setVisible(false);
        simulateButton->setVisible(false);
    }

    hint_ = ui::makeLabel(
        multiplayer_
            ? "路线不使用投票；宝箱必须选择不同遗物，头像展示 1 秒后确认。"
            : "单人模式由本地玩家直接决定路线和遗物。",
        17.0f,
        ui::inkMuted());
    hint_->setPosition(Vec2(center.x, origin.y + 32.0f));
    addChild(hint_, 2);
    refreshMarkers();
    return true;
}

void TreasureScene::selectRelic(int relicIndex) {
    if (claimed_) {
        return;
    }
    localSelection_ = relicIndex;
    if (!multiplayer_) {
        avatarDisplayReady_ = true;
        refreshMarkers();
        return;
    }
    avatarDisplayReady_ = false;
    unschedule("treasure_avatar_hold");
    if (localSelection_ >= 0 && teammateSelection_ >= 0 &&
        localSelection_ != teammateSelection_) {
        scheduleOnce(
            [this](float) {
                avatarDisplayReady_ = true;
                refreshMarkers();
            },
            1.0f,
            "treasure_avatar_hold");
    }
    refreshMarkers();
}

void TreasureScene::cycleTeammateSelection() {
    if (claimed_) {
        return;
    }
    ++teammateSelection_;
    if (teammateSelection_ >= static_cast<int>(kRelicNames.size())) {
        teammateSelection_ = -1;
    }
    avatarDisplayReady_ = false;
    unschedule("treasure_avatar_hold");
    if (localSelection_ >= 0 && teammateSelection_ >= 0 &&
        localSelection_ != teammateSelection_) {
        scheduleOnce(
            [this](float) {
                avatarDisplayReady_ = true;
                refreshMarkers();
            },
            1.0f,
            "treasure_avatar_hold");
    }
    refreshMarkers();
}

void TreasureScene::claimRelic() {
    if (claimed_ || localSelection_ < 0 ||
        (multiplayer_ && teammateSelection_ < 0)) {
        return;
    }
    if (multiplayer_ && localSelection_ == teammateSelection_) {
        if (hint_) {
            hint_->setString("两名玩家不能选择同一件遗物，请重新选择。");
        }
        return;
    }
    if (!avatarDisplayReady_) {
        return;
    }
    auto& session = ui::demo::CoopRunSession::instance();
    const auto& relic = kRelicNames[static_cast<std::size_t>(localSelection_)];
    const int playerCount = multiplayer_ ? 2 : 1;
    for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex) {
        session.addRelic(playerIndex, relic);
    }
    claimed_ = true;
    unschedule("treasure_avatar_hold");
    if (hint_) {
        hint_->setString(multiplayer_
                             ? "队伍已领取「" + relic +
                                   "」，两名玩家的本地模拟遗物列表均已更新。"
                             : "已领取「" + relic + "」。");
    }
    refreshMarkers();
}

void TreasureScene::returnToMap() {
    ui::demo::MultiplayerMapSession::instance().completeCurrentNode();
    ui::SceneNavigator::replace(
        AdventureMapScene::createScene(multiplayer_, localPlayerIsHost_));
}

void TreasureScene::refreshMarkers() {
    markerLayer_->removeAllChildren();
    for (int index = 0; index < 3; ++index) {
        const Vec2 position =
            relicPositions_[static_cast<std::size_t>(index)];
        if (localSelection_ == index) {
            auto background = DrawNode::create();
            background->drawSolidCircle(
                position + Vec2(-23.0f, 0.0f),
                19.0f,
                0.0f,
                24,
                ui::toColor4F(Color4B(174, 55, 49, 255)));
            markerLayer_->addChild(background, 1);
            auto label = ui::makeLabel("你", 14.0f, ui::ink());
            label->setPosition(position + Vec2(-23.0f, 0.0f));
            markerLayer_->addChild(label, 2);
        }
        if (multiplayer_ && teammateSelection_ == index) {
            auto background = DrawNode::create();
            background->drawSolidCircle(
                position + Vec2(23.0f, 0.0f),
                19.0f,
                0.0f,
                24,
                ui::toColor4F(Color4B(67, 126, 176, 255)));
            markerLayer_->addChild(background, 1);
            auto label = ui::makeLabel("队", 14.0f, ui::ink());
            label->setPosition(position + Vec2(23.0f, 0.0f));
            markerLayer_->addChild(label, 2);
        }
    }

    if (!multiplayer_) {
        teammateLabel_->setString("");
    } else if (teammateSelection_ < 0) {
        teammateLabel_->setString("模拟队友选择：未选择");
    } else {
        teammateLabel_->setString(
            "模拟队友选择：" +
            kRelicNames[static_cast<std::size_t>(teammateSelection_)]);
    }

    const bool bothSelected = localSelection_ >= 0 &&
                              (!multiplayer_ || teammateSelection_ >= 0);
    const bool different =
        multiplayer_ ? (bothSelected && localSelection_ != teammateSelection_)
                     : localSelection_ >= 0;
    const bool ready = different && avatarDisplayReady_;
    if (claimed_) {
        claimLabel_->setString("返回地图");
        claimLabel_->setTextColor(ui::ink());
        claimButton_->setEnabled(true);
    } else if (multiplayer_ && bothSelected && !different) {
        claimLabel_->setString("不能选择同一件遗物");
        claimLabel_->setTextColor(ui::danger());
        claimButton_->setEnabled(false);
    } else {
        claimLabel_->setString(
            ready ? (multiplayer_ ? "领取不同遗物" : "领取遗物")
                  : (multiplayer_
                         ? (different ? "正在展示双方头像…"
                                      : "等待两人选择不同遗物")
                         : "请选择一件遗物"));
        claimLabel_->setTextColor(ready ? ui::ink() : ui::inkMuted());
        claimButton_->setEnabled(ready);
    }

    if (!claimed_ && hint_) {
        if (bothSelected && !different) {
            hint_->setString("两名玩家选择了同一件遗物，无法领取。");
    } else if (multiplayer_ && different) {
            hint_->setString("双方选择不同；头像展示 1 秒后可领取遗物。");
        } else if (multiplayer_) {
            hint_->setString(
                "两人必须选择不同的遗物；点击选项后头像显示在下方。");
        } else {
            hint_->setString("由本地玩家选择遗物后领取。");
        }
    }
}

}  // namespace frontend
