#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/ReplayScene.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/SceneNavigator.h"
#include "ui/RestOptions.h"
#include "ui/CardPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/widgets/BattleHud.h"

USING_NS_CC;

namespace frontend {
Scene* RestSiteScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) RestSiteScene();
    if (scene && scene->initWithOptions(multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool RestSiteScene::initWithOptions(bool multiplayer, bool localPlayerIsHost,
        std::shared_ptr<const ui::runtime::ReplayCursor> replay) {
    replay_ = std::move(replay);
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    bool waiting = false;
    if (!replay_ && multiplayer_) {
        auto& network = ui::runtime::CoopNetworkRuntime::instance();
        if (!network.hasChapter()) return false;
        const auto& chapter = network.chapter();
        const auto phase = chapter.value("phase", std::string{});
        if (phase != "REST" && phase != "MAP") return false;
        scheduleUpdate();
        if (phase == "MAP") return true;
        waiting = chapter.value("waitingForPartner", false);
    } else if (!replay_) {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (!runtime.active() || runtime.adventure().phase != "REST") return false;
    }

    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(5, 10, 8, 255)));

    addCampfire(center);

    auto prompt = ui::makeLabel(
        waiting
            ? "正在等待队友完成营火选择。"
            : "我该做什么呢？",
        33.0f,
        Color4B(246, 236, 208, 255));
    prompt->enableOutline(
        Color4B(8, 14, 10, 230), 3.0f);
    const float promptY = origin.y + visible.height -
        std::clamp(visible.height * 0.5f - 300.0f, 125.0f, 205.0f);
    prompt->setPosition(Vec2(center.x, promptY));
    addChild(prompt, 5);

    const auto hudData = replay_ ? ui::replayHud(*replay_, "营火", "map_rest")
                                 : ui::adventureHud(multiplayer_, "营火", "map_rest");
    auto* hud = replay_ ? ReplayScene::makeHud(this, hudData) : ui::BattleHud::create(
        hudData,
        [this] { openHudMap(); },
        [this] { showHudDeck(); },
        [] {});
    addChild(hud, replay_ ? ReplayScene::Hud : 100);

    addOptions(center, promptY, !multiplayer_ && hasHatchRelic(hudData.relicIds));
    setActionsEnabled(!waiting);
    if (replay_) return true;

    hint_ = ui::makeLabel(
        waiting ? "你已处理完营火，正在等待队友。"
                : "休息恢复 30% 最大生命（" + std::to_string(hudData.maxHp * 3 / 10) + " 点），锻造升级牌组中的一张牌。",
        18.0f,
        Color4B(241, 232, 205, 245),
        Size(900.0f, 54.0f));
    hint_->setHorizontalAlignment(
        TextHAlignment::CENTER);
    hint_->enableOutline(
        Color4B(8, 14, 10, 225), 2.0f);
    hint_->setPosition(
        Vec2(center.x, origin.y + 82.0f));
    addChild(hint_, 6);

    if (multiplayer_) {
        addChild(ui::makeRibbonBackButton(Vec2(origin.x + 90, origin.y + 72), [this] {
            hint_->setString("请先完成营火选择，双方完成后将返回地图。");
        }), 7);
    } else {
        auto* back = ui::makeMenuButton("返回地图", Vec2(origin.x + 105, origin.y + 48), [] {
            ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
        }, 18.f);
        auto* menu = Menu::create(back, nullptr);
        menu->setPosition(Vec2::ZERO);
        addChild(menu, 6);
    }
    return true;
}

