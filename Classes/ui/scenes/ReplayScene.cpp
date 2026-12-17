#include "ui/scenes/ReplayScene.h"

#include "ui/AdventurePresentation.h"
#include "ui/CocosGUI.h"
#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/scenes/BattleScene.h"
#include "ui/scenes/RestSiteScene.h"
#include "ui/scenes/RewardScene.h"
#include "ui/scenes/ShopScene.h"

USING_NS_CC;

namespace frontend {
namespace {
using namespace ui::runtime;
constexpr std::size_t pageSize = 6;
const Color4B gold(243, 204, 125, 255);
const Color4B cream(245, 234, 211, 255);

Vec2 center() {
    auto* director = Director::getInstance();
    const auto size = director->getVisibleSize();
    return director->getVisibleOrigin() + Vec2(size.width / 2, size.height / 2);
}

Label* caption(Node* parent, const std::string& text, Vec2 pos, float width, float font, Color4B color) {
    auto* label = ui::addLabel(parent, text, font, pos, color, Size(width, font * 1.8f));
    label->setHorizontalAlignment(TextHAlignment::CENTER);
    label->setVerticalAlignment(TextVAlignment::CENTER);
    label->setOverflow(Label::Overflow::SHRINK);
    return label;
}

std::string roleName(const std::string& id) {
    return ui::characterArtworkId(id) == "silent" ? "静默猎手" : "铁甲勇士";
}

std::string resultName(const std::string& phase) {
    if (phase == "VICTORY") return "通关";
    if (phase == "DEFEAT") return "战败";
    if (phase == "ABORTED") return "中止";
    return "关卡结束";
}

using Cursor = std::shared_ptr<ReplayCursor>;

template<class T>
T* roomScene(const Cursor& cursor) {
    auto* scene = new (std::nothrow) T();
    if (scene && scene->initWithOptions(cursor->run->entry.cooperative(), cursor->viewer == 0, cursor)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

// Only this overlay can advance the recording. Room scenes receive a const cursor.
class PlaybackBar final : public Node {
public:
    static PlaybackBar* find(Scene* scene) {
        return dynamic_cast<PlaybackBar*>(scene->getChildByName("replay-controls"));
    }

    void previewMap() {
        if (busy()) return;
        ui::SceneNavigator::push(AdventureMapScene::createReplay(cursor_->run, cursor_->current().node.id));
    }

    void previewDeck() {
        if (busy()) return;
        const auto& state = cursor_->frame().state;
        showCards(ui::deckBrowser(state.masterDeck, ui::characterArtworkId(state.characterId),
                                   "复盘牌组 · 点击卡牌查看详情"));
    }

    void showCards(ui::CardGridPanel* panel) {
        if (!panel || busy()) return;
        // Pause the end-of-room timer and hide the controls behind the browser.
        pause();
        setVisible(false);
        panel->setCloseHandler([this, panel] {
            setVisible(true);
            resume();
            panel->removeFromParent();
        });
        getParent()->addChild(panel, ReplayScene::Browser);
    }

    static Scene* createRoom(const Cursor& cursor) {
        Scene* scene = nullptr;
        const auto& frame = cursor->frame();
        const auto& phase = frame.state.phase;
        if (phase == "BATTLE" && frame.battle) scene = roomScene<BattleScene>(cursor);
        else if (phase == "SHOP") scene = roomScene<ShopScene>(cursor);
        else if (phase == "REST") scene = roomScene<RestSiteScene>(cursor);
        else if (phase == "REWARD" || phase == "RELIC_REWARD" || phase == "POTION_REWARD")
            scene = roomScene<RewardScene>(cursor);
        if (!scene) {
            scene = Scene::create();
            scene->addChild(LayerColor::create(Color4B(16, 26, 27, 255)));
            auto* hud = ReplayScene::makeHud(scene, ui::replayHud(*cursor, "种子复盘"));
            scene->addChild(hud, ReplayScene::Hud);
            const auto title = cursor->done() ? resultName(phase) : "等待队友";
            ui::addLabel(scene, title, 42.f, center() + Vec2(0, 48), gold);
            caption(scene, cursor->action().caption, center() - Vec2(0, 34), 960.f, 26.f, cream);
        }
        const auto size = Director::getInstance()->getVisibleSize();
        const auto origin = Director::getInstance()->getVisibleOrigin();
        scene->addChild(ui::makeInputBlocker(size, origin), ReplayScene::BlockRoom);
        auto* bar = PlaybackBar::create();
        bar->cursor_ = cursor;
        bar->battle_ = dynamic_cast<BattleScene*>(scene);
        scene->addChild(bar, ReplayScene::Controls, "replay-controls");
        // Share the row below the HUD with the relics, clear of enemy intents.
        const float width = bar->battle_ ? std::min(1040.f, size.width * .68f) : std::min(1120.f, size.width - 28.f);
        bar->setPosition(bar->battle_ ? origin.x + size.width - width / 2 - 14.f : center().x,
                         origin.y + (bar->battle_ ? size.height - 125.f : 55.f));
        bar->build(width);
        return scene;
    }

private:
    CREATE_FUNC(PlaybackBar);
    Cursor cursor_;
    BattleScene* battle_ = nullptr;
    Label* status_ = nullptr;
    Node* next_ = nullptr;
    bool leaving_ = false;

    void build(float w) {
        const float side = w / 2 - 98.f;
        addChild(ui::makePanel(Size(w, 76), Color4B(16, 26, 27, 246), Color4B(154, 120, 73, 245)));
        addChild(ui::makeRectangleButton("返回地图", Vec2(-side, 0), [this] { back(); }, Size(154, 48), 20));
        const bool coop = cursor_->run->entry.cooperative();
        if (coop) {
            addChild(ui::makeRectangleButton(cursor_->viewer ? "切到房主" : "切到队友",
                Vec2(165 - side, 0), [this] {
                    if (!busy() && cursor_->switchViewer()) replace();
                }, Size(148, 48), 19));
        }
        status_ = caption(this, "", Vec2(coop ? 82.f : 0.f, 0), w - (coop ? 550.f : 380.f), 20, gold);
        next_ = ui::makeRectangleButton("下一步", Vec2(side, 0), [this] { next(); }, Size(154, 48), 21);
        next_->setCascadeOpacityEnabled(true);
        addChild(next_);
        refresh();
        if (cursor_->done()) finish();
    }

    void refresh() {
        std::string text = "复盘";
        if (cursor_->run->entry.cooperative()) text += cursor_->viewer ? " · 队友视角" : " · 房主视角";
        status_->setString(text + "   " + std::to_string(cursor_->step) + "/" +
            std::to_string(cursor_->current().steps.size() - 1) + "   " + cursor_->action().caption);
        next_->setVisible(!cursor_->done());
        next_->setOpacity(isScheduled("feedback") ? 110 : 255);
    }

    bool busy() const { return leaving_ || !isVisible() || isScheduled("feedback"); }

    void back() {
        if (leaving_) return;
        leaving_ = true;
        ui::SceneNavigator::pop();
    }

    void replace() {
        leaving_ = true;
        Director::getInstance()->replaceScene(createRoom(cursor_));
    }

    void finish() {
        scheduleOnce([this](float) { back(); }, 1.6f, "map");
    }

    void next() {
        if (busy() || !cursor_->advance()) return;
        if (!battle_ || !cursor_->frame().battle) return replace();
        battle_->playReplayStep();
        schedule([this](float) {
            if (leaving_ || battle_->playingFeedback()) return;
            unschedule("feedback");
            if (cursor_->done()) {
                status_->setString(status_->getString() + " · " + resultName(cursor_->frame().state.phase));
                finish();
            } else if (cursor_->frame().state.phase != "BATTLE") {
                replace();
            } else refresh();
        }, "feedback");
        refresh();
    }
};
} // namespace

ui::BattleHud* ReplayScene::makeHud(Scene* scene, const ui::BattleHudData& data) {
    return ui::BattleHud::create(data,
        [scene] { if (auto* bar = PlaybackBar::find(scene)) bar->previewMap(); },
        [scene] { if (auto* bar = PlaybackBar::find(scene)) bar->previewDeck(); },
        {});
}

void ReplayScene::showCards(Scene* scene, ui::CardGridPanel* panel) {
    if (auto* bar = PlaybackBar::find(scene)) bar->showCards(panel);
}

void ReplayScene::openRoom(std::shared_ptr<const ReplayTimeline> run, int nodeId) {
    for (std::size_t i = 0; i < run->rooms.size(); ++i) {
        if (run->rooms[i].node.id != nodeId) continue;
        ui::SceneNavigator::push(PlaybackBar::createRoom(std::make_shared<ReplayCursor>(ReplayCursor{run, i})));
        return;
    }
}

bool ReplayScene::init() {
    if (!Scene::init()) return false;
    const auto size = Director::getInstance()->getVisibleSize();
    auto* sheet = Node::create();
    addChild(LayerColor::create(ui::background()), -1);
    sheet->setPosition(center());
    sheet->setScale(std::min({1.f, size.width / 1350.f, size.height / 850.f}));
    addChild(sheet);
    ui::addLabel(sheet, "种子复盘", 46, Vec2(0, 366), ui::ink());
    ui::addLabel(sheet, "本机冒险记录  ·  联机记录保存在房主电脑上", 19, Vec2(0, 311), ui::inkMuted());
    sheet->addChild(ui::makeRibbonBackButton(Vec2(-557, -355), [this] {
        if (loading_.valid()) return;
        Director::getInstance()->setClearColor(ui::toColor4F(ui::background()));
        ui::SceneNavigator::pop();
    }));
    rows_ = Node::create();
    sheet->addChild(rows_);
    hint_ = caption(sheet, "", Vec2(0, -287), 1020, 19, ui::danger());
    try {
        entries_ = listHistory();
        drawPage();
    } catch (const std::exception&) {
        hint_->setString("无法读取本地复盘目录。");
    }
    return true;
}

void ReplayScene::drawPage() {
    rows_->removeAllChildren();
    if (entries_.empty()) {
        ui::addLabel(rows_, "暂无冒险记录", 32, Vec2(0, 30), ui::accent());
        ui::addLabel(rows_, "完成一次单机冒险或作为房主结束联机冒险后，记录会显示在这里。", 20, Vec2(0, -28), ui::inkMuted());
        return;
    }
    const auto pages = (entries_.size() + pageSize - 1) / pageSize;
    ui::addLabel(rows_, "名称 / 记录时间", 19, Vec2(-469, 248), ui::inkMuted());
    ui::addLabel(rows_, "模式 / 角色", 19, Vec2(-177, 248), ui::inkMuted());
    ui::addLabel(rows_, "进度 / 结果", 19, Vec2(62, 248), ui::inkMuted());
    ui::addLabel(rows_, "种子", 19, Vec2(267, 248), ui::inkMuted());
    const auto first = page_ * pageSize;
    for (auto i = first; i < std::min(entries_.size(), first + pageSize); ++i) {
        const auto& e = entries_[i];
        auto* row = ui::makePanel(Size(1260, 74), i % 2 ? ui::panelSecondary() : ui::panel());
        row->setPosition(0, 185.f - (i - first) * 79.f);
        rows_->addChild(row);
        caption(row, e.name, Vec2(-469, e.name == e.time ? 0 : 12), 300, 21, ui::ink());
        if (e.name != e.time) caption(row, e.time, Vec2(-469, -16), 300, 15, ui::inkMuted());
        ui::addLabel(row, e.cooperative() ? "联机" : "单机", 16, Vec2(-177, 14), ui::accent());
        auto roles = roleName(e.players.front().character);
        if (e.cooperative()) roles += " / " + roleName(e.players.back().character);
        caption(row, roles, Vec2(-177, -13), 265, 19, ui::ink());
        ui::addLabel(row, "第 " + std::to_string(e.floor) + " 层  ·  " + resultName(e.result), 20, Vec2(62, 0));
        ui::addLabel(row, std::to_string(e.seed), 20, Vec2(267, 0), ui::inkMuted());
        row->addChild(ui::makeRectangleButton("改名", Vec2(427, 0), [this, i] { editName(i); }, Size(100, 44), 19));
        row->addChild(ui::makeRectangleButton("查看地图", Vec2(551, 0), [this, i] { open(i); }, Size(124, 44), 19));
    }
    ui::addLabel(rows_, std::to_string(page_ + 1) + " / " + std::to_string(pages), 21, Vec2(0, -355));
    if (page_) rows_->addChild(ui::makeRectangleButton("上一页", Vec2(-167, -355), [this] {
        if (!loading_.valid()) { --page_; drawPage(); }
    }, Size(140, 48), 20));
    if (page_ + 1 < pages) rows_->addChild(ui::makeRectangleButton("下一页", Vec2(167, -355), [this] {
        if (!loading_.valid()) { ++page_; drawPage(); }
    }, Size(140, 48), 20));
}

void ReplayScene::editName(std::size_t index) {
    if (loading_.valid()) return;
    auto* modal = Node::create();
    addChild(modal, 10);
    modal->addChild(LayerColor::create(Color4B(0, 0, 0, 154)));
    modal->addChild(ui::makeInputBlocker(Director::getInstance()->getVisibleSize()), 1);
    auto* panel = ui::makePanel(Size(670, 344));
    panel->setPosition(center());
    modal->addChild(panel, 2);
    ui::addLabel(panel, "修改复盘名称", 28, Vec2(0, 115));
    auto* field = cocos2d::ui::TextField::create("输入名称", ui::fontPath(), 22);
    field->setMaxLengthEnabled(true);
    field->setMaxLength(32);
    field->ignoreContentAdaptWithSize(false);
    field->setTouchEnabled(true);
    field->setTouchAreaEnabled(true);
    field->setTouchSize(Size(566, 56));
    field->setCursorEnabled(true);
    field->setContentSize(Size(566, 56));
    field->setTextAreaSize(Size(566, 56));
    field->setTextVerticalAlignment(TextVAlignment::CENTER);
    field->setTextColor(ui::ink());
    field->setPlaceHolderColor(ui::inkMuted());
    field->setString(entries_[index].name);
    field->setPosition(Vec2(0, 31));
    auto* border = ui::makePanel(Size(590, 62), ui::background());
    border->setPosition(field->getPosition());
    panel->addChild(border);
    panel->addChild(field, 2);
    auto* message = ui::addLabel(panel, "最多 32 个字，修改名称不会改变种子。", 17, Vec2(0, -33), ui::inkMuted());
    const auto close = [field, modal] {
        field->didNotSelectSelf();
        modal->removeFromParent();
    };
    panel->addChild(ui::makeRectangleButton("取消", Vec2(-111, -107), close, Size(166, 49), 20));
    panel->addChild(ui::makeRectangleButton("保存", Vec2(111, -107), [this, field, index, message, close] {
        const auto name = field->getString();
        try {
            renameHistory(entries_[index], name);
            entries_[index].name = name;
            drawPage();
            close();
        } catch (const std::exception&) {
            message->setString("保存失败，请检查名称是否为空或目录是否可写。");
        }
    }, Size(166, 49), 20));
    field->attachWithIME();
}

void ReplayScene::open(std::size_t index) {
    if (loading_.valid()) return;
    hint_->setString("正在校验记录并还原冒险…");
    try {
        loading_ = std::async(std::launch::async, loadHistory, entries_.at(index));
        scheduleUpdate();
    } catch (const std::exception&) {
        hint_->setString("无法开始读取记录，请稍后重试。");
    }
}

void ReplayScene::update(float) {
    if (loading_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    unscheduleUpdate();
    try {
        auto run = loading_.get();
        hint_->setString("");
        ui::SceneNavigator::push(AdventureMapScene::createReplay(std::move(run)));
    } catch (const std::exception& e) {
        CCLOG("Replay error: %s", e.what());
        hint_->setString("无法还原本局，记录可能已损坏或与当前游戏版本不兼容。");
    }
}
} // namespace frontend
