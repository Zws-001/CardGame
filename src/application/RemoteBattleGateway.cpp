#include "application/RemoteBattleGateway.h"
#include "core/BattleEngine.h"
#include "network/BattleViewCodec.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
using Json = nlohmann::json;

BattlePhase phase(const std::string& name) {
    if (name == "INITIALIZING") return BattlePhase::Initializing;
    if (name == "PLAYER") return BattlePhase::Player;
    if (name == "ENEMY") return BattlePhase::Enemy;
    if (name == "VICTORY") return BattlePhase::Victory;
    if (name == "DEFEAT") return BattlePhase::Defeat;
    if (name == "ABORTED") return BattlePhase::Aborted;
    throw std::invalid_argument("Invalid battle phase");
}

CardInstance card(const Json& j) {
    CardInstance item{j.at("instanceId"), j.at("definitionId"), j.at("ownerId"),
                      j.at("upgraded"), j.at("currentCost"), j.at("playable")};
    if (!j.at("unplayableReason").is_null()) item.unplayableReason = j.at("unplayableReason").get<std::string>();
    return item;
}

std::map<EffectType, int> statuses(const Json& items) {
    std::map<EffectType, int> result;
    for (const auto& j : items) result.emplace(cardgame::wire::effectType(j.at("statusId").get<std::string>()), j.at("stacks"));
    return result;
}

std::optional<IntentView> intent(const Json& j) {
    if (j.is_null()) return std::nullopt;
    IntentView view{j.at("type"), j.at("damage"), j.at("hitCount"),
                    j.at("targetIds"), j.at("block"), {}, j.at("description")};
    if (j.contains("effects")) {
        for (const auto& effect : j.at("effects"))
            view.effects.push_back({cardgame::wire::effectType(effect.at("type").get<std::string>()),
                                    effect.at("amount").get<int>(), effect.value("hitCount", 1)});
    }
    // Older chapter hosts sent empty effect lists for these two intents.
    if (view.effects.empty() && view.type == "BUFF") view.effects.push_back(BattleEngine::Strengthen);
    if (view.effects.empty() && view.type == "DEBUFF") view.effects.push_back(BattleEngine::Weaken);
    return view;
}

}

BattleSnapshot RemoteBattleGateway::decodeSnapshot(const Json& j) {
    BattleSnapshot result{j.at("round"), phase(j.at("phase")), j.at("selfPlayerId"), {}, {}, {}};
    for (const auto& p : j.at("players")) {
        PlayerView player{p.at("playerId"), p.at("hp"), p.at("maxHp"), p.at("block"), p.at("energy"),
            p.at("turnEnded"), p.at("handCount"), p.at("drawCount"), p.at("discardCount"),
            p.at("exhaustCount"), p.at("powerCount"), statuses(p.at("statuses")), p.at("characterId"),
            p.at("nickname"), p.at("maxEnergy"), p.at("alive"), p.at("connected")};
        for (const auto& r : p.at("relics")) player.relics.push_back({r.at("relicId"), r.at("counter"), r.at("active")});
        result.players.push_back(std::move(player));
    }
    for (const auto& e : j.at("enemies")) {
        auto next = intent(e.at("intent"));
        result.enemies.push_back({e.at("entityId"), e.at("hp"), e.at("maxHp"), e.at("block"),
            next ? next->damage : 0, next && !next->targetIds.empty() ? next->targetIds.front() : 0,
            statuses(e.at("statuses")), e.at("definitionId"), e.at("name"), e.at("alive"), std::move(next)});
    }
    result.selfPotions=j.value("potionIds",std::vector<std::string>{});
    for (const auto* key : {"selfDrawPile", "selfDiscardPile"}) {
        auto& pile = std::string(key) == "selfDrawPile" ? result.selfDrawPile : result.selfDiscardPile;
        if (j.contains(key)) for (const auto& item : j.at(key)) {
            auto own = card(item);
            if (own.ownerId != result.selfPlayerId) throw std::invalid_argument("Unexpected private pile owner");
            pile.push_back(std::move(own));
        }
    }
    for (const auto& item : j.at("selfHand")) {
        auto own = card(item);
        if (own.ownerId != result.selfPlayerId) throw std::invalid_argument("Unexpected private hand owner");
        result.selfHand.push_back(std::move(own));
    }
    return result;
}

