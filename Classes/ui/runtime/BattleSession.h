#pragma once

#include "application/IBattleGateway.h"
#include "core/replay/AdventureReplay.h"
#include <optional>
#include <utility>

namespace frontend::ui::runtime {

// The runtime owns the gateway. Map overlays only detach the view, never its pending action.
class BattleSession {
    using Replay = cardgame::replay::AdventureReplay;
    using BattleActionKind = Replay::Kind;
public:
    const BattleSnapshot& battleSnapshot() const { return snapshot_; }
    Revision revision() const { return revision_; }
    bool busy() const { return !request_.empty(); }
    const std::string& pendingCard() const { return action_.id; }
    void requestBattleSnapshot() { if (transport_) transport_->requestSnapshot(); }

    void attachBattleUi(IBattleGateway::UpdateHandler update, IBattleGateway::ResultHandler result,
                        IBattleGateway::FinishHandler finish) {
        update_ = std::move(update);
        result_ = std::move(result);
        finish_ = std::move(finish);
    }
    void detachBattleUi() { attachBattleUi({}, {}, {}); }

    std::string playCard(const CardInstanceId& id, std::vector<EntityId> targets,
                         std::vector<CardInstanceId> discards = {}) {
        if (!transport_ || busy()) return {};
        auto request = transport_->playCard({snapshot_.selfPlayerId, snapshot_.round, id,
                                             targets, discards, revision_});
        return submit(std::move(request), {BattleActionKind::Play, 0, id, std::move(targets), std::move(discards)});
    }
    std::string endTurn() {
        if (!transport_ || busy()) return {};
        return submit(transport_->endTurn({snapshot_.selfPlayerId, snapshot_.round, revision_}),
                      {BattleActionKind::EndTurn});
    }
    std::string usePotion(std::size_t index, bool discard = false) {
        if (!transport_ || busy()) return {};
        return submit(transport_->usePotion({snapshot_.selfPlayerId, snapshot_.round, index, revision_, discard}),
                      {discard ? BattleActionKind::DiscardPotion : BattleActionKind::UsePotion, int(index)});
    }

protected:
    BattleSession() = default;
    ~BattleSession() = default;
    void resetBattle() {
        detachBattleUi();
        transport_ = nullptr;
        snapshot_ = {};
        revision_ = 0;
        clearPending();
    }
    void bindBattle(IBattleGateway& gateway, std::vector<Replay::Action>* history = nullptr,
                    IBattleGateway::FinishHandler settle = {}) {
        resetBattle();
        transport_ = &gateway;
        gateway.setUpdateHandler([this](Revision revision, const BattleSnapshot& state,
                                        const auto& events, std::uint64_t cursor) {
            snapshot_ = state;
            revision_ = revision;
            if (accepted_ && revision >= *accepted_) clearPending();
            if (update_) update_(revision, snapshot_, events, cursor);
        });
        gateway.setResultHandler([this, history](const CommandResponse& reply) {
            if (!busy() || accepted_ || reply.requestId != request_) return;
            if (reply.success) {
                if (history) history->push_back(action_);
                // A teammate's update can precede our receipt. Wait for both in either order.
                if (revision_ < reply.revision) accepted_ = reply.revision;
            }
            if (!accepted_) clearPending();
            if (result_) result_(reply);
        });
        gateway.setFinishHandler([this, settle](const BattleSummary& summary) {
            clearPending();
            if (settle) settle(summary);
            if (finish_) finish_(summary);
        });
    }

private:
    std::string submit(std::string id, Replay::Action action) {
        if (!id.empty()) {
            request_ = id;
            action_ = std::move(action);
        }
        return id;
    }
    void clearPending() {
        request_.clear();
        accepted_.reset();
        action_ = {};
    }

    IBattleGateway* transport_ = nullptr;
    BattleSnapshot snapshot_{};
    Revision revision_ = 0;
    std::string request_;
    std::optional<Revision> accepted_;
    Replay::Action action_{};
    IBattleGateway::UpdateHandler update_;
    IBattleGateway::ResultHandler result_;
    IBattleGateway::FinishHandler finish_;
};

}  // namespace frontend::ui::runtime
