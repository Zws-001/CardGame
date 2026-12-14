#include <cassert>

#include "ui/UiStateMachine.h"
#include "ui/RestOptions.h"

int main() {
    assert(!frontend::hasHatchRelic({}));
    assert(!frontend::hasHatchRelic({"shield"}));
    assert(frontend::hasHatchRelic({"shield", "dragon_egg"}));
    assert(frontend::hasHatchRelic({"hatchling"}));
    using frontend::ui::BattleUiState;
    using frontend::ui::UiStateMachine;

    UiStateMachine machine;
    assert(machine.state() == BattleUiState::Idle);

    assert(machine.selectCard("strike", true, true));
    assert(machine.state() == BattleUiState::TargetSelecting);
    assert(machine.chooseTarget("enemy-1"));
    assert(machine.beginCommand());
    assert(machine.state() == BattleUiState::Pending);
    machine.commandRejected();
    assert(machine.state() == BattleUiState::Idle);

    assert(machine.selectCard("defend", false, true));
    assert(machine.state() == BattleUiState::CardSelected);
    machine.cancelSelection();
    assert(machine.state() == BattleUiState::Idle);

    assert(!machine.selectCard("disabled", true, false));
    assert(machine.state() == BattleUiState::Idle);

    machine.endTurn();
    assert(machine.state() == BattleUiState::WaitingForTeammate);
    machine.reset();
    assert(machine.state() == BattleUiState::Idle);

    machine.disconnect();
    assert(machine.state() == BattleUiState::Disconnected);
    return 0;
}
