#pragma once

#include <memory>
#include <string>
#include <vector>

#include "common/BattleContracts.h"
#include "ui/UiStateMachine.h"
#include "cocos2d.h"

class RemoteBattleGateway;

namespace frontend {
namespace ui {
class CardView;
class HandView;
class BattleHud;
class PlayerDisplay;
class EnemyDisplay;
class ToastView;
class EnergyOrb;
class PileView;
}

class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool boss = false,
        bool multiplayer = false,
        bool localPlayerIsHost = true);
    static cocos2d::Scene* createCoreScene();
    static cocos2d::Scene* createNetworkScene(
        bool boss = false,
        bool localPlayerIsHost = true);
    bool initWithOptions(
        bool boss,
        bool multiplayer,
        bool localPlayerIsHost);
    void onEnter() override;
    void onExit() override;
    void update(float delta) override;

private:
    void returnToMenu();
    void returnToMap();
    void openReward();
    void openBossResult();
    void openMultiplayerBossResult();
    void returnToMultiplayerMapAfterBattle();
    void selectCard(const std::string& cardInstanceId);
    void onCardDragged(
        const std::string& cardInstanceId,
        const cocos2d::Vec2& worldPosition);
    void rebuildDemoHand();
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
    void attachCoreHandlers();
    void detachCoreHandlers();
    void attachNetworkHandlers();
    void detachNetworkHandlers();
    void submitCoreCard(
        const std::string& cardInstanceId,
        std::vector<EntityId> targetIds, std::vector<CardInstanceId> discards = {});
    void finishCoreBattle(const BattleSummary& summary);
    void navigateAfterCoreBattle();
    void playNoTargetCard(const std::string& cardInstanceId);
    void chooseEnemyTarget(const std::string& entityId);
    void cancelSelection();
    void refreshResourceUI();
    void playAttackFeedback(ui::EnemyDisplay* enemyDisplay);
    void showPileOverlay(const std::string& title, int count);
    void closePileOverlay();
    void endTurn();
    bool canUsePotion(std::size_t index) const;
    void showPotionMenu(std::size_t index);
    void closePotionMenu();
    void simulateTeammateEndTurn();
    bool advanceMultiplayerRoundIfReady();
    void updateHint(const std::string& text);

    struct EnemyDemoState {
        std::string entityId;
        std::string monsterId;
        std::string name;
        int hp = 0;
        int maxHp = 0;
        int block = 0;
        std::string intent;
        std::string status;
        bool deathAnimated = false;
        ui::EnemyDisplay* panel = nullptr;
        cocos2d::DrawNode* highlight = nullptr;
    };

    struct TeammateDemoState {
        std::string name;
        std::string character;
        int hp = 0;
        int maxHp = 0;
        int block = 0;
        int handCount = 0;
        std::string status;
        bool turnEnded = false;
        ui::PlayerDisplay* panel = nullptr;
    };

    void animateEnemyDeath(EnemyDemoState& enemy);

    ui::HandView* hand_ = nullptr;
    ui::PlayerDisplay* localPlayerDisplay_ = nullptr;
    cocos2d::Node* playerTarget_ = nullptr;
    std::vector<TeammateDemoState> teammates_;
    std::vector<EnemyDemoState> enemies_;
    ui::BattleHud* hud_ = nullptr;
    ui::ToastView* toast_ = nullptr;
    ui::EnergyOrb* energyOrb_ = nullptr;
    ui::PileView* drawPile_ = nullptr;
    ui::PileView* discardPile_ = nullptr;
    cocos2d::Node* pileOverlay_ = nullptr;
    std::string pileTitle_;
    cocos2d::Node* potionMenu_ = nullptr;
    std::string potionRequest_;
    cocos2d::Label* endTurnLabel_ = nullptr;
    cocos2d::Label* handCountLabel_ = nullptr;
    cocos2d::Label* simulateTeammateLabel_ = nullptr;
    cocos2d::MenuItemLabel* endTurnButton_ = nullptr;
    cocos2d::MenuItemLabel* simulateTeammateButton_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    ui::UiStateMachine stateMachine_;
    bool boss_ = false;
    bool multiplayer_ = false;
    bool localPlayerIsHost_ = true;
    bool coreMode_ = false;
    bool networkMode_ = false;
    std::shared_ptr<RemoteBattleGateway> networkGateway_;
    bool coreEndTurnPending_ = false;
    bool corePotionPending_ = false;
    bool coreFinishPending_ = false;
    float networkSnapshotRetryElapsed_ = 0.0f;
    bool coreSummaryHandled_ = false;
    bool suppressCoreSnapshotFeedback_ = false;
    bool coreFeedbackPlaying_ = false;
    std::uint64_t coreFeedbackGeneration_ = 0;
    int pendingTurnStartRound_ = 0;
    bool localTurnEnded_ = false;
    std::string localDisplayName_;
    std::string localCharacter_;
    int playerHp_ = 72;
    int playerMaxHp_ = 80;
    int round_ = 1;
    int energy_ = 3;
    int maxEnergy_ = 3;
    int drawCount_ = 2;
    int discardCount_ = 0;
    int playerBlock_ = 0;
    BattleSnapshot coreSnapshot_{};
    BattleSnapshot pendingCoreSnapshot_{};
    BattleSummary coreSummary_{};
    bool hasPendingCoreSnapshot_ = false;
};

}  // namespace frontend
