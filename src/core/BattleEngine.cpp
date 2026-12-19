#include "core/BattleEngine.h"
#include "core/TransactionProbe.h"

#include <algorithm>
#include "core/GameplayData.h"
#include <iterator>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <string_view>
#include <tuple>

namespace {
std::optional<EffectType> attackRelicEffect(std::string_view id) {
    if (!id.empty() && id.back() == '+') id.remove_suffix(1);
    if (id == "precision_badge") return EffectType::Dexterity;
    if (id == "reinforced_brace") return EffectType::Block;
    if (id == "momentum_coil") return EffectType::Strength;
    return std::nullopt;
}
}

void BattleEngine::initialize(const BattleConfig& config) {
    if (config.players.empty() || config.players.size() > 2 ||
        config.enemies.empty() || config.enemies.size() > 16)
        throw std::invalid_argument("Expected one or two players and one to sixteen enemies");
    BattleEngine next;
    next.config_ = config;
    next.startedAt_ = std::chrono::steady_clock::now();
    next.random_.seed(config.seed);
    std::set<EntityId> ids;
    for (const auto& playerConfig : config.players) {
        if (!playerConfig.id || !ids.insert(playerConfig.id).second ||
            playerConfig.hp < 1 || playerConfig.hp > playerConfig.maxHp ||
            playerConfig.maxHp > 1000000 || playerConfig.energy < 0 ||
            playerConfig.energy > 10000 || playerConfig.draw < 0 || playerConfig.draw > HandLimit)
            throw std::invalid_argument("Invalid player configuration");
        if (!playerConfig.potionIds.empty()) {
            const auto& data=gameplayData();
            if (playerConfig.potionIds.size()>std::size_t(data.shop.capacity))
                throw std::invalid_argument("Too many potions");
            for (const auto& id:playerConfig.potionIds)
                if (!data.potions.count(id)) throw std::invalid_argument("Unknown potion");
        }
        Player player{};
        player.config = playerConfig;
        player.unit = {playerConfig.hp, playerConfig.maxHp};
        if (playerConfig.deck.size() > 1024)
            throw std::invalid_argument("Deck exceeds 1024 cards");
        for (const auto& id : playerConfig.deck) {
            if (!config.cards.count(id)) throw std::invalid_argument("Unknown card definition");
            const auto& card = config.cards.at(id);
            if (card.cost < 0 || card.cost > 10000 || card.effects.size() > 32 ||
                card.type == CardType::Status || card.type == CardType::Curse ||
                card.target == TargetType::SingleAlly || card.target == TargetType::AllAllies ||
                std::any_of(card.effects.begin(), card.effects.end(), [](const Effect& effect) {
                    return effect.amount < 0 || effect.amount > 10000 ||
                           effect.hitCount < 1 || effect.hitCount > 100;
                }))
                throw std::invalid_argument("Unsupported card configuration");
            for (const auto& effect : card.effects) {
                const bool needsEnemy = effect.type == EffectType::Damage || effect.type == EffectType::Poison ||
                    effect.type == EffectType::Weak || effect.type == EffectType::Vulnerable ||
                    effect.type == EffectType::MultiplyPoison || effect.type == EffectType::BlockDamage ||
                    effect.type == EffectType::ConditionalDamage;
                if (needsEnemy && card.target != TargetType::SingleEnemy && card.target != TargetType::AllEnemies)
                    throw std::invalid_argument("Enemy effect requires an enemy target");
                if (effect.type == EffectType::Discard && effect.amount >= HandLimit)
                    throw std::invalid_argument("Discard count exceeds available hand slots");
                if (effect.type == EffectType::MultiplyPoison && effect.amount < 1)
                    throw std::invalid_argument("Poison multiplier must be positive");
            }
            player.draw.push_back({std::to_string(playerConfig.id) + "-" +
                                   std::to_string(player.draw.size() + 1), id});
        }
        next.shuffle(player.draw);
        next.players_.push_back(std::move(player));
    }
    for (const auto& enemy : config.enemies) {
        if (!enemy.id || !ids.insert(enemy.id).second || enemy.hp < 1 || enemy.hp > 1000000 ||
            enemy.attacks.empty() || enemy.attacks.size() > 64 ||
            enemy.phaseThreshold < 0 || enemy.phaseThreshold >= enemy.hp ||
            enemy.phaseBlock < 0 || enemy.phaseBlock > 10000 || enemy.phaseAttacks.size() > 64 ||
            (enemy.phaseThreshold > 0 && enemy.phaseAttacks.empty()) ||
            std::any_of(enemy.phaseAttacks.begin(), enemy.phaseAttacks.end(),
                        [](int value) { return value < 0 || value > 10000; }) ||
            std::any_of(enemy.attacks.begin(), enemy.attacks.end(),
                        [](int value) { return value < 0 || value > 10000; }))
            throw std::invalid_argument("Invalid enemy configuration");
        next.enemies_.push_back({enemy, {enemy.hp, enemy.hp}});
    }
    next.addEvent("BATTLE_STARTED");
    next.events_.back().definitionId = config.encounterId;
    for (auto& player : next.players_) {
        const bool upgraded = hasRelic(player, "field_kit+");
        if (!upgraded && !hasRelic(player, "field_kit")) continue;
        next.addEvent("RELIC_TRIGGERED", player.config.id);
        next.events_.back().relicId = upgraded ? "field_kit+" : "field_kit";
        next.applyStatus(player.unit, player.config.id, player.config.id,
                         EffectType::Strength, upgraded ? 2 : 1);
    }
    next.startRound();
    *this = std::move(next);
}

