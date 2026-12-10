#pragma once

#include <string>

#include "ui/demo/MultiplayerMapSession.h"

namespace frontend::ui {

struct BattleRoomPresentation {
    std::string assetId;
    std::string displayName;
};

inline BattleRoomPresentation battleRoomPresentation(
    demo::MapNodeType type) {
    using demo::MapNodeType;
    switch (type) {
        case MapNodeType::Elite:
            return {"map_elite", "精英"};
        case MapNodeType::Shop:
            return {"map_shop", "商店"};
        case MapNodeType::Rest:
            return {"map_rest", "营火"};
        case MapNodeType::Treasure:
            return {"map_chest", "宝箱"};
        case MapNodeType::Unknown:
            return {"map_unknown", "未知事件"};
        case MapNodeType::Boss:
            return {"map_chest_boss", "Boss"};
        case MapNodeType::Battle:
        case MapNodeType::Start:
            return {"map_monster", "普通战斗"};
    }
    return {"map_unknown", "未知事件"};
}

}  // namespace frontend::ui
