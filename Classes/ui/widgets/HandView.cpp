#include "ui/widgets/HandView.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

USING_NS_CC;

namespace frontend::ui {

HandView* HandView::create() {
    auto view = new (std::nothrow) HandView();
    if (view && view->init()) {
        view->autorelease();
        return view;
    }
    delete view;
    return nullptr;
}

bool HandView::init() {
    if (!Node::init()) {
        return false;
    }
    auto listener = EventListenerMouse::create();
    listener->onMouseMove = [this](Event* event) {
        auto* mouse = dynamic_cast<EventMouse*>(event);
        if (!mouse) {
            return;
        }
        updateHoverState(
            convertToNodeSpace(mouse->getLocationInView()));
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
    return true;
}

void HandView::setCards(const std::vector<CardViewData>& data) {
    for (auto* card : cards_) {
        card->setHovered(false);
        card->stopAllActions();
        card->setVisible(false);
        removeChild(card, false);
    }
    cards_.clear();
    basePositions_.clear();
    baseRotations_.clear();
    baseZOrders_.clear();
    selectedId_.clear();
    hoveredId_.clear();

    for (const auto& item : data) {
        auto card = BattleCardView::create(item);
        card->setClickHandler([this](const std::string& id) {
            if (selectionHandler_) {
                selectionHandler_(id);
            }
        });
        card->setDragHandler(
            [this](const std::string& id, const Vec2& position) {
                if (dragHandler_) {
                    dragHandler_(id, position);
                }
            });
        card->setTurnEnded(turnEnded_);
        addChild(card);
        cards_.push_back(card);
    }
    layoutCards();
    if (!turnEnded_) {
        for (auto* card : cards_) {
            // A mouse-hover layout can call stopAllActions() immediately after
            // a snapshot rebuild. Starting from opacity 0 would then leave every
            // new card permanently invisible, so entry animation only changes
            // scale while the cards remain fully opaque.
            card->setOpacity(255);
            card->setScale(0.9f);
            card->runAction(ScaleTo::create(0.16f, 1.0f));
        }
    }
}

void HandView::setEnergyAvailable(int energy) {
    for (auto* card : cards_) {
        card->setEnergyAvailable(energy);
    }
}

void HandView::select(const std::string& instanceId) {
    if (turnEnded_) {
        return;
    }
    selectedId_ = instanceId;
    hoveredId_.clear();
    for (std::size_t index = 0; index < cards_.size(); ++index) {
        const bool selected =
            cards_[index]->instanceId() == instanceId;
        cards_[index]->setHovered(false);
        cards_[index]->setSelected(selected);
        applyCardTransform(index, true);
    }
}

void HandView::clearSelection() {
    selectedId_.clear();
    for (auto* card : cards_) {
        card->setSelected(false);
    }
    layoutCards(true);
}

void HandView::removeCard(const std::string& instanceId) {
    for (std::size_t index = 0; index < cards_.size(); ++index) {
        if (cards_[index]->instanceId() != instanceId) {
            continue;
        }
        auto* card = cards_[index];
        cards_.erase(cards_.begin() + static_cast<std::ptrdiff_t>(index));
        basePositions_.erase(
            basePositions_.begin() + static_cast<std::ptrdiff_t>(index));
        baseRotations_.erase(
            baseRotations_.begin() + static_cast<std::ptrdiff_t>(index));
        baseZOrders_.erase(
            baseZOrders_.begin() + static_cast<std::ptrdiff_t>(index));
        card->setHovered(false);
        card->stopAllActions();
        card->setVisible(false);
        removeChild(card, false);
        if (selectedId_ == instanceId) {
            selectedId_.clear();
        }
        layoutCards(true);
        return;
    }
}

void HandView::shatterCard(const std::string& instanceId) {
    const auto found = std::find_if(cards_.begin(), cards_.end(),
        [&](const auto* card) { return card->instanceId() == instanceId; });
    if (found == cards_.end()) return;
    auto* card = *found;
    // Keep the animation outside the hand so the next snapshot can rebuild it.
    auto* effect = Node::create();
    getParent()->addChild(effect, getLocalZOrder() + 1);
    effect->setPosition(getPosition() + card->getPosition());
    effect->setRotation(card->getRotation());
    effect->setScale(card->getScale());
    const auto size = card->getContentSize();
    auto* mask = DrawNode::create();
    auto* clip = ClippingNode::create(mask);
    effect->addChild(clip);
    card->retain();
    removeCard(instanceId);
    clip->addChild(card);
    card->release();
    card->setInteractionEnabled(false);
    card->setPosition(Vec2::ZERO);
    card->setRotation(0);
    card->setScale(1);
    card->setVisible(true);

    // A jagged edge sweeps up the card. Each fragment starts at that edge.
    const float bottom = -size.height * 0.5f - 16;
    const float top = -bottom;
    constexpr float sweep = 0.52f;
    constexpr int columns = 12;
    const float step = size.width / columns;
    const auto edge = [](int i) { return float((i * 17 + i * i * 3) % 23 - 11); };
    const auto reveal = [=](float y) {
        mask->clear();
        for (int i = 0; i < columns; ++i) {
            const float x = i * step - size.width * 0.5f;
            const Vec2 a(x, y + edge(i)), b(x + step, y + edge(i + 1));
            const Vec2 c(x + step, top + 16), d(x, top + 16);
            mask->drawTriangle(a, b, c, Color4F::WHITE);
            mask->drawTriangle(a, c, d, Color4F::WHITE);
        }
    };
    reveal(bottom);
    constexpr int rows = 14;
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < columns; ++col) {
            const int n = row * columns + col;
            const float x = (col + 0.5f) * step - size.width * 0.5f;
            const float y = ((row + 0.5f) / rows - 0.5f) * size.height;
            const float start = sweep * (y - bottom - edge(col)) / (top - bottom);
            const float drift = float(n * 37 % 71 - 35);
            auto* shard = DrawNode::create();
            const Color4F color = n % 4 == 0 ? Color4F(1, 0.77f, 0.32f, 1)
                : n % 3 == 0 ? Color4F(0.36f, 0.8f, 0.61f, 1) : Color4F(0.13f, 0.23f, 0.21f, 1);
            shard->drawTriangle(Vec2(-7, -6), Vec2(7, -8), Vec2(drift * 0.18f, 10), color);
            shard->setPosition(Vec2(x, y));
            shard->setVisible(false);
            effect->addChild(shard, 1);
            shard->runAction(Sequence::create(DelayTime::create(start), Show::create(),
                Spawn::create(MoveBy::create(0.34f, Vec2(drift, 28 + n * 13 % 45)),
                    RotateBy::create(0.34f, drift * 5), ScaleTo::create(0.34f, 0),
                    FadeOut::create(0.34f), nullptr), nullptr));
        }
    }
    effect->runAction(Sequence::create(ActionFloat::create(sweep, bottom, top, reveal),
        DelayTime::create(0.36f), RemoveSelf::create(), nullptr));
}

