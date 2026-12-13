#include "application/LocalBattleGateway.h"
#include "core/BattleEngine.h"

#include <deque>
#include <stdexcept>
#include <thread>
#include <variant>

struct LocalBattleGateway::Impl {
    struct SnapshotRequest {};
    struct Pending {
        std::string id;
        std::variant<PlayCardCommand, EndTurnCommand, PotionCommand, SnapshotRequest> action;
    };
    BattleEngine engine;
    PlayerId viewer = 0;
    std::uint64_t nextId = 1, generation = 0, cursor = 0;
    std::deque<Pending> pending;
    ResultHandler result;
    UpdateHandler update;
    FinishHandler finish;
    std::thread::id owner = std::this_thread::get_id();
    bool pumping = false;

    void requireOwner() const {
        if (std::this_thread::get_id() != owner) throw std::logic_error("Gateway must run on its owning UI thread");
    }
};

LocalBattleGateway::LocalBattleGateway(const BattleConfig& config, PlayerId viewer)
    : impl_(std::make_shared<Impl>()) {
    if (config.players.size() != 1 || config.players.front().id != viewer)
        throw std::invalid_argument("Local gateway requires one matching player");
    impl_->engine.initialize(config);
    impl_->viewer = viewer;
    const auto& initial = impl_->engine.currentEvents();
    if (!initial.empty()) impl_->cursor = initial.back().eventId;
}

LocalBattleGateway::~LocalBattleGateway() {
    ++impl_->generation;
}

std::string LocalBattleGateway::playCard(const PlayCardCommand& command) {
    impl_->requireOwner();
    auto action = command;
    action.playerId = impl_->viewer;
    const auto id = "local-" + std::to_string(impl_->nextId++);
    impl_->pending.push_back({id, std::move(action)});
    return id;
}

std::string LocalBattleGateway::endTurn(const EndTurnCommand& command) {
    impl_->requireOwner();
    auto action = command;
    action.playerId = impl_->viewer;
    const auto id = "local-" + std::to_string(impl_->nextId++);
    impl_->pending.push_back({id, action});
    return id;
}

std::string LocalBattleGateway::usePotion(const PotionCommand& command) {
    impl_->requireOwner();
    auto action=command;
    action.playerId=impl_->viewer;
    const auto id="local-"+std::to_string(impl_->nextId++);
    impl_->pending.push_back({id,action});
    return id;
}

void LocalBattleGateway::requestSnapshot() {
    impl_->requireOwner();
    impl_->pending.push_back({{}, Impl::SnapshotRequest{}});
}

void LocalBattleGateway::clearHandlers() {
    impl_->requireOwner();
    ++impl_->generation;
    impl_->pending.clear();
    impl_->result = {};
    impl_->update = {};
    impl_->finish = {};
}

void LocalBattleGateway::setResultHandler(ResultHandler handler) {
    impl_->requireOwner();
    impl_->result = std::move(handler);
}
void LocalBattleGateway::setUpdateHandler(UpdateHandler handler) {
    impl_->requireOwner();
    impl_->update = std::move(handler);
}
void LocalBattleGateway::setFinishHandler(FinishHandler handler) {
    impl_->requireOwner();
    impl_->finish = std::move(handler);
}

void LocalBattleGateway::pumpCallbacks() {
    auto state = impl_;
    state->requireOwner();
    if (state->pumping) return;
    state->pumping = true;
    struct Reset { bool& value; ~Reset() { value = false; } } reset{state->pumping};
    const auto generation = state->generation;
    auto batch = std::move(state->pending);
    state->pending.clear();
    for (const auto& item : batch) {
        if (generation != state->generation) break;
        if (std::holds_alternative<Impl::SnapshotRequest>(item.action)) {
            if (auto handler = state->update)
                handler(state->engine.getRevision(), state->engine.snapshotFor(state->viewer), {}, state->cursor);
            continue;
        }
        auto settled = std::holds_alternative<PlayCardCommand>(item.action)
            ? state->engine.playCard(std::get<PlayCardCommand>(item.action))
            : std::holds_alternative<PotionCommand>(item.action)
            ? state->engine.usePotion(std::get<PotionCommand>(item.action))
            : state->engine.endTurn(std::get<EndTurnCommand>(item.action));
        if (settled.success && !settled.events.empty()) state->cursor = settled.events.back().eventId;
        if (auto handler = state->result)
            handler({item.id, settled.success, settled.errorCode, settled.message, settled.revision});
        if (!settled.success || generation != state->generation) continue;
        if (auto handler = state->update)
            handler(settled.revision, state->engine.snapshotFor(state->viewer),
                    BattleEngine::eventsFor(settled.events, state->viewer), state->cursor);
        if (generation == state->generation && state->engine.isFinished())
            if (auto handler = state->finish) handler(state->engine.summary());
    }
}
