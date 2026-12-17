#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace frontend::ui {

struct BattleHudData {
    std::string title;
    std::string characterId;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int gold = 0;
    int act = 1;
    int floor = 1;
    int round = 1;
    int deckCount = 0;
    std::string roomType;
    std::string roomName;
    std::vector<std::string> relicIds;
    std::vector<std::string> potionIds;
    int potionCapacity = 3;
    bool readOnly = false;
};

class BattleHud : public cocos2d::Node {
public:
    static BattleHud* create(
        const BattleHudData& data,
        std::function<void()> mapHandler,
        std::function<void()> deckHandler,
        std::function<void()> settingsHandler,
        std::function<void()> mainMenuHandler = {});
    bool initWithData(
        const BattleHudData& data,
        std::function<void()> mapHandler,
        std::function<void()> deckHandler,
        std::function<void()> settingsHandler,
        std::function<void()> mainMenuHandler = {});
    void refresh(const BattleHudData& data);
    void setPotionHandler(std::function<void(std::size_t)> handler);

private:
    struct HoverRegion {
        cocos2d::Rect area;
        std::string description;
        int potionIndex = -1;
    };

    void rebuildRelics(const std::vector<std::string>& relicIds);
    void rebuildPotions(
        const std::vector<std::string>& potionIds,
        int potionCapacity);
    void showTooltip(const std::string& text);
    void hideTooltip();
    void openSettings();
    void closeSettings();

    cocos2d::Label* hpLabel_ = nullptr;
    cocos2d::Label* blockLabel_ = nullptr;
    cocos2d::Label* goldLabel_ = nullptr;
    cocos2d::Label* roundLabel_ = nullptr;
    cocos2d::Label* actLabel_ = nullptr;
    cocos2d::Label* roomLabel_ = nullptr;
    cocos2d::Label* floorLabel_ = nullptr;
    cocos2d::Label* deckLabel_ = nullptr;
    cocos2d::Label* tooltip_ = nullptr;
    cocos2d::Node* relicLayer_ = nullptr;
    cocos2d::Node* potionLayer_ = nullptr;
    cocos2d::Node* settingsOverlay_ = nullptr;
    std::function<void()> mainMenuHandler_;
    std::function<void(std::size_t)> potionHandler_;
    std::vector<std::string> renderedRelicIds_;
    std::vector<std::string> renderedPotionIds_;
    int renderedPotionCapacity_ = 0;
    std::vector<HoverRegion> hoverRegions_;
};

}  // namespace frontend::ui