void HandView::setTurnEnded(bool ended) {
    turnEnded_ = ended;
    selectedId_.clear();
    hoveredId_.clear();
    for (auto* card : cards_) {
        card->setTurnEnded(ended);
    }
    layoutCards(true);
}

void HandView::setSelectionHandler(
    std::function<void(const std::string&)> handler) {
    selectionHandler_ = std::move(handler);
}

void HandView::setDragHandler(
    std::function<void(const std::string&, const Vec2&)> handler) {
    dragHandler_ = std::move(handler);
}

void HandView::layoutCards(bool animate) {
    if (cards_.empty()) {
        return;
    }
    basePositions_.clear();
    baseRotations_.clear();
    baseZOrders_.clear();
    const float availableWidth = 920.0f;
    const float spacing = std::min(
        154.0f,
        cards_.size() > 1
            ? availableWidth / static_cast<float>(cards_.size() - 1)
            : 0.0f);
    const float totalWidth =
        spacing * static_cast<float>(cards_.size() - 1);
    const float startX = -totalWidth * 0.5f;
    const bool hasSingleCenter = cards_.size() % 2 == 1;
    const float centerIndex = hasSingleCenter
                                  ? static_cast<float>(cards_.size() / 2)
                                  : static_cast<float>(cards_.size() - 1) * 0.5f;
    basePositions_.reserve(cards_.size());
    baseRotations_.reserve(cards_.size());
    baseZOrders_.reserve(cards_.size());
    for (std::size_t index = 0; index < cards_.size(); ++index) {
        const Vec2 position(
            startX + spacing * static_cast<float>(index),
            -34.0f * std::pow(
                         (static_cast<float>(index) - centerIndex) /
                             std::max(centerIndex, 1.0f),
                         2.0f));
        const float rotation =
            9.0f * (static_cast<float>(index) - centerIndex) /
            std::max(centerIndex, 1.0f);
        basePositions_.push_back(position);
        baseRotations_.push_back(rotation);
        const float distanceFromCenter =
            std::abs(static_cast<float>(index) - centerIndex);
        const int zOrder =
            static_cast<int>(cards_.size() * 2) -
            static_cast<int>(distanceFromCenter * 2.0f);
        baseZOrders_.push_back(zOrder);
        applyCardTransform(index, animate);
    }
}