void RestSiteScene::addCampfire(const Vec2& center) {
    const Size visible = Director::getInstance()->getVisibleSize();
    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_bg"));
    if (background) {
        const float scale = std::max(
            visible.width /
                background->getContentSize().width,
            visible.height /
                background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        addChild(background, -5);
    }
    auto leftLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_log_left"),
        Size(285.0f, 185.0f));
    if (leftLog) {
        leftLog->setPosition(
            Vec2(center.x - 150.0f, center.y - 160.0f));
        addChild(leftLog, 0);
    }
    auto rightLog = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_log_right"),
        Size(285.0f, 180.0f));
    if (rightLog) {
        rightLog->setPosition(
            Vec2(center.x + 165.0f, center.y - 165.0f));
        addChild(rightLog, 0);
    }
    auto fire = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_fire"),
        Size(190.0f, 132.0f));
    if (fire) {
        fire->setPosition(
            Vec2(center.x, center.y - 190.0f));
        addChild(fire, 2);
    }
    auto flame = Sprite::create(
        ui::AssetLibrary::sceneBackground(
            "rest_overgrowth_flame"));
    if (flame) {
        flame->setScale(0.30f);
        flame->setPosition(
            Vec2(center.x, center.y - 145.0f));
        flame->setColor(Color3B(121, 232, 65));
        flame->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(flame, 4);
    }

    if (!multiplayer_) {
        auto flameCore = Sprite::create(
            ui::AssetLibrary::sceneBackground("rest_overgrowth_flame"));
        if (flameCore) {
            flameCore->setScale(0.22f);
            flameCore->setPosition(
                Vec2(center.x, center.y - 140.0f));
            flameCore->setColor(Color3B(230, 255, 132));
            flameCore->setBlendFunc(BlendFunc::ADDITIVE);
            addChild(flameCore, 5);
        }
        auto* character = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterRest(replay_ ? ui::characterArtworkId(replay_->frame().state.characterId)
                                                    : ui::adventureCharacter(false)), Size(240, 240));
        if (character) {
            character->setPosition(center + Vec2(-245, -145));
            addChild(character, 1);
        }
        return;
    }
    auto seatedCharacter = [this](bool hostSeat) {
        if (replay_) return replay_->run->entry.players[hostSeat ? 0 : 1].character;
        auto& network = ui::runtime::CoopNetworkRuntime::instance();
        for (const auto& member : network.roomMembers()) {
            if ((member.playerId == network.hostPlayerId()) == hostSeat && member.characterId)
                return *member.characterId;
        }
        if (hostSeat == network.isHost()) return network.chapter().value("characterId", std::string{});
        for (const auto& player : network.latestBattleSnapshot().players)
            if ((player.id == network.hostPlayerId()) == hostSeat) return player.characterId;
        return std::string{};
    };
    for (bool hostSeat : {true, false}) {
        const auto id = seatedCharacter(hostSeat);
        if (id.empty()) continue;
        const bool seatedSilent = ui::characterArtworkId(id) == "silent";
        auto* character = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterRest(seatedSilent ? "silent" : "ironclad"),
            Size(245.0f, 245.0f));
        if (!character) continue;
        // The two seated sprites face opposite directions in the source art.
        character->setFlippedX(hostSeat == seatedSilent);
        character->setPosition(Vec2(center.x + (hostSeat ? -195.0f : 195.0f),
                                    center.y - (seatedSilent ? 121.0f : 132.0f)));
        addChild(character, 1);
    }
}

void RestSiteScene::addOptions(const Vec2& center, float promptY, bool hatch) {
    const Size visible = Director::getInstance()->getVisibleSize();
    const float span = hatch ? 700.f : 350.f;
    // Reserve space for MenuItemLabel's 1.2x press animation above the seated players.
    const float optionTop = promptY - 36.0f;
    const float optionBottom = center.y + 12.0f;
    const float optionScale = std::clamp(std::min(
        (optionTop - optionBottom) / (208.0f * 1.2f),
        (visible.width - 32.0f) / (span + 260.0f * 1.2f)), 0.01f, 1.0f);
    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 6);
    const auto addOption = [&](int index, const char* name, const char* artwork, std::function<void()> action) {
        const float offset = 350.f * index - span / 2;
        auto* label = ui::makeLabel(name, 26.f, Color4B(246, 236, 208, 255));
        auto* button = MenuItemLabel::create(label, [this, action](Ref*) {
            if (!replay_ && !forgePanel_ && networkActionRequestId_.empty()) action();
        });
        button->setContentSize(Size(260.0f, 208.0f));
        button->setScale(optionScale);
        button->setPosition(Vec2(center.x + offset * optionScale, (optionTop + optionBottom) * 0.5f));
        label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
        label->setPosition(Vec2(130.0f, 21.0f));
        if (auto* icon = ui::AssetLibrary::createSprite(
                ui::AssetLibrary::restOptionArtwork(artwork), Size(225.0f, 153.0f))) {
            icon->setPosition(Vec2(130.0f, 127.0f));
            button->addChild(icon);
        }
        actionButtons_[index] = button;
        menu->addChild(button);
    };
    addOption(0, "休息", "heal", [this] { rest(); });
    addOption(1, "锻造", "smith", [this] { openForgeOverlay(); });
    if (hatch) addOption(2, "孵化", "hatch", [this] { rest(); });
}

void RestSiteScene::rest() {
    if (multiplayer_) {
        submitNetworkRestAction("REST");
        return;
    }
    auto& run = ui::runtime::AdventureRuntime::instance();
    const int before = run.adventure().hp;
    if (!run.rest()) return;
    auto* heal = ui::makeLabel("+" + std::to_string(run.adventure().hp - before) + " HP",
                               28.f, Color4B(104, 219, 122, 255));
    heal->setPosition(Director::getInstance()->getVisibleOrigin() + Vec2(260, 350));
    addChild(heal, 26);
    heal->runAction(Sequence::create(
        Spawn::create(MoveBy::create(.8f, Vec2(0, 55)), FadeOut::create(.8f), nullptr),
        RemoveSelf::create(), nullptr));
    finishSoloAction();
}

void RestSiteScene::finishSoloAction() {
    setActionsEnabled(false);
    runAction(Sequence::create(DelayTime::create(1.f), CallFunc::create([] {
        ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
    }), nullptr));
}

