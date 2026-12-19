#pragma once

#include <array>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/AdventurePresentation.h"
#include "ui/runtime/ChapterRequest.h"

namespace frontend::ui {
class CardGridPanel;
}

#include <memory>

namespace frontend {
namespace ui::runtime { struct ReplayCursor; }

class RestSiteScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene(
        bool multiplayer = true,
        bool localPlayerIsHost = true);
    bool initWithOptions(bool multiplayer, bool localPlayerIsHost,
                         std::shared_ptr<const ui::runtime::ReplayCursor> replay = {});
    void update(float delta) override;

private:
    std::shared_ptr<const ui::runtime::ReplayCursor> replay_;
    void addCampfire(const cocos2d::Vec2& center);
    void addOptions(const cocos2d::Vec2& center, float promptY);
    void submitRestAction(ui::runtime::Choice kind, std::size_t index = 0);
    void openForgeOverlay();
    void closeForgeOverlay();
    void setActionsEnabled(bool enabled);

    bool multiplayer_ = true;
    bool localPlayerIsHost_ = true;
    std::array<cocos2d::MenuItemLabel*, 2> actionButtons_{};
    ui::CardGridPanel* forgePanel_ = nullptr;
    ui::runtime::ChapterRequest request_;
    cocos2d::Label* hint_ = nullptr;
};

}  // namespace frontend
