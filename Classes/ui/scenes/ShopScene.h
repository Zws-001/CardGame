#pragma once

#include <chrono>
#include <string>
#include <vector>

#include "cocos2d.h"
#include <nlohmann/json.hpp>
#include "ui/widgets/BattleHud.h"
#include "core/ShopSystem.h"

namespace frontend::ui {
class BattleHud;
}

namespace frontend {

class ShopScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true);
    static cocos2d::Scene* createPreviewScene();
    bool initWithOptions(
        bool multiplayer,
        bool localPlayerIsHost);
    void update(float delta) override;

private:
    struct Slot {
        std::size_t index = 0;
        std::string type;
        std::string itemId;
        int price = 0;
        bool sold = false;
        bool available = false;
        std::string disabledReason;
    };

    bool buildCoreShop();
    bool buildNetworkShop();
    bool buildPreviewShop();
    void previewChoice(int slot);
    void settlePreview();
    void openInventory();
    void closeInventory();
    void openMap();
    void openDeck();
    void rebuildItems();
    void selectSlot(std::size_t index);
    void clearSelection();
    void skipPurchase();
    void leaveShop();
    void refreshHint();
    void syncNetworkShop();
    void submitShopAction(const std::string& action, std::size_t index = 0);
    std::string currentCharacterId() const;
    ui::BattleHudData makeHudData() const;
    void refreshHud();

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool networkMode_ = false;
    bool previewMode_ = false;
    bool inventoryOpen_ = false;
    bool networkActionPending_ = false;
    std::string networkRequestId_;
    std::string networkError_;
    float networkRequestElapsed_ = 0.0f;
    std::chrono::steady_clock::time_point inventoryInputLockUntil_{};
    AdventureSnapshot previewPlayer_, previewPartner_;
    ShopSystem::Inventory previewStock_;
    int previewMine_ = -1, previewTheirs_ = -1;
    std::uint64_t renderedRevision_ =
        static_cast<std::uint64_t>(-1);
    cocos2d::Node* itemLayer_ = nullptr;
    cocos2d::Node* avatarLayer_ = nullptr;
    cocos2d::Node* priceLayer_ = nullptr;
    cocos2d::Node* inventoryBoard_ = nullptr;
    cocos2d::Node* roomMenu_ = nullptr;
    cocos2d::Node* shopMenu_ = nullptr;
    cocos2d::Node* inventoryBack_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
    ui::BattleHud* hud_ = nullptr;
    std::vector<Slot> slots_;
};

}  // namespace frontend