BattleEngine::Player* BattleEngine::findPlayer(PlayerId id) {
    for (auto& player : players_) if (player.config.id == id) return &player;
    return nullptr;
}

BattleEngine::Enemy* BattleEngine::findEnemy(EntityId id) {
    for (auto& enemy : enemies_) if (enemy.config.id == id && enemy.unit.hp) return &enemy;
    return nullptr;
}

std::size_t BattleEngine::preferredTargetSlot(const Enemy& enemy) const {
    // The seed chooses the opening side. Fixed enemy slots stagger attacks even if another enemy dies.
    const auto slot = static_cast<std::size_t>(&enemy - enemies_.data());
    return (static_cast<std::size_t>(config_.seed % players_.size()) +
            static_cast<std::size_t>(round_ - 1) + slot) % players_.size();
}

const BattleEngine::Player* BattleEngine::enemyTarget(const Enemy& enemy) const {
    if (players_.empty()) return nullptr;
    const auto first = preferredTargetSlot(enemy);
    for (std::size_t offset = 0; offset < players_.size(); ++offset) {
        const auto& candidate = players_[(first + offset) % players_.size()];
        if (candidate.unit.hp) return &candidate;
    }
    return nullptr;
}

bool BattleEngine::hasLivingPlayer() const {
    return std::any_of(players_.begin(), players_.end(), [](const Player& player) { return player.unit.hp > 0; });
}

std::string BattleEngine::validate(const Player* player, int round, Revision revision) const {
    if (!player) return "UNAUTHORIZED";
    if (isFinished()) return "BATTLE_FINISHED";
    if (phase_ != BattlePhase::Player || round_ != round) return "INVALID_PHASE";
    if (!player->unit.hp) return "PLAYER_DEAD";
    if (player->ended) return "TURN_ENDED";
    if (revision != revision_) return "STALE_STATE";
    return {};
}

CommandResult BattleEngine::reject(const std::string& code) const {
    return {false, code, code, revision_, {}};
}

CommandResult BattleEngine::accept() {
    return {true, "OK", "", ++revision_, std::move(events_)};
}

template<class Command, class Apply>
CommandResult BattleEngine::transact(const Command& command, Apply apply) {
    static_assert(std::is_nothrow_move_assignable_v<BattleEngine>);
    try {
        transaction_probe::checkpoint();
        BattleEngine next = *this;
        transaction_probe::checkpoint();
        auto result = (next.*apply)(command);
        transaction_probe::checkpoint();
        if (result.success) *this = std::move(next);
        return result;
    } catch (const std::exception&) {
        return reject("INTERNAL_ERROR");
    }
}

CommandResult BattleEngine::usePotion(const PotionCommand& command) {
    return transact(command,&BattleEngine::applyPotion);
}

CommandResult BattleEngine::playCard(const PlayCardCommand& command) {
    return transact(command, &BattleEngine::applyPlayCard);
}

