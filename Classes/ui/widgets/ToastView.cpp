#include "ui/widgets/ToastView.h"

#include "ui/UiFactory.h"
#include "ui/UiTheme.h"

USING_NS_CC;

namespace frontend::ui {

bool ToastView::init() {
    if (!Node::init()) {
        return false;
    }
    label_ = addLabel(this, "", 18, Vec2::ZERO, accent(), Size::ZERO, 1);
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
