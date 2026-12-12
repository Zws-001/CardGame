#include "CoreBattleBackend.h"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "core/GameplayData.h"

namespace
{
using Json = nlohmann::json;

std::string_view coreCharacter(std::string_view id)
{
    if (id == "ironclad") return "engineer";
    if (id == "silent") return "pathfinder";
    return id;
}

std::string_view roomCharacter(std::string_view id)
{
    if (id == "engineer") return "ironclad";
    if (id == "pathfinder") return "silent";
    return id;
}

const char* phaseName(BattlePhase phase)
{
    switch (phase) {
    case BattlePhase::Initializing: return "INITIALIZING";
    case BattlePhase::Player: return "PLAYER";
    case BattlePhase::Enemy: return "ENEMY";
    case BattlePhase::Victory: return "VICTORY";
    case BattlePhase::Defeat: return "DEFEAT";
    case BattlePhase::Aborted: return "ABORTED";
    }
    throw std::logic_error("Unknown battle phase");
}

const char* effectName(EffectType effect)
{
    static constexpr const char* names[] = {
        "damage", "block", "draw", "poison", "strength", "weak", "vulnerable",
        "discard", "dexterity", "metallicize", "barricade", "noxious_fumes",
        "multiply_poison", "double_block", "block_damage", "conditional_damage"
    };
    const auto index = static_cast<std::size_t>(effect);
    if (index >= sizeof(names) / sizeof(*names)) {
        throw std::logic_error("Unknown battle effect");
    }
    return names[index];
}

Json statuses(const std::map<EffectType, int>& values)
{
    auto result = Json::array();
    for (const auto& [effect, stacks] : values) {
        result.push_back({{"statusId", effectName(effect)}, {"stacks", stacks}});
    }
    return result;
}

Json cards(const std::vector<CardInstance>& hand)
{
    auto result = Json::array();
    for (const auto& card : hand) {
        result.push_back({{"instanceId", card.instanceId}, {"definitionId", card.definitionId},
            {"ownerId", card.ownerId}, {"upgraded", card.upgraded}, {"currentCost", card.currentCost},
            {"playable", card.playable}, {"unplayableReason",
                card.unplayableReason ? Json(*card.unplayableReason) : Json(nullptr)}});
    }
    return result;
}

Json intent(const std::optional<IntentView>& value)
{
    if (!value) {
        return nullptr;
    }
    auto effects = Json::array();
    for (const auto& effect : value->effects) {
        effects.push_back({{"type", effectName(effect.type)}, {"amount", effect.amount},
            {"hitCount", effect.hitCount}});
    }
    return {{"type", value->type}, {"damage", value->damage}, {"hitCount", value->hitCount},
        {"targetIds", value->targetIds}, {"block", value->block}, {"effects", std::move(effects)},
        {"description", value->description}};
}

Json snapshot(const BattleSnapshot& value)
{
    auto players = Json::array();
    for (const auto& p : value.players) {
        auto relics = Json::array();
        for (const auto& relic : p.relics) {
            relics.push_back({{"relicId", relic.relicId}, {"counter", relic.counter},
                {"active", relic.active}});
        }
        players.push_back({
            {"playerId", p.id}, {"characterId", roomCharacter(p.characterId)}, {"nickname", p.nickname},
            {"hp", p.hp}, {"maxHp", p.maxHp}, {"block", p.block}, {"energy", p.energy},
            {"maxEnergy", p.maxEnergy}, {"alive", p.alive}, {"turnEnded", p.turnEnded},
            {"connected", p.connected}, {"handCount", p.handCount}, {"drawCount", p.drawCount},
            {"discardCount", p.discardCount}, {"exhaustCount", p.exhaustCount},
            {"powerCount", p.powerCount}, {"statuses", statuses(p.statuses)}, {"relics", std::move(relics)}
        });
    }
    auto enemies = Json::array();
    for (const auto& e : value.enemies) {
        enemies.push_back({{"entityId", e.id}, {"definitionId", e.definitionId}, {"name", e.name},
            {"hp", e.hp}, {"maxHp", e.maxHp}, {"block", e.block}, {"alive", e.alive},
            {"statuses", statuses(e.statuses)}, {"intent", intent(e.intent)}});
    }
    return {{"round", value.round}, {"phase", phaseName(value.phase)}, {"selfPlayerId", value.selfPlayerId},
        {"players", std::move(players)}, {"enemies", std::move(enemies)}, {"selfHand", cards(value.selfHand)}};
}

Json terminal(const BattleSummary& value)
{
    auto players = Json::array();
    for (const auto& p : value.players) {
        players.push_back({{"playerId", p.id}, {"characterId", roomCharacter(p.characterId)},
            {"finalHp", p.finalHp}, {"damageDealt", p.damageDealt}, {"damageTaken", p.damageTaken},
            {"cardsPlayed", p.cardsPlayed}});
    }
    return {{"result", phaseName(value.result)}, {"reason", value.reason},
        {"totalRounds", value.totalRounds}, {"durationMs", value.durationMs}, {"players", std::move(players)}};
}

Json eventData(const BattleEvent& e, const std::string& encounter)
{
    const auto& type = e.type;
    const auto source = e.actor == 0 ? Json(nullptr) : Json(e.actor);
    if (type == "BATTLE_STARTED") return {{"encounterId", encounter}};
    if (type == "TURN_STARTED" || type == "TURN_ENDED") return {{"playerId", e.actor}, {"round", e.amount}};
    if (type == "PHASE_CHANGED") return {{"phase", phaseName(e.phase)}};
    if (type == "BATTLE_FINISHED") return {{"result", phaseName(e.phase)}, {"reason", e.reason}};
    if (type == "CARD_DRAWN" || type == "CARD_DISCARDED" || type == "DECK_SHUFFLED") {
        Json data = {{"playerId", e.actor}, {"count", e.amount}};
        if (!e.drawnCards.empty()) data["cards"] = cards(e.drawnCards);
        if (type == "CARD_DISCARDED" && !e.cards.empty()) data["cardInstanceIds"] = e.cards;
        return data;
    }
    if (type == "CARD_PLAYED" || type == "CARD_EXHAUSTED" || type == "CARD_POWER_APPLIED") {
        Json data = {{"playerId", e.actor}, {"definitionId", e.definitionId}};
        if (!e.cards.empty()) data["cardInstanceId"] = e.cards.front();
        return data;
    }
    if (type == "DAMAGE_DEALT") {
        return {{"sourceId", source}, {"targetId", e.target}, {"damageType", e.damageType},
            {"rawDamage", e.rawDamage}, {"blockedDamage", e.blockedDamage}, {"hpDamage", e.hpDamage},
            {"oldHp", e.oldHp}, {"newHp", e.newHp}, {"oldBlock", e.oldBlock}, {"newBlock", e.newBlock}};
    }
    if (type == "BLOCK_GAINED" || type == "BLOCK_REMOVED") {
        return {{"targetId", e.target}, {"amount", e.amount}, {"oldBlock", e.oldBlock}, {"newBlock", e.newBlock}};
    }
    if (type == "HP_HEALED") return {{"targetId", e.target}, {"amount", e.amount}, {"oldHp", e.oldHp}, {"newHp", e.newHp}};
    if (type == "ENERGY_CHANGED") return {{"playerId", e.actor}, {"oldValue", e.oldValue}, {"newValue", e.newValue}};
    if (type == "STATUS_APPLIED") return {{"sourceId", source}, {"targetId", e.target}, {"statusId", e.statusId},
        {"amount", e.amount}, {"totalStacks", e.totalStacks}};
    if (type == "STATUS_CHANGED") return {{"targetId", e.target}, {"statusId", e.statusId},
        {"oldStacks", e.oldValue}, {"newStacks", e.newValue}};
    if (type == "STATUS_REMOVED") return {{"targetId", e.target}, {"statusId", e.statusId}};
    if (type == "RELIC_TRIGGERED") return {{"playerId", e.actor}, {"relicId", e.relicId}, {"counter", e.amount}};
    if (type == "ENEMY_INTENT_CHANGED") return {{"entityId", e.actor}, {"intent", intent(e.intent)}};
    if (type == "ENTITY_DIED") return {{"entityId", e.target}};
    return Json::object();
}
}