CommandResult BattleEngine::applyPlayCard(const PlayCardCommand& command) {
    auto* player = findPlayer(command.playerId);
    const auto error = validate(player, command.round, command.expectedRevision);
    if (!error.empty()) return reject(error);
    const auto hand = std::find_if(player->hand.begin(), player->hand.end(), [&](const auto& card) {
        return card.instanceId == command.cardInstanceId;
    });
    if (hand == player->hand.end()) return reject("NOT_YOUR_CARD");
    const auto& definition = config_.cards.at(hand->definitionId);
    if (player->energy < definition.cost) return reject("NOT_ENOUGH_ENERGY");
    std::vector<Enemy*> targets;
    if (definition.target == TargetType::SingleEnemy) {
        if (command.targetIds.size() != 1) return reject("INVALID_TARGET");
        auto* target = findEnemy(command.targetIds.front());
        if (!target) return reject("INVALID_TARGET");
        targets.push_back(target);
    } else {
        if (!command.targetIds.empty()) return reject("INVALID_TARGET");
        if (definition.target == TargetType::AllEnemies)
            for (auto& enemy : enemies_) if (enemy.unit.hp) targets.push_back(&enemy);
    }
    std::size_t discardCount = 0;
    for (const auto& effect : definition.effects)
        if (effect.type == EffectType::Discard) discardCount += effect.amount;
    if (command.discardChoices.size() != std::min(discardCount, player->hand.size() - 1))
        return reject("INVALID_CHOICE");
    std::set<CardInstanceId> choices;
    for (const auto& id : command.discardChoices)
        if (id == hand->instanceId || !choices.insert(id).second ||
            std::none_of(player->hand.begin(), player->hand.end(),
                         [&](const auto& card) { return card.instanceId == id; }))
            return reject("INVALID_CHOICE");

    events_.clear();
    const CardInstance played = *hand;
    player->hand.erase(hand);
    transaction_probe::checkpoint();
    const int oldEnergy = player->energy;
    player->energy -= definition.cost;
    ++player->cardsPlayed;
    transaction_probe::checkpoint();
    addEvent("CARD_PLAYED", command.playerId, 0, 0, 0, {played.instanceId});
    events_.back().definitionId = played.definitionId;
    addEvent("ENERGY_CHANGED", command.playerId, 0, player->energy);
    events_.back().oldValue = oldEnergy;
    events_.back().newValue = player->energy;
    auto choice = command.discardChoices.begin();
    for (const auto& effect : definition.effects) {
        switch (effect.type) {
        case EffectType::Block:
            gainBlock(player->unit, command.playerId, effect.amount + status(player->unit, EffectType::Dexterity));
            break;
        case EffectType::DoubleBlock:
            gainBlock(player->unit, command.playerId, player->unit.block);
            break;
        case EffectType::Draw:
            draw(*player, effect.amount);
            break;
        case EffectType::Discard:
            for (int i = 0; i < effect.amount && choice != command.discardChoices.end(); ++i, ++choice) {
                const auto selected = std::find_if(player->hand.begin(), player->hand.end(),
                    [&](const auto& card) { return card.instanceId == *choice; });
                player->discard.push_back(*selected);
                player->hand.erase(selected);
                addEvent("CARD_DISCARDED", command.playerId, 0, 1, command.playerId, {*choice});
            }
            break;
        case EffectType::Strength:
        case EffectType::Dexterity:
        case EffectType::Metallicize:
        case EffectType::Barricade:
        case EffectType::NoxiousFumes:
            applyStatus(player->unit, command.playerId, command.playerId, effect.type, effect.amount);
            break;
        default:
            for (auto* enemy : targets) {
                if (!enemy->unit.hp) continue;
                if (effect.type == EffectType::Damage || effect.type == EffectType::BlockDamage ||
                    effect.type == EffectType::ConditionalDamage) {
                    if (effect.type == EffectType::ConditionalDamage &&
                        !status(enemy->unit, EffectType::Poison)) continue;
                    const int base = effect.type == EffectType::BlockDamage ? player->unit.block : effect.amount;
                    for (int hit = 0; hit < effect.hitCount && enemy->unit.hp; ++hit) {
                        const auto lost = damage(enemy->unit, player->unit, base, command.playerId, enemy->config.id);
                        player->damageDealt += std::min(lost, 1000000000 - player->damageDealt);
                        updateEnemyPhase(*enemy);
                    }
                } else if (effect.type == EffectType::MultiplyPoison) {
                    const int poison = status(enemy->unit, EffectType::Poison);
                    const auto total = std::min<std::int64_t>(1000000, static_cast<std::int64_t>(poison) * effect.amount);
                    if (total > poison)
                        applyStatus(enemy->unit, command.playerId, enemy->config.id,
                                    EffectType::Poison, static_cast<int>(total) - poison);
                } else {
                    applyStatus(enemy->unit, command.playerId, enemy->config.id, effect.type, effect.amount);
                }
            }
        }
    }
    switch (definition.destination) {
    case Destination::Discard: player->discard.push_back(played); break;
    case Destination::Exhaust:
        player->exhaust.push_back(played);
        addEvent("CARD_EXHAUSTED", command.playerId, 0, 0, 0, {played.instanceId});
        events_.back().definitionId = played.definitionId;
        break;
    case Destination::Power:
        player->power.push_back(played);
        addEvent("CARD_POWER_APPLIED", command.playerId, 0, 0, 0, {played.instanceId});
        events_.back().definitionId = played.definitionId;
        break;
    }
    if (definition.type == CardType::Attack) triggerAttackRelics(*player);
    checkOutcome();
    return accept();
}

