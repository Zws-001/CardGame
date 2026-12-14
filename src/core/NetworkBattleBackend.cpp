#include "core/NetworkBattleBackend.h"

#include <type_traits>
#include "core/AdventureController.h"
#include "core/GameplaySeed.h"
#include "core/GameplayData.h"

#include <limits>
#include <stdexcept>

namespace {
using Json = nlohmann::json;
const char* phase(BattlePhase value) {
    switch (value) {
    case BattlePhase::Initializing: return "INITIALIZING";
    case BattlePhase::Player: return "PLAYER";
    case BattlePhase::Enemy: return "ENEMY";
    case BattlePhase::Victory: return "VICTORY";
    case BattlePhase::Defeat: return "DEFEAT";
    case BattlePhase::Aborted: return "ABORTED";
    }
    throw std::logic_error("Unknown battle phase");
}

Json card(const CardInstance& c) {
    return {{"instanceId", c.instanceId}, {"definitionId", c.definitionId},
        {"ownerId", c.ownerId}, {"upgraded", c.upgraded}, {"currentCost", c.currentCost},
        {"playable", c.playable}, {"unplayableReason", c.unplayableReason ? Json(*c.unplayableReason) : Json(nullptr)}};
}

Json statuses(const std::map<EffectType, int>& values) {
    static const std::map<EffectType, std::string> names{
        {EffectType::Poison,"poison"}, {EffectType::Strength,"strength"}, {EffectType::Weak,"weak"},
        {EffectType::Vulnerable,"vulnerable"}, {EffectType::Dexterity,"dexterity"},
        {EffectType::Metallicize,"metallicize"}, {EffectType::Barricade,"barricade"}, {EffectType::NoxiousFumes,"noxious_fumes"}};
    auto items = Json::array();
    for (const auto& [type, stacks] : values) items.push_back({{"statusId", names.at(type)}, {"stacks", stacks}});
    return items;
}

Json intent(const std::optional<IntentView>& value) {
    if (!value) return nullptr;
    return {{"type", value->type}, {"damage", value->damage}, {"hitCount", value->hitCount},
        {"targetIds", value->targetIds}, {"block", value->block}, {"effects", Json::array()},
        {"description", value->description}};
}

Json event(const BattleEvent& e) {
    Json data = {{"playerId", e.actor}, {"targetId", e.target}, {"amount", e.amount}};
    if (e.type=="POTION_USED" || e.type=="POTION_DISCARDED") {
        data["potionId"]=e.definitionId;
    } else if (e.type == "DAMAGE_DEALT") {
        data = {{"sourceId", e.actor ? Json(e.actor) : Json(nullptr)}, {"targetId", e.target},
            {"damageType", e.damageType}, {"rawDamage", e.rawDamage}, {"blockedDamage", e.blockedDamage},
            {"hpDamage", e.hpDamage}, {"oldHp", e.oldHp}, {"newHp", e.newHp},
            {"oldBlock", e.oldBlock}, {"newBlock", e.newBlock}};
    } else if (e.type == "CARD_DRAWN" || e.type == "CARD_DISCARDED") {
        data = {{"playerId", e.actor}, {"count", e.amount}};
        if (!e.drawnCards.empty()) {
            data["cards"] = Json::array();
            for (const auto& drawn : e.drawnCards) data["cards"].push_back(card(drawn));
        }
        if (e.type == "CARD_DISCARDED" && !e.cards.empty()) data["cardInstanceIds"] = e.cards;
    } else if (!e.cards.empty()) {
        data["cardInstanceId"] = e.cards.front();
        data["definitionId"] = e.definitionId;
    } else if (e.type == "ENEMY_INTENT_CHANGED") {
        data = {{"entityId", e.actor}, {"intent", intent(e.intent)}};
    } else if (e.type == "BATTLE_FINISHED") {
        data = {{"result", phase(e.phase)}, {"reason", e.reason}};
    } else if (e.type == "BATTLE_STARTED") {
        data = {{"encounterId", e.definitionId}};
    } else if (e.type == "PHASE_CHANGED") {
        data = {{"phase", phase(e.phase)}};
    } else if (e.type == "TURN_STARTED" || e.type == "TURN_ENDED") {
        data = {{"playerId", e.actor}, {"round", e.amount}};
    } else if (e.type == "ENTITY_DIED") {
        data = {{"entityId", e.target}};
    } else if (e.type == "RELIC_TRIGGERED") {
        data = {{"playerId", e.actor}, {"relicId", e.relicId}, {"counter", e.amount}};
    } else if (e.type == "STATUS_APPLIED") {
        data = {{"sourceId", e.actor ? Json(e.actor) : Json(nullptr)}, {"targetId", e.target},
                {"statusId", e.statusId}, {"amount", e.amount}, {"totalStacks", e.totalStacks}};
    } else if (e.type == "STATUS_CHANGED") {
        data = {{"targetId", e.target}, {"statusId", e.statusId},
                {"oldStacks", e.oldValue}, {"newStacks", e.newValue}};
    } else if (e.type == "STATUS_REMOVED") {
        data = {{"targetId", e.target}, {"statusId", e.statusId}};
    } else if (e.type == "ENERGY_CHANGED") {
        data = {{"playerId", e.actor}, {"oldValue", e.oldValue}, {"newValue", e.newValue}};
    } else if (e.type == "BLOCK_GAINED" || e.type == "BLOCK_REMOVED") {
        data = {{"targetId", e.target}, {"amount", e.amount}, {"oldBlock", e.oldBlock}, {"newBlock", e.newBlock}};
    } else if (e.type == "HP_HEALED") {
        data = {{"targetId", e.target}, {"amount", e.amount}, {"oldHp", e.oldHp}, {"newHp", e.newHp}};
    } else if (e.type == "DECK_SHUFFLED") {
        data = {{"playerId", e.actor}, {"count", e.amount}};
    }
    return {{"eventId", e.eventId}, {"type", e.type}, {"data", std::move(data)}};
}
}

