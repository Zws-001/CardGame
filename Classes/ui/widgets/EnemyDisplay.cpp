#include "ui/widgets/EnemyDisplay.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

struct IntentSpec {
    std::string iconId;
    std::string value;
    std::string description;
};

struct StatusSpec {
    std::string iconId;
    int stacks = 0;
    std::string description;
};

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> result;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find(separator, start);
        const std::string item =
            text.substr(
                start,
                end == std::string::npos ? std::string::npos : end - start);
        if (!item.empty()) {
            result.push_back(item);
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return result;
}

std::string firstNumber(const std::string& text) {
    std::string result;
    for (char character : text) {
        if (std::isdigit(static_cast<unsigned char>(character))) {
            result.push_back(character);
        } else if (!result.empty()) {
            break;
        }
    }
    return result;
}

std::string attackCount(const std::string& text) {
    const std::size_t marker = text.find("×");
    return marker == std::string::npos
               ? ""
               : firstNumber(text.substr(marker + std::string("×").size()));
}

IntentSpec parseIntent(const std::string& text) {
    if (text.find("攻击") != std::string::npos) {
        const std::string damage = firstNumber(text);
        const std::string count = attackCount(text);
        if (!count.empty() && count != "1") {
            return {
                count == "2" ? "intent_attack_2" : "intent_attack_1",
                damage + "×" + count,
                "多段攻击：每次造成 " + damage + " 点伤害，共 " +
                    count + " 次",
            };
        }
        return {
            "intent_attack_1",
            damage,
            "攻击：造成 " + damage + " 点伤害",
        };
    }
    if (text.find("防") != std::string::npos) {
        return {"intent_defend", firstNumber(text), "防御：准备获得格挡"};
    }
    if (text.find("治疗") != std::string::npos ||
        text.find("回复") != std::string::npos) {
        return {"intent_heal", firstNumber(text), "治疗：恢复生命"};
    }
    if (text.find("召唤") != std::string::npos) {
        return {"intent_summon", "", "召唤：准备生成新的敌人"};
    }
    if (text.find("强") != std::string::npos ||
        text.find("增") != std::string::npos) {
        return {"intent_buff", firstNumber(text), "强化：获得增益效果"};
    }
    if (text.find("弱") != std::string::npos ||
        text.find("减") != std::string::npos) {
        return {"intent_debuff", firstNumber(text), "削弱：施加负面效果"};
    }
    if (text.find("状态") != std::string::npos ||
        text.find("牌") != std::string::npos) {
        return {"intent_status_card", "", "特殊行动：影响卡牌或状态"};
    }
    return {"intent_unknown", "", "特殊行动"};
}

std::string statusIconId(const std::string& name) {
    if (name == "中毒") {
        return "poison";
    }
    if (name == "虚弱") {
        return "weak";
    }
    if (name == "易伤") {
        return "vulnerable";
    }
    if (name == "力量") {
        return "strength";
    }
    if (name == "人工制品") {
        return "artifact";
    }
    if (name == "脆弱") {
        return "frail";
    }
    if (name == "敏捷") {
        return "dexterity";
    }
    return "unknown";
}

std::string statusHelp(const std::string& name, int stacks) {
    std::string effect;
    if (name == "中毒") {
        effect = "回合开始失去等同层数的生命";
    } else if (name == "虚弱") {
        effect = "造成的攻击伤害降低 25%";
    } else if (name == "易伤") {
        effect = "受到的攻击伤害增加 50%";
    } else if (name == "力量") {
        effect = "攻击伤害提高等同层数";
    } else if (name == "人工制品") {
        effect = "抵消下一次负面状态";
    } else if (name == "脆弱") {
        effect = "获得的格挡降低 25%";
    } else if (name == "敏捷") {
        effect = "获得的格挡提高等同层数";
    } else {
        effect = "持续效果";
    }
    return name + "（" + std::to_string(stacks) + "层）：" + effect;
}

