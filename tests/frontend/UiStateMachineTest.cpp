#include <cassert>

#include "ui/UiStateMachine.h"
#include "ui/TouchPolicy.h"

static void testTouchPolicy() {
    using namespace frontend::ui;
    static_assert(expandWidth(2400, 1080, 1600, 1000));
    static_assert(expandWidth(1920, 1080, 1600, 1000));
    static_assert(!expandWidth(2048, 1536, 1600, 1000));
    static_assert(returnToHand(180, 270) && !returnToHand(181, 270));
    TouchPress press;
    assert(!press.beginMove(5) && press.canRelease(5, false));
    press.shown = true;
    assert(!press.canRelease(0, false) && !press.canRelease(0, true));
    assert(press.beginMove(30));
    press.shown = false;
    assert(press.canRelease(100, true));
    assert(!press.canRelease(0, false)); // drag back onto a shop slot
    assert(!TouchPress{}.canRelease(60, false));
}

int main() {
    testTouchPolicy();
    using frontend::ui::BattleUiState;
    using frontend::ui::UiStateMachine;

    UiStateMachine machine;
    assert(machine.state() == BattleUiState::Idle);

    assert(machine.selectCard("strike", true, true));
    assert(machine.state() == BattleUiState::TargetSelecting);
    assert(machine.selectedCardId() == "strike");
    assert(machine.beginCommand());
    machine.cancelSelection();
    assert(!machine.beginCommand());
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
    machine.cancelSelection();
    assert(!machine.selectCard("strike", true, true));
    assert(machine.state() == BattleUiState::WaitingForTeammate);
    machine.reset();
    assert(machine.state() == BattleUiState::Idle);

    machine.finish();
    machine.cancelSelection();
    assert(machine.state() == BattleUiState::Finished);
    machine.disconnect();
    machine.cancelSelection();
    assert(machine.state() == BattleUiState::Disconnected);
    return 0;
}
