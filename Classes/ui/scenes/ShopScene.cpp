#include "ui/scenes/ShopScene.h"
#include "ui/scenes/ReplayScene.h"
#include "ui/runtime/ReplayTimeline.h"

#include <algorithm>
#include <cmath>

#include "core/GameplayData.h"
#include "ui/CardPresentation.h"
#include "ui/RelicPresentation.h"
#include "ui/SceneNavigator.h"
#include "ui/UiFactory.h"
#include "ui/UiTheme.h"
#include "ui/assets/AssetLibrary.h"
#include "ui/runtime/AdventureRuntime.h"
#include "ui/runtime/CoopNetworkRuntime.h"
#include "ui/scenes/AdventureMapScene.h"
#include "ui/AdventurePresentation.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardView.h"

USING_NS_CC;

namespace frontend {
using ui::runtime::Choice;
namespace {

constexpr float kSlotWidth = 168.0f;
constexpr float kSlotHeight = 246.0f;
constexpr float kShelfWidth = 1100.f;
constexpr float kShelfHeight = 660.f;
constexpr float kMerchantWidth = 300.0f;
constexpr float kMerchantHeight = 350.0f;

struct ItemText {
    std::string name;
    std::string description;
};

ItemText itemText(const ShopItemView& slot) {
    if (slot.type == "RELIC") {
        const auto relic = ui::relicPresentation(slot.itemId);
        return {relic.name, relic.description};
    }
    if (slot.type == "POTION") {
        const auto& potions = gameplayData().potions;
        const auto it = potions.find(slot.itemId);
        if (it != potions.end()) return {it->second.name, it->second.description};
        return {slot.itemId, "药水效果暂不可用"};
    }
    return {slot.itemId, {}};
}

std::string disabledReasonText(const std::string& reason) {
    if (reason.empty()) return {};
    if (reason == "NOT_ENOUGH_GOLD") return "金币不足";
    if (reason == "POTION_SLOTS_FULL") return "药水栏已满";
    if (reason == "DECK_FULL") return "牌组已满";
    if (reason == "RELIC_ALREADY_OWNED") return "已拥有该遗物";
    if (reason == "SHOP_ITEM_SOLD") return "已售出";
    return reason;
}

std::string resolutionText(const std::string& code) {
    if (code == "PURCHASED") return "本轮购买已完成";
    if (code == "SKIPPED") return "本轮无人购买";
    if (code == "SAME_SHOP_ITEM") return "双方选中了同一件商品，本轮未成交";
    if (code == "SHOP_TRANSACTION_REJECTED")
        return "购买组合无效，双方均未扣款或获得商品";
    return {};
}

struct ShopPosition {
    Vec2 center;
    float priceY;
};

}  // namespace

Scene* ShopScene::createScene(bool multiplayer, bool localPlayerIsHost) {
    return ui::makeNode(&ShopScene::initWithOptions, multiplayer, localPlayerIsHost, nullptr);
}

ui::BattleHudData ShopScene::makeHudData() const {
    if (replay_) return ui::replayHud(*replay_, "商店", "map_shop");
    return ui::adventureHud(multiplayer_, "商店", "map_shop");
}

bool ShopScene::initWithOptions(bool multiplayer, bool localPlayerIsHost,
        std::shared_ptr<const ui::runtime::ReplayCursor> replay) {
    replay_ = std::move(replay);
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    if (!replay_) request_.bind(multiplayer_);
    const Size visible =
        ui::layoutBounds().size;
    const Vec2 origin =
        ui::layoutBounds().origin;
    const Vec2 center = ui::visibleCenter();
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(8, 10, 11, 255)));

    if (auto* background = ui::addSceneBackground(this, "shop_merchant_room_hd"))
        background->getTexture()->setAntiAliasTexParameters();

    const auto characterId = replay_ ? ui::characterArtworkId(replay_->frame().state.characterId)
                                     : ui::adventureCharacter(multiplayer_);
    const float floorY = origin.y + visible.height * .48f;
    ui::addSprite(this, ui::AssetLibrary::characterShop(characterId), Size(250, 310), Vec2(center.x - 255.f, floorY), 0);

    const Size merchantSize(kMerchantWidth, kMerchantHeight);
    const Rect merchantHit = ui::centeredRect(Vec2::ZERO, merchantSize);
    auto* merchantRoot = Node::create();
    merchantRoot->setContentSize(merchantSize);
    merchantRoot->setPosition(Vec2(center.x + 256.f, floorY));
    addChild(merchantRoot, 2);
    const char* portrait = "asset-library/characters/merchant.png";
    auto* outline = ui::addSprite(merchantRoot, portrait, Size(kMerchantWidth + 14, kMerchantHeight + 14), Vec2::ZERO, 1);
    if (outline) {
        outline->setColor(Color3B::WHITE);
        outline->setOpacity(235);
        outline->setVisible(false);
    }
    ui::addSprite(merchantRoot, portrait, merchantSize, Vec2::ZERO, 2);
    const auto overMerchant = [merchantRoot, merchantHit](Event* event) {
        const auto point = static_cast<EventMouse*>(event)->getLocationInView();
        return merchantHit.containsPoint(merchantRoot->convertToNodeSpace(point));
    };
    const auto closed = [this] { return !inventoryBoard_->isVisible(); };
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [outline, overMerchant](Event* event) {
        if (outline) outline->setVisible(overMerchant(event));
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, merchantRoot);
    ui::bindTap(merchantRoot, merchantHit, [this] { setInventoryOpen(true); }, closed);

    const ui::BattleHudData hudData = makeHudData();
    hud_ = ui::attachRoomHud(this, hudData, localPlayerIsHost_, "商店", 120);

    inventoryBoard_ = Node::create();
    inventoryBoard_->setVisible(false);
    addChild(inventoryBoard_, 10);
    const float boardLeft = origin.x + 110.0f;
    const float boardRight =
        origin.x + visible.width - 110.0f;
    const float boardBottom = origin.y + 105.0f;
    const float boardTop =
        origin.y + visible.height - 130.0f;
    auto board = Sprite::create(
        ui::AssetLibrary::sceneBackground(
            "shop_inventory_rug"));
    if (board) {
        const Size boardSize(
            boardRight - boardLeft,
            boardTop - boardBottom);
        board->setScaleX(
            boardSize.width / board->getContentSize().width);
        board->setScaleY(
            boardSize.height / board->getContentSize().height);
        board->setPosition(
            Vec2(
                (boardLeft + boardRight) * 0.5f,
                (boardBottom + boardTop) * 0.5f));
        board->setOpacity(246);
        inventoryBoard_->addChild(board);
    }

    itemLayer_ = Node::create();
    inventoryBoard_->addChild(itemLayer_, 1);

    hint_ = ui::addCenteredLabel(inventoryBoard_, "", 17, Vec2(center.x, origin.y + 150),
                                 Color4B(238, 229, 207, 245), Size(1040, 82), 2, TextVAlignment::TOP);
    hint_->enableOutline(Color4B(8, 10, 10, 230), 2);
    if (replay_) {
        inventoryBoard_->setVisible(true);
        slots_ = replay_->frame().shop;
        hint_->setString(resolutionText(replay_->frame().shopResolution));
        rebuildItems();
        return true;
    }

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    if (multiplayer_) {
        const Vec2 checkout(center.x, origin.y + 64.f);
        auto* frame = ui::makePanel(Size(204, 54), Color4B(23, 48, 38, 245), Color4B(174, 147, 92, 255));
        frame->setPosition(checkout);
        inventoryBoard_->addChild(frame, 2);
        purchase_ = ui::makeMenuButton("√  提交购买", checkout, [this] {
            if (selected_ && !request_.pending()) submitShopAction(Choice::SubmitPurchase, *selected_);
        }, 25.f, Color4B(123, 242, 146, 255));
        purchase_->setDisabledColor(Color3B(132, 148, 135));
        menu->addChild(purchase_);
        cancel_ = ui::makeMenuButton("取消选择", checkout - Vec2(186, 0), [this] {
            selected_.reset();
            shopNotice_.clear();
            refreshHint();
        }, 18.f);
        menu->addChild(cancel_);
        refreshHint();
    }
    auto leave = ui::makeMenuButton(
        multiplayer_ ? "离开商店" : "前进",
        Vec2(origin.x + visible.width - 120.0f,
             origin.y + 70.0f),
        [this] { submitShopAction(Choice::LeaveShop); },
        20.0f);
    menu->addChild(leave);
    inventoryBoard_->addChild(menu, 3);

    roomMenu_ = ui::makeRibbonProceedButton(
        Vec2(origin.x + visible.width - 130.0f,
             origin.y + 120.0f),
        [this] { submitShopAction(Choice::LeaveShop); });
    addChild(roomMenu_, 16);

    inventoryBack_ = ui::makeRibbonBackButton(
        Vec2(origin.x + 90.0f, origin.y + 72.0f),
        [this] { setInventoryOpen(false); });
    inventoryBack_->setVisible(false);
    addChild(inventoryBack_, 16);

    if (multiplayer_) scheduleUpdate();
    refreshShop();
    return true;
}

