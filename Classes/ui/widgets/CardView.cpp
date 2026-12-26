#include "ui/widgets/CardView.h"

#include <utility>
#include <algorithm>
#include <cmath>
#include "ui/CardPresentation.h"

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"

USING_NS_CC;

namespace frontend::ui {
namespace {

constexpr float kCardWidth = 156.0f;
constexpr float kCardHeight = 228.0f;

}  // namespace

static Label* addCardText(Node* card, const CardViewData& data, bool battle, const Color4B& color) {
    const auto found = cardCatalog().find(data.artworkId);
    std::string line;
    if (found != cardCatalog().end()) {
        for (const auto& entry : cardKeywords(found->second)) {
            if (!line.empty()) line += " · ";
            line += entry.name;
        }
    }
    const float width = battle ? 150.f : 140.f;
    const bool special = !line.empty();
    const auto body = special ? cardDescription(found->second, false, false) : data.description;
    const float height = special ? (battle ? 40.f : 32.f) : (battle ? 58.f : 54.f);
    const float y = battle ? (special ? -86.f : -96.f) : (special ? -76.f : -84.f);
    auto* text = addCenteredLabel(card, body, special && !battle ? 13.f : 14.f, Vec2(0, y), color, Size(width, height), 3);
    text->setOverflow(Label::Overflow::SHRINK);
    if (special) {
        auto* keywords = addCenteredLabel(card, line, battle ? 14.f : 13.f, Vec2(0, battle ? -118 : -102),
                                          Color4B(255, 201, 91, 255), Size(width, 19), 3);
        keywords->setName("keyword-row");
        keywords->setOverflow(Label::Overflow::SHRINK);
    }
    return text;
}

void CardFace::build(Node* parent, const CardViewData& data, Style style) {
    hand_ = style == Style::Hand;
    // Card artwork, labels and hit geometry share the node's centered origin.
    parent->setAnchorPoint(Vec2::ZERO);
    parent->setCascadeColorEnabled(true);
    parent->setCascadeOpacityEnabled(true);
    const bool upgraded = !data.name.empty() && data.name.back() == '+';
    auto path = AssetLibrary::cardArtworkById(data.artworkId);
    if (path.empty()) path = AssetLibrary::cardArtwork(data.characterId, data.name);
    if (path.empty() && hand_) path = AssetLibrary::cardArtwork(data.characterId, "打击");
    const Size artSize(parent->getContentSize().width - (hand_ ? 24.f : 14.f), hand_ ? 126.f : 118.f);
    artwork_ = addSprite(parent, path, artSize, Vec2(0, hand_ ? 26 : 18), 1);

    const Vec2 costPosition = hand_ ? Vec2(-60, 107) : Vec2(-54, 90);
    const float size = hand_ ? 44.f : 34.f;
    const char* orb = data.characterId == "silent" ? "card_energy_silent" : "card_energy_ironclad";
    addSprite(parent, AssetLibrary::uiArtwork(orb), Size(size, size), costPosition, 3);
    cost_ = addLabel(parent, std::to_string(data.cost), hand_ ? 23 : 22, costPosition, Color4B::WHITE, Size::ZERO, 4);
    if (hand_) shadow_ = addLabel(parent, data.name, 18, Vec2(17, 105), Color4B(12, 15, 15, 225), Size::ZERO, 3);

    const auto titleColor = hand_ ? Color4B(249, 238, 214, 255) :
        upgraded ? Color4B(105, 235, 121, 255) : Color4B(247, 238, 215, 255);
    const int layer = hand_ ? 4 : 2;
    title_ = addLabel(parent, data.name, hand_ ? 18 : 20, hand_ ? Vec2(16, 107) : Vec2(17, 90),
                      titleColor, Size::ZERO, layer);
    type_ = addLabel(parent, data.type, hand_ ? 14 : 15, Vec2(0, hand_ ? -56 : -53),
                     hand_ ? Color4B(249, 237, 208, 255) : Color4B(225, 220, 196, 255), Size::ZERO, layer);
    description_ = addCardText(parent, data, hand_, !hand_ && upgraded
        ? Color4B(117, 238, 125, 255) : Color4B(236, 231, 207, 255));
}

void CardFace::refresh(bool affordable, uint8_t opacity) {
    const auto normal = hand_ ? Color4B(251, 240, 206, 255) : Color4B(244, 235, 205, 255);
    const auto warning = hand_ ? Color4B(255, 83, 66, 255) : Color4B(255, 92, 74, 255);
    cost_->setTextColor(affordable ? normal : warning);
    for (auto* label : {cost_, title_, shadow_, type_, description_}) {
        if (label) label->setOpacity(opacity);
    }
    if (hand_ && artwork_) artwork_->setOpacity(opacity);
}

void showCardKeywords(Node* card, const std::string& id, bool visible) {
    constexpr auto name = "keyword-popup";
    auto* popup = card->getChildByName(name);
    if (!visible) {
        if (popup) popup->removeFromParent();
        return;
    }
    if (popup || !card->getChildByName("keyword-row")) return;
    for (auto* node = card; node; node = node->getParent())
        if (!node->isVisible()) return;
    const auto entries = cardKeywords(cardCatalog().at(id));
    const float width = 274.f, height = 16.f + 77.f * entries.size();
    popup = Node::create();
    card->addChild(popup, 10, name);
    auto* frame = makePanel(Size(width, height), Color4B(19, 27, 30, 248), Color4B(202, 163, 87, 255));
    frame->setGlobalZOrder(20);
    popup->addChild(frame);
    float y = height / 2 - 20;
    for (const auto& entry : entries) {
        auto* title = addLabel(popup, entry.name, 18, Vec2(-width / 2 + 14, y),
                               Color4B(255, 201, 91, 255));
        title->setAnchorPoint(Vec2(0, 0.5f));
        auto* detail = addLabel(popup, entry.description, 16, Vec2(0, y - 36),
            Color4B(241, 237, 219, 255), Size(width - 28, 44));
        detail->setOverflow(Label::Overflow::SHRINK);
        title->setGlobalZOrder(21);
        detail->setGlobalZOrder(21);
        y -= 77;
    }
    // Keep the panel upright and at reading size as hand cards lift and rotate.
    auto place = [=](float) {
        const auto origin = layoutBounds().origin;
        const auto viewport = layoutBounds().size;
        const auto center = card->convertToWorldSpace(Vec2::ZERO);
        const auto size = card->getContentSize();
        const auto corner = card->convertToWorldSpace(Vec2(size.width / 2, size.height / 2));
        const auto other = card->convertToWorldSpace(Vec2(size.width / 2, -size.height / 2));
        const float radius = std::max(std::abs(corner.x - center.x), std::abs(other.x - center.x));
        const float offset = radius + width / 2 + 12;
        const float right = origin.x + viewport.width - width / 2 - 10;
        const float x = center.x + offset <= right ? center.x + offset : center.x - offset;
        const float y = std::max(origin.y + height / 2 + 10,
            std::min(center.y, origin.y + viewport.height - height / 2 - 10));
        popup->setPosition(card->convertToNodeSpace(Vec2(std::max(origin.x + width / 2 + 10, x), y)));
        popup->setRotation(-card->getRotation());
        popup->setScale(1.f / std::max(0.01f, card->getScaleX()));
    };
    place(0);
    popup->setCascadeOpacityEnabled(true);
    popup->setOpacity(0);
    popup->runAction(FadeIn::create(0.12f));
    popup->schedule(place, "follow-card");
}

void enableCardPreview(Node* owner, EventListenerTouchOneByOne* listener,
                       const CardViewData& data, bool draggable) {
    enableHold(owner, listener, [owner, &data](Vec2 start, bool visible) {
        auto* scene = owner->getScene();
        if (!scene) return;
        if (auto* old = scene->getChildByName("held-card")) {
            old->setVisible(false);
            if (scene->isRunning()) old->removeFromParent();
        }
        if (!visible) return;
        // Draw outside the scrolling clip and away from the pressed finger.
        auto* preview = CardView::create(data);
        preview->setInteractionEnabled(false);
        preview->setCardScale(2.f);
        const auto center = visibleCenter();
        preview->setPosition(center + Vec2(start.x < center.x ? 90.f : -90.f, 65.f));
        scene->addChild(preview, 1000, "held-card");
        showCardKeywords(preview, data.artworkId, true);
    }, draggable);
}

CardView* CardView::create(const CardViewData& data) {
    return makeNode(&CardView::initWithData, data);
}

bool CardView::initWithData(const CardViewData& data) {
    if (!Node::init()) {
        return false;
    }

    data_ = data;
    setContentSize(Size(kCardWidth, kCardHeight));
    face_.build(this, data_, CardFace::Style::Grid);

    face_.refresh(true, data_.playable ? 255 : 115);
    refreshFrame();

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(CardView::onTouchBegan, this);
    listener->onTouchCancelled = [this](Touch*, Event*) {
        pressed_ = false;
        updateScale();
    };
    listener->onTouchEnded = CC_CALLBACK_2(CardView::onTouchEnded, this);
    enableCardPreview(this, listener, data_, false);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const bool inside = containsPoint(mouse->getLocationInView());
        if (inside != hovered_) {
            hovered_ = inside;
            if (interactionEnabled_ && !pressed_) updateScale();
        }
        showCardKeywords(this, data_.artworkId, hovered_ && !pressed_);
    };
    mouseListener->onMouseScroll = mouseListener->onMouseMove;
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);
    return true;
}

