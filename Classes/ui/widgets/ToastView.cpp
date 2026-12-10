#include "ui/widgets/ToastView.h"

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {

ToastView* ToastView::create() {
    auto view = new (std::nothrow) ToastView();
    if (view && view->init()) {
        view->autorelease();
        return view;
    }
    delete view;
    return nullptr;
}

bool ToastView::init() {
    if (!Node::init()) {
        return false;
    }
    label_ = makeLabel("", 18.0f, accent());
    addChild(label_, 1);
    setOpacity(0);
    return true;
}

void ToastView::show(const std::string& message) {
    stopAllActions();
    label_->setString(message);
    setOpacity(255);
    runAction(Sequence::create(
        DelayTime::create(1.2f),
        FadeOut::create(0.35f),
        nullptr));
}

}  // namespace frontend::ui
