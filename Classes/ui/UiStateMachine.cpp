#include "ui/UiStateMachine.h"

namespace frontend::ui {

BattleUiState UiStateMachine::state() const {
    return state_;
}

const std::string& UiStateMachine::selectedCardId() const {
    return selectedCardId_;
}

bool UiStateMachine::canAcceptInput() const {
    return state_ == BattleUiState::Idle ||
           state_ == BattleUiState::CardSelected ||
           state_ == BattleUiState::TargetSelecting;
}

bool UiStateMachine::selectCard(
    const std::string& cardInstanceId,
    bool requiresTarget,
    bool playable) {
    if (!playable || !canAcceptInput()) {
        return false;
    }
    if (selectedCardId_ == cardInstanceId) {
        cancelSelection();
        return false;
    }
    selectedCardId_ = cardInstanceId;
    state_ = requiresTarget
                 ? BattleUiState::TargetSelecting
                 : BattleUiState::CardSelected;
    return true;
}

void UiStateMachine::cancelSelection() {
    if (canAcceptInput()) reset();
}

bool UiStateMachine::beginCommand() {
    if (selectedCardId_.empty() || !canAcceptInput()) {
        return false;
    }
    state_ = BattleUiState::Pending;
    return true;
}

void UiStateMachine::commandRejected() {
    if (state_ == BattleUiState::Pending) reset();
}

void UiStateMachine::endTurn() {
    selectedCardId_.clear();
    state_ = BattleUiState::WaitingForTeammate;
}

void UiStateMachine::finish() {
    selectedCardId_.clear();
    state_ = BattleUiState::Finished;
}

void UiStateMachine::disconnect() {
    selectedCardId_.clear();
    state_ = BattleUiState::Disconnected;
}

void UiStateMachine::reset() {
    selectedCardId_.clear();
    state_ = BattleUiState::Idle;
}

}  // namespace frontend::ui