void CardView::setSelected(bool selected) {
    if (selected_ == selected) return;
    selected_ = selected;
    refreshFrame();
    updateScale();
}

void CardView::setInteractionEnabled(bool enabled) {
    interactionEnabled_ = enabled;
}

void CardView::setCardScale(float scale) {
    baseScale_ = scale;
    updateScale();
}

void CardView::setClickHandler(
    std::function<void(const std::string&)> handler) {
    clickHandler_ = std::move(handler);
}

bool CardView::containsPoint(const Vec2& world) const {
    for (const Node* node = this; node; node = node->getParent()) {
        if (!node->isVisible()) return false;
        const auto* clip = dynamic_cast<const ClippingRectangleNode*>(node);
        if (clip && clip->isClippingEnabled() &&
            !clip->getClippingRegion().containsPoint(clip->convertToNodeSpace(world))) return false;
    }
    return centeredRect(Vec2::ZERO, Size(kCardWidth, kCardHeight))
        .containsPoint(convertToNodeSpace(world));
}

bool CardView::onTouchBegan(Touch* touch, Event*) {
    if ((!data_.playable && !touchLayout) || !interactionEnabled_) {
        return false;
    }
    if (!containsPoint(touch->getLocation())) return false;
    pressed_ = true;
    showCardKeywords(this, data_.artworkId, false);
    setScale(baseScale_ * 1.08f);
    return true;
}

void CardView::onTouchEnded(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    pressed_ = false;
    updateScale();
    if (data_.playable && containsPoint(touch->getLocation()) && clickHandler_) {
        // A purchase can rebuild the shop and release this card.
        auto click = clickHandler_;
        const auto id = data_.instanceId;
        click(id);
    }
}

void CardView::refreshFrame() {
    if (background_) removeChild(background_, true);
    background_ = makePanel(
        Size(kCardWidth, kCardHeight),
        characterCardBody(data_.characterId),
        selected_ ? Color4B(231, 190, 94, 255)
                  : characterCardFrame(data_.characterId));
    addChild(background_, 0);
}

void CardView::updateScale() {
    setScale(
        baseScale_ *
        (selected_ ? 1.04f : (hovered_ ? 1.06f : 1.0f)));
}

}  // namespace frontend::ui
