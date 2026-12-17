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

void makeLootRow(
    Node* parent,
    const Vec2& position,
    const std::string& iconPath,
    const std::string& text,
    const std::function<void()>& action) {
    auto row = Node::create();
    row->setPosition(position);
    parent->addChild(row, 4);

    row->addChild(ui::makePanel(Size(510, 66), Color4B(37, 116, 124, 245),
                                 Color4B(137, 206, 201, 220)));

    auto icon = AssetLibrary::createSprite(iconPath, Size(42.0f, 42.0f));
    if (icon) {
        icon->setPosition(Vec2(-215.0f, 0.0f));
        row->addChild(icon, 2);
    }
    auto label = ui::makeLabel(
        text, 22.0f, Color4B(239, 241, 220, 255));
    label->setPosition(Vec2(icon ? 28.f : 0.f, 0.f));
    row->addChild(label, 2);

    if (!action) return;
    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    auto hit = [row](Touch* touch, Event*) {
        return Rect(-255, -33, 510, 66).containsPoint(row->convertToNodeSpace(touch->getLocation()));
    };
    listener->onTouchBegan = hit;
    listener->onTouchEnded = [hit, action](Touch* touch, Event* event) {
        if (hit(touch, event)) action();
    };
    Director::getInstance()->getEventDispatcher()
        ->addEventListenerWithSceneGraphPriority(listener, row);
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
        networkPotionPresent_ = !potionId.empty();
    } else {
        auto& run = ui::runtime::AdventureRuntime::instance();
        const auto state = run.adventure();
        phase = state.phase;
        potionId = state.potionReward;
        cards = run.controller().getReward().choices;
        relics = run.controller().getRelicReward();
    }
    if (!acceptsPhase(phase)) return false;
    rewardPhase_ = phase;
    const auto hudData = replay_ ? ui::replayHud(*replay_, "战斗奖励", "map_monster")
                                 : ui::adventureHud(multiplayer_, "战斗奖励", "map_monster");

    auto background = Sprite::create(
        AssetLibrary::sceneBackground("relay_hall"));
    if (background) {
        const float scale = std::max(
            visible.width / background->getContentSize().width,
            visible.height / background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        background->setColor(Color3B(97, 105, 116));
        addChild(background, -5);
    }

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
        makeLootRow(this, Vec2(center.x, cursor), icon, text, replay_ ? std::function<void()>{} : action);
        cursor -= 78.f;
    };
    if (phase != "POTION_REWARD") {
        addRow(AssetLibrary::uiArtwork("top_bar_gold"),
               "金币奖励已自动加入 · 当前 " + std::to_string(hudData.gold), {});
    }
    if (!potionId.empty()) {
        const bool full = static_cast<int>(hudData.potionIds.size()) >= hudData.potionCapacity;
        const auto name = (full ? "替换药水 · " : "领取药水 · ") + potionName(potionId);
        addRow(AssetLibrary::potionArtwork(potionId), name, [this, full, potionId, bag = hudData.potionIds] {
            if (actionPending_) return;
            if (full) showPotionChoices(potionId, bag);
            else takePotion("CLAIM_POTION_REWARD");
        });
    }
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
    auto* skip = ui::makeMenuButton(phase == "POTION_REWARD" ? "跳过药水" : "跳过", origin + Vec2(visible.width - 150, 105),
                                    [this] { skipReward(); }, 25.f);
    auto* menu = Menu::create(skip, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 5);
    hint_ = ui::makeLabel("", 18.f, Color4B(226, 220, 200, 235), Size(760, 44));
    hint_->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    hint_->setPosition(center.x, origin.y + 82.f);
    addChild(hint_, 210);
    if (multiplayer_) scheduleUpdate();
    return true;
}