void ShopScene::setInventoryOpen(bool open) {
    if (open) {
        inventoryInputLockUntil_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
        refreshHint();
    }
    inventoryBoard_->setVisible(open);
    inventoryBack_->setVisible(open);
    roomMenu_->setVisible(!open);
}

void ShopScene::refreshShop() {
    if (multiplayer_) {
        const auto& network = ui::runtime::CoopNetworkRuntime::instance();
        if (!network.hasChapter()) return;
        const auto& chapter = network.chapter();
        const auto phase = chapter.value("phase", std::string{});
        if (ui::leaveChapterRoom(this, phase, localPlayerIsHost_) || phase != "SHOP") return;
        const auto revision = chapter.value("revision", std::uint64_t{0});
        if (revision == renderedRevision_ || !chapter.contains("shopView")) return;
        renderedRevision_ = revision;
        const auto& shop = chapter.at("shopView");
        slots_ = ui::runtime::shopSlots(shop);
        partnerLeft_ = false;
        for (const auto& choice : ui::runtime::shopSelections(shop))
            if (choice.playerId != network.localPlayerId() && choice.choice == "LEFT") partnerLeft_ = true;
        if (selected_ && (*selected_ >= slots_.size() || !slots_[*selected_].available)) {
            if (!request_.pending()) shopNotice_ = "商品已售出或不可购买，请重新选择。";
            selected_.reset();
        }
    } else {
        auto& runtime = ui::runtime::AdventureRuntime::instance();
        if (runtime.adventure().phase != "SHOP") {
            ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
            return;
        }
        slots_ = runtime.controller().getShopView().slots;
    }
    rebuildItems();
    hud_->refresh(makeHudData());
    refreshHint();
}

