#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/RelicPresentation.h"

namespace frontend::ui {

class RelicSelectionPanel : public cocos2d::Node {
public:
    static RelicSelectionPanel* create(
        const std::string& title,
        const std::string& subtitle);

    void setRelics(const std::vector<RelicPresentationData>& relics);
    void resetSelection(const std::string& message);
    void setSelectionHandler(
        std::function<void(const std::string&)> handler);
    void setCloseHandler(std::function<void()> handler);
    void setSkipHandler(std::function<void()> handler);

private:
    bool initWithOptions(
        const std::string& title,
        const std::string& subtitle);
    void selectRelic(std::size_t index);
    void refreshSelection();

    struct RelicCard {
        cocos2d::Node* root = nullptr;
        cocos2d::DrawNode* frame = nullptr;
    };

    std::vector<RelicPresentationData> relics_;
    std::vector<RelicCard> cards_;
    cocos2d::Node* relicLayer_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
    std::size_t selectedIndex_ =
        static_cast<std::size_t>(-1);
    bool selectionSent_ = false;
    std::function<void(const std::string&)> selectionHandler_;
    std::function<void()> closeHandler_;
    std::function<void()> skipHandler_;
};

}  // namespace frontend::ui
