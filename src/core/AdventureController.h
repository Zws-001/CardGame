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
struct ShopItemView {
    std::size_t slotIndex;
    std::string type, itemId;
    int price;
    bool sold, available;
    std::string disabledReason;
};
struct ShopSelectionView {
    PlayerId playerId;
    std::string choice = "NONE";
    int slotIndex = -1;
};
struct ShopView {
    std::string shopId;
    Revision revision = 0;
    std::vector<ShopItemView> slots;
    std::vector<ShopSelectionView> selections;
    bool waitingForPartner = false;
    std::string lastResolution;
};
struct PotionRewardView { bool present; std::string potionId; };
struct AdventureSnapshot {
    std::string characterId, phase = "IDLE";
    int currentNodeId = 0, hp = 0, maxHp = 0;
    std::vector<CardDefinitionId> masterDeck;
    std::vector<std::string> relicIds;
    std::vector<int> availableNodeIds;
    int gold = 0;
    std::vector<std::string> potionIds;
    std::string potionReward;
    int potionCapacity = 0;
};

BattleConfig demoBattle(std::uint32_t seed, bool cooperative);

class AdventureController {
public:
    static constexpr const char* MapVersion = "map-0.9";
    static constexpr int FinalFloor = 13;
    static constexpr int RestHealPercent = 30;
    static constexpr int restHeal(int maxHp) {
        return static_cast<int>(std::int64_t(maxHp) * RestHealPercent / 100);
    }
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
    ShopView getShopView() const;
    std::string tryBuyShopItem(std::size_t);
    PotionRewardView getPotionReward() const { return {!state_.potionReward.empty(), state_.potionReward}; }
    std::string claimPotionReward();
    std::string replacePotionReward(std::size_t index);
    bool skipPotionReward();
    bool discardPotion(std::size_t);
    bool claimTreasure();
    bool isFinished() const;

private:
    void appendBattlePlayer(BattleConfig& config) const;
    std::string battleId() const;
    static MapDTO generateMap(std::uint32_t seed);
    const MapNode& currentNode() const;
    friend class CooperativeAdventure;
    bool cooperative_ = false;
    PlayerId rewardOwner_ = 1;
    Revision shopRevision_ = 0;
    void advance();
    std::optional<std::uint32_t> fixedSeed_;
    std::uint32_t seed_ = 0;
    std::uint64_t run_ = 0;
    AdventureSnapshot state_;
    MapDTO map_;
    std::vector<std::string> offeredRelics_;
    std::vector<ShopItem> shop_;
};
