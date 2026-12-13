#pragma once
#include "core/AdventureController.h"

namespace ShopSystem {
using Inventory = std::vector<ShopItem>;
Inventory generate(std::uint32_t seed, int node, const AdventureSnapshot&, const AdventureSnapshot* partner = nullptr);
std::string check(const AdventureSnapshot&, const Inventory&, std::size_t);
ShopView view(const AdventureSnapshot&, const Inventory&, std::string id, Revision);
// Only used on staged copies. Publish after every participant succeeds.
std::string buy(AdventureSnapshot&, Inventory&, std::size_t);
}
