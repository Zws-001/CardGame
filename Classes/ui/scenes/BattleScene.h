#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ui/BattleFeedbackQueue.h"
#include "ui/UiStateMachine.h"
#include "cocos2d.h"


namespace frontend {
namespace ui::runtime { struct ReplayCursor; class BattleSession; }
namespace ui {
class CombatantDisplay;
class CardGridPanel;
class HandView;
class BattleHud;
class ToastView;
class EnergyOrb;
class PileView;
}

class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(bool multiplayer = false, bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost,
                         std::shared_ptr<const ui::runtime::ReplayCursor> replay = {});
    bool playingFeedback() const { return !feedback_.empty(); }
    void playReplayStep();
    void onEnter() override;
    void onExit() override;
    void update(float delta) override;

private:
    std::shared_ptr<const ui::runtime::ReplayCursor> replay_;
    bool canAct() const;
    const CardDefinition* playableCard(const std::string& instanceId) const;
    void selectCard(const std::string& cardInstanceId);
    void onCardDragged(
        const std::string& cardInstanceId,
        const cocos2d::Vec2& worldPosition);
    void applyCoreSnapshot(const BattleSnapshot& snapshot);
    void queueCoreFeedback(
        const BattleSnapshot& snapshot,
        const std::vector<BattleEvent>& events);
    void playCoreEventFeedback(const BattleEvent& event);
    void refreshCombatants(const std::vector<PlayerView>& players,
                           const std::vector<EnemyView>& enemies);
    bool canTarget(EntityId id) const;
    ui::CombatantDisplay* combatant(EntityId id) const;
    void highlightTargets(bool enabled);
    void submitCoreCard(
        const std::string& cardInstanceId,
        std::vector<EntityId> targetIds, std::vector<CardInstanceId> discards = {});
    void finishCoreBattle(const BattleSummary& summary);
    void navigateAfterCoreBattle();
    void chooseEnemyTarget(EntityId entityId);
    void cancelSelection();
    void refreshResourceUI();
    enum class Pile { Draw, Discard };
    void showPileOverlay(Pile pile);
    void refreshPile();
    void endTurn();
    bool canUsePotion(std::size_t index) const;
    void showPotionMenu(std::size_t index);
    void closePotionMenu();
    void updateHint(const std::string& text);

    ui::HandView* hand_ = nullptr;
    ui::CombatantDisplay* localPlayerDisplay_ = nullptr;
    std::map<EntityId, ui::CombatantDisplay*> combatants_;
    ui::BattleHud* hud_ = nullptr;
    ui::ToastView* toast_ = nullptr;
    ui::EnergyOrb* energyOrb_ = nullptr;
    ui::PileView* drawPile_ = nullptr;
    ui::PileView* discardPile_ = nullptr;
    ui::CardGridPanel* pileOverlay_ = nullptr;
    Pile pile_ = Pile::Draw;
    cocos2d::Node* potionMenu_ = nullptr;
    cocos2d::MenuItemLabel* endTurnButton_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    ui::UiStateMachine stateMachine_;
    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    ui::runtime::BattleSession* session_ = nullptr;
    bool coreFinishPending_ = false;
    bool coreSummaryHandled_ = false;
    ui::BattleFeedbackQueue feedback_;
    std::string characterId_;
    BattleSnapshot coreSnapshot_{};
    BattlePhase battleResult_ = BattlePhase::Initializing;
};

}  // namespace frontend
