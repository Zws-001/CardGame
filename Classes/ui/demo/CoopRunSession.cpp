#include "ui/demo/CoopRunSession.h"

#include <algorithm>
#include <cmath>

namespace frontend::ui::demo {
namespace {

bool isUpgraded(const std::string& cardName) {
    return !cardName.empty() && cardName.back() == '+';
}

}  // namespace

CoopRunSession& CoopRunSession::instance() {
    static CoopRunSession session;
    return session;
}

CoopRunSession::CoopRunSession() {
    reset();
}

void CoopRunSession::reset() {
    players_ = {
        {
            "玩家1",
            "铁甲战士",
            64,
            80,
            100,
            {"打击", "打击", "防御", "痛击"},
            {"燃烧之血"},
            {},
            3,
        },
        {
            "玩家2",
            "静默猎手",
            52,
            70,
            100,
            {"打击", "打击", "防御", "中和"},
            {"蛇之戒指"},
            {"fire_potion"},
            3,
        },
    };
}

void CoopRunSession::configureSinglePlayer(
    const std::string& characterId) {
    reset();
    if (characterId == "silent") {
        players_[0] = {
            "玩家1",
            "静默猎手",
            60,
            70,
            100,
            {"打击", "打击", "防御", "防御", "中和", "生存者"},
            {"蛇之戒指"},
            {"fire_potion"},
            3,
        };
    } else {
        players_[0] = {
            "玩家1",
            "铁甲战士",
            64,
            80,
            100,
            {"打击", "打击", "打击", "防御", "防御", "痛击"},
            {"燃烧之血"},
            {},
            3,
        };
    }
}

std::vector<CoopPlayerState>& CoopRunSession::players() {
    return players_;
}

const std::vector<CoopPlayerState>& CoopRunSession::players() const {
    return players_;
}

int CoopRunSession::heal(int playerIndex, int amount) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size()) || amount <= 0) {
        return 0;
    }
    auto& player = players_[static_cast<std::size_t>(playerIndex)];
    const int before = player.hp;
    player.hp = std::min(player.maxHp, player.hp + amount);
    return player.hp - before;
}

int CoopRunSession::healPercent(int playerIndex, float fraction) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size())) {
        return 0;
    }
    const int amount = static_cast<int>(std::ceil(
        static_cast<float>(players_[static_cast<std::size_t>(playerIndex)].maxHp) *
        fraction));
    return heal(playerIndex, amount);
}

void CoopRunSession::gainMaxHp(int playerIndex, int amount) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size()) || amount <= 0) {
        return;
    }
    auto& player = players_[static_cast<std::size_t>(playerIndex)];
    player.maxHp += amount;
    player.hp += amount;
}

bool CoopRunSession::upgradeFirstCard(int playerIndex) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size())) {
        return false;
    }
    auto& deck = players_[static_cast<std::size_t>(playerIndex)].deck;
    auto card = std::find_if(
        deck.begin(), deck.end(), [](const auto& name) {
            return !isUpgraded(name);
        });
    if (card == deck.end()) {
        return false;
    }
    *card += "+";
    return true;
}

bool CoopRunSession::upgradeCardAt(int playerIndex, int cardIndex) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size()) ||
        cardIndex < 0) {
        return false;
    }
    auto& deck = players_[static_cast<std::size_t>(playerIndex)].deck;
    if (cardIndex >= static_cast<int>(deck.size())) {
        return false;
    }
    auto& card = deck[static_cast<std::size_t>(cardIndex)];
    if (isUpgraded(card)) {
        return false;
    }
    card += "+";
    return true;
}

void CoopRunSession::addCard(
    int playerIndex,
    const std::string& cardName) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size())) {
        return;
    }
    players_[static_cast<std::size_t>(playerIndex)].deck.push_back(cardName);
}

void CoopRunSession::addRelic(
    int playerIndex,
    const std::string& relicName) {
    if (playerIndex < 0 ||
        playerIndex >= static_cast<int>(players_.size())) {
        return;
    }
    auto& relics = players_[static_cast<std::size_t>(playerIndex)].relics;
    if (std::find(relics.begin(), relics.end(), relicName) == relics.end()) {
        relics.push_back(relicName);
    }
}

}  // namespace frontend::ui::demo
