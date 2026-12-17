#include "ui/scenes/RewardScene.h"
#include "ui/scenes/ReplayScene.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <functional>

#include "ui/CardPresentation.h"
#include "ui/RelicPresentation.h"
#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardView.h"
#include "ui/widgets/RelicSelectionPanel.h"

USING_NS_CC;

namespace frontend {
using ui::AssetLibrary;
namespace {

std::string potionName(const std::string& id) {
    const auto found = gameplayData().potions.find(id);
    if (found != gameplayData().potions.end()) {
        return found->second.name;
    }
    if (id == "weak_potion") return "虚弱药水";
    if (id == "fire_potion") return "火焰药水";
    return id;
}

Node* makeLootRow(
    Node* parent,
    const Vec2& position,
    const std::string& iconPath,
    const std::string& text,
    const std::function<void()>& action) {
    auto row = Node::create();
    row->setPosition(position);
    parent->addChild(row, 4);

    auto background = DrawNode::create();
    background->drawSolidRect(
        Vec2(-255.0f, -33.0f),
        Vec2(255.0f, 33.0f),
        ui::toColor4F(Color4B(37, 116, 124, 245)));
    background->drawRect(
        Vec2(-255.0f, -33.0f),
        Vec2(255.0f, 33.0f),
        ui::toColor4F(Color4B(137, 206, 201, 220)));
    row->addChild(background);

    auto icon = AssetLibrary::createSprite(iconPath, Size(42.0f, 42.0f));
    if (icon) {
        icon->setPosition(Vec2(-215.0f, 0.0f));
        row->addChild(icon, 2);
    }
    auto label = ui::makeLabel(
        text, 22.0f, Color4B(239, 241, 220, 255));
    label->setPosition(Vec2(28.0f, 0.0f));
    row->addChild(label, 2);

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [row](Touch* touch, Event*) {
        const Vec2 local = row->convertToNodeSpace(touch->getLocation());
        return Rect(-255.0f, -33.0f, 510.0f, 66.0f)
            .containsPoint(local);
    };
    listener->onTouchEnded = [row, action](Touch* touch, Event*) {
        const Vec2 local = row->convertToNodeSpace(touch->getLocation());
        if (Rect(-255.0f, -33.0f, 510.0f, 66.0f)
                .containsPoint(local) &&
            action) {
            action();
        }
    };
    Director::getInstance()->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(listener, row);
    return row;
}

float takeRewardRow(float& cursor) {
    constexpr float rowStep = 78.0f;
    const float y = cursor;
    cursor -= rowStep;
    return y;
}

}  // namespace

Scene* RewardScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) RewardScene();
    if (scene && scene->initWithOptions(
                     multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool RewardScene::initWithOptions(bool multiplayer, bool localPlayerIsHost,
        std::shared_ptr<const ui::runtime::ReplayCursor> replay) {
    replay_ = std::move(replay);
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
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(7, 12, 14, 255)));

    std::string phase, potionId;
    std::vector<std::string> cards, relics;
    if (replay_) {
        const auto& frame = replay_->frame();
        phase = frame.state.phase;
        potionId = frame.state.potionReward;
        cards = frame.cards;
        relics = frame.relics;
    } else if (multiplayer_) {
        auto& network = ui::runtime::CoopNetworkRuntime::instance();
        if (!network.hasChapter()) return false;
        const auto& chapter = network.chapter();
        phase = chapter.value("phase", std::string{});
        if (phase == "MAP") {
            scheduleUpdate();
            return true;
        }
        cards = chapter.value("cardRewards", std::vector<std::string>{});
        relics = chapter.value("relicRewards", std::vector<std::string>{});
        if (chapter.contains("potionReward") && chapter.at("potionReward").value("present", false))
            potionId = chapter.at("potionReward").value("potionId", std::string{});
        networkPhase_ = phase;
        networkPotionPresent_ = !potionId.empty();
    } else {
        auto& run = ui::runtime::AdventureRuntime::instance();
        const auto state = run.adventure();
        phase = state.phase;
        potionId = state.potionReward;
        cards = run.controller().getReward().choices;
        relics = run.controller().getRelicReward();
    }
    if (phase != "REWARD" && phase != "RELIC_REWARD" && phase != "POTION_REWARD") return false;
    const auto hudData = replay_ ? ui::replayHud(*replay_, "战斗奖励", "map_monster")
                                 : ui::adventureHud(multiplayer_, "战斗奖励", "map_monster");

    auto background = Sprite::create(
        AssetLibrary::sceneBackground("overgrowth"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setOpacity(90);
        addChild(background, -5);
    }
    auto shade = LayerColor::create(
        Color4B(4, 8, 9, 205), visible.width, visible.height);
    addChild(shade, -4);

    auto character = AssetLibrary::createSprite(
        AssetLibrary::characterCombat(hudData.characterId),
        Size(330.0f, 330.0f));
    if (character) {
        character->setPosition(
            Vec2(origin.x + 225.0f, origin.y + 360.0f));
        character->setOpacity(90);
        addChild(character, -1);
    }

    auto hud = replay_ ? ReplayScene::makeHud(this, hudData) : ui::BattleHud::create(
        hudData,
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, replay_ ? ReplayScene::Hud : 100);

    const std::string bannerPath =
        AssetLibrary::uiArtwork("reward_banner");
    auto banner = AssetLibrary::createSprite(
        bannerPath, Size(700.0f, 170.0f));
    if (banner) {
        banner->setPosition(
            Vec2(center.x, center.y + 310.0f));
        addChild(banner, 2);
    }
    ui::addLabel(
        this,
        phase == "RELIC_REWARD"
            ? "精英战利品"
            : phase == "POTION_REWARD"
                  ? "药水奖励"
                  : "搜刮！",
        38.0f,
        Vec2(center.x, center.y + 315.0f),
        Color4B(58, 39, 27, 255));

    float cursor = center.y + 185.f;
    auto addRow = [&](const std::string& icon, const std::string& text, std::function<void()> action) {
        makeLootRow(this, Vec2(center.x, takeRewardRow(cursor)), icon, text, action);
    };
    if (phase != "POTION_REWARD") {
        addRow(AssetLibrary::uiArtwork("top_bar_gold"),
               "金币奖励已自动加入 · 当前 " + std::to_string(hudData.gold), {});
    }
    if (!potionId.empty())
        addRow(AssetLibrary::potionArtwork(potionId), potionName(potionId), [this] { claimPotion(); });
    if (!cards.empty())
        addRow(AssetLibrary::uiArtwork("top_bar_deck"), "选择一张牌  ·  " +
               std::to_string(cards.size()) + " 个选项", [this, cards] { showCardChoices(cards); });
    if (!relics.empty())
        addRow(AssetLibrary::uiArtwork("top_bar_relic"), "选择一件遗物",
               [this, relics] { showRelicChoices(relics); });

    if (replay_) {
        if (!cards.empty()) showCardChoices(cards);
        else if (!relics.empty()) showRelicChoices(relics);
        return true;
    }
    auto* skip = ui::makeMenuButton("跳过", origin + Vec2(visible.width - 150, 105),
                                    [this] { skipReward(); }, 25.f);
    auto* menu = Menu::create(skip, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);
    if (multiplayer_) {
        networkHint_ = ui::makeLabel("选择要领取的奖励。", 18.f, Color4B(226, 220, 200, 235), Size(760, 44));
        networkHint_->setHorizontalAlignment(TextHAlignment::CENTER);
        networkHint_->setPosition(center.x, origin.y + 82.f);
        addChild(networkHint_, 6);
        scheduleUpdate();
    }
    if (phase == "POTION_REWARD") showPotionChoices();
    return true;
}

void RewardScene::showCardChoices(const std::vector<std::string>& choices) {
    if (networkActionPending_ || choices.empty() || getChildByName("card-choices")) return;
    const auto size = Director::getInstance()->getVisibleSize();
    const auto origin = Director::getInstance()->getVisibleOrigin();
    auto* overlay = Node::create();
    addChild(overlay, 20, "card-choices");
    overlay->addChild(LayerColor::create(Color4B(5, 9, 10, 150)));
    overlay->addChild(ui::makeInputBlocker(size, origin));
    auto* layout = Node::create();
    layout->setPosition(origin + Vec2(size.width / 2, size.height / 2));
    overlay->addChild(layout);
    if (auto* banner = AssetLibrary::createSprite(AssetLibrary::uiArtwork("reward_banner"), Size(720, 175))) {
        banner->setPosition(0, 300);
        layout->addChild(banner);
    }
    ui::addLabel(layout, "选择一张牌", 34.f, Vec2(0, 323), Color4B(67, 45, 29, 255));
    if (!replay_) ui::addLabel(layout, "点击卡牌加入自己的牌组", 18.f, Vec2(0, 230), Color4B(226, 220, 200, 235));
    const auto character = replay_ ? ui::characterArtworkId(replay_->frame().state.characterId)
                                   : ui::adventureCharacter(multiplayer_);
    const float spacing = std::min(360.f, (size.width - 80.f) / choices.size());
    const float offset = (choices.size() - 1) * .5f;
    for (std::size_t index = 0; index < choices.size(); ++index) {
        const auto& id = choices[index];
        const auto found = cardCatalog().find(id);
        if (found == cardCatalog().end()) continue;
        auto* view = ui::CardView::create(ui::cardViewData(found->second, character,
                                                          "reward-" + std::to_string(index)));
        view->setCardScale(std::min(1.38f, spacing / 172.f));
        view->setPosition((index - offset) * spacing, -35.f);
        if (!replay_) view->setClickHandler([this, id](const std::string&) { takeReward(id, false); });
        layout->addChild(view);
    }
    if (replay_) return;
    layout->addChild(ui::makeRectangleButton("跳过卡牌", Vec2(0, -330), [this, overlay] {
        skipReward();
        overlay->removeFromParent();
    }, Size(208, 53), 22.f), 3);
}

void RewardScene::showRelicChoices(const std::vector<std::string>& choices) {
    if (networkActionPending_ || getChildByName("relic-choices")) return;
    std::vector<ui::RelicSelectionData> options;
    for (const auto& id : choices) {
        const auto item = ui::relicPresentation(id);
        options.push_back({id, item.name, item.description, item.iconId, item.classification});
    }
    auto* panel = ui::RelicSelectionPanel::create("选择一件遗物", replay_ ? "遗物奖励" : "点击遗物加入自己的遗物列表");
    if (!panel) return;
    panel->setRelics(options);
    if (!replay_) {
        panel->setSelectionHandler([this](const std::string& id) { takeReward(id, true); });
        panel->setCloseHandler([panel] { panel->removeFromParent(); });
        panel->setSkipHandler([this] { skipReward(); });
    }
    addChild(panel, 20, "relic-choices");
}

void RewardScene::claimPotion() {
    if (multiplayer_) {
        submitNetworkReward("CLAIM_POTION_REWARD");
        return;
    }
    auto& run = ui::runtime::AdventureRuntime::instance();
    const auto state = run.adventure();
    if (state.potionIds.size() >= static_cast<std::size_t>(state.potionCapacity)) showPotionChoices();
    else if (run.claimPotionReward()) continueSolo();
}

void RewardScene::continueSolo() {
    if (ui::runtime::AdventureRuntime::instance().adventure().phase == "MAP")
        ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
    else
        ui::SceneNavigator::replace(RewardScene::createScene(false, true));
}

void RewardScene::update(float) {
    if (!multiplayer_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    syncNetworkReward();
}

void RewardScene::submitNetworkReward(const std::string& action, const std::string& id, std::size_t slot) {
    if (networkActionPending_) return;
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    networkRewardError_.clear();
    if (action == "CLAIM_POTION_REWARD" && network.chapter().value("potionSlotsFree", 1) <= 0) {
        showPotionChoices();
        return;
    }
    network.clearError();
    networkActionPending_ = !network.chapterAction(action, id, slot).empty();
    if (!networkActionPending_) networkRewardError_ = "无法发送奖励选择，请重试。";
}

void RewardScene::syncNetworkReward() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (ui::leaveChapterRoom(this, phase, localPlayerIsHost_)) return;
    if (phase != networkPhase_ &&
        phase != "REWARD" &&
        phase != "RELIC_REWARD" &&
        phase != "POTION_REWARD") {
        return;
    }
    const bool hasPotion = chapter.value("potionReward", nlohmann::json::object())
                               .value("present", false);
    // Claiming a potion before a card/relic changes the bag but not the phase.
    if (phase != networkPhase_ || hasPotion != networkPotionPresent_) {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            RewardScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    if (networkActionPending_ && !network.localError().empty()) {
        networkActionPending_ = false;
        networkRewardError_ = "奖励选择未成功，请重试。";
        network.clearError();
        network.requestChapterSnapshot();
    }
    if (networkHint_) {
        if (!networkRewardError_.empty()) {
            networkHint_->setString(networkRewardError_);
        } else if (chapter.value(
                "waitingForPartner", false)) {
            networkHint_->setString(
                "你已处理完奖励，正在等待队友。");
        } else if (!networkActionPending_) {
            networkHint_->setString(
                "选择要领取的奖励。");
        } else {
            networkHint_->setString(
                "已提交选择，正在等待房主确认。");
        }
    }
}

void RewardScene::takeReward(const std::string& id, bool relic) {
    if (multiplayer_) {
        submitNetworkReward(relic ? "CHOOSE_RELIC" : "CHOOSE_CARD", id);
        return;
    }
    auto& run = ui::runtime::AdventureRuntime::instance();
    if (relic ? run.chooseRelicReward(id) : run.chooseCardReward(id)) continueSolo();
}

void RewardScene::showPotionChoices() {
    if (getChildByName("potion-choices")) return;
    std::vector<std::string> bag;
    int capacity;
    std::string reward;
    if (multiplayer_) {
        const auto& chapter = ui::runtime::CoopNetworkRuntime::instance().chapter();
        bag = chapter.at("potionIds").get<std::vector<std::string>>();
        capacity = chapter.at("potionCapacity");
        reward = chapter.at("potionReward").value("potionId", std::string{});
    } else {
        auto state = ui::runtime::AdventureRuntime::instance().adventure();
        bag = state.potionIds;
        capacity = state.potionCapacity;
        reward = state.potionReward;
    }
    if (reward.empty()) return;
    auto* panel = LayerColor::create(Color4B(18, 20, 24, 245));
    panel->setName("potion-choices");
    addChild(panel, 200);
    auto block = EventListenerTouchOneByOne::create();
    block->setSwallowTouches(true);
    block->onTouchBegan = [](Touch*, Event*) { return true; };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(block, panel);
    auto director = Director::getInstance();
    const auto size = director->getVisibleSize();
    const auto center = director->getVisibleOrigin() + Vec2(size.width/2, size.height/2);
    auto label = ui::makeLabel("药水奖励 · " + potionName(reward), 34, Color4B(242,231,206,255));
    label->setPosition(center + Vec2(0, size.height*0.34f));
    panel->addChild(label,1);
    auto choose = [this,label](const std::string& action, std::size_t slot) {
        if (multiplayer_) {
            submitNetworkReward(action, {}, slot);
            label->setString(networkActionPending_ ? "等待房主确认" : "请求未发送，请重试");
            return;
        }
        auto& game = ui::runtime::AdventureRuntime::instance();
        const bool ok = action=="SKIP_POTION_REWARD" ? game.skipPotionReward() :
            action=="REPLACE_POTION_REWARD" ? game.replacePotionReward(slot) : game.claimPotionReward();
        if (!ok) { label->setString("奖励状态已变化，请重新选择"); return; }
        continueSolo();
    };
    const bool full = static_cast<int>(bag.size()) >= capacity;
    if (full) {
        const int cols = bag.size()>4 ? 4 : 1;
        const int rows = (static_cast<int>(bag.size()) + cols - 1)/cols;
        for (std::size_t i=0; i<bag.size(); ++i) {
            Vec2 pos = center + Vec2((int(i)%cols - (cols-1)*0.5f)*size.width*0.22f,
                ((rows-1)*0.5f-int(i)/cols)*size.height*0.095f);
            panel->addChild(ui::makeRectangleButton("替换 "+std::to_string(i+1)+" · "+potionName(bag[i]),
                pos,[choose,i]{choose("REPLACE_POTION_REWARD",i);},Size(size.width*0.21f,54),20),2);
        }
    } else {
        panel->addChild(ui::makeRectangleButton("领取药水",center,[choose]{choose("CLAIM_POTION_REWARD",0);}),2);
    }
    panel->addChild(ui::makeRectangleButton("跳过，保留现有药水",center-Vec2(0,size.height*0.32f),
        [choose]{choose("SKIP_POTION_REWARD",0);}),2);
}

void RewardScene::skipReward() {
    if (multiplayer_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        const auto action =
            network.chapter().value(
                "phase", std::string{}) ==
                    "POTION_REWARD"
                ? "SKIP_POTION_REWARD"
                : "SKIP_REWARD";
        submitNetworkReward(action);
        return;
    }
    auto& run = ui::runtime::AdventureRuntime::instance();
    const bool potion = run.adventure().phase == "POTION_REWARD";
    if (potion ? run.skipPotionReward() : run.skipReward()) continueSolo();
}

void RewardScene::openHudMap() {
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(
            multiplayer_, localPlayerIsHost_, "返回奖励"));
}

void RewardScene::showHudDeck() {
    ui::showAdventureDeck(this, multiplayer_, "奖励", 120);
}

}  // namespace frontend
