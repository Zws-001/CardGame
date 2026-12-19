#include "ui/widgets/EnergyOrb.h"

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {

bool EnergyOrb::init() {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(118.0f, 118.0f));
    artwork_ = addSprite(this, AssetLibrary::potionArtwork("empty_orb"), Size(136, 136), Vec2::ZERO, 2);
    if (artwork_) artwork_->setScale(1.02f);
    orb_ = DrawNode::create();
    addChild(orb_, 1);
    count_ = addLabel(this, "0/0", 26, Vec2(0, artwork_ ? -2 : 0), Color4B(248, 239, 219, 255), Size::ZERO, 3);
    drawOrb(false);
    return true;
}

void EnergyOrb::setEnergy(int current, int maximum) {
    count_->setString(std::to_string(current) + "/" + std::to_string(maximum));
    if (highlighted_ != (current == 0)) drawOrb(current == 0);
}

void EnergyOrb::drawOrb(bool highlighted) {
    highlighted_ = highlighted;
    orb_->clear();
    const Color4B core =
        highlighted_ ? Color4B(183, 91, 44, 220)
                     : Color4B(31, 106, 119, 215);
    orb_->drawSolidCircle(
        Vec2(0.0f, 0.0f), 42.0f, 0.0f, 48, toColor4F(core));
    orb_->drawSolidCircle(
        Vec2(-11.0f, 13.0f),
        18.0f,
        0.0f,
        28,
        toColor4F(Color4B(139, 219, 210, 58)));
    if (artwork_) {
        artwork_->setColor(highlighted ? Color3B(255, 204, 154) : Color3B::WHITE);
        return;
    }
    const Color4B fill =
        highlighted_ ? accent() : Color4B(82, 129, 158, 255);
    orb_->drawSolidCircle(
        Vec2::ZERO, 45.0f, 0.0f, 48, toColor4F(fill));
    orb_->drawCircle(
        Vec2::ZERO,
        54.0f,
        0.0f,
        48,
        false,
        toColor4F(Color4B(108, 190, 194, 255)));
}

}  // namespace frontend::ui
