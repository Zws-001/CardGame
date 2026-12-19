#pragma once

#include <string>

#include "cocos2d.h"

namespace frontend::ui {

class ToastView : public cocos2d::Node {
public:
    CREATE_FUNC(ToastView);
    bool init() override;
    void show(const std::string& message);

private:
    cocos2d::Label* label_ = nullptr;
};

}  // namespace frontend::ui