BattleEvent RemoteBattleGateway::decodeEvent(const Json& j, PlayerId viewer) {
    const auto& d = j.at("data");
    BattleEvent e{};
    e.eventId = j.at("eventId");
    e.type = j.at("type");
    e.actor = d.value("playerId", d.value("entityId", EntityId{}));
    if (d.contains("sourceId") && !d["sourceId"].is_null()) e.actor = d["sourceId"];
    e.target = d.value("targetId", e.type == "ENTITY_DIED" ? e.actor : EntityId{});
    e.amount = d.value("amount", d.value("count", d.value("round", d.value("counter", 0))));
    e.definitionId = d.value("definitionId", d.value("encounterId", std::string{}));
    if (e.actor==viewer && d.contains("potionId")) e.definitionId=d.at("potionId");
    e.damageType = d.value("damageType", std::string{});
    e.statusId = d.value("statusId", std::string{});
    e.relicId = d.value("relicId", std::string{});
    e.reason = d.value("reason", std::string{});
    e.rawDamage = d.value("rawDamage", 0);
    e.blockedDamage = d.value("blockedDamage", 0);
    e.hpDamage = d.value("hpDamage", 0);
    if (e.type == "DAMAGE_DEALT") e.amount = e.hpDamage;
    e.oldHp = d.value("oldHp", 0);
    e.newHp = d.value("newHp", 0);
    e.oldBlock = d.value("oldBlock", 0);
    e.newBlock = d.value("newBlock", 0);
    e.oldValue = d.value("oldValue", d.value("oldStacks", 0));
    e.newValue = d.value("newValue", d.value("newStacks", 0));
    e.totalStacks = d.value("totalStacks", 0);
    if (d.contains("phase")) e.phase = phase(d["phase"]);
    if (d.contains("result")) e.phase = phase(d["result"]);
    if (d.contains("intent")) e.intent = intent(d["intent"]);
    if (d.contains("cardInstanceId")) e.cards.push_back(d.at("cardInstanceId"));
    if (e.actor == viewer) {
        if (d.contains("cardInstanceIds")) e.cards = d.at("cardInstanceIds").get<std::vector<CardInstanceId>>();
        if (d.contains("cards")) {
            for (const auto& value : d["cards"]) {
                auto drawn = card(value);
                if (drawn.ownerId != viewer) throw std::invalid_argument("Unexpected private draw owner");
                e.cards.push_back(drawn.instanceId);
                e.drawnCards.push_back(std::move(drawn));
            }
        }
    }
    return e;
}

RemoteBattleGateway::RemoteBattleGateway(NetworkBattleGateway::Submit submit)
    : transport_(std::move(submit)) {}

std::string RemoteBattleGateway::playCard(const PlayCardCommand& command) {
    if (command.round < 1) throw std::invalid_argument("Invalid turn number");
    const auto id = transport_.playCard({BattleAction::Kind::PlayCard, static_cast<std::uint32_t>(command.round),
        command.expectedRevision, command.cardInstanceId, command.targetIds, command.discardChoices});
    pending_.insert(id);
    return id;
}

std::string RemoteBattleGateway::endTurn(const EndTurnCommand& command) {
    if (command.round < 1) throw std::invalid_argument("Invalid turn number");
    const auto id = transport_.endTurn(static_cast<std::uint32_t>(command.round), command.expectedRevision);
    pending_.insert(id);
    return id;
}

std::string RemoteBattleGateway::usePotion(const PotionCommand& command) {
    const auto id = transport_.usePotion(command.round, command.index, command.expectedRevision, command.discard);
    pending_.insert(id);
    return id;
}

void RemoteBattleGateway::requestSnapshot() {
    transport_.requestSnapshot(revision_, cursor_);
}

void RemoteBattleGateway::clearHandlers() {
    std::scoped_lock lock(mutex_);
    ++generation_;
    inbox_.clear();
    overflow_ = false;
    pending_.clear();
    result_ = {};
    update_ = {};
    finish_ = {};
}

void RemoteBattleGateway::receive(Json message) {
    if (!message.is_object() || !message.contains("type") || !message["type"].is_string()) return;
    const auto type = message.value("type", std::string{});
    if (type != "COMMAND_RES" && type != "LOCAL_ERROR" && type != "BATTLE_START" &&
        type != "BATTLE_UPDATE" && type != "SYNC_RES" && type != "BATTLE_END") return;
    std::scoped_lock lock(mutex_);
    if (!overflow_ && inbox_.size() < 512) {
        inbox_.push_back(std::move(message));
        return;
    }
    // The transport is ordered. Keep the newest battle's start and end so
    // snapshot recovery can identify it and the UI still receives its summary.
    auto retain = [&](Json packet) {
        const auto& kind = packet.at("type");
        const auto receipt = [](const Json& item) {
            return item.at("type") == "COMMAND_RES" || item.at("type") == "LOCAL_ERROR";
        };
        if (receipt(packet)) {
            if (inbox_.size() >= 509) {
                auto oldest = std::find_if(inbox_.begin(), inbox_.end(), receipt);
                if (oldest != inbox_.end()) inbox_.erase(oldest);
            }
            inbox_.push_back(std::move(packet));
            return;
        }
        if (!packet.contains("battleId") || !packet["battleId"].is_string()) return;
        if (kind == "BATTLE_START") {
            inbox_.erase(std::remove_if(inbox_.begin(), inbox_.end(),
                [&](const Json& item) { return !receipt(item); }), inbox_.end());
        }
        else if (kind == "BATTLE_END" || kind == "BATTLE_UPDATE") {
            const auto start = std::find_if(inbox_.begin(), inbox_.end(),
                [](const Json& item) { return item.at("type") == "BATTLE_START"; });
            if (start != inbox_.end() && start->at("battleId") != packet.at("battleId")) return;
            inbox_.erase(std::remove_if(inbox_.begin(), inbox_.end(),
                [&](const Json& old) { return old.at("type") == kind; }), inbox_.end());
        } else return;
        inbox_.push_back(std::move(packet));
    };
    if (!overflow_) {
        std::deque<Json> backlog;
        backlog.swap(inbox_);
        overflow_ = true;
        for (auto& packet : backlog) retain(std::move(packet));
    }
    retain(std::move(message));
}