CommandResult BattleEngine::endTurn(const EndTurnCommand& command) {
    return transact(command, &BattleEngine::applyEndTurn);
}

CommandResult BattleEngine::applyEndTurn(const EndTurnCommand& command) {
    auto* player = findPlayer(command.playerId);
    const auto error = validate(player, command.round, command.expectedRevision);
    if (!error.empty()) return reject(error);
    events_.clear();
    gainBlock(player->unit, command.playerId, status(player->unit, EffectType::Metallicize));
    const bool upgraded = hasRelic(*player, "reserve_plating+");
    if (upgraded || hasRelic(*player, "reserve_plating")) {
        addEvent("RELIC_TRIGGERED", command.playerId);
        events_.back().relicId = upgraded ? "reserve_plating+" : "reserve_plating";
        gainBlock(player->unit, command.playerId, upgraded ? 4 : 3);
    }
    tickRegeneration(*player);
    std::vector<CardInstanceId> discarded;
    for (auto& card : player->hand) {
        discarded.push_back(card.instanceId);
        player->discard.push_back(std::move(card));
    }
    if (!discarded.empty()) {
        const int amount = static_cast<int>(discarded.size());
        addEvent("CARD_DISCARDED", command.playerId, 0, amount, command.playerId, std::move(discarded));
    }
    player->hand.clear();
    decay(player->unit, command.playerId);
    player->ended = true;
    addEvent("TURN_ENDED", command.playerId, 0, round_);
    if (std::all_of(players_.begin(), players_.end(), [](const Player& p) {
        return !p.unit.hp || p.ended;
    })) enemyPhase();
    return accept();
}

void BattleEngine::startRound() {
    ++round_;
    phase_ = BattlePhase::Player;
    for (auto& player : players_) {
        if (!player.unit.hp) continue;
        if (player.unit.block && !status(player.unit, EffectType::Barricade)) {
            addEvent("BLOCK_REMOVED", player.config.id, player.config.id, player.unit.block);
            events_.back().oldBlock = player.unit.block;
            player.unit.block = 0;
        }
        poisonTick(player.unit, player.config.id);
        if (!player.unit.hp) continue;
        player.energy = player.config.energy;
        if (round_ == 1) {
            if (hasRelic(player, "reserve_cell+")) player.energy += 2;
            else if (hasRelic(player, "reserve_cell")) ++player.energy;
            if (hasRelic(player, "shock_lining+")) player.unit.block = 10;
            else if (hasRelic(player, "shock_lining")) player.unit.block = 6;
        }
        player.ended = false;
        player.attacksPlayed = 0;
        addEvent("TURN_STARTED", player.config.id, 0, round_);
        const int fumes = status(player.unit, EffectType::NoxiousFumes);
        if (fumes)
            for (auto& enemy : enemies_)
                if (enemy.unit.hp) applyStatus(enemy.unit, player.config.id, enemy.config.id, EffectType::Poison, fumes);
        int bonus = 0;
        if (round_ == 1) {
            if (hasRelic(player, "spare_pouch+")) bonus = 2;
            else if (hasRelic(player, "spare_pouch")) bonus = 1;
        }
        draw(player, std::min(HandLimit, player.config.draw) + bonus);
    }
    checkOutcome();
}

