#include "ui/widgets/CombatantDisplay.h"

#include <algorithm>
#include <cmath>
#include "ui/AdventurePresentation.h"
#include "ui/CardPresentation.h"
#include "ui/EnemyMechanic.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

void transient(Node* parent, Node* node, int layer, float delay, FiniteTimeAction* effect) {
    node->setVisible(delay == 0.f);
    parent->addChild(node, layer);
    node->runAction(Sequence::create(DelayTime::create(delay), Show::create(), effect,
                                     RemoveSelf::create(), nullptr));
}

void showFloatingText(
    Node* scene,
    const Vec2& position,
    const std::string& text,
    const Color4B& color, float delay = 0.f) {
    auto label = makeLabel(text, 28.0f, color);
    label->enableOutline(Color4B(9, 16, 23, 230), 2);
    label->setPosition(position);
    transient(scene, label, 9, delay, Spawn::create(
        MoveBy::create(.46f, Vec2(0, 86)), FadeOut::create(.46f), nullptr));
}

constexpr float debuffTravel = .20f;

void launchDebuff(Node* scene, const Vec2& from, const Vec2& to) {
    const Color4F violet(.76f, .46f, 1.f, .94f);
    for (int i = 0; i < 6; ++i) {
        auto* mote = DrawNode::create();
        mote->drawSolidCircle(Vec2::ZERO, 10.f - i, 0, 16, violet);
        mote->drawSolidCircle(Vec2::ZERO, 5.f - i * .6f, 0, 12, Color4F::WHITE);
        mote->setPosition(from);
        transient(scene, mote, 7, i * .012f, JumpTo::create(debuffTravel, to, 65.f, 1));
    }
}

void showStatusPulse(Node* scene, const Vec2& position, const std::string& artwork, bool hostile = false) {
    const auto tint = hostile ? Color4F(.76f, .46f, 1.f, .94f) : Color4F(.46f, 1.f, .74f, .95f);
    const float delay = hostile ? debuffTravel : 0.f;
    auto* wave = DrawNode::create();
    wave->drawCircle(Vec2::ZERO, 67, 0, 48, false, tint);
    for (int i = 0; i < 8; ++i) {
        const float angle = CC_DEGREES_TO_RADIANS(i * 45.f);
        const Vec2 direction(std::cos(angle), std::sin(angle));
        if (hostile) {
            wave->drawSegment(direction * 52, direction * 78, 2.5f, tint);
        } else {
            const auto p = direction * 55;
            wave->drawSegment(p - Vec2(6, 0), p + Vec2(6, 0), 2, Color4F::YELLOW);
            wave->drawSegment(p - Vec2(0, 6), p + Vec2(0, 6), 2, Color4F::YELLOW);
        }
    }
    wave->setPosition(position);
    wave->setScale(.35f);
    transient(scene, wave, 7, delay, Spawn::create(
        ScaleTo::create(.27f, 1.5f), FadeOut::create(.27f), nullptr));
    auto* icon = AssetLibrary::createSprite(artwork, Size(58, 58));
    if (!icon) return;
    icon->setPosition(position);
    transient(scene, icon, 8, delay, Sequence::create(
        ScaleBy::create(.1f, 1.22f),
        Spawn::create(MoveBy::create(.24f, Vec2(0, hostile ? -38 : 38)), FadeOut::create(.24f), nullptr),
        nullptr));
}

}  // namespace

bool CombatantDisplay::init() {
    if (!Node::init()) return false;
    statusGroup_ = Node::create();
    statusGroup_->setPosition(Vec2(0.0f, -158.0f));
    addChild(statusGroup_, 3);

    nameShadow_ = addLabel(this, "", 20, Vec2(1, -75), Color4B(9, 13, 12, 225));
    name_ = addLabel(this, "", 20, Vec2(0, -73), Color4B(247, 236, 213, 255), Size::ZERO, 3);
    healthLayer_ = DrawNode::create();
    addChild(healthLayer_, 2);
    health_ = addLabel(this, "", 15, Vec2(-8, -103), Color4B(249, 237, 213, 255), Size::ZERO, 4);
    blockIcon_ = addSprite(this, AssetLibrary::uiArtwork("intent_defend"), Size(20, 20), Vec2(62, -129), 4);
    block_ = addLabel(this, "", 16, Vec2(88, -129), Color4B(166, 218, 244, 255), Size::ZERO, 4);

    tooltip_ = makePanel(Size(302, 102), Color4B(11, 20, 26, 246), Color4B(219, 179, 102, 255));
    tooltipText_ = addCenteredLabel(tooltip_, "", 15, Vec2::ZERO, Color4B(250, 235, 209, 255), Size(288, 94), 0);
    tooltip_->setVisible(false);
    addChild(tooltip_, 8);

    const auto describe = [this](Vec2 world, bool show) {
        const Vec2 local = convertToNodeSpace(world);
        const bool intent = intentGroup_ && !intentHelp_.empty() &&
            local.distanceSquared(intentGroup_->getPosition()) <= 29.f * 29.f;
        const auto hit = std::find_if(hoverRegions_.begin(), hoverRegions_.end(),
            [&](const HoverRegion& region) { return region.area.containsPoint(local); });
        const bool inside = intent || hit != hoverRegions_.end();
        tooltip_->setVisible(show && inside);
        if (!tooltip_->isVisible()) return inside;
        tooltipText_->setString(intent ? intentHelp_ : hit->description);
        // Keep the tooltip clear of the hand, HUD and hovered icon.
        tooltip_->setPosition(0, intent ? 90.f : -31.f);
        return true;
    };
    auto* mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [describe](Event* event) {
        describe(static_cast<EventMouse*>(event)->getLocationInView(), true);
    };
    if (touchLayout) {
        auto* touch = EventListenerTouchOneByOne::create();
        touch->setSwallowTouches(true);
        touch->onTouchBegan = [describe](Touch* t, Event*) { return describe(t->getLocation(), false); };
        touch->onTouchEnded = [](Touch*, Event*) {};
        enableHold(this, touch, describe);
        _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, this);
    }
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
    portrait_ = addSprite(this, path, size, Vec2(0, y), 1);
}