void RemoteBattleGateway::pumpCallbacks() {
    if (pumping_) return;
    pumping_ = true;
    struct Reset { bool& value; ~Reset() { value = false; } } reset{pumping_};
    std::deque<Json> batch;
    bool overflow;
    {
        std::scoped_lock lock(mutex_);
        batch.swap(inbox_);
        overflow = std::exchange(overflow_, false);
    }
    const auto generation = generation_;
    const auto awaiting = overflow ? pending_ : std::unordered_set<std::string>{};
    for (const auto& message : batch) {
        if (generation != generation_) break;
        try {
            deliver(message);
        } catch (const Json::exception&) {
            const auto id = message.find("requestId");
            const auto request = id != message.end() && id->is_string() ? id->get<std::string>() : std::string{};
            if (auto handler = result_) handler({request, false, "INVALID_MESSAGE", "Invalid battle message", revision_});
        } catch (const std::invalid_argument&) {
            if (auto handler = result_) handler({{}, false, "INVALID_MESSAGE", "Invalid battle data", revision_});
        } catch (const std::out_of_range&) {
            if (auto handler = result_) handler({{}, false, "INVALID_MESSAGE", "Unknown battle value", revision_});
        }
    }
    for (const auto& id : awaiting) {
        if (generation != generation_) break;
        if (pending_.erase(id)) {
            if (auto handler = result_) handler({id, false, "INTERNAL_ERROR", "Receipt unavailable after queue overflow", revision_});
        }
    }
    if (overflow && generation == generation_ && !finished_) requestSnapshot();
}

void RemoteBattleGateway::deliver(const Json& message) {
    const auto type = message.at("type").get<std::string>();
    const auto& body = message.at("payload");
    const auto battle = message.value("battleId", std::string{});
    if (type == "COMMAND_RES" || type == "LOCAL_ERROR") {
        const auto id = message.value("requestId", std::string{});
        if (!id.empty() && !pending_.count(id)) return;
        if (id.empty() && type != "LOCAL_ERROR") return;
        CommandResponse reply{id, body.at("ok"), body.at("errorCode"),
                              body.at("message"), body.value("revision", revision_)};
        pending_.erase(id);
        if (auto handler = result_) handler(reply);
        return;
    }
    const bool start = type == "BATTLE_START";
    if (battle.empty() || (!start && battle != battleId_)) return;
    if (type == "BATTLE_END") {
        if (finished_ || body.at("revision").get<Revision>() < revision_) return;
        BattleSummary summary{battle, body.at("reason"), phase(body.at("result")),
                              body.at("totalRounds"), {}, body.at("durationMs")};
        for (const auto& p : body.at("players"))
            summary.players.push_back({p.at("playerId"), p.at("finalHp"), p.at("damageDealt"),
                p.at("damageTaken"), p.at("cardsPlayed"), p.at("characterId")});
        finished_ = true;
        if (auto handler = finish_) handler(summary);
        return;
    }
    if (type == "SYNC_RES" && !body.at("ok").get<bool>()) return;
    const auto revision = body.at("revision").get<Revision>();
    if ((start && battle == battleId_) || (!start && (finished_ || revision < revision_ ||
        (type == "BATTLE_UPDATE" && revision == revision_)))) return;
    const auto view = decodeSnapshot(body.at("snapshot"));
    std::vector<BattleEvent> events;
    auto cursor = start ? std::uint64_t{} : cursor_;
    if (type != "SYNC_RES") {
        for (const auto& item : body.at("events")) {
            auto decoded = decodeEvent(item, view.selfPlayerId);
            if (decoded.eventId <= cursor) continue;
            cursor = decoded.eventId;
            events.push_back(std::move(decoded));
        }
    }
    cursor = std::max(cursor, body.at("lastEventId").get<std::uint64_t>());
    if (start) { battleId_ = battle; finished_ = false; }
    revision_ = revision;
    cursor_ = cursor;
    if (auto handler = update_) handler(revision_, view, events, cursor_);
}