std::vector<StatusSpec> parseStatuses(const std::string& text) {
    std::vector<StatusSpec> result;
    if (text.empty() || text == "无" || text == "状态：无" ||
        text == "死亡") {
        return result;
    }
    for (const auto& token : split(text, ';')) {
        const std::size_t separator = token.find(':');
        if (separator == std::string::npos) {
            continue;
        }
        const std::string name = token.substr(0, separator);
        const int stacks = std::max(
            0, std::atoi(token.c_str() + separator + 1));
        if (stacks <= 0) {
            continue;
        }
        result.push_back({
            statusIconId(name),
            stacks,
            statusHelp(name, stacks),
        });
    }
    return result;
}

}  // namespace

EnemyDisplay* EnemyDisplay::create(const EnemyDisplayData& data) {
    auto display = new (std::nothrow) EnemyDisplay();
    if (display && display->initWithData(data)) {
        display->autorelease();
        return display;
    }
    delete display;
    return nullptr;
}

bool EnemyDisplay::initWithData(const EnemyDisplayData& data) {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(250.0f, 350.0f));
    setCascadeColorEnabled(true);
    setCascadeOpacityEnabled(true);

    auto shadow = DrawNode::create();
    shadow->drawSolidCircle(
        Vec2(0.0f, -65.0f),
        data.boss ? 98.0f : 77.0f,
        0.0f,
        36,
        toColor4F(Color4B(9, 15, 14, 100)));
    shadow->setScaleY(0.24f);
    addChild(shadow, 0);

    portrait_ = AssetLibrary::createSprite(
        AssetLibrary::monsterArtwork(data.monsterId),
        data.boss ? Size(292.0f, 262.0f) : Size(220.0f, 210.0f));
    if (portrait_) {
        portrait_->setPosition(Vec2(0.0f, 42.0f));
        addChild(portrait_, 1);
    }

    intentGroup_ = Node::create();
    intentGroup_->setPosition(Vec2(0.0f, 185.0f));
    addChild(intentGroup_, 3);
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

    tooltip_ = makeLabel(
        "", 14.0f, Color4B(244, 232, 208, 255), Size(245.0f, 42.0f));
    tooltip_->setHorizontalAlignment(TextHAlignment::CENTER);
    tooltip_->setVerticalAlignment(TextVAlignment::CENTER);
    tooltip_->enableOutline(Color4B(7, 10, 10, 235), 2.0f);
    tooltip_->setVisible(false);
    addChild(tooltip_, 8);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const Vec2 local = convertToNodeSpace(mouse->getLocationInView());
        for (const auto& region : hoverRegions_) {
            if (!region.area.containsPoint(local)) {
                continue;
            }
            tooltip_->setString(region.description);
            tooltip_->setPosition(
                Vec2(
                    0.0f,
                    region.area.origin.y > 0.0f ? 226.0f : -178.0f));
            tooltip_->setVisible(true);
            return;
        }
        tooltip_->setVisible(false);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);

    refresh(data);
    return true;
}

