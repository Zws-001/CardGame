#pragma once

#include "core/GameplayData.h"

namespace frontend::ui {

// Entity IDs are reused across encounters. Only the definition identifies the passive.
inline const EnemyConfig* phaseMechanic(const std::string& definitionId) {
    for (const auto& encounter : gameplayData().encounters)
        for (const auto& enemy : encounter.second)
            if (enemy.definitionId == definitionId && enemy.phaseThreshold > 0)
                return &enemy;
    return nullptr;
}

inline std::string phaseHelp(const EnemyConfig& enemy, int hp) {
    const bool tower = enemy.definitionId == "signal-tower-101";
    const std::string title = tower ? "信号护盾" : "熔炉护盾";
    std::string opening = "行动重置，从攻击开始。";
    if (enemy.strengthenAt == 0) opening = "行动重置，从强化开始，保留已有力量。";
    else if (enemy.weakenAt == 0) opening = "行动重置，从施加虚弱开始。";
    else if (enemy.defendAt == 0) opening = "行动重置，从防御开始。";
    return title + (hp <= enemy.phaseThreshold ? "（已触发）" : "（每场一次）") +
        "\n生命首次降至 " + std::to_string(enemy.phaseThreshold) +
        " 或以下且存活时，\n立即获得 " + std::to_string(enemy.phaseBlock) +
        " 点格挡，进入第二阶段。\n" + opening;
}

}  // namespace frontend::ui
