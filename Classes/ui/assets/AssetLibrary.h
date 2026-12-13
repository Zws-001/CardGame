#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend::ui {

class AssetLibrary {
public:
    static std::string cardArtwork(
        const std::string& characterId,
        const std::string& cardName);
    static std::string cardArtworkById(const std::string& cardId);
    static std::string relicArtwork(const std::string& relicId);
    static std::string characterCombat(const std::string& characterId);
    static std::string characterIcon(const std::string& characterId);
    static std::string characterRest(const std::string& characterId);
    static std::string characterShop(const std::string& characterId);
    static std::string monsterArtwork(const std::string& monsterId);
    static std::string mapNodeArtwork(const std::string& nodeType);
    static std::string restOptionArtwork(const std::string& optionId);
    static std::string sceneBackground(const std::string& sceneId);
    static std::string potionArtwork(const std::string& potionId);
    static std::string statusArtwork(const std::string& statusId);
    static std::string uiArtwork(const std::string& uiId);

    static cocos2d::Sprite* createSprite(
        const std::string& path,
        const cocos2d::Size& maxSize);
    static bool exists(const std::string& path);

private:
    static std::string resolve(const std::string& category, const std::string& id);
};

}  // namespace frontend::ui
