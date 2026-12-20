#pragma once

#include <optional>
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardGridPanel.h"

struct BattleSnapshot;

namespace frontend::ui {
namespace runtime { struct ReplayCursor; }
BattleHudData replayHud(const runtime::ReplayCursor& cursor, const std::string& title = {},
                        const std::string& roomAsset = {}, const BattleSnapshot* battle = nullptr);

std::string characterArtworkId(const std::string& id);
std::string adventureCharacter(bool multiplayer);
std::vector<std::string> adventureDeck(bool multiplayer);
BattleHudData adventureHud(bool multiplayer, const std::string& title,
                           const std::string& roomAsset = {}, const BattleSnapshot* battle = nullptr);
BattleHudData battleHud(bool multiplayer, const BattleSnapshot& battle);
CardGridPanel* deckBrowser(bool multiplayer, const std::string& caption);
CardGridPanel* deckBrowser(const std::vector<std::string>& deck, const std::string& character,
                           const std::string& caption);
void showAdventureDeck(cocos2d::Scene* scene, bool multiplayer, const std::string& caption, int layer);
BattleHud* attachRoomHud(cocos2d::Scene* scene, const BattleHudData& data,
                         bool host, const std::string& caption, int deckLayer);
bool pumpCoopScene(cocos2d::Scene* scene, bool mapOverlay = false);
bool leaveChapterRoom(cocos2d::Scene* scene, const std::string& phase, bool host);

}  // namespace frontend::ui
