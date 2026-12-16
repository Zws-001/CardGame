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

Label* addCardText(Node* card, const CardViewData& data, bool battle, const Color4B& color) {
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
    auto* text = makeLabel(body, special && !battle ? 13.f : 14.f, color,
        Size(width, special ? (battle ? 40.f : 32.f) : (battle ? 58.f : 54.f)));
    text->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    text->setOverflow(Label::Overflow::SHRINK);
    text->setPosition(0, battle ? (special ? -86.f : -96.f) : (special ? -76.f : -84.f));
    card->addChild(text, 3);
    if (special) {
        auto* keywords = makeLabel(line, battle ? 14.f : 13.f, Color4B(255, 201, 91, 255),
                                   Size(width, 19.f));
        keywords->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
        keywords->setOverflow(Label::Overflow::SHRINK);
        keywords->setPosition(0, battle ? -118.f : -102.f);
        card->addChild(keywords, 3, "keyword-row");
    }
    return text;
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
        const auto origin = Director::getInstance()->getVisibleOrigin();
        const auto viewport = Director::getInstance()->getVisibleSize();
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

CardView* CardView::create(const CardViewData& data) {
    auto view = new (std::nothrow) CardView();
    if (view && view->initWithData(data)) {
        view->autorelease();
        return view;
    }
    delete view;
    return nullptr;
}

bool CardView::initWithData(const CardViewData& data) {
    if (!Node::init()) {
        return false;
    }

    data_ = data;
    setContentSize(Size(kCardWidth, kCardHeight));
    // All card art, labels and hit geometry are centered on the node origin.
    // A middle anchor would shift the entire visual left and down by half a
    // card, which caused reward and grid cards to appear off-center.
    setAnchorPoint(Vec2::ZERO);
    setCascadeColorEnabled(true);
    setCascadeOpacityEnabled(true);

    const Color4B frameColor =
        characterCardFrame(data_.characterId);
    background_ = makePanel(
        Size(kCardWidth, kCardHeight),
        characterCardBody(data_.characterId),
        frameColor);
    addChild(background_, 0);

    std::string artPath =
        AssetLibrary::cardArtworkById(data_.artworkId);
    if (artPath.empty()) {
        artPath = AssetLibrary::cardArtwork(
            data_.characterId, data_.name);
    }
    artwork_ = AssetLibrary::createSprite(
        artPath, Size(kCardWidth - 14.0f, 118.0f));
    if (artwork_) {
        artwork_->setPosition(Vec2(0.0f, 18.0f));
        addChild(artwork_, 1);
    }

    energyOrb_ = AssetLibrary::createSprite(
        AssetLibrary::uiArtwork(
            data_.characterId == "silent"
                ? "card_energy_silent"
                : "card_energy_ironclad"),
        Size(34.0f, 34.0f));
    if (energyOrb_) {
        energyOrb_->setPosition(Vec2(-54.0f, 90.0f));
        addChild(energyOrb_, 3);
    }

    costLabel_ = makeLabel(
        std::to_string(data_.cost),
        22.0f,
        Color4B(244, 235, 205, 255));
    costLabel_->setPosition(Vec2(-54.0f, 90.0f));
    addChild(costLabel_, 4);

    nameLabel_ = makeLabel(
        data_.name,
        20.0f,
        !data_.name.empty() && data_.name.back() == '+'
            ? Color4B(105, 235, 121, 255)
            : Color4B(247, 238, 215, 255));
    nameLabel_->setPosition(Vec2(17.0f, 90.0f));
    addChild(nameLabel_, 2);

    typeLabel_ = makeLabel(
        data_.type,
        15.0f,
        Color4B(225, 220, 196, 255));
    typeLabel_->setPosition(Vec2(0.0f, -53.0f));
    addChild(typeLabel_, 2);

    descriptionLabel_ = addCardText(this, data_, false,
        !data_.name.empty() && data_.name.back() == '+'
            ? Color4B(117, 238, 125, 255)
            : Color4B(236, 231, 207, 255));

    refreshVisual();

    auto listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = CC_CALLBACK_2(CardView::onTouchBegan, this);
    listener->onTouchMoved = CC_CALLBACK_2(CardView::onTouchMoved, this);
    listener->onTouchEnded = CC_CALLBACK_2(CardView::onTouchEnded, this);
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

    auto mouseListener = EventListenerMouse::create();
    mouseListener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        const Vec2 local =
            convertToNodeSpace(mouse->getLocationInView());
        const bool inside = Rect(
                       -kCardWidth * 0.5f,
                       -kCardHeight * 0.5f,
                       kCardWidth,
                       kCardHeight)
                       .containsPoint(local);
        if (inside != hovered_) {
            hovered_ = inside;
            if (interactionEnabled_) refreshVisual();
        }
        showCardKeywords(this, data_.artworkId, hovered_ && !pressed_);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        mouseListener, this);
    return true;
}