void HandView::applyCardTransform(std::size_t index, bool animate) {
    if (index >= cards_.size()) {
        return;
    }
    auto* card = cards_[index];
    card->stopAllActions();
    const bool selected = card->instanceId() == selectedId_;
    const bool hovered =
        !selected && !turnEnded_ &&
        card->instanceId() == hoveredId_;
    Vec2 target = basePositions_[index];
    float scale = turnEnded_ ? 0.92f : 1.0f;
    int zOrder = baseZOrders_[index];

    if (turnEnded_) {
        target.y -= 12.0f;
    } else if (selected) {
        const float centerIndex =
            cards_.size() % 2 == 1
                ? static_cast<float>(cards_.size() / 2)
                : static_cast<float>(cards_.size() - 1) * 0.5f;
        const float horizontal =
            (static_cast<float>(index) - centerIndex) /
            std::max(centerIndex, 1.0f);
        target += Vec2(horizontal * 48.0f, 58.0f);
        scale = 1.1f;
        zOrder = 120;
    } else if (hovered) {
        target.y += 38.0f;
        scale = 1.07f;
        zOrder = 100;
    }

    card->setLocalZOrder(zOrder);
    if (animate) {
        card->runAction(Spawn::create(
            MoveTo::create(0.18f, target),
            RotateTo::create(0.18f, baseRotations_[index]),
            ScaleTo::create(0.18f, scale),
            nullptr));
    } else {
        card->setPosition(target);
        card->setRotation(baseRotations_[index]);
        card->setScale(scale);
    }
}

void HandView::updateHoverState(const Vec2& localPosition) {
    if (turnEnded_ || !selectedId_.empty()) {
        if (!hoveredId_.empty()) {
            for (auto* card : cards_) {
                if (card->instanceId() == hoveredId_) {
                    card->setHovered(false);
                    break;
                }
            }
            hoveredId_.clear();
            layoutCards(true);
        }
        return;
    }

    std::string nextHovered;
    int bestZOrder = std::numeric_limits<int>::min();
    for (std::size_t index = 0; index < cards_.size(); ++index) {
        Vec2 local = localPosition - basePositions_[index];
        local = local.rotateByAngle(
            Vec2::ZERO,
            -CC_DEGREES_TO_RADIANS(baseRotations_[index]));
        if (!Rect(-81.0f, -117.0f, 162.0f, 234.0f)
                 .containsPoint(local)) {
            continue;
        }
        if (baseZOrders_[index] > bestZOrder) {
            bestZOrder = baseZOrders_[index];
            nextHovered = cards_[index]->instanceId();
        }
    }

    if (nextHovered == hoveredId_) {
        return;
    }
    for (auto* card : cards_) {
        card->setHovered(card->instanceId() == nextHovered);
    }
    hoveredId_ = nextHovered;
    layoutCards(true);
}

}  // namespace frontend::ui
