#include "ui/widgets/EnergyOrb.h"

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {

EnergyOrb* EnergyOrb::create() {
    auto orb = new (std::nothrow) EnergyOrb();
    if (orb && orb->init()) {
        orb->autorelease();
        return orb;
    }
    delete orb;
    return nullptr;
}

bool EnergyOrb::init() {
    if (!Node::init()) {
        return false;
    }
    setContentSize(Size(118.0f, 118.0f));
    artwork_ = AssetLibrary::createSprite(
        AssetLibrary::potionArtwork("empty_orb"), Size(136.0f, 136.0f));
    if (artwork_) {
        addChild(artwork_, 2);
    }
    orb_ = DrawNode::create();
    addChild(orb_, 1);
    count_ = makeLabel(
        "0/0", 26.0f, Color4B(248, 239, 219, 255));
    addChild(count_, 3);
    refresh();
    return true;
}

void EnergyOrb::setEnergy(int current, int maximum) {
    current_ = current;
    maximum_ = maximum;
    refresh();
}

void EnergyOrb::setHighlighted(bool highlighted) {
    highlighted_ = highlighted;
    refresh();
}

void EnergyOrb::refresh() {
    if (!orb_ || !count_) {
        return;
    }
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
        artwork_->setScale(1.02f);
        artwork_->setColor(
            highlighted_ ? Color3B(255, 204, 154) : Color3B::WHITE);
        count_->setPosition(Vec2(0.0f, -2.0f));
        count_->setString(
            std::to_string(current_) + "/" + std::to_string(maximum_));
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
    count_->setString(
        std::to_string(current_) + "/" + std::to_string(maximum_));
}

}  // namespace frontend::ui
