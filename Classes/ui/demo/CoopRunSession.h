#pragma once

#include <string>
#include <vector>

namespace frontend::ui::demo {

struct CoopPlayerState {
    std::string name;
    std::string character;
    int hp = 0;
    int maxHp = 0;
    int gold = 0;
    std::vector<std::string> deck;
    std::vector<std::string> relics;
    std::vector<std::string> potions;
    int potionCapacity = 3;
};

class CoopRunSession {
public:
    static CoopRunSession& instance();

    void reset();
    void configureSinglePlayer(const std::string& characterId);
    std::vector<CoopPlayerState>& players();
    const std::vector<CoopPlayerState>& players() const;
    int heal(int playerIndex, int amount);
    int healPercent(int playerIndex, float fraction);
    void gainMaxHp(int playerIndex, int amount);
    bool upgradeFirstCard(int playerIndex);
    bool upgradeCardAt(int playerIndex, int cardIndex);
    void addCard(int playerIndex, const std::string& cardName);
    void addRelic(int playerIndex, const std::string& relicName);

private:
    CoopRunSession();
    std::vector<CoopPlayerState> players_;
};

}  // namespace frontend::ui::demo
