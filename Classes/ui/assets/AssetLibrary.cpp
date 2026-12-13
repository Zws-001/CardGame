#include "ui/assets/AssetLibrary.h"

#include <algorithm>

USING_NS_CC;

namespace frontend::ui {
namespace {

const char* cardIdFor(
    const std::string& characterId,
    const std::string& cardName) {
    if (cardName == "打击") {
        return characterId == "silent" ? "strike_silent" : "strike_ironclad";
    }
    if (cardName == "防御") {
        return characterId == "silent" ? "defend_silent" : "defend_ironclad";
    }
    if (cardName == "痛击") {
        return "bash";
    }
    if (cardName == "剑柄打击") {
        return "pommel_strike";
    }
    if (cardName == "中和") {
        return "neutralize";
    }
    if (cardName == "生存者") {
        return "survivor";
    }
    return "";
}

}  // namespace

std::string AssetLibrary::resolve(
    const std::string& category,
    const std::string& id) {
    if (id.empty()) {
        return "";
    }
    const std::string stem =
        "asset-library/" + category + "/" + id;
    for (const char* extension : {".webp", ".png"}) {
        const std::string path = stem + extension;
        if (exists(path)) {
            return path;
        }
    }
    return "";
}

std::string AssetLibrary::cardArtwork(
    const std::string& characterId,
    const std::string& cardName) {
    return resolve("cards", cardIdFor(characterId, cardName));
}

std::string AssetLibrary::cardArtworkById(const std::string& cardId) {
    if (cardId.empty()) {
        return "";
    }
    std::string base = cardId;
    if (!base.empty() && base.back() == '+') {
        base.pop_back();
    }
    return resolve("cards", base);
}

std::string AssetLibrary::relicArtwork(const std::string& relicId) {
    std::string id = relicId;
    if (!id.empty() && id.back() == '+') {
        id.pop_back();
    }
    if (id == "recovery_patch") {
        return resolve("relics", "blood_vial");
    }
    if (id == "shock_lining" ||
        id == "reserve_plating") {
        return resolve("relics", "orichalcum");
    }
    if (id == "reserve_cell") {
        return resolve("relics", "lantern");
    }
    if (id == "precision_badge") {
        return resolve("relics", "kunai");
    }
    if (id == "reinforced_brace") {
        return resolve("relics", "vajra");
    }
    if (id == "momentum_coil") {
        return resolve("relics", "ornamental_fan");
    }
    return resolve("relics", id);
}

std::string AssetLibrary::characterCombat(const std::string& characterId) {
    return resolve("characters", "combat_" + characterId);
}

std::string AssetLibrary::characterIcon(const std::string& characterId) {
    return resolve("characters", "character_icon_" + characterId);
}

std::string AssetLibrary::characterRest(const std::string& characterId) {
    return resolve("rest_site", "rest_" + characterId);
}

std::string AssetLibrary::characterShop(const std::string& characterId) {
    return resolve("characters", "shop_" + characterId);
}

std::string AssetLibrary::monsterArtwork(const std::string& monsterId) {
    return resolve("monsters", monsterId);
}

std::string AssetLibrary::mapNodeArtwork(const std::string& nodeType) {
    return resolve("map_nodes", nodeType);
}

std::string AssetLibrary::restOptionArtwork(const std::string& optionId) {
    return resolve("rest_site", "option_" + optionId);
}

std::string AssetLibrary::sceneBackground(const std::string& sceneId) {
    return resolve("scenes", sceneId);
}

std::string AssetLibrary::potionArtwork(const std::string& potionId) {
    return resolve("ui", potionId);
}

std::string AssetLibrary::statusArtwork(const std::string& statusId) {
    return resolve("ui", "status_" + statusId);
}

std::string AssetLibrary::uiArtwork(const std::string& uiId) {
    return resolve("ui", uiId);
}

bool AssetLibrary::exists(const std::string& path) {
    return !path.empty() &&
           FileUtils::getInstance()->isFileExist(path);
}

Sprite* AssetLibrary::createSprite(
    const std::string& path,
    const Size& maxSize) {
    if (!exists(path)) {
        return nullptr;
    }
    auto sprite = Sprite::create(path);
    if (!sprite) {
        return nullptr;
    }
    const float scale = std::min(
        maxSize.width / sprite->getContentSize().width,
        maxSize.height / sprite->getContentSize().height);
    sprite->setScale(scale);
    return sprite;
}

}  // namespace frontend::ui
