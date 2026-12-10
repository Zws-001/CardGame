#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/widgets/CardView.h"

namespace frontend::ui {

class CardGridPanel : public cocos2d::Node {
public:
    enum class Mode {
        Browse,
        Select,
    };

    static CardGridPanel* create(
        const std::string& title,
        const std::string& subtitle,
        Mode mode);
    bool initWithOptions(
        const std::string& title,
        const std::string& subtitle,
        Mode mode);

    void setCards(const std::vector<CardViewData>& cards);
    void setDetailProvider(
        std::function<std::string(std::size_t)> provider);
    void setSelectionHandler(
        std::function<void(std::size_t)> handler);
    void setCloseHandler(std::function<void()> handler);

private:
    void focusCard(std::size_t index);

    Mode mode_ = Mode::Browse;
    std::string title_;
    std::string subtitle_;
    std::vector<CardViewData> cards_;
    std::vector<CardView*> cardViews_;
    std::string focusedCardId_;
    CardView* previewCard_ = nullptr;
    cocos2d::Label* detailLabel_ = nullptr;
    std::function<std::string(std::size_t)> detailProvider_;
    std::function<void(std::size_t)> selectionHandler_;
    std::function<void()> closeHandler_;
};

}  // namespace frontend::ui