void RestSiteScene::update(float delta) {
    if (!multiplayer_ || Director::getInstance()->getRunningScene() != this) {
        return;
    }
    ui::runtime::CoopNetworkRuntime::instance().pump();
    syncNetworkRest(delta);
}

void RestSiteScene::syncNetworkRest(float delta) {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (ui::leaveChapterRoom(this, phase, localPlayerIsHost_)) return;
    if (chapter.value("waitingForPartner", false)) {
        if (!networkActionRequestId_.empty()) {
            network.takeChapterActionResult(networkActionRequestId_);
            networkActionRequestId_.clear();
            hint_->setString("你已处理完营火，正在等待队友。");
        }
        setActionsEnabled(false);
        return;
    }
    if (!networkActionRequestId_.empty()) {
        const auto response = network.takeChapterActionResult(networkActionRequestId_);
        if (response && !response->success) {
            networkActionRequestId_.clear();
            setActionsEnabled(true);
            if (response->errorCode == "STALE_STATE") {
                network.requestChapterSnapshot();
                hint_->setString("队友刚完成了选择。请重新选择休息或锻造。");
            } else {
                hint_->setString(response->message.empty()
                    ? "营火选择未生效，请重新选择。"
                    : response->message);
            }
            return;
        }
        networkActionElapsed_ += delta;
        if (networkActionElapsed_ >= 2.0f && !networkActionSyncRequested_) {
            networkActionSyncRequested_ = true;
            network.requestChapterSnapshot();
            hint_->setString("正在核对营火选择是否生效……");
        }
        if (networkActionElapsed_ >= 6.0f) {
            networkActionRequestId_.clear();
            setActionsEnabled(true);
            hint_->setString("未收到营火结果，请重新选择。");
        }
    }
}

bool RestSiteScene::submitNetworkRestAction(const char* action, std::size_t index) {
    if (!networkActionRequestId_.empty()) return false;
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    networkActionRequestId_ = network.chapterAction(action, {}, index, true);
    if (networkActionRequestId_.empty()) {
        hint_->setString(network.localError().empty() ? "无法提交营火选择。" : network.localError());
        return false;
    }
    networkActionElapsed_ = 0.0f;
    networkActionSyncRequested_ = false;
    setActionsEnabled(false);
    hint_->setString("已提交选择，等待房主确认……");
    return true;
}

void RestSiteScene::setActionsEnabled(bool enabled) {
    for (auto* button : actionButtons_) {
        if (button) button->setEnabled(enabled);
    }
}

void RestSiteScene::openForgeOverlay() {
    if (forgePanel_ || (multiplayer_ && !ui::runtime::CoopNetworkRuntime::instance().hasChapter())) return;
    const auto deck = ui::adventureDeck(multiplayer_);
    std::vector<ui::CardViewData> cards;
    std::vector<std::size_t> deckSlots;
    const auto characterId = ui::adventureCharacter(multiplayer_);
    for (std::size_t index = 0; index < deck.size(); ++index) {
        const auto found = cardCatalog().find(deck[index]);
        if (found == cardCatalog().end()) continue;
        deckSlots.push_back(index);
        auto view = ui::cardViewData(found->second, characterId, std::to_string(index));
        view.playable = hasCardUpgrade(deck[index]);
        cards.push_back(std::move(view));
    }
    if (std::none_of(cards.begin(), cards.end(), [](const auto& card) { return card.playable; })) {
        hint_->setString("牌组中没有可锻造的卡牌，可以选择休息。");
        return;
    }
    forgePanel_ = ui::CardGridPanel::create(
        "锻造",
        "选择一张牌查看升级前后效果，再次点击确认。",
        ui::CardGridPanel::Mode::Select);
    forgePanel_->setCloseHandler(
        [this] { closeForgeOverlay(); });
    forgePanel_->setSelectionHandler(
        [this, deckSlots](std::size_t index) {
            if (index >= deckSlots.size() || !forgePanel_) return;
            const auto slot = deckSlots[index];
            if (multiplayer_) {
                if (submitNetworkRestAction("UPGRADE_CARD", slot)) closeForgeOverlay();
            } else if (ui::runtime::AdventureRuntime::instance().upgradeCard(slot)) {
                forgePanel_->playSelectionSuccess();
                finishSoloAction();
            }
        });
    forgePanel_->setCards(cards);
    addChild(forgePanel_, 30);
}

void RestSiteScene::closeForgeOverlay() {
    if (forgePanel_) {
        forgePanel_->removeFromParent();
        forgePanel_ = nullptr;
    }
}


void RestSiteScene::openHudMap() {
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(
            multiplayer_, localPlayerIsHost_, "返回营火"));
}

void RestSiteScene::showHudDeck() {
    ui::showAdventureDeck(this, multiplayer_, "营火", 30);
}

}  // namespace frontend