void ShopScene::rebuildItems() {
    highlights_.assign(slots_.size(), nullptr);
    itemLayer_->removeAllChildren();
    itemNames_.assign(slots_.size(), {});
    const Size visible =
        ui::layoutBounds().size;
    const Vec2 origin =
        ui::layoutBounds().origin;
    // Keep the backend indices (including sold slots) for both purchases and markers.
    const auto countType = [this](const char* type) {
        return static_cast<int>(std::count_if(slots_.begin(), slots_.end(),
            [type](const ShopItemView& slot) { return slot.type == type; }));
    };
    const int cards = countType("CARD");
    const int relics = countType("RELIC");
    const int potions = countType("POTION");
    const int top = std::min(cards, (cards + 3) / 2);
    const int bottom = cards - top;
    const float scale = std::clamp(std::min((visible.height - 334.f) / kShelfHeight,
        (visible.width - 220.f) * .8f / kShelfWidth), 0.1f, 1.f);
    const Vec2 shelfOrigin(origin.x + (visible.width - kShelfWidth * scale) * .5f,
        origin.y + 196.f + (visible.height - 334.f - kShelfHeight * scale) * .5f);
    itemLayer_->setScale(scale);
    itemLayer_->setPosition(shelfOrigin);
    // Align the two rare cards under the first two of five common cards.
    const float split = kShelfWidth * 2.f / 5.f;
    int cardIndex = 0, relicIndex = 0, potionIndex = 0;
    std::vector<ShopPosition> positions;
    positions.reserve(slots_.size());
    const std::string characterId = replay_ ? ui::characterArtworkId(replay_->frame().state.characterId)
                                            : ui::adventureCharacter(multiplayer_);
    for (const auto& slot : slots_) {
        const bool cardSlot = slot.type == "CARD";
        const bool relic = slot.type == "RELIC";
        float x, y;
        if (cardSlot) {
            const bool upper = cardIndex < top;
            const int column = upper ? cardIndex : cardIndex - top;
            const float width = upper ? kShelfWidth : split;
            x = width * (column + .5f) / (upper ? top : bottom);
            y = upper ? 522.f : 188.f;
            ++cardIndex;
        } else {
            const int column = relic ? relicIndex++ : potionIndex++;
            x = split + (kShelfWidth - split) * (column + .5f) / (relic ? relics : potions);
            y = relic ? 284.f : 124.f;
        }
        const float priceY = y - (cardSlot ? 140.f : 54.f);
        positions.push_back({Vec2(x, y), priceY});
        if (slot.sold) continue;
        const Rect hit = cardSlot
            ? Rect(-kSlotWidth / 2, -kSlotHeight / 2, kSlotWidth, kSlotHeight)
            : Rect(-52.f, -69.f, 104.f, 113.f);
        auto root = Node::create();
        root->setContentSize(hit.size);
        root->setPosition(Vec2(x, y));
        itemLayer_->addChild(root, 2);

        ItemText text;
        const auto select = [this, index = slot.slotIndex] { selectSlot(index); };
        if (cardSlot) {
            const auto found = cardCatalog().find(slot.itemId);
            if (found == cardCatalog().end()) continue;
            auto view = ui::cardViewData(found->second, characterId, "shop-" + std::to_string(slot.slotIndex));
            view.playable = slot.available;
            if (auto* card = ui::CardView::create(view)) {
                card->setCardScale(1.08f);
                if (!replay_) card->setClickHandler([select](const std::string&) { select(); });
                root->addChild(card, 2);
            }
            text = {view.name, view.description};
        } else {
            text = itemText(slot);
            const auto path = relic ? ui::AssetLibrary::relicArtwork(slot.itemId)
                                    : ui::AssetLibrary::potionArtwork(slot.itemId);
            const float side = relic ? 78.f : 66.f;
            if (auto* icon = ui::addSprite(root, path, Size(side, side), Vec2::ZERO, 2))
                icon->setOpacity(slot.available ? 255 : 135);
            else
                ui::addLabel(root, text.name, 16, Vec2::ZERO, Color4B::WHITE);
        }

        if (multiplayer_ && !replay_) {
            itemNames_[slot.slotIndex] = text.name;
            auto* highlight = ui::makePanel(Size(hit.size.width + 10, hit.size.height + 10),
                Color4B(58, 168, 86, 52), Color4B(123, 242, 146, 255));
            highlight->setPosition(Vec2(x, y));
            highlight->setVisible(false);
            itemLayer_->addChild(highlight, 1);
            highlights_[slot.slotIndex] = highlight;
        }

        auto* priceLabel = ui::makeLabel(std::to_string(slot.price), 21.f,
            slot.available ? Color4B(255, 246, 215, 255) : Color4B(244, 139, 116, 255));
        priceLabel->enableOutline(Color4B(24, 30, 26, 245), 2.f);
        const Vec2 coinPosition(x - priceLabel->getContentSize().width * .5f - 3.f, priceY);
        auto* coin = ui::addSprite(itemLayer_, ui::AssetLibrary::uiArtwork("top_bar_gold"), Size(23, 23), coinPosition, 1);
        priceLabel->setPosition(x + (coin ? 14.f : 0.f), priceY);
        itemLayer_->addChild(priceLabel, 1);

        if (replay_) continue;
        const auto unavailable = disabledReasonText(slot.disabledReason);
        const auto detail = text.name + "\n" + text.description + "\n价格：" + std::to_string(slot.price) +
                            (unavailable.empty() ? "" : " · " + unavailable);
        auto hover = EventListenerMouse::create();
        hover->onMouseMove =
            [this, root, detail, cardSlot, hit, hovered = false](Event* event) mutable {
                auto* mouse = dynamic_cast<EventMouse*>(event);
                if (!mouse || !inventoryBoard_->isVisible()) return;
                const bool inside = hit.containsPoint(
                    root->convertToNodeSpace(mouse->getLocationInView()));
                if (inside == hovered) return;
                hovered = inside;
                if (!cardSlot) root->setScale(inside ? 1.075f : 1.f);
                if (request_.pending()) return;
                if (inside) hint_->setString(detail);
                else if (hint_->getString() == detail) refreshHint();
            };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            hover, root);

        if (!cardSlot) ui::bindTap(root, hit, select, [this] { return inventoryBoard_->isVisible(); },
            [this, detail](Vec2, bool show) {
                if (show) hint_->setString(detail);
                else if (hint_->getString() == detail) refreshHint();
            });
    }

    if (!multiplayer_) return;
    const auto* network = replay_ ? nullptr : &ui::runtime::CoopNetworkRuntime::instance();
    const auto selections = replay_ ? replay_->frame().selections
        : ui::runtime::shopSelections(network->chapter().at("shopView"));
    const auto local = replay_ ? replay_->run->entry.players[replay_->viewer].id : network->localPlayerId();
    for (const auto& selection : selections) {
        const int slotIndex = selection.slotIndex;
        if (selection.choice != "BUY" || slotIndex < 0 || slotIndex >= static_cast<int>(slots_.size())) continue;
        const auto playerId = selection.playerId;
        std::string character = "ironclad";
        if (replay_) {
            for (const auto& player : replay_->run->entry.players)
                if (player.id == playerId) character = ui::characterArtworkId(player.character);
        } else {
            for (const auto& player : network->roomMembers())
                if (player.playerId == playerId && player.characterId) character = ui::characterArtworkId(*player.characterId);
        }
        const auto& position = positions[slotIndex];
        const float x = position.center.x;
        const float markY = position.priceY - 31.f;
        const bool mine = playerId == local;
        const float markX = x + (mine ? -40.f : 40.f);
        if (ui::addSprite(itemLayer_, ui::AssetLibrary::characterIcon(character), Size(32, 32),
                          Vec2(markX - 16, markY), 3)) {
            auto* name = ui::addLabel(itemLayer_, mine ? "你" : "队友", 12, Vec2(markX + 17, markY),
                                      Color4B(245, 233, 207, 255), Size::ZERO, 4);
            name->enableOutline(Color4B(8, 9, 9, 220), 2);
        }
    }
}