void RewardScene::showCardChoices(const std::vector<std::string>& choices) {
    if (actionPending_ || choices.empty() || getChildByName("card-choices")) return;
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
    if (actionPending_ || getChildByName("relic-choices")) return;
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

void RewardScene::takePotion(const std::string& action, std::size_t slot) {
    if (actionPending_ || replay_) return;
    if (multiplayer_) return submitNetworkReward(action, {}, slot);
    auto& game = ui::runtime::AdventureRuntime::instance();
    const bool ok = action == "SKIP_POTION_REWARD" ? game.skipPotionReward() :
                    action == "REPLACE_POTION_REWARD" ? game.replacePotionReward(slot) :
                    game.claimPotionReward();
    if (ok) continueSolo();
    else hint_->setString("药水未领取，请重新选择。");
}

void RewardScene::continueSolo() {
    actionPending_ = true;
    if (ui::runtime::AdventureRuntime::instance().adventure().phase == "MAP")
        ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
    else
        ui::SceneNavigator::replace(RewardScene::createScene(false, true));
}

void RewardScene::update(float dt) {
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    if (actionPending_) requestElapsed_ += dt;
    syncNetworkReward();
}

void RewardScene::submitNetworkReward(const std::string& action, const std::string& id, std::size_t slot) {
    if (actionPending_) return;
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    requestElapsed_ = 0;
    requestId_ = network.chapterAction(action, id, slot, true);
    actionPending_ = !requestId_.empty();
    hint_->setString(actionPending_ ? "等待房主确认。" : "无法发送奖励选择，请重试。");
}

void RewardScene::syncNetworkReward() {
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) return;
    const auto& chapter = network.chapter();
    const auto phase = chapter.value("phase", std::string{});
    if (ui::leaveChapterRoom(this, phase, localPlayerIsHost_)) return;
    if (!acceptsPhase(phase)) return;
    const bool hasPotion = chapter.value("potionReward", nlohmann::json::object())
                               .value("present", false);
    // Claiming a potion before a card/relic changes the bag but not the phase.
    if (phase != rewardPhase_ || hasPotion != networkPotionPresent_) {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            RewardScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    if (!actionPending_) return;
    const auto result = network.takeChapterActionResult(requestId_);
    if ((result && !result->success) || requestElapsed_ >= 6.f) {
        actionPending_ = false;
        hint_->setString("奖励尚未确认，正在重新同步，请稍后重试。");
        network.requestChapterSnapshot();
    }
}

void RewardScene::takeReward(const std::string& id, bool relic) {
    if (actionPending_ || replay_) return;
    if (multiplayer_) {
        submitNetworkReward(relic ? "CHOOSE_RELIC" : "CHOOSE_CARD", id);
        return;
    }
    auto& run = ui::runtime::AdventureRuntime::instance();
    if (relic ? run.chooseRelicReward(id) : run.chooseCardReward(id)) continueSolo();
}

void RewardScene::showPotionChoices(const std::string& reward, const std::vector<std::string>& bag) {
    if (getChildByName("potion-choices")) return;
    auto* director = Director::getInstance();
    const auto size = director->getVisibleSize();
    const auto origin = director->getVisibleOrigin();
    const Vec2 center = origin + Vec2(size.width / 2, size.height / 2);
    auto* panel = LayerColor::create(Color4B(10, 16, 24, 232));
    addChild(panel, 200, "potion-choices");
    panel->addChild(ui::makeInputBlocker(size, origin));
    ui::addLabel(panel, "药水栏已满 · " + potionName(reward), 32.f,
                 center + Vec2(0, 245), Color4B(242, 231, 206, 255));
    float y = center.y + 115.f;
    for (std::size_t i = 0; i < bag.size(); ++i) {
        makeLootRow(panel, Vec2(center.x, y), AssetLibrary::potionArtwork(bag[i]),
                    "替换第 " + std::to_string(i + 1) + " 瓶 · " + potionName(bag[i]),
                    [this, i] { takePotion("REPLACE_POTION_REWARD", i); });
        y -= 78.f;
    }
    makeLootRow(panel, Vec2(center.x, y - 30), {}, "跳过，保留现有药水",
                [this] { takePotion("SKIP_POTION_REWARD"); });
    panel->addChild(ui::makeRibbonBackButton(origin + Vec2(110, 88), [this, panel] {
        if (!actionPending_) panel->removeFromParent();
    }), 5);
}

void RewardScene::skipReward() {
    if (actionPending_ || replay_) return;
    if (rewardPhase_ == "POTION_REWARD") return takePotion("SKIP_POTION_REWARD");
    if (multiplayer_) return submitNetworkReward("SKIP_REWARD");
    if (ui::runtime::AdventureRuntime::instance().skipReward()) continueSolo();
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