void BattleEngine::enemyPhase() {
    phase_ = BattlePhase::Enemy;
    addEvent("PHASE_CHANGED");
    events_.back().phase = phase_;
    for (std::size_t index = 0; index < enemies_.size(); ++index) {
        if (!hasLivingPlayer()) break;
        auto& enemy = enemies_[index];
        if (!enemy.unit.hp) continue;
        enemy.unit.block = 0;
        poisonTick(enemy.unit, enemy.config.id);
        if (!enemy.unit.hp) continue;
        updateEnemyPhase(enemy);
        const auto* target = enemyTarget(enemy);
        if (!target) break;
        auto* player = findPlayer(target->config.id);
        const auto action = intentFor(enemy).value();
        if (action.type == "BLOCK") {
            gainBlock(enemy.unit, enemy.config.id, action.block);
        } else if (action.type == "BUFF" || action.type == "DEBUFF") {
            const auto& effect = action.effects.front();
            applyStatus(action.type == "BUFF" ? enemy.unit : player->unit, enemy.config.id,
                        action.targetIds.front(), effect.type, effect.amount);
        } else {
            const auto base = attacks(enemy)[enemy.action];
            for (int hit=0; hit<action.hitCount && player->unit.hp; ++hit)
                player->damageTaken += damage(player->unit, enemy.unit,
                    action.hitCount == 2 ? (base+1)/2 : base, enemy.config.id, player->config.id);
        }
        if (!player->unit.hp && hasLivingPlayer()) {
            const auto downedSlot = static_cast<std::size_t>(player - players_.data());
            for (std::size_t following = index + 1; following < enemies_.size(); ++following) {
                const auto& pending = enemies_[following];
                if (!pending.unit.hp || preferredTargetSlot(pending) != downedSlot) continue;
                addEvent("ENEMY_INTENT_CHANGED", pending.config.id);
                events_.back().intent = intentFor(pending);
            }
        }
        enemy.action = (enemy.action + 1) % attacks(enemy).size();
        decay(enemy.unit, enemy.config.id);
    }
    checkOutcome();
    if (!isFinished()) startRound();
}

void BattleEngine::checkOutcome() {
    if (isFinished()) return;
    if (!hasLivingPlayer()) {
        phase_ = BattlePhase::Defeat;
        reason_ = "ALL_PLAYERS_DEAD";
    } else if (std::none_of(enemies_.begin(), enemies_.end(), [](const Enemy& e) { return e.unit.hp > 0; })) {
        phase_ = BattlePhase::Victory;
        reason_ = "ALL_ENEMIES_DEAD";
        for (auto& player : players_)
            if (player.unit.hp) {
                const int recovery = hasRelic(player, "recovery_patch+") ? 7 :
                    (hasRelic(player, "recovery_patch") ? 4 : 0);
                const int healed = std::min(recovery, player.unit.maxHp - player.unit.hp);
                if (healed > 0) {
                    addEvent("HP_HEALED", player.config.id, player.config.id, healed);
                    events_.back().oldHp = player.unit.hp;
                    player.unit.hp += healed;
                    events_.back().newHp = player.unit.hp;
                }
            }
    }
    if (isFinished()) {
        endedAt_ = std::chrono::steady_clock::now();
        addEvent("BATTLE_FINISHED");
        events_.back().phase = phase_;
        events_.back().reason = reason_;
    }
}

int BattleEngine::status(const Unit& unit, EffectType effect) {
    const auto found = unit.statuses.find(effect);
    return found == unit.statuses.end() ? 0 : found->second;
}

void BattleEngine::gainBlock(Unit& unit, EntityId id, int amount) {
    const int added = std::min(1000000 - unit.block, amount);
    if (added <= 0) return;
    addEvent("BLOCK_GAINED", id, id, added);
    events_.back().oldBlock = unit.block;
    unit.block += added;
    events_.back().newBlock = unit.block;
}

void BattleEngine::applyStatus(Unit& unit, EntityId source, EntityId target, EffectType effect, int amount) {
    const int previous = status(unit, effect);
    const int added = std::min(1000000 - previous, amount);
    if (added <= 0) return;
    unit.statuses[effect] = previous + added;
    addEvent("STATUS_APPLIED", source, target, added);
    events_.back().statusId = statusId(effect);
    events_.back().totalStacks = previous + added;
}

const char* BattleEngine::statusId(EffectType effect) {
    static const std::map<EffectType, const char*> statusIds{
        {EffectType::Poison, "poison"}, {EffectType::Strength, "strength"}, {EffectType::Weak, "weak"},
        {EffectType::Vulnerable, "vulnerable"}, {EffectType::Dexterity, "dexterity"},
        {EffectType::Metallicize, "metallicize"}, {EffectType::Barricade, "barricade"},
        {EffectType::NoxiousFumes, "noxious_fumes"}
    };
    return statusIds.at(effect);
}

void BattleEngine::changeStatus(Unit& unit, EntityId id, EffectType effect, int next) {
    const int previous = status(unit, effect);
    if (previous == next) return;
    if (next == 0) unit.statuses.erase(effect);
    else unit.statuses[effect] = next;
    addEvent(next ? "STATUS_CHANGED" : "STATUS_REMOVED", 0, id);
    events_.back().statusId = statusId(effect);
    events_.back().oldValue = previous;
    events_.back().newValue = next;
}

