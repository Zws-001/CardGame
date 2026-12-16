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
        Discard,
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
    void playSelectionSuccess();

private:
    void focusCard(std::size_t index);
    void confirmFocusedCard();
    void rebuildSelectionPreview();
    void clearSelectionPreview();
    void updateGridPosition();

    Mode mode_ = Mode::Browse;
    std::string title_;
    std::string subtitle_;
    std::vector<CardViewData> cards_;
    std::vector<CardView*> cardViews_;
    cocos2d::Node* cardLayer_ = nullptr;
    cocos2d::Node* selectionPreview_ = nullptr;
    CardView* previewBefore_ = nullptr;
    CardView* previewAfter_ = nullptr;
    cocos2d::DrawNode* selectionArrows_ = nullptr;
    std::string focusedCardId_;
    std::size_t focusedIndex_ = static_cast<std::size_t>(-1);
    CardView* previewCard_ = nullptr;
    cocos2d::Sprite* scrollTrack_ = nullptr;
    cocos2d::Sprite* scrollTrain_ = nullptr;
    cocos2d::Label* emptyLabel_ = nullptr;
    cocos2d::Label* detailLabel_ = nullptr;
    cocos2d::DrawNode* confirmBanner_ = nullptr;
    cocos2d::Node* confirmHit_ = nullptr;
    cocos2d::Label* confirmGlyph_ = nullptr;
    std::function<std::string(std::size_t)> detailProvider_;
    std::function<void(std::size_t)> selectionHandler_;
    std::function<void()> closeHandler_;
    float gridOffset_ = 0.0f;
    float maxGridOffset_ = 0.0f;
    float dragStartY_ = 0.0f;
    float dragLastY_ = 0.0f;
    bool draggingGrid_ = false;
    bool selectionCommitted_ = false;
};

}  // namespace frontend::ui
