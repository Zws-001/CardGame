#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/widgets/BattleCardView.h"

namespace frontend::ui {

class HandView : public cocos2d::Node {
public:
    CREATE_FUNC(HandView);
    bool init() override;

    void setCards(const std::vector<CardViewData>& cards);
    std::size_t cardCount() const { return cards_.size(); }
    void setEnergyAvailable(int energy);
    void select(const std::string& instanceId);
    void clearSelection();
    bool inReturnZone(const cocos2d::Vec2& world) const;
    void removeCard(const std::string& instanceId);
    void shatterCard();
    void setTurnEnded(bool ended);
    void setSelectionHandler(
        std::function<void(const std::string&)> handler);
    void setDragHandler(
        std::function<void(const std::string&, const cocos2d::Vec2&)> handler);

private:
    void layoutCards(bool animate = false);
    void applyCardTransform(std::size_t index, bool animate);
    void updateHoverState(const cocos2d::Vec2& localPosition);

    std::vector<BattleCardView*> cards_;
    struct CardPose {
        cocos2d::Vec2 position;
        float rotation;
        int z;
        float horizontal;
    };
    std::vector<CardPose> poses_;
    std::function<void(const std::string&)> selectionHandler_;
    std::function<void(const std::string&, const cocos2d::Vec2&)> dragHandler_;
    std::string selectedId_;
    std::string hoveredId_;
    bool turnEnded_ = false;
};

}  // namespace frontend::ui
