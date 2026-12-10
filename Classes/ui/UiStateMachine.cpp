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
    selectedTargetId_.clear();
    state_ = requiresTarget
                 ? BattleUiState::TargetSelecting
                 : BattleUiState::CardSelected;
    return true;
}

bool UiStateMachine::chooseTarget(const std::string& targetId) {
    if (state_ != BattleUiState::TargetSelecting || targetId.empty()) {
        return false;
    }
    selectedTargetId_ = targetId;
    return true;
}

void UiStateMachine::cancelSelection() {
    if (state_ == BattleUiState::Pending) {
        return;
    }
    selectedCardId_.clear();
    selectedTargetId_.clear();
    state_ = BattleUiState::Idle;
}

bool UiStateMachine::beginCommand() {
    if (selectedCardId_.empty() ||
        state_ == BattleUiState::Pending ||
        state_ == BattleUiState::Finished ||
        state_ == BattleUiState::Disconnected) {
        return false;
    }
    state_ = BattleUiState::Pending;
    return true;
}

void UiStateMachine::commandRejected() {
    if (state_ == BattleUiState::Pending) {
        selectedCardId_.clear();
        selectedTargetId_.clear();
        state_ = BattleUiState::Idle;
    }
}

void UiStateMachine::endTurn() {
    selectedCardId_.clear();
    selectedTargetId_.clear();
    state_ = BattleUiState::WaitingForTeammate;
}

void UiStateMachine::finish() {
    selectedCardId_.clear();
    selectedTargetId_.clear();
    state_ = BattleUiState::Finished;
}

void UiStateMachine::disconnect() {
    selectedCardId_.clear();
    selectedTargetId_.clear();
    state_ = BattleUiState::Disconnected;
}

void UiStateMachine::reset() {
    selectedCardId_.clear();
    selectedTargetId_.clear();
    state_ = BattleUiState::Idle;
}

}  // namespace frontend::ui
