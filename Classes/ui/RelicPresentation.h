#pragma once

#include <string>

#include "core/GameplayData.h"

namespace frontend::ui {

struct RelicPresentationData {
    std::string id;
    std::string name;
    std::string description;
    std::string classification;
};

inline RelicPresentationData relicPresentation(
    const std::string& rawId) {
    RelicPresentationData data;
    data.id = rawId;
    data.name = rawId;
    data.classification = "精英遗物";
    data.description = "效果由 Core 维护。";

    std::string id = rawId;
    if (!id.empty() && id.back() == '+') {
        id.pop_back();
    }

    const auto definition = gameplayData().relics.find(id);
    if (definition != gameplayData().relics.end()) {
        data.name = definition->second.name;
        data.description = definition->second.description;
    } else if (id == "anchor") {
        data.name = "锚";
        data.description = "战斗开始时获得 10 点格挡。";
    } else if (id == "lantern") {
        data.name = "灯笼";
        data.description =
            "每场战斗第一回合获得 1 点额外能量。";
    } else if (id == "ring_of_the_snake") {
        data.name = "蛇之戒指";
        data.description =
            "每场战斗第一回合额外抽 2 张牌。";
    } else if (id == "burning_blood") {
        data.name = "燃烧之血";
        data.description =
            "每场战斗结束后回复 6 点生命。";
    }

    if (!rawId.empty() && rawId.back() == '+') {
        data.name += "+";
        data.description += "（已升级）";
    }
    return data;
}

}  // namespace frontend::ui
