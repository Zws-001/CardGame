#include "ui/widgets/EnemyPanel.h"

#include <algorithm>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {

EnemyPanel* EnemyPanel::create(const EnemyPanelData& data) {
    auto panel = new (std::nothrow) EnemyPanel();
    if (panel && panel->initWithData(data)) {
        panel->autorelease();
        return panel;
    }
    delete panel;
    return nullptr;
}

bool EnemyPanel::initWithData(const EnemyPanelData& data) {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(420.0f, 160.0f));
    auto background = makePanel(getContentSize(), panel(), border());
    addChild(background, 0);

    name_ = addLabel(this, "", 28.0f, Vec2(0.0f, 56.0f));
    healthBar_ = DrawNode::create();
    addChild(healthBar_, 1);
    health_ = addLabel(this, "", 19.0f, Vec2(0.0f, 16.0f), accent());
    intent_ = addLabel(this, "", 20.0f, Vec2(0.0f, -27.0f));
    details_ = addLabel(this, "", 16.0f, Vec2(0.0f, -60.0f), inkMuted());
    refresh(data);
    return true;
}

void EnemyPanel::refresh(const EnemyPanelData& data) {
    name_->setString(data.name);
    health_->setString(
        "HP " + std::to_string(data.hp) + " / " + std::to_string(data.maxHp) +
        "    格挡 " + std::to_string(data.block));
    intent_->setString("意图：" + data.intent);
    details_->setString("状态：" + data.status);

    healthBar_->clear();
    constexpr float width = 340.0f;
    constexpr float height = 16.0f;
    const Vec2 left(-width * 0.5f, 31.0f);
    const Vec2 right(width * 0.5f, 31.0f + height);
    healthBar_->drawSolidRect(left, right, toColor4F(Color4B(88, 52, 48, 255)));
    if (data.maxHp > 0) {
        const float ratio =
            std::max(0.0f, std::min(1.0f,
                static_cast<float>(data.hp) /
                    static_cast<float>(data.maxHp)));
        healthBar_->drawSolidRect(
            left,
            Vec2(left.x + width * ratio, right.y),
            toColor4F(Color4B(174, 55, 49, 255)));
        const float blockRatio =
            std::max(0.0f, std::min(1.0f,
                static_cast<float>(data.block) /
                    static_cast<float>(data.maxHp)));
        const float blockStart = left.x + width * ratio;
        const float blockEnd = std::min(
            right.x, blockStart + width * blockRatio);
        healthBar_->drawSolidRect(
            Vec2(blockStart, left.y),
            Vec2(blockEnd, right.y),
            toColor4F(Color4B(67, 126, 176, 255)));
    }
    healthBar_->drawRect(left, right, toColor4F(border()));
}

}  // namespace frontend::ui
