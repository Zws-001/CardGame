#pragma once

#include "core/BattleEngine.h"

struct MapNode {
    int id;
    std::string type;
    std::vector<int> next;
    std::string encounterId;
    int floor = 0;
    int column = 0;
    bool pairedElite = false;
};
struct MapDTO { int startNodeId = 0; std::vector<MapNode> nodes; };
struct RewardDTO { std::vector<CardDefinitionId> choices; };
struct ShopItem {
    std::string id, type;
    int price;
    bool sold = false;
};
struct AdventureSnapshot {
    std::string characterId, phase = "IDLE";
    int currentNodeId = 0, hp = 0, maxHp = 0;
    std::vector<CardDefinitionId> masterDeck;
    std::vector<std::string> relicIds;
    std::vector<int> availableNodeIds;
    int gold = 0;
};

BattleConfig demoBattle(std::uint32_t seed, bool cooperative);

class AdventureController {
public:
    static constexpr const char* MapVersion = "map-0.9";
    static constexpr int FinalFloor = 13;
    AdventureController() = default;
    explicit AdventureController(std::uint32_t seed) : fixedSeed_(seed), seed_(seed) {}
    std::uint32_t seed() const { return seed_; }
    bool startAdventure(const std::string& characterId);
    AdventureSnapshot getSnapshot() const { return state_; }
    MapDTO getMap() const { return map_; }
    bool selectMapNode(int nodeId);
    BattleConfig createBattleConfig() const;
    bool completeBattle(const BattleSummary& summary);
    RewardDTO getReward() const;
    bool chooseCardReward(const CardDefinitionId& cardId);
    bool skipReward();
    bool rest();
    std::vector<std::string> getRelicReward() const;
    bool chooseRelicReward(const std::string& relicId);
    bool upgradeCard(std::size_t deckIndex);
    bool upgradeRelic(const std::string& relicId);
    bool removeCard(std::size_t deckIndex);
    std::vector<ShopItem> getShop() const;
    bool buyShopItem(std::size_t index);
    bool leaveShop();
    bool claimTreasure();
    bool isFinished() const;

private:
    std::string battleId() const;
    static MapDTO generateMap(std::uint32_t seed);
    const MapNode& currentNode() const;
    std::vector<ShopItem> createShop(int nodeId) const;
    void advance();
    std::optional<std::uint32_t> fixedSeed_;
    std::uint32_t seed_ = 0;
    std::uint64_t run_ = 0;
    AdventureSnapshot state_;
    MapDTO map_;
    std::vector<std::string> offeredRelics_;
    std::vector<ShopItem> shop_;
};