void ShopScene::selectSlot(std::size_t index) {
    if (!inventoryBoard_->isVisible()) {
        return;
    }
    if (std::chrono::steady_clock::now() <
        inventoryInputLockUntil_) {
        return;
    }
    if (index >= slots_.size() || slots_[index].sold) {
        return;
    }
    if (!multiplayer_) {
        submitShopAction(Choice::BuyItem, index);
        return;
    }
    if (request_.pending()) return;
    shopNotice_.clear();
    if (!slots_[index].available) {
        shopNotice_ = disabledReasonText(slots_[index].disabledReason);
        selected_.reset();
    } else if (selected_ == index) {
        selected_.reset();
    } else {
        selected_ = index;
    }
    refreshHint();
}

void ShopScene::submitShopAction(Choice kind, std::size_t index) {
    if (replay_ || request_.pending()) return;
    shopNotice_.clear();
    if (!request_.submit({kind, index})) {
        if (multiplayer_) {
            shopNotice_ = "无法发送商店操作，请重试。";
            refreshHint();
        } else if (hint_ && kind == Choice::BuyItem) {
            hint_->setString(disabledReasonText(request_.errorCode()));
        }
        return;
    }
    if (request_.pending()) {
        if (kind == Choice::LeaveShop) selected_.reset();
        refreshHint();
    }
    else if (kind == Choice::LeaveShop)
        ui::SceneNavigator::replace(AdventureMapScene::createScene(false, true));
    else refreshShop();
}

