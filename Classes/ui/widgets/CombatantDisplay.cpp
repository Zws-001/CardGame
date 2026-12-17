#include "ui/widgets/CombatantDisplay.h"

#include <algorithm>
#include "ui/AdventurePresentation.h"
#include "ui/CardPresentation.h"
#include "ui/EnemyMechanic.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

struct StatusIcon {
    EffectType type;
    const char* keyword;
    const char* artwork;
};

constexpr StatusIcon statusIcons[] = {
    {EffectType::Poison, "Poison", "poison"},
    {EffectType::Weak, "Weak", "weak"},
    {EffectType::Vulnerable, "Vulnerable", "vulnerable"},
    {EffectType::Strength, "Strength", "strength"},
    {EffectType::Dexterity, "Dexterity", "dexterity"},
};

}  // namespace

bool CombatantDisplay::init() {
    if (!Node::init()) return false;
    statusGroup_ = Node::create();
    statusGroup_->setPosition(Vec2(0.0f, -158.0f));
    addChild(statusGroup_, 3);

    nameShadow_ = makeLabel(
        "", 20.0f, Color4B(9, 13, 12, 225));
    nameShadow_->setPosition(Vec2(1.0f, -75.0f));
    addChild(nameShadow_, 2);
    name_ = makeLabel(
        "", 20.0f, Color4B(247, 236, 213, 255));
    name_->setPosition(Vec2(0.0f, -73.0f));
    addChild(name_, 3);

    healthLayer_ = DrawNode::create();
    addChild(healthLayer_, 2);
    health_ = makeLabel(
        "", 15.0f, Color4B(249, 237, 213, 255));
    health_->setPosition(Vec2(-8.0f, -103.0f));
    addChild(health_, 4);
    blockIcon_ = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork("intent_defend"),
        Size(20.0f, 20.0f));
    if (blockIcon_) {
        blockIcon_->setPosition(Vec2(62.0f, -129.0f));
        addChild(blockIcon_, 4);
    }
    block_ = makeLabel(
        "", 16.0f, Color4B(166, 218, 244, 255));
    block_->setPosition(Vec2(88.0f, -129.0f));
    addChild(block_, 4);

    tooltip_ = makePanel(Size(302, 102), Color4B(11, 20, 26, 246), Color4B(219, 179, 102, 255));
    tooltipText_ = makeLabel("", 15.f, Color4B(250, 235, 209, 255), Size(288, 94));
    tooltipText_->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    tooltip_->addChild(tooltipText_);
    tooltip_->setVisible(false);
    addChild(tooltip_, 8);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const Vec2 local = convertToNodeSpace(mouse->getLocationInView());
        const bool intent = intentGroup_ && !intentHelp_.empty() &&
            local.distanceSquared(intentGroup_->getPosition()) <= 29.f * 29.f;
        const auto hit = std::find_if(hoverRegions_.begin(), hoverRegions_.end(),
            [&](const HoverRegion& region) { return region.area.containsPoint(local); });
        tooltip_->setVisible(intent || hit != hoverRegions_.end());
        if (!tooltip_->isVisible()) return;
        tooltipText_->setString(intent ? intentHelp_ : hit->description);
        // Keep the tooltip clear of the hand, HUD and hovered icon.
        tooltip_->setPosition(0, intent ? 90.f : -31.f);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);
    return true;
}

void CombatantDisplay::setPortrait(const std::string& path, Size size, float y, float radius) {
    auto* shadow = DrawNode::create();
    shadow->setPositionY(-53.f);
    shadow->drawSolidCircle(Vec2::ZERO, radius, 0, 36, toColor4F(Color4B(9, 15, 14, 100)));
    shadow->setScaleY(.24f);
    addChild(shadow);
    portrait_ = AssetLibrary::createSprite(path, size);
    if (portrait_) {
        portrait_->setPosition(Vec2(0, y));
        addChild(portrait_, 1);
    }
}

CombatantDisplay* CombatantDisplay::createPlayer(const PlayerView& player, bool local) {
    auto* panel = create();
    if (!panel) return nullptr;
    panel->local_ = local;
    panel->setContentSize(Size(260, 340));
    panel->setPortrait(AssetLibrary::characterCombat(characterArtworkId(player.characterId)),
                       Size(230, 230), 47.f, 74.f);
    panel->statusGroup_->setPositionY(-166.f);
    panel->details_ = makeLabel("", 14.f, Color4B(211, 218, 203, 255), Size(236, 24));
    panel->details_->setPosition(Vec2(0, -205));
    panel->details_->setHorizontalAlignment(TextHAlignment::CENTER);
    panel->addChild(panel->details_, 3);
    panel->refresh(player);
    return panel;
}

