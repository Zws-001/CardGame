#pragma once

#include "common/BattleContracts.h"

struct FrontendBattleSample {
    BattleSnapshot snapshot;
    std::vector<BattleEvent> events;
    Revision revision;
    std::uint64_t lastEventId;
};

BattleConfig makeFrontendBattleConfig();
FrontendBattleSample makeFrontendBattleSample();
