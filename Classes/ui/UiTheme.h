#pragma once

#include "cocos2d.h"

namespace frontend::ui {

inline const char* fontPath() {
    return "fonts/simhei.ttf";
}

inline cocos2d::Color4B background() {
    return {238, 231, 216, 255};
}

inline cocos2d::Color4B panel() {
    return {250, 245, 235, 255};
}

inline cocos2d::Color4B panelSecondary() {
    return {228, 216, 195, 255};
}

inline cocos2d::Color4B ink() {
    return {32, 22, 16, 255};
}

inline cocos2d::Color4B inkMuted() {
    return {92, 72, 56, 255};
}

inline cocos2d::Color4B border() {
    return {92, 65, 43, 255};
}

inline cocos2d::Color4B accent() {
    return {146, 69, 45, 255};
}

inline cocos2d::Color4B danger() {
    return {176, 48, 42, 255};
}

inline cocos2d::Color4F toColor4F(const cocos2d::Color4B& color) {
    return {
        color.r / 255.0f,
        color.g / 255.0f,
        color.b / 255.0f,
        color.a / 255.0f,
    };
}

inline constexpr float margin = 48.0f;
inline constexpr float panelRadius = 10.0f;

}  // namespace frontend::ui