CombatantDisplay* CombatantDisplay::createEnemy(const EnemyView& enemy, bool boss) {
    auto* panel = create();
    if (!panel) return nullptr;
    panel->setContentSize(Size(250, 350));
    panel->mechanic_ = phaseMechanic(enemy.definitionId);
    panel->setCascadeColorEnabled(true);
    panel->setCascadeOpacityEnabled(true);
    panel->setPortrait(AssetLibrary::monsterArtwork(enemy.definitionId),
                       boss ? Size(244, 244) : Size(218, 218), boss ? 53.f : 42.f, boss ? 98.f : 77.f);
    const auto& id = enemy.definitionId;
    if (panel->portrait_ && (id == "drone-yard-101" || id == "drone-yard-102" || id == "vault-warden-102")) {
        const float duration = enemy.id % 2 ? 1.2f : .95f;
        panel->portrait_->runAction(RepeatForever::create(Sequence::create(
            EaseSineInOut::create(MoveBy::create(duration, Vec2(0, 9))),
            EaseSineInOut::create(MoveBy::create(duration, Vec2(0, -9))), nullptr)));
    }
    panel->intentGroup_ = Node::create();
    panel->intentGroup_->setPosition(Vec2(0, boss ? 209.f : 185.f));
    panel->addChild(panel->intentGroup_, 3);
    panel->refresh(enemy);
    return panel;
}

void CombatantDisplay::setHandCount(std::size_t count) {
    details_->setString("手牌 " + std::to_string(count) + (local_ ? "/10" : ""));
}

void CombatantDisplay::refresh(const PlayerView& player) {
    if (portrait_) {
        portrait_->setColor(player.turnEnded ? Color3B(140, 140, 140) : Color3B::WHITE);
        portrait_->setOpacity(player.turnEnded ? 175 : 255);
    }
    std::string name = player.nickname;
    if (local_) name = characterArtworkId(player.characterId) == "silent" ? "你 · 静默猎手" : "你 · 铁甲战士";
    if (player.turnEnded) name += " · 已结束";
    // Local counts follow the interactive hand, never a delayed animation batch.
    if (!local_) setHandCount(player.handCount);
    refreshStats(name, player.hp, player.maxHp, player.block, player.statuses);
}

void CombatantDisplay::refresh(const EnemyView& enemy) {
    refreshStats(enemy.name, enemy.hp, enemy.maxHp, enemy.block, enemy.statuses);
    refreshIntent(enemy.intent);
}

void CombatantDisplay::refreshIntent(const std::optional<IntentView>& intent) {
    intentGroup_->removeAllChildren();
    intentHelp_.clear();
    tooltip_->setVisible(false);
    if (intent) showIntent(*intent);
}

void CombatantDisplay::refreshStats(const std::string& name, int hp, int maxHp, int block,
                                    const std::map<EffectType, int>& statuses) {
    name_->setString(name);
    nameShadow_->setString(name);
    maxHp_ = maxHp;
    const bool changed = statuses_ != statuses;
    if (changed) statuses_ = statuses;
    refreshVitals(hp, block, changed);
}

void CombatantDisplay::applyStatusEvent(const BattleEvent& event) {
    for (const auto& spec : statusIcons) {
        if (event.statusId != spec.artwork) continue;
        const int stacks = event.type == "STATUS_APPLIED" ? event.totalStacks : event.newValue;
        if (stacks > 0) statuses_[spec.type] = stacks;
        else statuses_.erase(spec.type);
        refreshStatuses();
        return;
    }
}

void CombatantDisplay::refreshStatuses() {
    tooltip_->setVisible(false);
    hoverRegions_.clear();
    statusGroup_->removeAllChildren();
    float x = 0;
    if (mechanic_ && hp_ > 0) {
        const char* id = mechanic_->definitionId == "signal-tower-101" ? "signal_guard" : "furnace_guard";
        if (auto* badge = AssetLibrary::createSprite(AssetLibrary::statusArtwork(id), Size(32, 32))) {
            statusGroup_->addChild(badge);
            if (hp_ <= mechanic_->phaseThreshold) badge->setOpacity(155);
            hoverRegions_.push_back({Rect(-17, statusGroup_->getPositionY() - 17, 34, 34),
                                     phaseHelp(*mechanic_, hp_)});
            x += 34;
        }
    }
    for (const auto& spec : statusIcons) {
        auto found = statuses_.find(spec.type);
        if (found == statuses_.end() || found->second <= 0) continue;
        auto* icon = AssetLibrary::createSprite(AssetLibrary::statusArtwork(spec.artwork), Size(29, 29));
        if (!icon) continue;
        icon->setPositionX(x);
        statusGroup_->addChild(icon);
        const auto stacks = std::to_string(found->second);
        auto* count = makeLabel(stacks, 13.f, Color4B(247, 234, 206, 255));
        count->enableOutline(Color4B(8, 11, 10, 230), 2.f);
        count->setPosition(Vec2(x + 10, -9));
        statusGroup_->addChild(count, 4);
        const auto keyword = keywordInfo(spec.keyword);
        hoverRegions_.push_back({Rect(x - 17, statusGroup_->getPositionY() - 17, 34, 34),
            keyword.name + "（" + stacks + "层）：" + keyword.description});
        x += 34;
    }
    const float start = x > 0 ? (34 - x) / 2 : 0;
    statusGroup_->setPositionX(start);
    for (auto& region : hoverRegions_) region.area.origin.x += start;
}

