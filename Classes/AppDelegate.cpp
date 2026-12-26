/****************************************************************************
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 
 http://www.cocos2d-x.org
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 ****************************************************************************/

#include "AppDelegate.h"
#include <algorithm>
#include "ui/scenes/MainMenuScene.h"
#include "ui/UiFactory.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
#include "platform/android/CCGLViewImpl-android.h"
#else
#include "platform/desktop/CCGLViewImpl-desktop.h"
#endif

// #define USE_AUDIO_ENGINE 1

#if USE_AUDIO_ENGINE
#include "audio/include/AudioEngine.h"
#endif

USING_NS_CC;

static cocos2d::Size designResolutionSize = cocos2d::Size(1600, 1000);

AppDelegate::AppDelegate()
{
}

AppDelegate::~AppDelegate() 
{
#if USE_AUDIO_ENGINE
    AudioEngine::end();
#endif
}

// if you want a different context, modify the value of glContextAttrs
// it will affect all platforms
void AppDelegate::initGLContextAttrs()
{
    // set OpenGL context attributes: red,green,blue,alpha,depth,stencil,multisamplesCount
    GLContextAttrs glContextAttrs = {8, 8, 8, 8, 24, 8, 0};

    GLView::setGLContextAttrs(glContextAttrs);
}

// if you want to use the package manager to install more packages,  
// don't modify or remove this function
static int register_all_packages()
{
    return 0; //flag for packages manager
}

bool AppDelegate::applicationDidFinishLaunching() {
    // initialize director
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    if(!glview) {
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
        glview = GLViewImpl::createWithFullScreen("Spire Adventure");
#else
        glview = GLViewImpl::create("Spire Adventure");
#endif
        if (!glview) {
            cocos2d::log("CardGame startup failed: could not create the OpenGL view.");
            return false;
        }
        director->setOpenGLView(glview);
    }

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
    if (auto* desktopView = dynamic_cast<GLViewImpl*>(glview)) {
        if (!desktopView->isFullscreen()) {
            desktopView->setFullscreen();
        }
    }
#endif

    // turn on display FPS
    director->setDisplayStats(false);

    // set FPS. the default value is 1.0/60 if you don't call this
    director->setAnimationInterval(1.0f / 60);

    // Expand the longer axis while retaining the full reference canvas.
    if (frontend::ui::touchLayout) {
        const auto frame = glview->getFrameSize();
        const auto policy = frontend::ui::expandWidth(frame.width, frame.height, designResolutionSize.width, designResolutionSize.height)
            ? ResolutionPolicy::FIXED_HEIGHT : ResolutionPolicy::FIXED_WIDTH;
        glview->setDesignResolutionSize(designResolutionSize.width, designResolutionSize.height, policy);
        // Reserve the device insets outside the minimum playable area.
        const auto safe = director->getSafeAreaRect().size;
        if (safe.width > 0 && safe.height > 0) {
            const float extra = std::max(designResolutionSize.width / safe.width,
                                         designResolutionSize.height / safe.height);
            if (extra > 1.f)
                glview->setDesignResolutionSize(designResolutionSize.width * extra,
                                                designResolutionSize.height * extra, policy);
        }
        // Cocos assigns the first contact slot zero. Secondary fingers must not
        // activate another control while the primary finger is playing a card.
        auto* guard = EventListenerTouchOneByOne::create();
        guard->setSwallowTouches(true);
        guard->onTouchBegan = [](Touch* touch, Event*) { return touch->getID() != 0; };
        director->getEventDispatcher()->addEventListenerWithFixedPriority(guard, -1);
    } else {
        glview->setDesignResolutionSize(designResolutionSize.width, designResolutionSize.height, ResolutionPolicy::NO_BORDER);
    }
    register_all_packages();

    auto scene = frontend::MainMenuScene::createScene();
    if (!scene) {
        cocos2d::log("CardGame startup failed: could not create the initial scene.");
        return false;
    }

    // run
    director->runWithScene(scene);

    return true;
}

// This function will be called when the app is inactive. Note, when receiving a phone call it is invoked.
void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();

#if USE_AUDIO_ENGINE
    AudioEngine::pauseAll();
#endif
}

// this function will be called when the app is active again
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();

#if USE_AUDIO_ENGINE
    AudioEngine::resumeAll();
#endif
}