void ShopScene::refreshHint() {
    if (!hint_) {
        return;
    }
    if (!multiplayer_) {
        hint_->setString(ui::touchLayout ? "长按商品查看效果，轻触购买。" : "悬停商品查看效果，点击购买。");
        return;
    }
    const bool enabled = selected_.has_value() && !request_.pending();
    purchase_->setEnabled(enabled);
    cancel_->setEnabled(enabled);
    for (std::size_t i = 0; i < highlights_.size(); ++i)
        if (highlights_[i]) highlights_[i]->setVisible(selected_ == i);

    std::string hint;
    if (request_.pending()) {
        hint = "正在等待房主确认。";
    } else if (!shopNotice_.empty()) {
        hint = shopNotice_;
    } else if (selected_) {
        const auto cost = slots_[*selected_].price;
        const int gold = ui::runtime::CoopNetworkRuntime::instance().chapter().value("gold", 0);
        hint = "已选 " + itemNames_[*selected_] + "   ·   花费 " + std::to_string(cost) +
               " 金币   ·   购买后剩余 " + std::to_string(gold - cost) + " 金币";
    } else {
        hint = ui::touchLayout ? "长按查看效果，轻触选择或取消，再点 √ 提交购买。" : "点击商品选择，再点 √ 提交购买。再次点击可取消选择。";
    }
    if (partnerLeft_) hint += "\n队友已离开商店，你可以继续购物。";
    hint_->setString(hint);
}

void ShopScene::update(float delta) {
    if (!multiplayer_ || Director::getInstance()->getRunningScene() != this) return;
    if (!ui::pumpCoopScene(this)) return;
    if (const auto response = request_.poll(delta)) {
        if (response->success) {
            if (selected_) shopNotice_ = "购买成功。";
            selected_.reset();
        } else {
            selected_.reset();
            shopNotice_ = response->errorCode == "STALE_STATE"
                ? "库存已更新，请重新选择。" : disabledReasonText(response->errorCode);
            if (shopNotice_.empty()) shopNotice_ = "商店操作未成功，请重试。";
        }
        refreshHint();
    }
    refreshShop();
}

}  // namespace frontend
