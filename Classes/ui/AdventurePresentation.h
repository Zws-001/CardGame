#pragma once

#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardGridPanel.h"

struct BattleSnapshot;

namespace frontend::ui {

std::string characterArtworkId(const std::string& id);
std::string adventureCharacter(bool multiplayer);
std::vector<std::string> adventureDeck(bool multiplayer);
BattleHudData adventureHud(bool multiplayer, const std::string& title,
                           const std::string& roomAsset = {}, const BattleSnapshot* battle = nullptr);
BattleHudData battleHud(bool multiplayer, const BattleSnapshot& battle);
CardGridPanel* deckBrowser(bool multiplayer, const std::string& caption);
void showAdventureDeck(cocos2d::Scene* scene, bool multiplayer, const std::string& caption, int layer);
bool leaveChapterRoom(cocos2d::Scene* scene, const std::string& phase, bool host);

}  // namespace frontend::ui
