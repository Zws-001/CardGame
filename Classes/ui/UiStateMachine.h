#pragma once

#include <string>

namespace frontend::ui {

enum class BattleUiState {
    Idle,
    CardSelected,
    TargetSelecting,
    Pending,
    WaitingForTeammate,
    Finished,
    Disconnected,
};

class UiStateMachine {
public:
    BattleUiState state() const;
    const std::string& selectedCardId() const;

    bool canAcceptInput() const;
    bool selectCard(
        const std::string& cardInstanceId,
        bool requiresTarget,
        bool playable);
    bool chooseTarget(const std::string& targetId);
    void cancelSelection();
    bool beginCommand();
    void commandRejected();
    void endTurn();
    void finish();
    void disconnect();
    void reset();

private:
    BattleUiState state_ = BattleUiState::Idle;
    std::string selectedCardId_;
    std::string selectedTargetId_;
};

}  // namespace frontend::ui
