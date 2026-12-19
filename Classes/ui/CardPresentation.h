#pragma once

#include <string>
#include <vector>

#include "core/GameplayData.h"

namespace frontend::ui {

struct StatusIcon {
    EffectType type;
    const char* keyword;
    const char* artwork;
};

inline constexpr StatusIcon statusIcons[] = {
    {EffectType::Poison, "Poison", "poison"},
    {EffectType::Weak, "Weak", "weak"},
    {EffectType::Vulnerable, "Vulnerable", "vulnerable"},
    {EffectType::Strength, "Strength", "strength"},
    {EffectType::Dexterity, "Dexterity", "dexterity"},
    {EffectType::Metallicize, "Metallicize", "metallicize"},
    {EffectType::Barricade, "Barricade", "barricade"},
    {EffectType::NoxiousFumes, "NoxiousFumes", "noxious_fumes"},
};

struct CardViewData {
    std::string characterId, instanceId, name, type, description;
    int cost = 0;
    bool playable = true;
    std::string artworkId;
};

inline std::string cardTypeName(CardType type) {
    if (type == CardType::Attack) {
        return "攻击";
    }
    if (type == CardType::Power) {
        return "能力";
    }
    return "技能";
}

inline ItemDefinition keywordInfo(const std::string& id) {
    auto entry = gameplayData().keywords.at(id);
    if (id == "Weak") entry.description = "造成的攻击伤害降低 " + std::to_string(BattleEngine::WeakReductionPercent) + "%。";
    if (id == "Vulnerable") entry.description = "受到的攻击伤害增加 " + std::to_string(BattleEngine::VulnerableIncreasePercent) + "%。";
    if (id == "Discard") entry.description = "将手牌移入弃牌堆，洗牌后可以再次抽到。";
    if (id == "Poison") entry.description = "回合开始时失去等同于中毒层数的生命，然后中毒减少 " +
        std::to_string(BattleEngine::PoisonDecay) + " 层。";
    if (id == "ConditionalDamage") entry.description = "目标中毒时，额外造成卡牌上标明的伤害。";
    return entry;
}

inline std::vector<ItemDefinition> cardKeywords(const CardDefinition& card) {
    std::vector<ItemDefinition> entries;
    for (const auto& id : card.keywordIds) {
        if (id == "Damage" || id == "Block" || id == "Draw" || id == "Exhaust") continue;
        entries.push_back(keywordInfo(id));
    }
    if (card.destination == Destination::Exhaust)
        entries.push_back({"消耗", "打出后移入消耗堆，本场战斗不再洗回抽牌堆。", ""});
    return entries;
}

inline std::string cardDescription(
    const CardDefinition& card,
    bool upgraded = false, bool includeDestination = true) {
    std::string result;
    const auto next = cardCatalog().find(card.id + "+");
    const auto& shown = upgraded && next != cardCatalog().end() ? next->second : card;
    for (const auto& effect : shown.effects) {
        const int amount = effect.amount;
        std::string text;
        switch (effect.type) {
            case EffectType::Damage:
                if (shown.target == TargetType::AllEnemies) text = "对所有敌人";
                text += "造成 " + std::to_string(amount) + " 点伤害";
                if (effect.hitCount > 1) {
                    text += "，共 " + std::to_string(effect.hitCount) + " 次";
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
    if (includeDestination && shown.destination == Destination::Exhaust) result += "。消耗";
    return result.empty() ? "无额外效果" : result;
}

inline CardViewData cardViewData(const CardDefinition& card, const std::string& character,
                                 const std::string& instanceId) {
    return {character, instanceId, card.name, cardTypeName(card.type), cardDescription(card),
            card.cost, true, card.id};
}

inline CardViewData battleCardData(const CardDefinition& card, const std::string& character,
                                   const CardInstance& instance) {
    auto view = cardViewData(card, character, instance.instanceId);
    view.cost = instance.currentCost;
    view.playable = instance.playable;
    return view;
}

}  // namespace frontend::ui
