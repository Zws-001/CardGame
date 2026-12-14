#include "ui/SceneNavigator.h"

USING_NS_CC;

namespace frontend::ui {

void SceneNavigator::replace(Scene* scene, float transitionSeconds) {
    if (!scene) {
        return;
    }
    Director::getInstance()->replaceScene(
        TransitionFade::create(transitionSeconds, scene));
}

void SceneNavigator::push(Scene* scene) {
    if (!scene) {
        return;
    }
    Director::getInstance()->pushScene(scene);
}

void SceneNavigator::pop() {
    Director::getInstance()->popScene();
}

}  // namespace frontend::ui
