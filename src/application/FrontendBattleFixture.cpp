#include "application/FrontendBattleFixture.h"
#include "core/BattleEngine.h"

BattleConfig makeFrontendBattleConfig() {
    BattleConfig config{"frontend-fixture", "training-relay", 55,
        {{1, "ironclad", 80, 80, 3, 5, {"strike", "guard", "targeted", "expensive", "finisher"}, {}, "Trainee"}},
        {{101, 12, {2}, "training-relay", "Training Relay", 8, 2, {3}}}, {}};
    const auto add = [&](CardDefinition card) {
        const auto id = card.id;
        config.cards.emplace(id, std::move(card));
    };
    add({"strike", CardType::Attack, TargetType::SingleEnemy, 1, {{EffectType::Damage, 3}}, Destination::Discard, "Pulse"});
    add({"guard", CardType::Skill, TargetType::Self, 1, {{EffectType::Block, 5}}, Destination::Discard, "Guard"});
    add({"targeted", CardType::Attack, TargetType::SingleEnemy, 1, {{EffectType::Damage, 5}}, Destination::Discard, "Focused pulse"});
    add({"expensive", CardType::Attack, TargetType::SingleEnemy, 4, {{EffectType::Damage, 8}}, Destination::Discard, "Heavy pulse"});
    add({"finisher", CardType::Attack, TargetType::SingleEnemy, 1, {{EffectType::Damage, 16}}, Destination::Discard, "Shutdown"});
    return config;
}

FrontendBattleSample makeFrontendBattleSample() {
    BattleEngine engine;
    engine.initialize(makeFrontendBattleConfig());
    const auto& events = engine.currentEvents();
    return {engine.snapshotFor(1), BattleEngine::eventsFor(events, 1), engine.getRevision(),
            events.empty() ? 0 : events.back().eventId};
}
