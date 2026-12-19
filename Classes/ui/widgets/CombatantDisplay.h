#pragma once

#include "cocos2d.h"
#include "common/BattleContracts.h"

namespace frontend::ui {

class CombatantDisplay final : public cocos2d::Node {
public:
    static CombatantDisplay* createPlayer(const PlayerView& player, bool local);
    static CombatantDisplay* createEnemy(const EnemyView& enemy, bool boss);
    void refresh(const PlayerView& player);
    void refresh(const EnemyView& enemy);
    void refreshIntent(const std::optional<IntentView>& intent);
    void setTargeted(bool targeted);
    void playEvent(const BattleEvent& event, CombatantDisplay* source);
    void refreshVitals(int hp, int block, bool statusesChanged = false);
    void refreshBlock(int block) { refreshVitals(hp_, block); }
    void refreshHealth(int hp) { refreshVitals(hp, displayedBlock_); }
    void setHandCount(std::size_t count);

private:
    CREATE_FUNC(CombatantDisplay);
    bool init() override;
    void setPortrait(const std::string& path, cocos2d::Size size, float y, float radius);
    void refreshStats(const std::string& name, int hp, int maxHp, int block,
                      const std::map<EffectType, int>& statuses);
    void showIntent(const IntentView& intent);
    void refreshStatuses();
    std::string applyStatusEvent(const BattleEvent& event);
    cocos2d::DrawNode* highlight_ = nullptr;
    bool deathAnimated_ = false;

    struct HoverRegion {
        cocos2d::Rect area;
        std::string description;
    };
    std::vector<HoverRegion> hoverRegions_;
    std::map<EffectType, int> statuses_;
    const EnemyConfig* mechanic_ = nullptr;
    std::string intentHelp_;
    int hp_ = 0;
    int displayedBlock_ = 0;
    int maxHp_ = 0;
    bool local_ = false;
    cocos2d::Sprite* portrait_ = nullptr;
    cocos2d::Node* intentGroup_ = nullptr;
    cocos2d::Node* statusGroup_ = nullptr;
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* nameShadow_ = nullptr;
    cocos2d::Label* health_ = nullptr;
    cocos2d::Sprite* blockIcon_ = nullptr;
    cocos2d::Label* block_ = nullptr;
    cocos2d::Label* details_ = nullptr;
    cocos2d::Node* tooltip_ = nullptr;
    cocos2d::Label* tooltipText_ = nullptr;
    cocos2d::DrawNode* healthLayer_ = nullptr;
};

}  // namespace frontend::ui