BattleBackendResult CoreBattleBackend::start(const std::string& battleId,
    const std::string& encounterId, const std::vector<RoomMemberSnapshot>& players)
{
    try {
        const auto& data = gameplayData();
        const auto encounter = data.encounters.find(encounterId);
        if (encounter == data.encounters.end()) {
            return {"INVALID_ENCOUNTER", "Unknown encounter"};
        }
        BattleConfig config{battleId, encounterId, std::random_device{}(), {}, encounter->second, data.cards};
        for (const auto& member : players) {
            if (!member.characterId) {
                return {"INVALID_CHARACTER", "A player has not selected a character"};
            }
            const auto character = coreCharacter(*member.characterId);
            const auto found = std::find_if(data.players.begin(), data.players.end(),
                [&](const PlayerConfig& candidate) { return candidate.characterId == character; });
            if (found == data.players.end()) {
                return {"INVALID_CHARACTER", "Unknown character"};
            }
            auto player = *found;
            player.id = member.playerId;
            player.nickname = member.nickname;
            config.players.push_back(std::move(player));
        }

        BattleEngine next;
        next.initialize(config);
        auto initialEvents = next.currentEvents();
        encounterId_ = encounterId;
        engine_ = std::move(next);
        lastEventId_ = 0;
        saveEvents(std::move(initialEvents));
        return {"OK", "", engine_->getRevision()};
    } catch (const std::exception& error) {
        return {"INTERNAL_ERROR", error.what()};
    }
}

