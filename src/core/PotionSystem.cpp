#include "core/BattleEngine.h"
#include "core/GameplayData.h"
#include <algorithm>

void BattleEngine::heal(Player& p, int amount) {
    const int gained=std::min(amount,p.unit.maxHp-p.unit.hp);
    if (!gained || !p.unit.hp) return;
    addEvent("HP_HEALED",p.config.id,p.config.id,gained);
    events_.back().oldHp=p.unit.hp;
    p.unit.hp+=gained;
    events_.back().newHp=p.unit.hp;
}

void BattleEngine::tickRegeneration(Player& p) {
    for (auto it=p.regeneration.begin();it!=p.regeneration.end();) {
        heal(p,it->first);
        if (--it->second==0) it=p.regeneration.erase(it);
        else ++it;
    }
}


// No target parameter. The authenticated actor always owns the bag and receives the effect.
CommandResult BattleEngine::applyPotion(const PotionCommand& c) {
    auto* p=findPlayer(c.playerId);
    auto error=validate(p,c.round,c.expectedRevision);
    if (!error.empty()) return reject(error);
    auto& bag=p->config.potionIds;
    if (c.index>=bag.size()) return reject("INVALID_POTION_SLOT");
    const auto& def=gameplayData().potions.at(bag[c.index]);
    const auto& effect=def.effect;
    const auto id=c.playerId;
    events_.clear();
    addEvent(c.discard?"POTION_DISCARDED":"POTION_USED",id,id,def.amount,id);
    events_.back().definitionId=def.potionId;
    if (!c.discard) {
        if (effect=="Heal") heal(*p,def.amount);
        else if (effect=="Block") gainBlock(p->unit,id,def.amount);
        else if (effect=="Draw") draw(*p,def.amount);
        else if (effect=="Energy") {
            addEvent("ENERGY_CHANGED",id,id,def.amount);
            events_.back().oldValue=p->energy;
            p->energy+=def.amount;
            events_.back().newValue=p->energy;
        } else if (effect=="Strength" || effect=="Dexterity")
            applyStatus(p->unit,id,id,effect=="Strength"?EffectType::Strength:EffectType::Dexterity,def.amount);
        else if (effect=="Cleanse") {
            for (auto status:{EffectType::Weak,EffectType::Vulnerable,EffectType::Poison})
                changeStatus(p->unit,id,status,0);
        } else if (effect=="Regen") p->regeneration.emplace_back(def.amount,def.turns);
        else return reject("INVALID_POTION");
    }
    bag.erase(bag.begin()+c.index);
    return accept();
}