void CardView::setSelected(bool selected) {
    selected_ = selected;
    refreshVisual();
}

void CardView::setPlayable(bool playable) {
    data_.playable = playable;
    refreshVisual();
}

void CardView::setEnergyAvailable(int energy) {
    energyAvailable_ = energy;
    refreshVisual();
}

void CardView::setInteractionEnabled(bool enabled) {
    interactionEnabled_ = enabled;
}

void CardView::setTurnEnded(bool ended) {
    interactionEnabled_ = !ended;
    if (!ended) {
        setScale(1.0f);
        setOpacity(255);
        setColor(Color3B::WHITE);
        return;
    }

    setSelected(false);
    runAction(Spawn::create(
        MoveBy::create(0.24f, Vec2(0.0f, -48.0f)),
        ScaleTo::create(0.24f, 0.86f),
        FadeTo::create(0.24f, 130),
        TintTo::create(0.24f, 145, 145, 145),
        nullptr));
}

void CardView::setCardScale(float scale) {
    baseScale_ = scale;
    refreshVisual();
}

const std::string& CardView::instanceId() const {
    return data_.instanceId;
}

void CardView::setClickHandler(
    std::function<void(const std::string&)> handler) {
    clickHandler_ = std::move(handler);
}

void CardView::setDragHandler(
    std::function<void(const std::string&, const Vec2&)> handler) {
    dragHandler_ = std::move(handler);
}

bool CardView::onTouchBegan(Touch* touch, Event*) {
    if (!data_.playable || !interactionEnabled_) {
        return false;
    }
    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (!Rect(
            -kCardWidth * 0.5f,
            -kCardHeight * 0.5f,
            kCardWidth,
            kCardHeight)
             .containsPoint(local)) {
        return false;
    }
    pressed_ = true;
    showCardKeywords(this, data_.artworkId, false);
    dragged_ = false;
    touchStartWorld_ = touch->getLocation();
    setScale(baseScale_ * 1.08f);
    return true;
}

void CardView::onTouchMoved(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    if (touch->getLocation().distance(touchStartWorld_) > 22.0f) {
        dragged_ = true;
    }
}

void CardView::onTouchEnded(Touch* touch, Event*) {
    if (!pressed_) {
        return;
    }
    pressed_ = false;
    refreshVisual();

    if (dragged_ && dragHandler_) {
        dragHandler_(data_.instanceId, touch->getLocation());
        return;
    }

    const Vec2 local = convertToNodeSpace(touch->getLocation());
    if (Rect(
            -kCardWidth * 0.5f,
            -kCardHeight * 0.5f,
            kCardWidth,
            kCardHeight)
            .containsPoint(local) &&
        clickHandler_) {
        clickHandler_(data_.instanceId);
    }
}

void CardView::refreshVisual() {
    if (!background_) {
        return;
    }

    removeChild(background_, true);
    background_ = makePanel(
        Size(kCardWidth, kCardHeight),
        characterCardBody(data_.characterId),
        selected_ ? Color4B(231, 190, 94, 255)
                  : characterCardFrame(data_.characterId));
    addChild(background_, 0);
    background_->setLocalZOrder(0);

    const uint8_t opacity = data_.playable ? 255 : 115;
    costLabel_->setTextColor(
        data_.cost > energyAvailable_
            ? Color4B(255, 92, 74, 255)
            : Color4B(244, 235, 205, 255));
    costLabel_->setOpacity(opacity);
    nameLabel_->setOpacity(opacity);
    typeLabel_->setOpacity(opacity);
    descriptionLabel_->setOpacity(opacity);
    setScale(
        baseScale_ *
        (selected_ ? 1.04f : (hovered_ ? 1.06f : 1.0f)));
}

}  // namespace frontend::ui
