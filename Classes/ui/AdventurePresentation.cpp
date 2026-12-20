#include "ui/AdventurePresentation.h"
#include <utility>

#include "ui/CardPresentation.h"
#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/scenes/MainMenuScene.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/ReplayTimeline.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/scenes/ReplayScene.h"

namespace frontend::ui {

std::string characterArtworkId(const std::string& id) {
    return id == "silent" || id == "pathfinder" ? "silent" : "ironclad";
}

std::string adventureCharacter(bool multiplayer) {
    if (!multiplayer) return characterArtworkId(runtime::AdventureRuntime::instance().adventure().characterId);
    const auto& chapter = runtime::CoopNetworkRuntime::instance().chapter();
    return chapter.is_object() ? characterArtworkId(chapter.value("characterId", std::string{})) : "ironclad";
}

std::vector<std::string> adventureDeck(bool multiplayer) {
    if (!multiplayer) return runtime::AdventureRuntime::instance().adventure().masterDeck;
    std::vector<std::string> deck;
    const auto& chapter = runtime::CoopNetworkRuntime::instance().chapter();
    if (!chapter.contains("masterDeck")) return deck;
    // Preserve source positions, including unknown cards, for forge commands.
    for (const auto& item : chapter.at("masterDeck")) {
        std::string id;
        if (item.is_string()) id = item.get<std::string>();
        if (item.is_object()) {
            id = item.value("definitionId", std::string{});
            if (item.value("upgraded", false) && !id.empty() && id.back() != '+') id += '+';
        }
        deck.push_back(id);
    }
    return deck;
}

namespace {
void fillChapter(BattleHudData& data, const AdventureSnapshot& state) {
    data.characterId = characterArtworkId(state.characterId);
    data.hp = state.hp;
    data.maxHp = state.maxHp;
    data.gold = state.gold;
    data.deckCount = static_cast<int>(state.masterDeck.size());
    data.relicIds = state.relicIds;
    data.potionIds = state.potionIds;
    data.potionCapacity = state.potionCapacity;
}

BattleHudData finishHud(BattleHudData data, bool multiplayer, const std::string& type, const BattleSnapshot* battle) {
    data.multiplayer = multiplayer;
    if (!battle) return data;
    // During a fight the chapter still contains the pre-battle values.
    for (const auto& player : battle->players) {
        if (player.id != battle->selfPlayerId) continue;
        data.hp = player.hp;
        data.maxHp = player.maxHp;
        data.block = player.block;
        if (!player.characterId.empty()) data.characterId = characterArtworkId(player.characterId);
        data.potionIds = battle->selfPotions;
        if (!multiplayer) {
            data.relicIds.clear();
            for (const auto& relic : player.relics) data.relicIds.push_back(relic.relicId);
        }
        break;
    }
    if (data.roomType.empty()) {
        data.round = battle->round;
        const bool boss = type == "BOSS";
        data.title = boss ? "Boss 战" : multiplayer ? "双人战斗" : "战斗";
        data.roomType = boss ? "map_chest_boss" : type == "ELITE" ? "map_elite" : "map_monster";
        data.roomName = boss ? "Boss" : type == "ELITE" ? "精英" : "普通战斗";
    }
    return data;
}

} // namespace

BattleHudData replayHud(const runtime::ReplayCursor& cursor, const std::string& title,
                        const std::string& roomAsset, const BattleSnapshot* battle) {
    BattleHudData data;
    data.readOnly = true;
    data.title = data.roomName = title;
    data.roomType = roomAsset;
    data.round = 0;
    data.floor = cursor.current().node.floor + 1;
    fillChapter(data, cursor.frame().state);
    return finishHud(std::move(data), cursor.run->entry.cooperative(), cursor.current().node.type, battle);
}

BattleHudData adventureHud(bool multiplayer, const std::string& title,
                           const std::string& roomAsset, const BattleSnapshot* battle) {
    BattleHudData data;
    data.title = data.roomName = title;
    data.roomType = roomAsset;
    data.round = 0;
    std::string type;
    if (multiplayer) {
        const auto& chapter = runtime::CoopNetworkRuntime::instance().chapter();
        if (chapter.is_object()) {
            data.characterId = characterArtworkId(chapter.value("characterId", std::string{}));
            data.hp = chapter.value("hp", 0);
            data.maxHp = chapter.value("maxHp", 0);
            data.gold = chapter.value("gold", 0);
            if (chapter.contains("masterDeck")) data.deckCount = static_cast<int>(chapter.at("masterDeck").size());
            data.relicIds = chapter.value("relicIds", std::vector<std::string>{});
            data.potionIds = chapter.value("potionIds", std::vector<std::string>{});
            data.potionCapacity = chapter.value("potionCapacity", gameplayData().shop.capacity);
            const int current = chapter.value("currentNodeId", 0);
            if (chapter.contains("map") && chapter.at("map").contains("nodes")) {
                for (const auto& node : chapter.at("map").at("nodes")) {
                    if (node.value("id", 0) != current) continue;
                    data.floor = node.value("floor", 0) + 1;
                    type = node.value("type", std::string{});
                    break;
                }
            }
        }
    } else {
        auto& run = runtime::AdventureRuntime::instance();
        const auto state = run.adventure();
        fillChapter(data, state);
        if (const auto* node = run.findNode(state.currentNodeId)) {
            data.floor = node->floor + 1;
            type = node->type;
        }
    }
    return finishHud(std::move(data), multiplayer, type, battle);
}

BattleHudData battleHud(bool multiplayer, const BattleSnapshot& battle) {
    return adventureHud(multiplayer, {}, {}, &battle);
}

CardGridPanel* deckBrowser(bool multiplayer, const std::string& caption) {
    return deckBrowser(adventureDeck(multiplayer), adventureCharacter(multiplayer), caption);
}

CardGridPanel* deckBrowser(const std::vector<std::string>& deck, const std::string& character,
                           const std::string& caption) {
    std::vector<CardViewData> cards;
    for (std::size_t i = 0; i < deck.size(); ++i) {
        const auto found = cardCatalog().find(deck[i]);
        if (found == cardCatalog().end()) continue;
        cards.push_back(cardViewData(found->second, character, "deck-" + std::to_string(i)));
    }
    auto* panel = CardGridPanel::create("牌组 · " + std::to_string(cards.size()) + " 张",
                                       caption, CardGridPanel::Mode::Browse);
    if (panel) panel->setCards(cards);
    return panel;
}

void showAdventureDeck(cocos2d::Scene* scene, bool multiplayer, const std::string& caption, int layer) {
    if (scene->getChildByName("deck-browser")) return;
    auto* panel = deckBrowser(multiplayer, caption + "牌组 · 点击卡牌查看详情");
    if (!panel) return;
    panel->setCloseHandler([panel] { panel->removeFromParent(); });
    scene->addChild(panel, layer, "deck-browser");
}

BattleHud* attachRoomHud(cocos2d::Scene* scene, const BattleHudData& data,
                         bool host, const std::string& caption, int deckLayer) {
    const bool multiplayer = data.multiplayer;
    auto* hud = data.readOnly ? ReplayScene::makeHud(scene, data) : BattleHud::create(data,
        [multiplayer, host, caption] {
            SceneNavigator::push(AdventureMapScene::createScene(multiplayer, host, "返回" + caption));
        },
        [scene, multiplayer, caption, deckLayer] {
            if (!scene->getChildByName("pile-browser"))
                showAdventureDeck(scene, multiplayer, caption, deckLayer);
        });
    scene->addChild(hud, data.readOnly ? ReplayScene::Hud : 100);
    return hud;
}

bool pumpCoopScene(cocos2d::Scene* scene, bool mapOverlay) {
    using namespace cocos2d;
    if (Director::getInstance()->getRunningScene() != scene) return false;
    auto& network = runtime::CoopNetworkRuntime::instance();
    if (network.disconnectNotice().empty()) network.pump();
    const auto notice = network.disconnectNotice();
    if (notice.empty()) return true;

    scene->unscheduleUpdate();
    if (mapOverlay) {
        // Let the underlying room handle the exit after removing the pushed map.
        SceneNavigator::pop();
        return false;
    }
    network.leave();
    auto* screen = Scene::create();
    const auto center = visibleCenter();
    screen->addChild(LayerColor::create(background()));
    auto* panel = makePanel(Size(680, 280));
    panel->setPosition(center);
    screen->addChild(panel, 1);
    addLabel(screen, "联机已结束", 32, center + Vec2(0, 80), accent(), Size::ZERO, 2);
    addCenteredLabel(screen, notice, 20, center, ink(), Size(620, 74), 2, TextVAlignment::CENTER);
    addMenu(screen, 3, makeMenuButton("返回主菜单", center + Vec2(0, -85), [] {
        SceneNavigator::replace(MainMenuScene::createScene());
    }, 23));
    SceneNavigator::replace(screen);
    return false;
}

bool leaveChapterRoom(cocos2d::Scene* scene, const std::string& phase, bool host) {
    if (phase == "MAP") {
        scene->unscheduleUpdate();
        SceneNavigator::replace(AdventureMapScene::createScene(true, host));
        return true;
    }
    if (phase != "VICTORY" && phase != "DEFEAT" && phase != "ABORTED") return false;
    scene->unscheduleUpdate();
    const bool victory = phase == "VICTORY";
    SceneNavigator::replace(ResultScene::createScene(victory, true, host, victory));
    return true;
}

}  // namespace frontend::ui
