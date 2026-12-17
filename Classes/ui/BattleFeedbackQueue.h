#pragma once

#include <deque>
#include "common/BattleContracts.h"

namespace frontend::ui {

// Only actor visuals lag behind the accepted state. Never replay a hand or energy value.
class BattleFeedbackQueue {
public:
    bool empty() const { return batches_.empty(); }

    void push(const BattleSnapshot& snapshot, const std::vector<BattleEvent>& events) {
        std::vector<BattleEvent> visible;
        bool announcedRound = false;
        for (const auto& event : events) {
            const auto& type = event.type;
            // The engine emits TURN_STARTED once per living player in the same round.
            if (type == "TURN_STARTED") {
                if (!announcedRound) visible.push_back(event);
                announcedRound = true;
                continue;
            }
            if (type == "DAMAGE_DEALT" || type == "STATUS_APPLIED" ||
                type == "STATUS_CHANGED" || type == "STATUS_REMOVED" ||
                type == "BLOCK_GAINED" || type == "BLOCK_REMOVED" || type == "HP_HEALED" ||
                type == "ENEMY_INTENT_CHANGED" ||
                type == "ENTITY_DIED" ||
                type == "RELIC_TRIGGERED" ||
                (type == "CARD_EXHAUSTED" && event.actor == snapshot.selfPlayerId))
                visible.push_back(event);
        }
        if (visible.empty()) {
            if (empty()) return;
            // A sync during playback supersedes the final pose, never the pending hits.
            batches_.back().players = snapshot.players;
            batches_.back().enemies = snapshot.enemies;
            return;
        }
        batches_.push_back({snapshot.players, snapshot.enemies, std::move(visible)});
    }

    template<class Play, class Refresh>
    void advance(float dt, Play play, Refresh refresh) {
        if (empty()) return;
        delay_ -= dt;
        while (delay_ <= 0 && !empty()) {
            auto& batch = batches_.front();
            if (batch.next < batch.events.size()) {
                const auto& event = batch.events[batch.next++];
                play(event);
                const auto& type = event.type;
                if (type == "STATUS_APPLIED" || type == "ENTITY_DIED") delay_ = .48f;
                else if (type == "DAMAGE_DEALT" || type == "BLOCK_GAINED" || type == "HP_HEALED") delay_ = .36f;
                else if (type == "ENEMY_INTENT_CHANGED" || type == "BLOCK_REMOVED") delay_ = .08f;
                else delay_ = .23f;
                return;
            }
            refresh(batch.players, batch.enemies);
            batches_.pop_front();
        }
    }

private:
    struct Batch {
        std::vector<PlayerView> players;
        std::vector<EnemyView> enemies;
        std::vector<BattleEvent> events;
        std::size_t next = 0;
    };
    std::deque<Batch> batches_;
    float delay_ = 0;
};

}  // namespace frontend::ui