void CombatantDisplay::refreshVitals(int hp, int block, bool statusesChanged) {
    const bool badgeChanged = mechanic_ && (hp_ == 0 || hp == 0 ||
        (hp_ <= mechanic_->phaseThreshold) != (hp <= mechanic_->phaseThreshold));
    hp_ = hp;
    displayedBlock_ = block;
    if (statusesChanged || badgeChanged) refreshStatuses();
    if (intentGroup_ && portrait_) {
        portrait_->setColor(hp <= 0 ? Color3B(105, 105, 105) : Color3B::WHITE);
        portrait_->setOpacity(hp <= 0 ? 105 : 255);
    }
    health_->setString(std::to_string(hp) + " / " + std::to_string(maxHp_));
    block_->setString(block > 0 ? std::to_string(block) : "");
    if (blockIcon_) blockIcon_->setVisible(block > 0);
    healthLayer_->clear();
    const float width = details_ ? 210.f : 204.f;
    const Vec2 left(-width / 2, -113), right(width / 2, -90);
    const auto endX = [&](int value) {
        return left.x + width * std::clamp(static_cast<float>(value) / std::max(maxHp_, 1), 0.f, 1.f);
    };
    healthLayer_->drawSolidRect(left, right, toColor4F(Color4B(43, 27, 24, 255)));
    healthLayer_->drawSolidRect(left, Vec2(endX(hp), right.y), toColor4F(Color4B(193, 54, 47, 255)));
    if (block > 0) {
        healthLayer_->drawSolidRect(Vec2(endX(hp), left.y), Vec2(endX(hp + block), right.y),
                                    toColor4F(Color4B(71, 148, 196, 255)));
    }
    healthLayer_->drawRect(left, right, toColor4F(Color4B(228, 197, 132, 225)));
}

void CombatantDisplay::showIntent(const IntentView& intent) {
    std::string iconId = "intent_unknown", value, help = intent.description;
    if (intent.type == "ATTACK") {
        iconId = intent.hitCount == 2 ? "intent_attack_2" : "intent_attack_1";
        value = std::to_string(intent.damage);
        help = "攻击：造成 " + value + " 点伤害";
        if (intent.hitCount > 1) {
            value += "×" + std::to_string(intent.hitCount);
            help = "多段攻击：每次造成 " + std::to_string(intent.damage) +
                   " 点伤害，共 " + std::to_string(intent.hitCount) + " 次";
        }
    } else if (intent.type == "BLOCK" || intent.block > 0) {
        iconId = "intent_defend";
        value = std::to_string(intent.block > 0 ? intent.block : intent.damage);
        help = "防御：准备获得格挡";
    } else if (intent.type == "BUFF" || intent.type == "DEBUFF") {
        const bool buff = intent.type == "BUFF";
        iconId = buff ? "intent_buff" : "intent_debuff";
        // Network snapshots omit the structured effect list.
        const auto amount = intent.effects.empty() ? (buff ? 2 : 1) : intent.effects.front().amount;
        value = std::to_string(amount);
        help = buff ? "强化：自身获得 " + value + " 层力量" : "削弱：对目标施加 " + value + " 层虚弱";
    }
    auto* glow = DrawNode::create();
    glow->drawSolidCircle(Vec2::ZERO, 25, 0, 28, toColor4F(Color4B(10, 16, 16, 100)));
    intentGroup_->addChild(glow);
    auto* icon = AssetLibrary::createSprite(AssetLibrary::uiArtwork(iconId), Size(43, 43));
    if (icon) intentGroup_->addChild(icon);
    if (!value.empty()) {
        auto* label = makeLabel(value, 18.f, Color4B(250, 234, 205, 255));
        label->enableOutline(Color4B(8, 11, 11, 220), 2.f);
        label->setPosition(Vec2(16, -13));
        intentGroup_->addChild(label, 5);
    }
    intentHelp_ = help;
}

}  // namespace frontend::ui