BattleBackendResult NetworkBattleBackend::start(const std::string& id, const std::string& encounter,
                                                const std::vector<RoomMemberSnapshot>& members) {
    if (chapter_) return {"INVALID_PARAMETER", "The room is running a chapter"};
    if (encounter != "relay-yard") return {"INVALID_ENCOUNTER", "Unknown cooperative encounter"};
    if (members.size() != 2) return {"NOT_READY", "Cooperative battles require two players"};
    auto seed = fixedSeed_ ? *fixedSeed_ : newGameplaySeed();
    if (!fixedSeed_)
        while (lastSeed_ && seed == *lastSeed_) seed = newGameplaySeed();
    auto config = demoBattle(seed, true);
    const auto prototypes = config.players;
    config.battleId = id;
    for (std::size_t i = 0; i < members.size(); ++i) {
        const auto& member = members[i];
        if (!member.characterId || (*member.characterId != "ironclad" && *member.characterId != "silent"))
            return {"INVALID_CHARACTER", "Unknown room character"};
        config.players[i] = prototypes[*member.characterId == "ironclad" ? 0 : 1];
        config.players[i].id = member.playerId;
        config.players[i].nickname = member.nickname;
        config.players[i].characterId = *member.characterId;
    }
    config.enemies.front().name = "Relay Guard";
    config.enemies.front().definitionId = "relay-guard";
    return initialize(config);
}

BattleBackendResult NetworkBattleBackend::initialize(const BattleConfig& config) {
    try {
        BattleEngine next;
        next.initialize(config);
        auto initialEvents = next.currentEvents();
        auto reply = resultFor(next);
        engine_ = std::move(next);
        events_ = std::move(initialEvents);
        lastSeed_ = config.seed;
        lastEventId_ = events_.empty() ? 0 : events_.back().eventId;
        return reply;
    } catch (const std::exception&) {
        return {"INTERNAL_ERROR", "Could not initialize battle"};
    }
}

