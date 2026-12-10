#include <cassert>

#include "ui/demo/CoopRunSession.h"

int main() {
    using frontend::ui::demo::CoopRunSession;

    auto& run = CoopRunSession::instance();
    run.reset();
    assert(run.players().size() == 2);
    run.configureSinglePlayer("silent");
    assert(run.players()[0].character == "静默猎手");
    assert(run.players()[0].maxHp == 70);
    assert(run.players()[0].potionCapacity == 3);
    assert(run.players()[0].potions.size() == 1);
    assert(run.players()[0].potions.front() == "fire_potion");

    run.configureSinglePlayer("ironclad");
    assert(run.players()[0].potionCapacity == 3);
    assert(run.players()[0].potions.empty());
    run.configureSinglePlayer("silent");

    const auto beforeUpgradeCard = run.players()[0].deck[0];
    assert(run.upgradeCardAt(0, 0));
    assert(run.players()[0].deck[0] == beforeUpgradeCard + "+");

    const int beforeHp = run.players()[0].hp;
    assert(run.heal(0, 5) == 5);
    assert(run.players()[0].hp == beforeHp + 5);

    const int beforeMaxHp = run.players()[1].maxHp;
    run.gainMaxHp(1, 7);
    assert(run.players()[1].maxHp == beforeMaxHp + 7);

    const auto beforeDeck = run.players()[0].deck.size();
    run.addCard(0, "Byrdonis Egg");
    assert(run.players()[0].deck.size() == beforeDeck + 1);

    const auto beforeRelics = run.players()[1].relics.size();
    run.addRelic(1, "锚");
    assert(run.players()[1].relics.size() == beforeRelics + 1);
    run.addRelic(1, "灯笼");
    assert(run.players()[1].relics[beforeRelics] == "锚");
    assert(run.players()[1].relics[beforeRelics + 1] == "灯笼");
    return 0;
}
