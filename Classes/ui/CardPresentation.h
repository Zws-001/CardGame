#pragma once

#include <string>

#include "core/GameplayData.h"

namespace frontend::ui {

inline std::string cardTypeName(CardType type) {
    if (type == CardType::Attack) {
        return "攻击";
    }
    if (type == CardType::Power) {
        return "能力";
    }
    return "技能";
}

inline std::string cardDescription(
    const CardDefinition& card,
    bool upgraded = false) {
    std::string result;
    for (const auto& effect : card.effects) {
        int amount = effect.amount;
        if (upgraded) {
            switch (effect.type) {
                case EffectType::Damage:
                case EffectType::Block:
                    amount += 2;
                    break;
                case EffectType::Draw:
                case EffectType::Poison:
                case EffectType::Strength:
                    ++amount;
                    break;
                default:
                    break;
            }
        }
        std::string text;
        switch (effect.type) {
            case EffectType::Damage:
                text = "造成 " + std::to_string(amount) + " 点伤害";
                if (effect.hitCount > 1) {
                    text += " " + std::to_string(effect.hitCount) + " 次";
                }
                break;
            case EffectType::Block:
                text = "获得 " + std::to_string(amount) + " 点格挡";
                break;
            case EffectType::Draw:
                text = "抽 " + std::to_string(amount) + " 张牌";
                break;
            case EffectType::Discard:
                text = "弃 " + std::to_string(amount) + " 张牌";
                break;
            case EffectType::Poison:
                text = "施加 " + std::to_string(amount) + " 层中毒";
                break;
            case EffectType::Weak:
                text = "施加 " + std::to_string(amount) + " 层虚弱";
                break;
            case EffectType::Vulnerable:
                text = "施加 " + std::to_string(amount) + " 层易伤";
                break;
            case EffectType::Strength:
                text = "获得 " + std::to_string(amount) + " 点力量";
                break;
            case EffectType::Dexterity:
                text = "获得 " + std::to_string(amount) + " 点敏捷";
                break;
            case EffectType::MultiplyPoison:
                text = "使中毒层数变为 " +
                       std::to_string(amount) + " 倍";
                break;
            case EffectType::Metallicize:
                text = "获得 " + std::to_string(amount) +
                       " 层金属化：每回合结束获得格挡";
                break;
            case EffectType::Barricade:
                text = "格挡在回合开始时不再消失";
                break;
            case EffectType::NoxiousFumes:
                text = "每回合开始给予所有敌人 " +
                       std::to_string(amount) + " 层中毒";
                break;
            case EffectType::DoubleBlock:
                text = "将当前格挡翻倍";
                break;
            case EffectType::BlockDamage:
                text = "造成等同于当前格挡的伤害";
                break;
            case EffectType::ConditionalDamage:
                text = "若目标中毒，额外造成 " +
                       std::to_string(amount) + " 点伤害";
                break;
            default:
                text = "效果由 Core 结算";
                break;
        }
        if (!result.empty()) {
            result += "；";
        }
        result += text;
    }
    return result.empty() ? "无额外效果" : result;
}

}  // namespace frontend::ui
