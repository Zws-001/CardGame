#pragma once

#include <cstdint>
#include <chrono>
#include <map>
#include <optional>
#include <random>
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
};
struct PlayerConfig {
    PlayerId id;
    std::string characterId;
    int hp, maxHp, energy, draw;
    std::vector<CardDefinitionId> deck;
    std::vector<std::string> relics;
    std::string nickname;
};
struct EnemyConfig {
    EntityId id; int hp; std::vector<int> attacks;
    std::string definitionId, name;
    int phaseThreshold = 0, phaseBlock = 0;
    std::vector<int> phaseAttacks;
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
};
struct PlayerSummary {
    PlayerId id; int finalHp, damageDealt, damageTaken, cardsPlayed;
    std::string characterId;
};
struct BattleSummary {
    std::string battleId, reason;
    BattlePhase result;
    int totalRounds;
    std::vector<PlayerSummary> players;
    std::uint64_t durationMs = 0;
};

class BattleEngine {
public:
    static constexpr const char* RulesVersion = "core-0.4";
    void initialize(const BattleConfig& config);
    CommandResult playCard(const PlayCardCommand& command);
    CommandResult endTurn(const EndTurnCommand& command);
    BattleSnapshot snapshotFor(PlayerId viewerId) const;
    BattlePhase getPhase() const { return phase_; }
    Revision getRevision() const { return revision_; }
    bool isFinished() const;
    void abortBattle(const std::string& reason);
    const std::vector<BattleEvent>& currentEvents() const { return events_; }
    BattleSummary summary() const;
    std::string stateDigest() const;
    static std::vector<BattleEvent> eventsFor(const std::vector<BattleEvent>&, PlayerId);

private:
    struct Unit {
        int hp, maxHp, block = 0;
        std::map<EffectType, int> statuses;
    };
    struct Player {
        PlayerConfig config;
        Unit unit;
        int energy = 0, damageDealt = 0, damageTaken = 0, cardsPlayed = 0;
        bool ended = false;
        int attacksPlayed = 0;
        std::vector<CardInstance> hand, draw, discard, exhaust, power;
    };
    struct Enemy { EnemyConfig config; Unit unit; std::size_t action = 0; bool secondPhase = false; };
    Player* findPlayer(PlayerId);
    const Player* enemyTarget() const;
    Enemy* findEnemy(EntityId);
    CommandResult reject(const std::string&) const;
    CommandResult accept();
    CommandResult applyPlayCard(const PlayCardCommand&);
    CommandResult applyEndTurn(const EndTurnCommand&);
    template<class Command, class Apply>
    CommandResult transact(const Command&, Apply);
    std::string validate(const Player*, int round, Revision) const;
    void addEvent(std::string, EntityId actor = 0, EntityId target = 0, int amount = 0,
                  PlayerId privateTo = 0, std::vector<CardInstanceId> cards = {});
    void shuffle(std::vector<CardInstance>&);
    void draw(Player&, int);
    void startRound();
    void enemyPhase();
    void checkOutcome();
    void poisonTick(Unit&, EntityId);
    void updateEnemyPhase(Enemy&);
    void gainBlock(Unit&, EntityId, int);
    void applyStatus(Unit&, EntityId source, EntityId target, EffectType, int);
    void triggerAttackRelics(Player&);
    static const std::vector<int>& attacks(const Enemy&);
    void decay(Unit&, EntityId);
    void changeStatus(Unit&, EntityId, EffectType, int);
    static const char* statusId(EffectType);
    std::optional<IntentView> intentFor(const Enemy&) const;
    int damage(Unit&, const Unit&, int, EntityId source, EntityId target);
    static int attackAmount(const Unit&, const Unit&, int);
    static int status(const Unit&, EffectType);
    static bool hasRelic(const Player&, const std::string&);
    CardInstance visibleCard(const Player&, CardInstance) const;

    BattleConfig config_{};
    std::vector<Player> players_;
    std::vector<Enemy> enemies_;
    std::mt19937 random_;
    BattlePhase phase_ = BattlePhase::Initializing;
    Revision revision_ = 0;
    std::uint64_t eventId_ = 0;
    int round_ = 0;
    std::string reason_;
    std::vector<BattleEvent> events_;
    std::chrono::steady_clock::time_point startedAt_{}, endedAt_{};
};
