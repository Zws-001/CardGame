#include "core/ShopSystem.h"
#include "core/GameplayData.h"
#include <algorithm>

namespace ShopSystem {
namespace {
bool owns(const AdventureSnapshot& s, const std::string& id) {
    return std::any_of(s.relicIds.begin(), s.relicIds.end(), [&](const auto& r){return r==id || r==id+"+";});
}
}
Inventory generate(std::uint32_t seed, int node, const AdventureSnapshot& a, const AdventureSnapshot* b) {
    const auto& data = gameplayData();
    const auto& sizes = b ? data.shop.duo : data.shop.solo;
    std::seed_seq domain{seed, static_cast<std::uint32_t>(node), 0x53484f50U, b ? 2u : 1u};
    std::mt19937 rng(domain);
    auto roll = [&](const auto& range){return range[0] + int(rng() % (range[1]-range[0]+1));};
    Inventory stock;
    auto offer = [&](const std::string& id, int category) {
        stock.push_back({id, category<2 ? "CARD" : category==2 ? "RELIC" : "POTION",
                         roll(data.shop.prices[category])});
    };
    using Pool = std::vector<std::string>;
    auto take = [&](Pool& pool, int category) {
        const auto i = rng()%pool.size();
        offer(pool[i],category);
        pool[i] = pool.back();
        pool.pop_back();
    };
    // Split by rarity first. Aim for 30/30/40 with two different characters.
    // Exhausted pools redistribute their quota without unbounded rerolls.
    for (int tier=0;tier<2;++tier) {
        std::array<Pool,3> pools;
        for (const auto& [id,card] : data.cards) {
            if (data.starterOnlyCards.count(id) || card.rarity!=(tier?"RARE":"COMMON")) continue;
            if (card.characterId==a.characterId) pools[0].push_back(id);
            else if (b && card.characterId==b->characterId) pools[1].push_back(id);
            else if (card.characterId=="common") pools[2].push_back(id);
        }
        const bool different = b && a.characterId!=b->characterId;
        const int count = roll(sizes[tier]);
        const int per = (3*count+5)/10;
        std::array<int,3> quota{different?per:(6*count+5)/10, different?per:0,0};
        quota[2] = count-quota[0]-quota[1];
        const auto start = stock.size();
        for (int i=0;i<3;++i)
            for (int n=0;n<quota[i] && !pools[i].empty();++n) take(pools[i],tier);
        Pool spare;
        for (const auto& p:pools) spare.insert(spare.end(),p.begin(),p.end());
        while (stock.size()-start < std::size_t(count) && !spare.empty()) take(spare,tier);
    }
    Pool relics, potions;
    for (const auto& id:data.shopRelics)
        if (!owns(a,id) || (b && !owns(*b,id))) relics.push_back(id);
    for (const auto& p:data.potions) potions.push_back(p.first);
    for (int n=roll(sizes[2]);n>0 && !relics.empty();--n) take(relics,2);
    for (int n=roll(sizes[3]);n>0 && !potions.empty();--n) take(potions,3);
    return stock;
}

std::string check(const AdventureSnapshot& p, const Inventory& stock, std::size_t i) {
    if (p.phase!="SHOP") return "SHOP_NOT_ACTIVE";
    if (i>=stock.size()) return "INVALID_SHOP_SLOT";
    const auto& item = stock[i];
    if (item.sold) return "SHOP_ITEM_SOLD";
    if (item.price<=0 || (item.type!="RELIC" && item.type!="CARD" && item.type!="POTION"))
        return "INVALID_SHOP_SLOT";
    if (item.type=="RELIC" && owns(p,item.id)) return "RELIC_ALREADY_OWNED";
    if (item.type=="POTION" && (p.potionCapacity <= 0 || p.potionIds.size() >= std::size_t(p.potionCapacity))) return "POTION_SLOTS_FULL";
    if (item.type=="CARD" && p.masterDeck.size()>=1024) return "DECK_FULL";
    if (item.price>p.gold) return "NOT_ENOUGH_GOLD";
    return {};
}

ShopView view(const AdventureSnapshot& p, const Inventory& stock, std::string id, Revision rev) {
    ShopView result{std::move(id),rev};
    for (std::size_t i=0;i<stock.size();++i) {
        const auto& item=stock[i];
        const auto reason=check(p,stock,i);
        result.slots.push_back({i,item.type,item.id,item.price,item.sold,reason.empty(),reason});
    }
    return result;
}

std::string buy(AdventureSnapshot& p, Inventory& stock, std::size_t i) {
    auto reason=check(p,stock,i);
    if (!reason.empty()) return reason;
    auto& item=stock[i];
    auto& bag=item.type=="CARD"?p.masterDeck:item.type=="RELIC"?p.relicIds:p.potionIds;
    bag.push_back(item.id);
    p.gold-=item.price;
    item.sold=true;
    return {};
}
}
