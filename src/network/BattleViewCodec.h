#pragma once

#include "common/BattleContracts.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace cardgame::wire {
using Json = nlohmann::json;

// Stable wire names shared by the chapter host, standalone battles and the client.
inline constexpr const char* effectNames[] = {
    "damage", "block", "draw", "poison", "strength", "weak", "vulnerable",
    "discard", "dexterity", "metallicize", "barricade", "noxious_fumes",
    "multiply_poison", "double_block", "block_damage", "conditional_damage"
};

inline const char* effectName(EffectType effect) {
    const auto index = static_cast<std::size_t>(effect);
    if (index >= std::size(effectNames)) throw std::logic_error("Unknown battle effect");
    return effectNames[index];
}

inline EffectType effectType(std::string_view name) {
    const auto it = std::find(std::begin(effectNames), std::end(effectNames), name);
    if (it == std::end(effectNames)) throw std::invalid_argument("Unknown battle effect");
    return static_cast<EffectType>(it - std::begin(effectNames));
}

inline Json statuses(const std::map<EffectType, int>& values)
{
    auto result = Json::array();
    for (const auto& [effect, stacks] : values) {
        result.push_back({{"statusId", effectName(effect)}, {"stacks", stacks}});
    }
    return result;
}

inline Json intent(const std::optional<IntentView>& value)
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

}  // namespace cardgame::wire