void BattleEngine::triggerAttackRelics(Player& player) {
    if (++player.attacksPlayed % 3 != 0) return;
    for (const auto& id : player.config.relics) {
        const auto effect = attackRelicEffect(id);
        if (!effect) continue;
        addEvent("RELIC_TRIGGERED", player.config.id, 0, player.attacksPlayed);
        events_.back().relicId = id;
        const bool upgraded = id.back() == '+';
        if (*effect == EffectType::Block) gainBlock(player.unit, player.config.id, upgraded ? 6 : 4);
        else applyStatus(player.unit, player.config.id, player.config.id,
                         *effect, upgraded ? 2 : 1);
    }
}

const std::vector<int>& BattleEngine::attacks(const Enemy& enemy) {
    return enemy.secondPhase ? enemy.config.phaseAttacks : enemy.config.attacks;
}

void BattleEngine::updateEnemyPhase(Enemy& enemy) {
    if (enemy.secondPhase || !enemy.config.phaseThreshold || !enemy.unit.hp ||
        enemy.unit.hp > enemy.config.phaseThreshold) return;
    enemy.secondPhase = true;
    enemy.action = 0;
    gainBlock(enemy.unit, enemy.config.id, enemy.config.phaseBlock);
    addEvent("ENEMY_INTENT_CHANGED", enemy.config.id);
    events_.back().intent = intentFor(enemy);
}

int BattleEngine::attackAmount(const Unit& attacker, const Unit& target, int base) {
    const int weak = status(attacker, EffectType::Weak) ? 100 - WeakReductionPercent : 100;
    const int vulnerable = status(target, EffectType::Vulnerable) ? 100 + VulnerableIncreasePercent : 100;
    // Apply both modifiers before rounding, including for weak attackers hitting vulnerable targets.
    const std::int64_t damage = base + status(attacker, EffectType::Strength);
    return static_cast<int>(damage * weak * vulnerable / (100 * 100));
}

int BattleEngine::damage(Unit& unit, const Unit& attacker, int base, EntityId source, EntityId target) {
    const int raw = attackAmount(attacker, unit, base);
    const int absorbed = std::min(raw, unit.block);
    unit.block -= absorbed;
    const int lost = std::min(unit.hp, raw - absorbed);
    unit.hp -= lost;
    addEvent("DAMAGE_DEALT", source, target, lost);
    auto& event = events_.back();
    event.damageType = "ATTACK";
    event.rawDamage = raw;
    event.blockedDamage = absorbed;
    event.hpDamage = lost;
    event.oldHp = unit.hp + lost;
    event.newHp = unit.hp;
    event.oldBlock = unit.block + absorbed;
    event.newBlock = unit.block;
    if (!unit.hp) addEvent("ENTITY_DIED", source, target);
    return lost;
}

void BattleEngine::poisonTick(Unit& unit, EntityId id) {
    const int poison = status(unit, EffectType::Poison);
    if (!poison) return;
    const int lost = std::min(unit.hp, poison);
    unit.hp -= lost;
    addEvent("DAMAGE_DEALT", 0, id, lost);
    auto& event = events_.back();
    event.damageType = "POISON";
    event.rawDamage = poison;
    event.hpDamage = lost;
    event.oldHp = unit.hp + lost;
    event.newHp = unit.hp;
    event.oldBlock = event.newBlock = unit.block;
    changeStatus(unit, id, EffectType::Poison, std::max(0, poison - PoisonDecay));
    if (!unit.hp) addEvent("ENTITY_DIED", 0, id);
}

void BattleEngine::decay(Unit& unit, EntityId id) {
    for (const auto effect : {EffectType::Weak, EffectType::Vulnerable}) {
        const int current = status(unit, effect);
        if (current > 0) changeStatus(unit, id, effect, current - 1);
    }
}

bool BattleEngine::hasRelic(const Player& player, const std::string& id) {
    return std::find(player.config.relics.begin(), player.config.relics.end(), id) != player.config.relics.end();
}

void BattleEngine::shuffle(std::vector<CardInstance>& cards) {
    for (std::size_t count = cards.size(); count > 1; --count) {
        const std::uint64_t range = std::uint64_t{1} << 32;
        const auto limit = range - range % count;
        std::uint64_t sample;
        do { sample = random_(); } while (sample >= limit);
        std::swap(cards[count - 1], cards[sample % count]);
    }
}

