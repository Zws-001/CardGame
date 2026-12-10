#include "ui/demo/DemoData.h"

namespace frontend::ui::demo {

const std::vector<CharacterData>& characters() {
    static const std::vector<CharacterData> data = {
        {
            "ironclad",
            "铁甲战士",
            "80 HP",
            "格挡与力量",
            "初始牌组偏向直接攻击和保留格挡。",
        },
        {
            "silent",
            "静默猎手",
            "70 HP",
            "中毒与抽牌",
            "利用中毒层数和快速循环击倒敌人。",
        },
    };
    return data;
}

const CharacterData& characterById(const std::string& characterId) {
    const auto& data = characters();
    for (const auto& character : data) {
        if (character.id == characterId) {
            return character;
        }
    }
    return data.front();
}

const std::vector<CardData>& battleCardsForCharacter(
    const std::string& characterId) {
    static const std::vector<CardData> ironcladCards = {
        {"demo-strike-1", "打击", "攻击", "造成 8 点伤害。", 1, true, true},
        {"demo-defend-1", "防御", "技能", "获得 5 点格挡。", 1, false, true},
        {"demo-bash", "痛击", "攻击", "造成 8 点伤害并施加剧烈状态。", 2, true, true},
        {"demo-strike-2", "打击", "攻击", "造成 8 点伤害。", 1, true, true},
        {"demo-pommel", "剑柄打击", "攻击", "造成 9 点伤害。", 2, true, true},
    };
    static const std::vector<CardData> silentCards = {
        {"silent-strike-1", "打击", "攻击", "造成 6 点伤害。", 1, true, true},
        {"silent-defend-1", "防御", "技能", "获得 5 点格挡。", 1, false, true},
        {"silent-neutralize", "中和", "攻击", "造成 3 点伤害并施加虚弱。", 0, true, true},
        {"silent-survivor", "生存者", "技能", "获得 8 点格挡。", 1, false, true},
        {"silent-catalyst", "催化剂", "技能", "使中毒层数翻倍。", 1, false, true},
    };
    return characterId == "silent" ? silentCards : ironcladCards;
}

const std::vector<RewardData>& rewards() {
    static const std::vector<RewardData> data = {
        {"铁斩波", "获得格挡，并造成等同于当前格挡的伤害。"},
        {"耸耸肩", "获得 8 点格挡，并抽 1 张牌。"},
        {"战意", "获得 2 点力量。"},
    };
    return data;
}

const std::vector<RoomMemberData>& roomMembers() {
    static const std::vector<RoomMemberData> data = {
        {"玩家1", "铁甲战士", true, true},
        {"玩家2", "静默猎手", true, false},
    };
    return data;
}

}  // namespace frontend::ui::demo
