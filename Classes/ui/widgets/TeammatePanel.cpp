#include "ui/widgets/TeammatePanel.h"

#include <algorithm>
#include <cmath>

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kWidth = 250.0f;
constexpr float kHeight = 126.0f;

}  // namespace

TeammatePanel* TeammatePanel::create(const TeammatePanelData& data) {
    auto panel = new (std::nothrow) TeammatePanel();
    if (panel && panel->initWithData(data)) {
        panel->autorelease();
        return panel;
    }
    delete panel;
    return nullptr;
}

bool TeammatePanel::initWithData(const TeammatePanelData& data) {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(kWidth, kHeight));
    addChild(makePanel(getContentSize(), panelSecondary(), border()), 0);

    name_ = addLabel(this, "", 20.0f, Vec2(0.0f, 42.0f));
    health_ = addLabel(this, "", 16.0f, Vec2(0.0f, 5.0f), inkMuted());
    state_ = addLabel(
        this, "", 15.0f, Vec2(0.0f, -40.0f), inkMuted(),
        Size(220.0f, 24.0f));
    healthBar_ = DrawNode::create();
    addChild(healthBar_, 1);
    refresh(data);
    return true;
}

void TeammatePanel::refresh(const TeammatePanelData& data) {
    stopAllActions();
    data_ = data;
    displayedHp_ = static_cast<float>(data.hp);
    name_->setString(data.name + " · " + data.character);
    health_->setString(
        "HP " + std::to_string(data.hp) + "/" +
        std::to_string(data.maxHp) + "  格挡 " +
        std::to_string(data.block) + "  手牌 " +
        std::to_string(data.handCount));

    std::string state = data.turnEnded ? "已结束回合" : data.status;
    if (state.empty()) {
        state = "等待行动";
    }
    state_->setString(state);
    state_->setTextColor(data.turnEnded ? accent() : inkMuted());
    drawHealthBar(displayedHp_);
}

void TeammatePanel::refreshAnimated(
    const TeammatePanelData& data,
    float duration) {
    stopAllActions();
    data_ = data;
    name_->setString(data.name + " · " + data.character);
    state_->setString(data.turnEnded ? "已结束回合" : data.status);
    state_->setTextColor(data.turnEnded ? accent() : inkMuted());
    const float from = displayedHp_;
    const float to = static_cast<float>(data.hp);
    runAction(ActionFloat::create(
        duration,
        from,
        to,
        [this](float value) {
            displayedHp_ = value;
            health_->setString(
                "HP " + std::to_string(static_cast<int>(std::lround(value))) +
                "/" + std::to_string(data_.maxHp) + "  格挡 " +
                std::to_string(data_.block) + "  手牌 " +
                std::to_string(data_.handCount));
            drawHealthBar(value);
        }));
}

void TeammatePanel::drawHealthBar(float hpValue) {
    healthBar_->clear();
    constexpr float width = 210.0f;
    constexpr float height = 9.0f;
    const Vec2 left(-width * 0.5f, 20.0f);
    const Vec2 right(width * 0.5f, 20.0f + height);
    healthBar_->drawSolidRect(
        left, right, toColor4F(Color4B(88, 52, 48, 255)));
    if (data_.maxHp > 0) {
        const float hpRatio = std::max(
            0.0f,
            std::min(
                1.0f,
                hpValue / static_cast<float>(data_.maxHp)));
        healthBar_->drawSolidRect(
            left,
            Vec2(left.x + width * hpRatio, right.y),
            toColor4F(Color4B(174, 55, 49, 255)));

        const float blockRatio = std::max(
            0.0f,
            std::min(
                1.0f,
                static_cast<float>(data_.block) /
                    static_cast<float>(data_.maxHp)));
        const float blockStart = left.x + width * hpRatio;
        healthBar_->drawSolidRect(
            Vec2(blockStart, left.y),
            Vec2(std::min(right.x, blockStart + width * blockRatio), right.y),
            toColor4F(Color4B(67, 126, 176, 255)));
    }
    healthBar_->drawRect(left, right, toColor4F(border()));
}

}  // namespace frontend::ui
