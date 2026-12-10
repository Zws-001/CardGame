#pragma once

#include <stdexcept>
#include <string_view>

namespace cardgame::detail {

struct VictoryReward {
    const char* nextPhase;
    int gold;
};

class AdventureRoom {
public:
    virtual ~AdventureRoom() = default;
    virtual const char* entryPhase() const = 0;
    virtual VictoryReward onVictory() const {
        throw std::logic_error("This room does not host a battle");
    }
};

class BattleRoom : public AdventureRoom {
public:
    const char* entryPhase() const override { return "BATTLE"; }
    VictoryReward onVictory() const override { return {"REWARD", 18}; }
};

class EliteRoom final : public BattleRoom {
public:
    VictoryReward onVictory() const override { return {"RELIC_REWARD", 32}; }
};

class BossRoom final : public BattleRoom {
public:
    VictoryReward onVictory() const override { return {"VICTORY", 0}; }
};

class RestRoom final : public AdventureRoom {
public:
    const char* entryPhase() const override { return "REST"; }
};

class ShopRoom final : public AdventureRoom {
public:
    const char* entryPhase() const override { return "SHOP"; }
};

inline const AdventureRoom& roomFor(std::string_view type) {
    static const BattleRoom battle;
    static const EliteRoom elite;
    static const BossRoom boss;
    static const RestRoom rest;
    static const ShopRoom shop;
    if (type == "BATTLE") return battle;
    if (type == "ELITE") return elite;
    if (type == "BOSS") return boss;
    if (type == "REST") return rest;
    if (type == "SHOP") return shop;
    throw std::logic_error("Unknown enterable room type");
}

} // namespace cardgame::detail
