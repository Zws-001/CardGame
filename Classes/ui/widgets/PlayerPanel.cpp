#include "ui/widgets/PlayerPanel.h"

#include <algorithm>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {

PlayerPanel* PlayerPanel::create(const PlayerPanelData& data) {
    auto panel = new (std::nothrow) PlayerPanel();
    if (panel && panel->initWithData(data)) {
        panel->autorelease();
        return panel;
    }
    delete panel;
    return nullptr;
}

bool PlayerPanel::initWithData(const PlayerPanelData& data) {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(330.0f, 190.0f));
    auto background = makePanel(getContentSize(), panel(), border());
    addChild(background, 0);

    name_ = addLabel(this, "", 27.0f, Vec2(0.0f, 62.0f));
    healthBar_ = DrawNode::create();
    addChild(healthBar_, 1);
    health_ = addLabel(this, "", 19.0f, Vec2(0.0f, 8.0f), accent());
    resources_ = addLabel(this, "", 19.0f, Vec2(0.0f, -25.0f));
    details_ = addLabel(
        this, "", 16.0f, Vec2(0.0f, -56.0f), inkMuted(), Size(285.0f, 45.0f));
    details_->setVerticalAlignment(TextVAlignment::TOP);
    refresh(data);
    return true;
}

void PlayerPanel::refresh(const PlayerPanelData& data) {
    name_->setString(data.name);
    health_->setString(
        "HP " + std::to_string(data.hp) + " / " + std::to_string(data.maxHp));
    resources_->setString("格挡 " + std::to_string(data.block));
    details_->setString(
        "遗物：" + data.relic + "\n状态：" + data.status);

    healthBar_->clear();
    constexpr float width = 270.0f;
    constexpr float height = 16.0f;
    const Vec2 left(-width * 0.5f, 22.0f);
    const Vec2 right(width * 0.5f, 22.0f + height);
    healthBar_->drawSolidRect(left, right, toColor4F(Color4B(88, 52, 48, 255)));
    if (data.maxHp > 0) {
        const float hpRatio =
            std::max(0.0f, std::min(1.0f,
                static_cast<float>(data.hp) /
                    static_cast<float>(data.maxHp)));
        healthBar_->drawSolidRect(
            left,
            Vec2(left.x + width * hpRatio, right.y),
            toColor4F(Color4B(174, 55, 49, 255)));
        const float blockRatio =
            std::max(0.0f, std::min(1.0f,
                static_cast<float>(data.block) /
                    static_cast<float>(data.maxHp)));
        const float blockStart = left.x + width * hpRatio;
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
