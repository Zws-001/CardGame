#pragma once

#include <string>

#include "core/GameplayData.h"

namespace frontend::ui {

struct RelicPresentationData {
    std::string id;
    std::string name;
    std::string description;
    std::string iconId;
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
    if (id == "recovery_patch") {
        data.name = "修复补丁";
        data.description =
            "每击败一名敌人，回复 4 点生命；升级后回复 7 点。";
        data.iconId = "blood_vial";
    } else if (id == "field_kit") {
        data.name = "现场工具包";
        data.description =
            "战斗开始时获得 1 点力量；升级后获得 2 点。";
        data.iconId = "bag_of_preparation";
    } else if (id == "spare_pouch") {
        data.name = "备用袋";
        data.description =
            "每场战斗第一回合额外抽 1 张牌；升级后额外抽 2 张。";
        data.iconId = "bag_of_preparation";
    } else if (id == "shock_lining") {
        data.name = "缓冲内衬";
        data.description =
            "每场战斗第一回合获得 6 点格挡；升级后获得 10 点。";
        data.iconId = "orichalcum";
    } else if (id == "reserve_cell") {
        data.name = "备用电池";
        data.description =
            "每场战斗第一回合获得 1 点额外能量；升级后获得 2 点。";
        data.iconId = "lantern";
    } else if (id == "precision_badge") {
        data.name = "精密徽章";
        data.description =
            "每打出第 3 张攻击牌获得 1 点敏捷；升级后获得 2 点。";
        data.iconId = "kunai";
    } else if (id == "reinforced_brace") {
        data.name = "加固支架";
        data.description =
            "每打出第 3 张攻击牌获得 4 点格挡；升级后获得 6 点。";
        data.iconId = "vajra";
    } else if (id == "momentum_coil") {
        data.name = "动量线圈";
        data.description =
            "每打出第 3 张攻击牌获得 1 点力量；升级后获得 2 点。";
        data.iconId = "ornamental_fan";
    } else if (id == "reserve_plating") {
        data.name = "备用装甲";
        data.description =
            "每回合结束时获得 3 点格挡；升级后获得 4 点。";
        data.iconId = "orichalcum";
    } else if (id == "anchor") {
        data.name = "锚";
        data.description = "战斗开始时获得 10 点格挡。";
        data.iconId = "anchor";
    } else if (id == "lantern") {
        data.name = "灯笼";
        data.description =
            "每场战斗第一回合获得 1 点额外能量。";
        data.iconId = "lantern";
    } else if (id == "ring_of_the_snake") {
        data.name = "蛇之戒指";
        data.description =
            "每场战斗第一回合额外抽 2 张牌。";
        data.iconId = "ring_of_the_snake";
    } else if (id == "burning_blood") {
        data.name = "燃烧之血";
        data.description =
            "每场战斗结束后回复 6 点生命。";
        data.iconId = "burning_blood";
    }

    if (definition != gameplayData().relics.end()) {
        data.name = definition->second.name;
        data.description = definition->second.description;
        if (data.iconId.empty()) {
            data.iconId = id;
        }
    }

    if (!rawId.empty() && rawId.back() == '+') {
        data.name += "+";
        data.description += "（已升级）";
    }
    return data;
}

inline std::string relicDisplayName(const std::string& id) {
    return relicPresentation(id).name;
}

}  // namespace frontend::ui
