#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/ReplayScene.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/SceneNavigator.h"
#include "ui/CardPresentation.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/widgets/BattleHud.h"

USING_NS_CC;

namespace frontend {
using ui::runtime::Choice;
Scene* RestSiteScene::createScene(bool multiplayer, bool localPlayerIsHost) {
    return ui::makeNode(&RestSiteScene::initWithOptions, multiplayer, localPlayerIsHost, nullptr);
}

bool RestSiteScene::initWithOptions(bool multiplayer, bool localPlayerIsHost,
        std::shared_ptr<const ui::runtime::ReplayCursor> replay) {
    replay_ = std::move(replay);
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    if (!replay_) request_.bind(multiplayer_);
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
    const Vec2 center = ui::visibleCenter();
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
    ui::attachRoomHud(this, hudData, localPlayerIsHost_, "营火", 30);

    addOptions(center, promptY);
    setActionsEnabled(!waiting);
    if (replay_) return true;

    const auto hint = waiting ? "你已处理完营火，正在等待队友。"
        : "休息恢复 " + std::to_string(AdventureController::RestHealPercent) + "% 最大生命（" +
          std::to_string(AdventureController::restHeal(hudData.maxHp)) + " 点），锻造升级牌组中的一张牌。";
    hint_ = ui::addCenteredLabel(this, hint, 18, Vec2(center.x, origin.y + 82), Color4B(241, 232, 205, 245),
                                 Size(900, 54), 6, TextVAlignment::TOP);
    hint_->enableOutline(Color4B(8, 14, 10, 225), 2);

    if (multiplayer_) {
        addChild(ui::makeRibbonBackButton(Vec2(origin.x + 90, origin.y + 72), [this] {
            hint_->setString("请先完成营火选择，双方完成后将返回地图。");
        }), 7);
    } else {
        auto* back = ui::makeMenuButton("返回地图", Vec2(origin.x + 105, origin.y + 48), [] {
            ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
        }, 18.f);
        ui::addMenu(this, 6, back);
    }
    return true;
}

void RestSiteScene::addCampfire(const Vec2& center) {
    ui::addSceneBackground(this, "rest_overgrowth_bg");
    const auto prop = [this, center](const char* id, Size size, Vec2 offset, int layer) {
        ui::addSprite(this, ui::AssetLibrary::sceneBackground(id), size, center + offset, layer);
    };
    prop("rest_overgrowth_log_left", Size(285, 185), Vec2(-150, -160), 0);
    prop("rest_overgrowth_log_right", Size(285, 180), Vec2(165, -165), 0);
    prop("rest_overgrowth_fire", Size(190, 132), Vec2(0, -190), 2);

    const auto flame = [this, center](float scale, float y, Color3B color, int layer) {
        auto* sprite = Sprite::create(ui::AssetLibrary::sceneBackground("rest_overgrowth_flame"));
        if (!sprite) return;
        sprite->setScale(scale);
        sprite->setPosition(center + Vec2(0, y));
        sprite->setColor(color);
        sprite->setBlendFunc(BlendFunc::ADDITIVE);
        addChild(sprite, layer);
    };
    flame(.30f, -145, Color3B(121, 232, 65), 4);
    if (!multiplayer_) {
        flame(.22f, -140, Color3B(230, 255, 132), 5);
        const auto id = replay_ ? ui::characterArtworkId(replay_->frame().state.characterId)
                                : ui::adventureCharacter(false);
        ui::addSprite(this, ui::AssetLibrary::characterRest(id), Size(240, 240), center + Vec2(-245, -145), 1);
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
        for (const auto& player : network.battleSnapshot().players)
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

void RestSiteScene::addOptions(const Vec2& center, float promptY) {
    const Size visible = Director::getInstance()->getVisibleSize();
    constexpr float span = 350.f;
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
            if (!replay_ && !forgePanel_ && !request_.pending()) action();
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
    addOption(0, "休息", "heal", [this] { submitRestAction(Choice::Rest); });
    addOption(1, "锻造", "smith", [this] { openForgeOverlay(); });
}

void RestSiteScene::submitRestAction(Choice kind, std::size_t index) {
    if (replay_ || request_.pending()) return;
    const int before = !multiplayer_ && kind == Choice::Rest
        ? ui::runtime::AdventureRuntime::instance().adventure().hp : 0;
    if (!request_.submit({kind, index})) {
        if (multiplayer_) hint_->setString("无法提交营火选择。");
        return;
    }
    setActionsEnabled(false);
    if (request_.pending()) {
        if (forgePanel_) closeForgeOverlay();
        hint_->setString("已提交选择，等待房主确认……");
        return;
    }
    if (kind == Choice::Rest) {
        const int healed = ui::runtime::AdventureRuntime::instance().adventure().hp - before;
        auto* heal = ui::addLabel(this, "+" + std::to_string(healed) + " HP", 28.f,
            Director::getInstance()->getVisibleOrigin() + Vec2(260, 350), Color4B(104, 219, 122, 255),
            Size::ZERO, 26);
        heal->runAction(Sequence::create(
            Spawn::create(MoveBy::create(.8f, Vec2(0, 55)), FadeOut::create(.8f), nullptr),
            RemoveSelf::create(), nullptr));
    } else if (forgePanel_) {
        forgePanel_->playSelectionSuccess();
    }
    runAction(Sequence::create(DelayTime::create(1.f), CallFunc::create([] {
        ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
    }), nullptr));
}

void RestSiteScene::update(float delta) {
    if (!multiplayer_ || Director::getInstance()->getRunningScene() != this) {
        return;
    }
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    if (!ui::pumpCoopScene(this)) return;
    if (!network.hasChapter()) {
        return;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (ui::leaveChapterRoom(this, phase, localPlayerIsHost_)) return;
    if (chapter.value("waitingForPartner", false)) {
        if (request_.pending()) {
            request_.clear();
            hint_->setString("你已处理完营火，正在等待队友。");
        }
        setActionsEnabled(false);
        return;
    }
    if (const auto reply = request_.poll(delta)) {
        setActionsEnabled(true);
        hint_->setString(reply->errorCode == "STALE_STATE" ? "队友刚完成了选择。请重新选择休息或锻造。" :
                         reply->message.empty() ? "营火选择未生效，请重新选择。" : reply->message);
    }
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
            submitRestAction(Choice::UpgradeCard, deckSlots[index]);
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


}  // namespace frontend
