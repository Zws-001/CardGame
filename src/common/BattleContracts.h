#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

using PlayerId = std::uint32_t;
using EntityId = std::uint32_t;
using Revision = std::uint64_t;
using CardInstanceId = std::string;
using CardDefinitionId = std::string;
enum class BattlePhase { Initializing, Player, Enemy, Victory, Defeat, Aborted };
enum class CardType { Attack, Skill, Power, Status, Curse };
enum class TargetType { Self, SingleEnemy, AllEnemies, SingleAlly, AllAllies, None };
enum class EffectType { Damage, Block, Draw, Poison, Strength, Weak, Vulnerable, Discard,
                        Dexterity, Metallicize, Barricade, NoxiousFumes, MultiplyPoison,
                        DoubleBlock, BlockDamage, ConditionalDamage };
enum class Destination { Discard, Exhaust, Power };

struct Effect { EffectType type; int amount; int hitCount = 1; };
struct CardDefinition {
    CardDefinitionId id;
    CardType type;
    TargetType target;
    int cost;
    std::vector<Effect> effects;
    Destination destination = Destination::Discard;
    std::string name;
    std::string characterId, rarity, description, assetId;
    std::vector<std::string> keywordIds;
};
struct PlayerConfig {
    PlayerId id;
    std::string characterId;
    int hp, maxHp, energy, draw;
    std::vector<CardDefinitionId> deck;
    std::vector<std::string> relics;
    std::string nickname;
    std::vector<std::string> potionIds;
};
struct EnemyConfig {
    EntityId id; int hp; std::vector<int> attacks;
    std::string definitionId, name;
    int phaseThreshold = 0, phaseBlock = 0;
    std::vector<int> phaseAttacks;
    int defendAt = -1, doubleHitAt = -1, strengthenAt = -1, weakenAt = -1;
};
struct BattleConfig {
    std::string battleId, encounterId;
    std::uint32_t seed;
    std::vector<PlayerConfig> players;
    std::vector<EnemyConfig> enemies;
    std::map<CardDefinitionId, CardDefinition> cards;
};
struct PlayCardCommand {
    PlayerId playerId;
    int round;
    CardInstanceId cardInstanceId;
    std::vector<EntityId> targetIds;
    std::vector<CardInstanceId> discardChoices;
    Revision expectedRevision;
};
struct PotionCommand {
    PlayerId playerId;
    int round;
    std::size_t index;
    Revision expectedRevision;
    bool discard = false;
};
struct EndTurnCommand { PlayerId playerId; int round; Revision expectedRevision; };
struct CardInstance {
    CardInstanceId instanceId; CardDefinitionId definitionId;
    PlayerId ownerId = 0;
    bool upgraded = false;
    int currentCost = 0;
    bool playable = false;
    std::optional<std::string> unplayableReason;
};
struct IntentView {
    std::string type;
    int damage = 0, hitCount = 0;
    std::vector<EntityId> targetIds;
    int block = 0;
    std::vector<Effect> effects;
    std::string description;
};
struct BattleEvent {
    std::uint64_t eventId;
    std::string type;
    EntityId actor, target;
    int amount;
    PlayerId privateTo;
    std::vector<CardInstanceId> cards;
    std::string definitionId, damageType, statusId, relicId, reason;
    int rawDamage = 0, blockedDamage = 0, hpDamage = 0;
    int oldHp = 0, newHp = 0, oldBlock = 0, newBlock = 0;
    int oldValue = 0, newValue = 0, totalStacks = 0;
    BattlePhase phase = BattlePhase::Initializing;
    std::vector<CardInstance> drawnCards;
    std::optional<IntentView> intent;
};
struct CommandResult {
    bool success;
    std::string errorCode, message;
    Revision revision;
    std::vector<BattleEvent> events;
};
struct RelicView { std::string relicId; int counter; bool active; };
struct PlayerView {
    PlayerId id;
    int hp, maxHp, block, energy;
    bool turnEnded;
    std::size_t handCount, drawCount, discardCount, exhaustCount, powerCount;
    std::map<EffectType, int> statuses;
    std::string characterId, nickname;
    int maxEnergy = 0;
    bool alive = false, connected = true;
    std::vector<RelicView> relics;
};
struct EnemyView {
    EntityId id;
    int hp, maxHp, block, damage;
    PlayerId target;
    std::map<EffectType, int> statuses;
    std::string definitionId, name;
    bool alive = false;
    std::optional<IntentView> intent;
};
struct BattleSnapshot {
    int round;
    BattlePhase phase;
    PlayerId selfPlayerId;
    std::vector<PlayerView> players;
    std::vector<EnemyView> enemies;
    std::vector<CardInstance> selfHand;
    std::vector<std::string> selfPotions;
    std::vector<CardInstance> selfDrawPile;
    std::vector<CardInstance> selfDiscardPile;
};
struct PlayerSummary {
    PlayerId id; int finalHp, damageDealt, damageTaken, cardsPlayed;
    std::string characterId;
    std::vector<std::string> potionIds;
};
struct BattleSummary {
    std::string battleId, reason;
    BattlePhase result;
    int totalRounds;
    std::vector<PlayerSummary> players;
    std::uint64_t durationMs = 0;
};


