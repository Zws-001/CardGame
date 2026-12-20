#pragma once

#include <chrono>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/ChapterRequest.h"
#include "core/AdventureController.h"
#include "ui/widgets/BattleHud.h"

#include <memory>

namespace frontend {
namespace ui::runtime { struct ReplayCursor; }

class ShopScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = false,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost,
                         std::shared_ptr<const ui::runtime::ReplayCursor> replay = {});
    void update(float delta) override;

private:
    std::shared_ptr<const ui::runtime::ReplayCursor> replay_;
    void refreshShop();
    void setInventoryOpen(bool open);
    void rebuildItems();
    void selectSlot(std::size_t index);
    void refreshHint();
    void submitShopAction(ui::runtime::Choice kind, std::size_t index = 0);
    ui::BattleHudData makeHudData() const;

    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    ui::runtime::ChapterRequest request_;
    std::string shopNotice_;
    std::optional<std::size_t> selected_;
    std::vector<cocos2d::Node*> highlights_;
    std::vector<std::string> itemNames_;
    cocos2d::MenuItemLabel* purchase_ = nullptr;
    cocos2d::MenuItemLabel* cancel_ = nullptr;
    bool partnerLeft_ = false;
    std::chrono::steady_clock::time_point inventoryInputLockUntil_{};
    std::uint64_t renderedRevision_ =
        static_cast<std::uint64_t>(-1);
    cocos2d::Node* itemLayer_ = nullptr;
    cocos2d::Node* inventoryBoard_ = nullptr;
    cocos2d::Node* roomMenu_ = nullptr;
    cocos2d::Node* inventoryBack_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
    ui::BattleHud* hud_ = nullptr;
    std::vector<ShopItemView> slots_;
};

}  // namespace frontend