BattleBackendResult CoreBattleBackend::apply(PlayerId playerId, const BattleAction& action)
{
    if (!engine_) {
        return {"BATTLE_NOT_FOUND", "Battle has not started"};
    }
    if (action.round == 0 ||
        action.round > static_cast<std::uint32_t>(std::numeric_limits<int>::max())) {
        return {"INVALID_PARAMETER", "Round is out of range", engine_->getRevision()};
    }

    const int round = static_cast<int>(action.round);
    auto result = action.kind == BattleAction::Kind::PlayCard
        ? engine_->playCard({playerId, round, action.cardInstanceId, action.targetIds,
            action.discardChoices, action.expectedRevision})
        : engine_->endTurn({playerId, round, action.expectedRevision});
    BattleBackendResult reply{result.errorCode, result.message, result.revision};
    if (result.success) {
        saveEvents(std::move(result.events));
        if (engine_->isFinished()) reply.summary = terminal(engine_->summary());
    }
    return reply;
}

BattleView CoreBattleBackend::view(PlayerId playerId) const
{
    if (!engine_) {
        return {};
    }
    auto visible = Json::array();
    for (const auto& event : BattleEngine::eventsFor(events_, playerId)) {
        visible.push_back({{"eventId", event.eventId}, {"type", event.type},
            {"data", eventData(event, encounterId_)}});
    }
    return {snapshot(engine_->snapshotFor(playerId)), std::move(visible), lastEventId_};
}

BattleBackendResult CoreBattleBackend::abort(const std::string& reason)
{
    if (!engine_) {
        return {"BATTLE_NOT_FOUND", "Battle has not started"};
    }
    engine_->abortBattle(reason);
    saveEvents(engine_->currentEvents());
    return {"OK", "", engine_->getRevision(), terminal(engine_->summary())};
}

void CoreBattleBackend::saveEvents(std::vector<BattleEvent> events)
{
    if (!events.empty()) lastEventId_ = events.back().eventId;
    events_ = std::move(events);
}