BattleBackendResult NetworkBattleBackend::apply(std::uint32_t player, const BattleAction& action) {
    if (action.round > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
        return resultFor(engine_, "INVALID_PARAMETER", "Round out of range");
    const auto round = static_cast<int>(action.round);
    static_assert(std::is_nothrow_move_assignable_v<BattleEngine>);
    static_assert(std::is_nothrow_move_assignable_v<std::optional<CooperativeAdventure>>);
    try {
        // Network serializes commands and caches receipts. Stage the battle as well
        // as the chapter so a terminal command commits both at the same revision.
        BattleEngine next = engine_;
        auto settled = action.kind == BattleAction::Kind::PlayCard
            ? next.playCard({player, round, action.cardInstanceId, action.targetIds,
                             action.discardChoices, action.expectedRevision})
            : next.endTurn({player, round, action.expectedRevision});
        if (!settled.success)
            return resultFor(engine_, std::move(settled.errorCode), std::move(settled.message));

        std::optional<CooperativeAdventure> progress;
        if (chapter_ && next.isFinished()) {
            progress = chapter_;
            if (!progress->completeBattle(next.summary()))
                return resultFor(engine_, "INTERNAL_ERROR", "Chapter settlement rejected");
        }
        auto reply = resultFor(next);
        if (recording_.is_object()) {
            recording_["actions"].push_back({{"type", "BATTLE"}, {"actor", player},
                {"play", action.kind == BattleAction::Kind::PlayCard}, {"round", action.round},
                {"revision", action.expectedRevision}, {"card", action.cardInstanceId},
                {"targets", action.targetIds}, {"discards", action.discardChoices}});
        }
        engine_ = std::move(next);
        if (progress) chapter_ = std::move(progress);
        events_ = std::move(settled.events);
        if (!events_.empty()) lastEventId_ = events_.back().eventId;
        if (progress) saveChapterHistory();
        return reply;
    } catch (const std::exception&) {
        return resultFor(engine_, "INTERNAL_ERROR", "Battle command could not be committed");
    }
}

BattleBackendResult NetworkBattleBackend::applyPotion(PlayerId actor, const std::string& battleId,
        int round, Revision expected, std::size_t index, bool discard) try {
    if (!chapter_ || engine_.summary().battleId!=battleId) return {"STALE_STATE"};
    auto progress=chapter_->view(actor);
    if (!progress || progress->player.phase!="BATTLE") return {"INVALID_PHASE"};
    auto next=engine_;
    auto settled=next.usePotion({actor,round,index,expected,discard});
    if (!settled.success) return resultFor(engine_,settled.errorCode,settled.message);
    auto reply=resultFor(next);
    if (recording_.is_object())
        recording_["actions"].push_back({{"type","POTION"},{"actor",actor},{"battleId",battleId},
            {"round",round},{"revision",expected},{"index",index},{"discard",discard}});
    engine_=std::move(next);
    events_=std::move(settled.events);
    lastEventId_=events_.back().eventId;
    return reply;
} catch (const std::exception&) { return {"INTERNAL_ERROR"}; }

BattleView NetworkBattleBackend::view(std::uint32_t player) const {
    const auto snapshot = engine_.snapshotFor(player);
    Json players = Json::array(), enemies = Json::array(), hand = Json::array(), events = Json::array();
    for (const auto& p : snapshot.players) {
        Json relics = Json::array();
        for (const auto& r : p.relics) relics.push_back({{"relicId", r.relicId}, {"counter", r.counter}, {"active", r.active}});
        players.push_back({{"playerId", p.id}, {"characterId", p.characterId}, {"nickname", p.nickname},
            {"hp", p.hp}, {"maxHp", p.maxHp}, {"block", p.block}, {"energy", p.energy}, {"maxEnergy", p.maxEnergy},
            {"turnEnded", p.turnEnded}, {"alive", p.alive}, {"connected", p.connected}, {"handCount", p.handCount},
            {"drawCount", p.drawCount}, {"discardCount", p.discardCount}, {"exhaustCount", p.exhaustCount},
            {"powerCount", p.powerCount}, {"statuses", statuses(p.statuses)}, {"relics", std::move(relics)}});
    }
    for (const auto& e : snapshot.enemies)
        enemies.push_back({{"entityId", e.id}, {"definitionId", e.definitionId}, {"name", e.name}, {"hp", e.hp},
            {"maxHp", e.maxHp}, {"block", e.block}, {"alive", e.alive}, {"statuses", statuses(e.statuses)}, {"intent", intent(e.intent)}});
    for (const auto& c : snapshot.selfHand) hand.push_back(card(c));
    Json drawPile = Json::array(), discardPile = Json::array();
    for (const auto& c : snapshot.selfDrawPile) drawPile.push_back(card(c));
    for (const auto& c : snapshot.selfDiscardPile) discardPile.push_back(card(c));
    for (const auto& e : BattleEngine::eventsFor(events_, player)) events.push_back(event(e));
    return {{{"round", snapshot.round}, {"phase", phase(snapshot.phase)}, {"selfPlayerId", player},
             {"players", std::move(players)}, {"enemies", std::move(enemies)}, {"selfHand", std::move(hand)},
             {"selfDrawPile", std::move(drawPile)}, {"selfDiscardPile", std::move(discardPile)},
             {"potionIds",snapshot.selfPotions}},
            std::move(events), lastEventId_};
}

BattleBackendResult NetworkBattleBackend::abort(const std::string& reason) {
    if (!engine_.isFinished()) {
        engine_.abortBattle(reason);
        events_ = engine_.currentEvents();
        if (!events_.empty()) lastEventId_ = events_.back().eventId;
    }
    return resultFor(engine_);
}

BattleBackendResult NetworkBattleBackend::resultFor(const BattleEngine& engine, std::string code, std::string message) {
    BattleBackendResult reply{std::move(code), std::move(message), engine.getRevision()};
    if (reply.errorCode != "OK" || !engine.isFinished()) return reply;
    const auto summary = engine.summary();
    auto players = Json::array();
    for (const auto& p : summary.players)
        players.push_back({{"playerId", p.id}, {"characterId", p.characterId}, {"finalHp", p.finalHp},
            {"damageDealt", p.damageDealt}, {"damageTaken", p.damageTaken}, {"cardsPlayed", p.cardsPlayed}});
    reply.summary = {{"revision", engine.getRevision()}, {"result", phase(summary.result)}, {"reason", summary.reason},
        {"totalRounds", summary.totalRounds}, {"durationMs", summary.durationMs}, {"players", std::move(players)}};
    return reply;
}

ChapterCommandResult NetworkBattleBackend::chapterCommand(const std::string& type, const std::string& runId,
    std::uint32_t actor, const Json& payload, const std::vector<RoomMemberSnapshot>& members) try {
    if (type == "START_CHAPTER_REQ") {
        if (chapter_ || members.size() != 2) return {"INVALID_PARAMETER"};
        std::vector<CooperativeAdventure::Member> participants;
        for (const auto& m : members) {
            if (m.characterId != "ironclad" && m.characterId != "silent") return {"INVALID_CHARACTER"};
            participants.push_back({m.playerId, m.characterId == "ironclad" ? "engineer" : "pathfinder", m.nickname});
        }
        const auto seed = fixedSeed_ ? *fixedSeed_ : newGameplaySeed();
        Json incoming;
        if (!historyDirectory_.empty()) {
            auto players = Json::array();
            for (const auto& m : members)
                players.push_back({{"id", m.playerId}, {"name", m.nickname}, {"character", *m.characterId},
                    {"characterId", m.characterId == "ironclad" ? "engineer" : "pathfinder"}});
            incoming = {{"format", 1}, {"mapVersion", AdventureController::MapVersion},
                {"rulesVersion", BattleEngine::CooperativeRulesVersion}, {"dataVersion", gameplayData().version},
                {"seed", seed}, {"runId", runId}, {"players", std::move(players)}, {"actions", Json::array()}};
        }
        chapter_.emplace(runId, seed, participants[0], participants[1]);
        hostPlayer_ = participants[0].id;
        recording_ = std::move(incoming);
        return {};
    }

    if (!chapter_) return {"INVALID_PARAMETER"};
    const auto view = chapter_->view(actor);
    if (!view) return {"UNAUTHORIZED"};
    const auto readCounter = [](const Json& value) -> std::uint64_t {
        if (value.is_number_unsigned()) return value.get<std::uint64_t>();
        if (value.is_number_integer() && value.get<std::int64_t>() >= 0)
            return value.get<std::uint64_t>();
        throw std::invalid_argument("Expected a nonnegative integer");
    };
    const auto expected = readCounter(payload.at("expectedRevision"));
    if (view->revision != expected) return {"STALE_STATE"};

    if (type == "CHAPTER_SELECT_NODE_REQ") {
        const auto node = readCounter(payload.at("nodeId"));
        if (node > std::numeric_limits<int>::max()) return {"INVALID_PARAMETER"};
        auto next = *chapter_;
        if (!next.selectNode(actor, static_cast<int>(node), expected)) return {"INVALID_PARAMETER"};
        const auto config = next.battleConfig();
        ChapterCommandResult reply;
        if (config) reply = {"OK", config->battleId, config->encounterId};
        if (recording_.is_object())
            recording_["actions"].push_back({{"type", type}, {"actor", actor},
                                             {"payload", {{"nodeId", node}, {"expectedRevision", expected}}}});
        if (config && initialize(*config).errorCode != "OK") {
            if (recording_.is_object()) recording_["actions"].erase(recording_["actions"].end() - 1);
            return {"INTERNAL_ERROR"};
        }
        chapter_ = std::move(next);
        return reply;
    }

    using Kind = CooperativeRoomAction::Kind;
    static const std::map<std::string, Kind> kinds{
        {"CHOOSE_CARD", Kind::ChooseCard}, {"CHOOSE_RELIC", Kind::ChooseRelic},
        {"SKIP_REWARD", Kind::SkipReward}, {"REST", Kind::Rest}, {"UPGRADE_CARD", Kind::UpgradeCard},
        {"UPGRADE_RELIC", Kind::UpgradeRelic}, {"REMOVE_CARD", Kind::RemoveCard},
        {"SELECT_SHOP_ITEM", Kind::BuyItem}, {"CLEAR_SHOP_SELECTION",Kind::ClearSelection},
        {"SKIP_SHOP_PURCHASE",Kind::SkipPurchase}, {"CLAIM_POTION_REWARD",Kind::ClaimPotion},
        {"SKIP_POTION_REWARD",Kind::SkipPotion}, {"DISCARD_POTION",Kind::DiscardPotion},
        {"REPLACE_POTION_REWARD",Kind::ReplacePotion},
        {"BUY_ITEM", Kind::BuyItem}, {"LEAVE_SHOP", Kind::LeaveShop}
    };
    const auto kind = kinds.find(payload.at("action").get<std::string>());
    if (kind == kinds.end()) return {"INVALID_PARAMETER"};
    if (!payload.contains("index") &&
        (kind->second == Kind::UpgradeCard || kind->second == Kind::RemoveCard))
        return {"INVALID_PARAMETER"};
    if (!payload.contains("index") && (kind->second==Kind::BuyItem || kind->second==Kind::DiscardPotion || kind->second==Kind::ReplacePotion))
        return {kind->second==Kind::BuyItem ? "INVALID_SHOP_SLOT":"INVALID_POTION_SLOT"};
    const auto index = payload.contains("index") ? readCounter(payload.at("index")) : 0;
    if (index > std::numeric_limits<std::size_t>::max()) return {"INVALID_PARAMETER"};
    auto next = *chapter_;
    const bool takesId = kind->second == Kind::ChooseCard || kind->second == Kind::ChooseRelic ||
                         kind->second == Kind::UpgradeRelic || kind->second==Kind::BuyItem ||
                         kind->second==Kind::ClearSelection || kind->second==Kind::SkipPurchase ||
                         kind->second==Kind::LeaveShop;
    const auto id = takesId ? payload.value("id", std::string{}) : std::string{};
    const auto code=next.tryAct(actor,{kind->second,static_cast<std::size_t>(index),id},expected);
    if (code!="OK") return {code};
    if (recording_.is_object())
        recording_["actions"].push_back({{"type", type}, {"actor", actor},
            {"payload", {{"action", kind->first}, {"index", index}, {"id", id}, {"expectedRevision", expected}}}});
    chapter_ = std::move(next);
    return {};
} catch (const Json::exception&) {
    throw;
} catch (const std::invalid_argument&) {
    throw;
} catch (const std::exception&) {
    return {"INTERNAL_ERROR"};
}

Json NetworkBattleBackend::chapterView(std::uint32_t actor) const {
    if (!chapter_) return {};
    const auto view = chapter_->view(actor);
    if (!view) return {};
    const auto& p = view->player;
    auto nodes = Json::array();
    const auto map = chapter_->map();
    for (const auto& n : map.nodes)
        nodes.push_back({{"id", n.id}, {"type", n.type}, {"next", n.next}, {"floor", n.floor}, {"column", n.column}});
    auto shop = Json::array();
    for (const auto& item : view->shop)
        shop.push_back({{"id", item.id}, {"type", item.type}, {"price", item.price}, {"sold", item.sold}});
    const auto& s=view->shopView;
    Json slots=Json::array(), selections=Json::array();
    for (const auto& slot:s.slots)
        slots.push_back({{"slotIndex",slot.slotIndex},{"itemId",slot.itemId},{"type",slot.type},
            {"price",slot.price},{"sold",slot.sold},{"available",slot.available},{"disabledReason",slot.disabledReason}});
    for (const auto& choice:s.selections)
        selections.push_back({{"playerId",choice.playerId},{"choice",choice.choice},{"slotIndex",choice.slotIndex}});
    Json detail={{"shopId",s.shopId},{"revision",view->revision},{"slots",std::move(slots)},
        {"selections",std::move(selections)},{"waitingForPartner",s.waitingForPartner},{"lastResolution",s.lastResolution}};
    auto bag=p.phase=="BATTLE"?engine_.snapshotFor(actor).selfPotions:p.potionIds;
    return {{"shopView",std::move(detail)},{"potionIds",bag},{"potionCapacity",p.potionCapacity},
            {"potionSlotsFree",p.potionCapacity-int(bag.size())},
            {"potionReward",{{"present",!p.potionReward.empty()},{"potionId",p.potionReward}}},
            {"revision", view->revision}, {"seed", view->seed}, {"selfPlayerId", actor},
            {"map", {{"startNodeId", map.startNodeId}, {"nodes", std::move(nodes)}}},
            {"phase", p.phase}, {"currentNodeId", p.currentNodeId}, {"availableNodeIds", p.availableNodeIds},
            {"characterId", p.characterId}, {"hp", p.hp}, {"maxHp", p.maxHp}, {"gold", p.gold},
            {"masterDeck", p.masterDeck}, {"relicIds", p.relicIds}, {"waitingForPartner", view->waitingForPartner},
            {"cardRewards", view->cardRewards}, {"relicRewards", view->relicRewards}, {"shop", std::move(shop)}};
}

bool NetworkBattleBackend::abortChapter() {
    if (!chapter_) return false;
    auto next = *chapter_;
    if (!next.abort()) return false;
    if (recording_.is_object()) {
        std::string reason;
        if (chapter_->battleConfig() && engine_.getPhase() == BattlePhase::Aborted)
            reason = engine_.summary().reason;
        recording_["actions"].push_back({{"type", "ABORT"}, {"battleReason", reason}});
    }
    chapter_ = std::move(next);
    saveChapterHistory();
    return true;
}

bool NetworkBattleBackend::saveChapterHistory() noexcept {
    if (!savedChapterId_.empty()) return true;
    if (!recording_.is_object()) return false;
    try {
        const auto state = chapterView(hostPlayer_);
        const auto& phase = state.at("phase");
        if (phase != "VICTORY" && phase != "DEFEAT" && phase != "ABORTED") return false;
        recording_["final"] = Json::array();
        for (const auto& player : recording_["players"])
            recording_["final"].push_back(chapterView(player.at("id")));
        savedChapterId_ = cardgame::replay::CooperativeHistory(historyDirectory_).save(recording_, state);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}
