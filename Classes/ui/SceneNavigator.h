#pragma once

#include "cocos2d.h"

namespace frontend::ui {

class SceneNavigator {
public:
    static void replace(cocos2d::Scene* scene, float transitionSeconds = 0.2f);
    static void push(cocos2d::Scene* scene);
    static void pop();
};

}  // namespace frontend::ui