void BattleEngine::draw(Player& player, int count) {
    constexpr std::size_t handLimit = HandLimit;
    if (count <= 0 || player.hand.size() >= handLimit) return;

    auto remaining = std::min(static_cast<std::size_t>(count), handLimit - player.hand.size());
    while (remaining) {
        if (player.draw.empty()) {
            if (player.discard.empty()) break;
            player.draw.swap(player.discard);
            shuffle(player.draw);
            addEvent("DECK_SHUFFLED", player.config.id, 0, static_cast<int>(player.draw.size()));
        }

        const auto amount = std::min(remaining, player.draw.size());
        addEvent("CARD_DRAWN", player.config.id, 0, static_cast<int>(amount), player.config.id);
        auto& event = events_.back();
        event.cards.reserve(amount);
        event.drawnCards.reserve(amount);
        for (std::size_t i = 0; i < amount; ++i) {
            player.hand.push_back(std::move(player.draw.back()));
            player.draw.pop_back();
            event.cards.push_back(player.hand.back().instanceId);
            event.drawnCards.push_back(visibleCard(player, player.hand.back()));
        }
        remaining -= amount;
    }
}

void BattleEngine::addEvent(std::string type, EntityId actor, EntityId target, int amount,
                            PlayerId privateTo, std::vector<CardInstanceId> cards) {
    events_.push_back({++eventId_, std::move(type), actor, target, amount, privateTo, std::move(cards)});
}

std::vector<BattleEvent> BattleEngine::eventsFor(const std::vector<BattleEvent>& events, PlayerId viewer) {
    auto visible = events;
    for (auto& event : visible)
        if (event.privateTo && event.privateTo != viewer) {
            event.cards.clear();
            event.drawnCards.clear();
            if (event.type=="POTION_USED" || event.type=="POTION_DISCARDED") {
                event.definitionId.clear();
                event.amount=0;
            }
        }
    return visible;
}

CardInstance BattleEngine::visibleCard(const Player& player, CardInstance card) const {
    card.ownerId = player.config.id;
    card.upgraded = !card.definitionId.empty() && card.definitionId.back() == '+';
    card.currentCost = config_.cards.at(card.definitionId).cost;
    const auto reason = validate(&player, round_, revision_);
    if (!reason.empty()) card.unplayableReason = reason;
    else if (player.energy < card.currentCost) card.unplayableReason = "NOT_ENOUGH_ENERGY";
    card.playable = !card.unplayableReason.has_value();
    return card;
}

std::optional<IntentView> BattleEngine::intentFor(const Enemy& enemy) const {
    const auto* target = enemyTarget(enemy);
    if (!target || !enemy.unit.hp || isFinished()) return std::nullopt;
    const int base = attacks(enemy)[enemy.action];
    const int slot = static_cast<int>(enemy.action);
    if (slot == enemy.config.strengthenAt)
        return IntentView{"BUFF",0,0,{enemy.config.id},0,{Strengthen},
                          "Gain " + std::to_string(Strengthen.amount) + " Strength"};
    if (slot == enemy.config.weakenAt)
        return IntentView{"DEBUFF",0,0,{target->config.id},0,{Weaken},
                          "Apply " + std::to_string(Weaken.amount) + " Weak"};
    if (slot == enemy.config.defendAt)
        return IntentView{"BLOCK", 0, 0, {enemy.config.id}, base, {}, "Gain block"};
    const int hits = slot == enemy.config.doubleHitAt ? 2 : 1;
    const int damage = attackAmount(enemy.unit, target->unit, hits == 2 ? (base+1)/2 : base);
    return IntentView{"ATTACK", damage, hits, {target->config.id}, 0, {},
                      "Attack for " + std::to_string(damage)};
}

