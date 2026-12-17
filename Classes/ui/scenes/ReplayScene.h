#pragma once
#include "cocos2d.h"
#include "ui/runtime/ReplayTimeline.h"
#include <future>

namespace frontend {
namespace ui { class BattleHud; struct BattleHudData; class CardGridPanel; }

class ReplayScene : public cocos2d::Scene {
public:
    CREATE_FUNC(ReplayScene);
    bool init() override;
    void update(float) override;
    static void openRoom(std::shared_ptr<const ui::runtime::ReplayTimeline> run, int nodeId);
    // Only the read-only controls sit above the room input blocker.
    enum Layer { BlockRoom = 500, Piles, Controls, Hud, Browser };
    static ui::BattleHud* makeHud(cocos2d::Scene* scene, const ui::BattleHudData& data);
    static void showCards(cocos2d::Scene* scene, ui::CardGridPanel* panel);
private:
    void drawPage();
    void editName(std::size_t index);
    void open(std::size_t index);

    std::vector<ui::runtime::ReplayEntry> entries_;
    std::future<std::shared_ptr<const ui::runtime::ReplayTimeline>> loading_;
    std::size_t page_ = 0;
    cocos2d::Node* rows_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
};
}