void EnemyDisplay::refresh(const EnemyDisplayData& data) {
    if (portrait_) {
        portrait_->setColor(
            data.hp <= 0 ? Color3B(105, 105, 105) : Color3B::WHITE);
        portrait_->setOpacity(data.hp <= 0 ? 105 : 255);
    }
    name_->setString(data.name);
    nameShadow_->setString(data.name);
    health_->setString(
        std::to_string(data.hp) + " / " + std::to_string(data.maxHp));
    block_->setString(
        data.block > 0 ? std::to_string(data.block) : "");
    if (blockIcon_) {
        blockIcon_->setVisible(data.block > 0);
    }

    hoverRegions_.clear();
    intentGroup_->removeAllChildren();
    const auto intents = split(data.intent, ';');
    constexpr float intentGap = 72.0f;
    for (std::size_t index = 0; index < intents.size(); ++index) {
        const IntentSpec spec = parseIntent(intents[index]);
        const Vec2 offset(
            (static_cast<float>(index) -
             (static_cast<float>(intents.size()) - 1.0f) * 0.5f) *
                intentGap,
            0.0f);
        auto glow = DrawNode::create();
        glow->drawSolidCircle(
            offset,
            25.0f,
            0.0f,
            28,
            toColor4F(Color4B(10, 16, 16, 100)));
        intentGroup_->addChild(glow);
        auto icon = AssetLibrary::createSprite(
            AssetLibrary::uiArtwork(spec.iconId), Size(43.0f, 43.0f));
        if (icon) {
            icon->setPosition(offset);
            intentGroup_->addChild(icon);
        }
        if (!spec.value.empty()) {
            auto valueShadow = makeLabel(
                spec.value, 18.0f, Color4B(8, 11, 11, 235));
            valueShadow->enableOutline(Color4B(8, 11, 11, 235), 2.0f);
            valueShadow->setPosition(offset + Vec2(17.0f, -14.0f));
            intentGroup_->addChild(valueShadow, 4);
            auto value = makeLabel(
                spec.value, 18.0f, Color4B(250, 234, 205, 255));
            value->enableOutline(Color4B(8, 11, 11, 220), 2.0f);
            value->setPosition(offset + Vec2(16.0f, -13.0f));
            intentGroup_->addChild(value, 5);
        }
        hoverRegions_.push_back({
            Rect(
                185.0f + offset.x - 29.0f,
                185.0f + offset.y - 29.0f,
                58.0f,
                58.0f),
            spec.description,
        });
    }

    statusGroup_->removeAllChildren();
    const auto statuses = parseStatuses(data.status);
    constexpr float statusGap = 34.0f;
    for (std::size_t index = 0; index < statuses.size(); ++index) {
        const auto& status = statuses[index];
        const Vec2 offset(
            (static_cast<float>(index) -
             (static_cast<float>(statuses.size()) - 1.0f) * 0.5f) *
                statusGap,
            0.0f);
        auto icon = AssetLibrary::createSprite(
            AssetLibrary::statusArtwork(status.iconId),
            Size(29.0f, 29.0f));
        if (!icon) {
            continue;
        }
        icon->setPosition(offset);
        statusGroup_->addChild(icon);
        auto countShadow = makeLabel(
            std::to_string(status.stacks),
            14.0f,
            Color4B(7, 10, 9, 255));
        countShadow->setPosition(offset + Vec2(11.0f, -10.0f));
        statusGroup_->addChild(countShadow, 3);
        auto count = makeLabel(
            std::to_string(status.stacks),
            13.0f,
            Color4B(247, 234, 206, 255));
        count->enableOutline(Color4B(8, 11, 10, 230), 2.0f);
        count->setPosition(offset + Vec2(10.0f, -9.0f));
        statusGroup_->addChild(count, 4);
        hoverRegions_.push_back({
            Rect(
                offset.x - 17.0f,
                -158.0f + offset.y - 17.0f,
                34.0f,
                34.0f),
            status.description,
        });
    }

    healthLayer_->clear();
    constexpr float width = 204.0f;
    const Vec2 left(-width * 0.5f, -113.0f);
    const Vec2 right(width * 0.5f, -90.0f);
    healthLayer_->drawSolidRect(
        left, right, toColor4F(Color4B(43, 27, 24, 255)));
    if (data.maxHp > 0) {
        const float hpRatio = std::clamp(
            static_cast<float>(data.hp) /
                static_cast<float>(data.maxHp),
            0.0f,
            1.0f);
        healthLayer_->drawSolidRect(
            left,
            Vec2(left.x + width * hpRatio, right.y),
            toColor4F(Color4B(193, 54, 47, 255)));
        if (data.block > 0) {
            const float blockRatio = std::clamp(
                static_cast<float>(data.block) /
                    static_cast<float>(data.maxHp),
                0.0f,
                1.0f);
            const float blockStart = left.x + width * hpRatio;
            healthLayer_->drawSolidRect(
                Vec2(blockStart, left.y),
                Vec2(
                    std::min(right.x, blockStart + width * blockRatio),
                    right.y),
                toColor4F(Color4B(71, 148, 196, 255)));
        }
    }
    healthLayer_->drawRect(
        left, right, toColor4F(Color4B(228, 197, 132, 225)));
}

}  // namespace frontend::ui
