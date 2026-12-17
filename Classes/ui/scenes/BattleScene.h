#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/BattleContracts.h"
#include "ui/UiStateMachine.h"
#include "cocos2d.h"

class RemoteBattleGateway;
struct CommandResponse;

#include <memory>

namespace frontend {
namespace ui::runtime { struct ReplayCursor; }
namespace ui {
class CombatantDisplay;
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
    bool playingFeedback() const { return coreFeedbackPlaying_; }
    void playReplayStep();
    void onEnter() override;
    void onExit() override;
    void update(float delta) override;

private:
    std::shared_ptr<const ui::runtime::ReplayCursor> replay_;
    void returnToMap();
    void selectCard(const std::string& cardInstanceId);
    void onCardDragged(
        const std::string& cardInstanceId,
        const cocos2d::Vec2& worldPosition);
    void rebuildCoreHand();
    void applyCoreSnapshot(const BattleSnapshot& snapshot);
    void queueCoreFeedback(
        const BattleSnapshot& snapshot,
        const std::vector<BattleEvent>& events);
    void playCoreEventFeedback(const BattleEvent& event);
    void applyStagedVitals(
        const BattleEvent& event,
        bool updateHp);
    void finishCoreFeedback();
    void attachBattleHandlers();
    void handleCommandResult(const CommandResponse& response);
    void submitCoreCard(
        const std::string& cardInstanceId,
        std::vector<EntityId> targetIds, std::vector<CardInstanceId> discards = {});
    void finishCoreBattle(const BattleSummary& summary);
    void navigateAfterCoreBattle();
    void chooseEnemyTarget(EntityId entityId);
    void cancelSelection();
    void refreshResourceUI();
    void playAttackFeedback(ui::CombatantDisplay* enemyDisplay);
    void showPileOverlay(const std::string& title);
    void closePileOverlay();
    void endTurn();
    bool canUsePotion(std::size_t index) const;
    void showPotionMenu(std::size_t index);
    void closePotionMenu();
    void updateHint(const std::string& text);

    struct EnemyDisplayState {
        EntityId entityId = 0;
        bool deathAnimated = false;
        ui::CombatantDisplay* panel = nullptr;
        cocos2d::DrawNode* highlight = nullptr;
    };

    void animateEnemyDeath(EnemyDisplayState& enemy);

    ui::HandView* hand_ = nullptr;
    ui::CombatantDisplay* localPlayerDisplay_ = nullptr;
    std::map<PlayerId, ui::CombatantDisplay*> players_;
    std::vector<EnemyDisplayState> enemies_;
    ui::BattleHud* hud_ = nullptr;
    ui::ToastView* toast_ = nullptr;
    ui::EnergyOrb* energyOrb_ = nullptr;
    ui::PileView* drawPile_ = nullptr;
    ui::PileView* discardPile_ = nullptr;
    cocos2d::Node* pileOverlay_ = nullptr;
    std::string pileTitle_;
    cocos2d::Node* potionMenu_ = nullptr;
    std::string potionRequest_;
    cocos2d::Label* handCountLabel_ = nullptr;
    cocos2d::MenuItemLabel* endTurnButton_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    ui::UiStateMachine stateMachine_;
    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    std::shared_ptr<RemoteBattleGateway> networkGateway_;
    bool coreEndTurnPending_ = false;
    bool corePotionPending_ = false;
    bool coreFinishPending_ = false;
    bool coreSummaryHandled_ = false;
    bool suppressCoreSnapshotFeedback_ = false;
    bool coreFeedbackPlaying_ = false;
    std::uint64_t coreFeedbackGeneration_ = 0;
    int pendingTurnStartRound_ = 0;
    std::string characterId_;
    BattleSnapshot coreSnapshot_{};
    BattleSnapshot pendingCoreSnapshot_{};
    BattlePhase battleResult_ = BattlePhase::Initializing;
    bool hasPendingCoreSnapshot_ = false;
};

}  // namespace frontend