BattleSnapshot BattleEngine::snapshotFor(PlayerId viewer) const {
    BattleSnapshot snapshot{round_, phase_, viewer, {}, {}, {}};
    for (const auto& p : players_) {
        snapshot.players.push_back({p.config.id, p.unit.hp, p.unit.maxHp, p.unit.block, p.energy,
            p.ended, p.hand.size(), p.draw.size(), p.discard.size(), p.exhaust.size(), p.power.size(),
            p.unit.statuses, p.config.characterId, p.config.nickname, p.config.energy, p.unit.hp > 0});
        for (const auto& id : p.config.relics) {
            const int counter = attackRelicEffect(id) ? p.attacksPlayed % 3 : 0;
            snapshot.players.back().relics.push_back({id, counter, true});
        }
        if (viewer == p.config.id) snapshot.selfPotions=p.config.potionIds;
        if (viewer == p.config.id) {
            for (const auto& card : p.hand) snapshot.selfHand.push_back(visibleCard(p, card));
            const auto publishPile = [&](const auto& source, auto& destination) {
                for (const auto& card : source) {
                    auto view = visibleCard(p, card);
                    view.playable = false;
                    view.unplayableReason = "CARD_NOT_IN_HAND";
                    destination.push_back(std::move(view));
                }
            };
            publishPile(p.draw, snapshot.selfDrawPile);
            publishPile(p.discard, snapshot.selfDiscardPile);
            // Browsing reveals composition without disclosing the next draw.
            std::sort(snapshot.selfDrawPile.begin(), snapshot.selfDrawPile.end(),
                [](const CardInstance& a, const CardInstance& b) {
                    return std::tie(a.definitionId, a.instanceId) < std::tie(b.definitionId, b.instanceId);
                });
        }
    }
    for (const auto& e : enemies_) {
        auto intent = intentFor(e);
        const int damage = intent ? intent->damage : 0;
        const PlayerId targetId = intent ? intent->targetIds.front() : 0;
        snapshot.enemies.push_back({e.config.id, e.unit.hp, e.unit.maxHp, e.unit.block, damage,
            targetId, e.unit.statuses, e.config.definitionId, e.config.name, e.unit.hp > 0, std::move(intent)});
    }
    return snapshot;
}

bool BattleEngine::isFinished() const {
    return phase_ == BattlePhase::Victory || phase_ == BattlePhase::Defeat || phase_ == BattlePhase::Aborted;
}

void BattleEngine::abortBattle(const std::string& reason) {
    if (phase_ == BattlePhase::Initializing || isFinished()) return;
    // Prepare the terminal event before changing the live state.
    std::string terminalReason = reason;
    std::vector<BattleEvent> terminalEvents{
        {eventId_ + 1, "BATTLE_FINISHED", 0, 0, 0, 0, {}}};
    terminalEvents.front().phase = BattlePhase::Aborted;
    terminalEvents.front().reason = terminalReason;
    phase_ = BattlePhase::Aborted;
    reason_ = std::move(terminalReason);
    ++revision_;
    ++eventId_;
    endedAt_ = std::chrono::steady_clock::now();
    events_ = std::move(terminalEvents);
}

BattleSummary BattleEngine::summary() const {
    BattleSummary result{config_.battleId, reason_, phase_, round_, {}};
    for (const auto& p : players_)
        result.players.push_back({p.config.id, p.unit.hp, p.damageDealt, p.damageTaken, p.cardsPlayed,
                                  p.config.characterId,p.config.potionIds});
    if (isFinished()) result.durationMs = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(endedAt_ - startedAt_).count());
    return result;
}

std::string BattleEngine::stateDigest() const {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << revision_ << ' ' << eventId_ << ' ' << round_ << ' ' << static_cast<int>(phase_)
        << ' ' << reason_.size() << ':' << reason_ << ' ' << random_;
    const auto unit = [&out](const Unit& u) {
        out << ' ' << u.hp << ' ' << u.block << ' ' << u.statuses.size();
        for (const auto& pair : u.statuses) out << ' ' << static_cast<int>(pair.first) << ' ' << pair.second;
    };
    for (const auto& p : players_) {
        out << ' ' << p.config.id;
        unit(p.unit);
        out << " potions " << p.config.potionIds.size();
        for (const auto& id:p.config.potionIds) out << ' ' << id.size() << ':' << id;
        out << " regen " << p.regeneration.size();
        for (auto tick:p.regeneration) out << ' ' << tick.first << ' ' << tick.second;
        out << ' ' << p.energy << ' ' << p.ended << ' ' << p.cardsPlayed << ' ' << p.attacksPlayed
            << ' ' << p.damageDealt << ' ' << p.damageTaken;
        for (const auto* pile : {&p.hand, &p.draw, &p.discard, &p.exhaust, &p.power}) {
            out << ' ' << pile->size();
            for (const auto& card : *pile)
                out << ' ' << card.instanceId << ' ' << card.definitionId.size() << ':' << card.definitionId;
        }
    }
    for (const auto& e : enemies_) {
        out << ' ' << e.config.id << ' ' << e.action << ' ' << e.secondPhase;
        unit(e.unit);
    }
    return out.str();
}