CombatantDisplay* CombatantDisplay::createPlayer(const PlayerView& player, bool local) {
    auto* panel = create();
    if (!panel) return nullptr;
    panel->local_ = local;
    panel->setCascadeColorEnabled(true);
    panel->setContentSize(Size(260, 340));
    panel->setPortrait(AssetLibrary::characterCombat(characterArtworkId(player.characterId)),
                       Size(230, 230), 47.f, 74.f);
    panel->statusGroup_->setPositionY(-166.f);
    panel->details_ = addCenteredLabel(panel, "", 14, Vec2(0, -205), Color4B(211, 218, 203, 255),
                                       Size(236, 24), 3, TextVAlignment::TOP);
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
    details_->setString("手牌 " + std::to_string(count) + (local_ ? "/" + std::to_string(BattleEngine::HandLimit) : ""));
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

std::string CombatantDisplay::applyStatusEvent(const BattleEvent& event) {
    for (const auto& spec : statusIcons) {
        if (event.statusId != spec.artwork) continue;
        const int stacks = event.type == "STATUS_APPLIED" ? event.totalStacks : event.newValue;
        if (stacks > 0) statuses_[spec.type] = stacks;
        else statuses_.erase(spec.type);
        refreshStatuses();
        return keywordInfo(spec.keyword).name;
    }
    return event.statusId;
}

void CombatantDisplay::setTargeted(bool targeted) {
    if (targeted && !highlight_) {
        highlight_ = DrawNode::create();
        addChild(highlight_, 4);
        auto* glow = DrawNode::create();
        glow->drawSolidCircle(Vec2::ZERO, 112.f, 0, 32, toColor4F(Color4B(206, 166, 83, 46)));
        glow->setPositionY(-62);
        glow->setScaleY(18.f / 112.f);
        highlight_->addChild(glow);
        const auto color = toColor4F(Color4B(232, 190, 98, 235));
        for (float side : {-1.f, 1.f}) {
            const Vec2 corner(116 * side, -5);
            highlight_->drawLine(corner, Vec2(116 * side, -32), color);
            highlight_->drawLine(corner, Vec2(89 * side, -5), color);
        }
    }
    if (highlight_) highlight_->setVisible(targeted);
}

void CombatantDisplay::playEvent(const BattleEvent& event, CombatantDisplay* source) {
    auto* scene = getParent();
    const Vec2 position = getPosition();
    const bool targetEnemy = intentGroup_ != nullptr;
    auto* sourceEnemy = source && source->intentGroup_ ? source : nullptr;
    if (event.type == "DAMAGE_DEALT") {
        std::string text;
        Color4B color = danger();
        if (event.damageType == "POISON") {
            text = "中毒 -" + std::to_string(event.hpDamage);
            color = Color4B(128, 207, 70, 255);
        } else {
            text = "-" + std::to_string(event.hpDamage) + " HP";
            if (event.blockedDamage > 0) {
                text = "格挡 " +
                       std::to_string(event.blockedDamage) +
                       " · " + text;
            }
        }
        showFloatingText(scene, position + Vec2(0, 42), text, color);
        if (sourceEnemy && event.damageType != "POISON") {
            sourceEnemy->stopAllActions();
            sourceEnemy->runAction(Sequence::create(MoveBy::create(.12f, Vec2(-26, -3)),
                                                    MoveBy::create(.16f, Vec2(26, 3)), nullptr));
        }
        if (targetEnemy) {
            auto* slash = DrawNode::create();
            slash->drawLine(Vec2(-50, 55), Vec2(50, -55), toColor4F(danger()));
            slash->drawLine(Vec2(-38, 62), Vec2(62, -42), toColor4F(accent()));
            slash->setPosition(position);
            transient(scene, slash, 7, 0, FadeOut::create(.22f));
        } else {
            stopAllActions();
            runAction(Sequence::create(TintTo::create(.07f, 255, 105, 86),
                                       TintTo::create(.12f, 255, 255, 255), nullptr));
        }
        const float dx = targetEnemy ? 12.f : 13.f;
        runAction(Sequence::create(MoveBy::create(.04f, Vec2(dx, 0)),
            MoveBy::create(.04f, Vec2(-2 * dx, 0)), MoveBy::create(.04f, Vec2(dx, 0)), nullptr));
        refreshVitals(event.newHp, event.newBlock);
        return;
    }

    if (event.type == "STATUS_APPLIED" || event.type == "STATUS_CHANGED" ||
        event.type == "STATUS_REMOVED") {
        const auto name = applyStatusEvent(event);
        const bool applied = event.type == "STATUS_APPLIED";
        const bool hostile = applied && sourceEnemy && !targetEnemy;
        const bool buff = applied && event.actor == event.target;
        if (hostile || buff) {
            const Vec2 impact = position + Vec2(0, 35);
            if (hostile) launchDebuff(scene, sourceEnemy->getPosition() + Vec2(0, 52), impact);
            auto artwork = AssetLibrary::statusArtwork(event.statusId);
            if (artwork.empty()) artwork = AssetLibrary::uiArtwork(hostile ? "intent_debuff" : "intent_buff");
            showStatusPulse(scene, impact, artwork, hostile);
        }
        const int change = applied ? event.amount : event.newValue - event.oldValue;
        if (change || event.type == "STATUS_REMOVED") {
            const auto value = event.type == "STATUS_REMOVED" ? std::string(" 消失") :
                (change > 0 ? " +" : " ") + std::to_string(change);
            showFloatingText(scene, position + Vec2(0, (hostile || buff) ? 96.f : 58.f),
                name + value,
                hostile ? Color4B(232, 179, 255, 255) : change > 0 ?
                    Color4B(236, 199, 96, 255) : Color4B(189, 186, 172, 255),
                hostile ? debuffTravel : 0.f);
        }
        return;
    }
    if (event.type == "BLOCK_REMOVED") {
        refreshBlock(event.newBlock);
        return;
    }
    if (event.type == "BLOCK_GAINED" || event.type == "HP_HEALED") {
        const bool heal = event.type == "HP_HEALED";
        if (heal) refreshHealth(event.newHp);
        else refreshBlock(event.newBlock);
        showStatusPulse(scene, position + Vec2(0, 35),
                        AssetLibrary::uiArtwork(heal ? "intent_heal" : "intent_defend"));
        showFloatingText(scene, position + Vec2(0, 96), "+" + std::to_string(event.amount) + (heal ? " HP" : " 格挡"),
                         heal ? Color4B(91, 195, 111, 255) : Color4B(92, 177, 220, 255));
        return;
    }
    if (event.type != "ENTITY_DIED" || !targetEnemy || deathAnimated_) return;
    deathAnimated_ = true;
    setTargeted(false);
    auto* burst = DrawNode::create();
    for (int i = 0; i < 12; ++i) {
        const auto angle = CC_DEGREES_TO_RADIANS(i * 30.f);
        const Vec2 direction(std::cos(angle), std::sin(angle));
        burst->drawLine(direction * (25 + i % 3 * 7), direction * (54 + i % 4 * 9),
                        toColor4F(i % 2 ? danger() : accent()));
    }
    burst->setPosition(position + Vec2(0, 15));
    transient(scene, burst, 8, 0, Spawn::create(ScaleTo::create(.38f, 1.8f),
        FadeOut::create(.38f), RotateBy::create(.38f, 36.f), nullptr));
    stopAllActions();
    setVisible(true);
    setOpacity(255);
    setColor(Color3B::WHITE);
    runAction(Sequence::create(Spawn::create(MoveBy::create(.42f, Vec2(0, -20)),
        ScaleTo::create(.42f, .84f), FadeOut::create(.42f), nullptr), Hide::create(), nullptr));
    showFloatingText(scene, position + Vec2(0, -38), "击败", accent());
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
        if (!intent.effects.empty()) {
            const auto& effect = intent.effects.front();
            value = std::to_string(effect.amount);
            const auto it = std::find_if(std::begin(statusIcons), std::end(statusIcons),
                [&](const auto& spec) { return spec.type == effect.type; });
            if (it != std::end(statusIcons))
                help = (buff ? "强化：自身获得 " : "削弱：对目标施加 ") + value +
                       " 层" + keywordInfo(it->keyword).name;
        }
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
