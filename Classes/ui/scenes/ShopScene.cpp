#include "ui/scenes/ShopScene.h"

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
#include "ui/scenes/MainMenuScene.h"
#include "ui/scenes/ResultScene.h"
#include "ui/widgets/BattleHud.h"
#include "ui/widgets/CardGridPanel.h"
#include "ui/widgets/CardView.h"

USING_NS_CC;

namespace frontend {
namespace {

constexpr float kSlotWidth = 168.0f;
constexpr float kSlotHeight = 246.0f;
constexpr float kSlotGapX = 194.0f;
constexpr float kSlotGapY = 298.0f;
constexpr std::size_t kColumns = 6;
constexpr float kMerchantWidth = 300.0f;
constexpr float kMerchantHeight = 350.0f;

std::string itemDisplayName(
    const std::string& type,
    const std::string& id) {
    if (type == "CARD") {
        const auto found = gameplayData().cards.find(id);
        return found == gameplayData().cards.end()
                   ? id
                   : found->second.name;
    }
    if (type == "RELIC") {
        return ui::relicPresentation(id).name;
    }
    if (type == "POTION") {
        const auto found = gameplayData().potions.find(id);
        return found == gameplayData().potions.end()
                   ? id
                   : found->second.name;
    }
    return id;
}

std::string itemDescription(
    const std::string& type,
    const std::string& id) {
    if (type == "CARD") {
        const auto found = gameplayData().cards.find(id);
        return found == gameplayData().cards.end()
                   ? "卡牌效果暂不可用"
                   : ui::cardDescription(found->second);
    }
    if (type == "RELIC") {
        return ui::relicPresentation(id).description;
    }
    if (type == "POTION") {
        const auto found = gameplayData().potions.find(id);
        return found == gameplayData().potions.end()
                   ? "药水效果暂不可用"
                   : found->second.description;
    }
    return {};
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
    if (code == "PURCHASED") return "双方购买已原子结算";
    if (code == "SKIPPED") return "本轮无人购买，可以继续选择";
    if (code == "SAME_SHOP_ITEM") return "不能选择同一件商品，请重新选择";
    if (code == "SHOP_TRANSACTION_REJECTED")
        return "购买组合无效，双方均未扣款或获得商品";
    return {};
}

std::string chapterCharacterId(const nlohmann::json& chapter) {
    const std::string id =
        chapter.value("characterId", std::string{});
    return id == "silent" || id == "pathfinder"
               ? "silent"
               : "ironclad";
}

std::vector<Vec2> slotOutline() {
    const float hw = kSlotWidth * 0.5f;
    const float hh = kSlotHeight * 0.5f;
    return {
        Vec2(-hw + 16.0f, -hh),
        Vec2(hw - 16.0f, -hh),
        Vec2(hw, -hh + 16.0f),
        Vec2(hw, hh - 16.0f),
        Vec2(hw - 16.0f, hh),
        Vec2(-hw + 16.0f, hh),
        Vec2(-hw, hh - 16.0f),
        Vec2(-hw, -hh + 16.0f),
    };
}

}  // namespace

Scene* ShopScene::createScene(
    bool multiplayer,
    bool localPlayerIsHost) {
    auto scene = new (std::nothrow) ShopScene();
    if (scene &&
        scene->initWithOptions(
            multiplayer, localPlayerIsHost)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

Scene* ShopScene::createPreviewScene() {
    auto scene = new (std::nothrow) ShopScene();
    if (scene) {
        scene->previewMode_ = true;
    }
    if (scene &&
        scene->initWithOptions(false, true)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

std::string ShopScene::currentCharacterId() const {
    if (previewMode_) {
        if (!gameplayData().players.empty()) {
            const std::string id =
                gameplayData().players.front().characterId;
            return id == "silent" || id == "pathfinder"
                       ? "silent"
                       : "ironclad";
        }
        return "ironclad";
    }
    if (networkMode_) {
        return chapterCharacterId(
            ui::runtime::CoopNetworkRuntime::instance().chapter());
    }
    return ui::runtime::AdventureRuntime::instance()
        .displayCharacterId();
}

ui::BattleHudData ShopScene::makeHudData() const {
    ui::BattleHudData data;
    data.title = "商店";
    data.round = 0;
    data.roomType = "map_shop";
    data.roomName = "商店";
    data.act = 1;
    if (previewMode_) {
        data.characterId = currentCharacterId();
        data.hp = 64;
        data.maxHp = 80;
        data.gold = previewGold_;
        data.deckCount =
            static_cast<int>(previewDeck_.size());
        data.floor = 4;
        data.relicIds = previewRelicIds_;
        data.potionIds = previewPotionIds_;
        data.potionCapacity = previewPotionCapacity_;
        return data;
    }
    if (networkMode_) {
        const auto& chapter =
            ui::runtime::CoopNetworkRuntime::instance().chapter();
        data.characterId = chapterCharacterId(chapter);
        data.hp = chapter.value("hp", 0);
        data.maxHp = chapter.value("maxHp", 0);
        data.gold = chapter.value("gold", 0);
        data.deckCount =
            static_cast<int>(chapter["masterDeck"].size());
        for (const auto& relic : chapter["relicIds"]) {
            if (relic.is_string()) {
                data.relicIds.push_back(
                    relic.get<std::string>());
            }
        }
        for (const auto& potion : chapter["potionIds"]) {
            if (potion.is_string()) {
                data.potionIds.push_back(
                    potion.get<std::string>());
            }
        }
        data.potionCapacity =
            chapter.value("potionCapacity", 3);
        int floor = 1;
        const int currentNodeId =
            chapter.value("currentNodeId", 0);
        for (const auto& node : chapter["map"]["nodes"]) {
            if (node.value("id", 0) == currentNodeId) {
                floor = node.value("floor", 0) + 1;
                break;
            }
        }
        data.floor = floor;
        return data;
    }

    auto& runtime =
        ui::runtime::AdventureRuntime::instance();
    const auto adventure = runtime.adventure();
    data.characterId = runtime.displayCharacterId();
    data.hp = adventure.hp;
    data.maxHp = adventure.maxHp;
    data.gold = adventure.gold;
    data.deckCount =
        static_cast<int>(adventure.masterDeck.size());
    data.relicIds = adventure.relicIds;
    data.potionIds = adventure.potionIds;
    data.potionCapacity = adventure.potionCapacity;
    const auto* node =
        runtime.findNode(adventure.currentNodeId);
    data.floor = node ? node->floor + 1 : 1;
    return data;
}

void ShopScene::refreshHud() {
    if (hud_) {
        hud_->refresh(makeHudData());
    }
}

bool ShopScene::initWithOptions(
    bool multiplayer,
    bool localPlayerIsHost) {
    if (!Scene::init()) {
        return false;
    }
    multiplayer_ = multiplayer;
    localPlayerIsHost_ = localPlayerIsHost;
    networkMode_ = multiplayer_;
    const Size visible =
        Director::getInstance()->getVisibleSize();
    const Vec2 origin =
        Director::getInstance()->getVisibleOrigin();
    const Vec2 center(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height * 0.5f);
    Director::getInstance()->setClearColor(
        ui::toColor4F(Color4B(8, 10, 11, 255)));

    auto background = Sprite::create(
        ui::AssetLibrary::sceneBackground(
            "shop_merchant_room_hd"));
    if (background) {
        background->getTexture()->setAntiAliasTexParameters();
        const float scale = std::max(
            visible.width /
                background->getContentSize().width,
            visible.height /
                background->getContentSize().height);
        background->setScale(scale);
        background->setPosition(center);
        addChild(background, -5);
    }

    const std::string characterId = currentCharacterId();
    if (previewMode_ && !gameplayData().players.empty()) {
        const auto& player = gameplayData().players.front();
        previewDeck_ = player.deck;
        previewRelicIds_ = player.relics;
        previewPotionIds_ = player.potionIds;
        previewPotionCapacity_ =
            std::max(1, gameplayData().shop.capacity);
    }
    auto currentCharacter = ui::AssetLibrary::createSprite(
        ui::AssetLibrary::characterShop(characterId),
        Size(250.0f, 310.0f));
    if (currentCharacter) {
        currentCharacter->setPosition(
            Vec2(origin.x + 545.0f,
                 origin.y + visible.height * 0.48f));
        addChild(currentCharacter, 0);
    }

    auto merchantRoot = Node::create();
    merchantRoot->setContentSize(
        Size(kMerchantWidth, kMerchantHeight));
    merchantRoot->setPosition(
        Vec2(origin.x + visible.width * 0.66f,
             origin.y + visible.height * 0.48f));
    addChild(merchantRoot, 2);
    auto merchantOutline =
        ui::AssetLibrary::createSprite(
            "asset-library/characters/merchant.png",
            Size(
                kMerchantWidth + 14.0f,
                kMerchantHeight + 14.0f));
    if (merchantOutline) {
        merchantOutline->setColor(Color3B::WHITE);
        merchantOutline->setOpacity(235);
        merchantOutline->setVisible(false);
        merchantRoot->addChild(merchantOutline, 1);
    }
    auto merchant = ui::AssetLibrary::createSprite(
        "asset-library/characters/merchant.png",
        Size(kMerchantWidth, kMerchantHeight));
    if (merchant) {
        merchantRoot->addChild(merchant, 2);
    }
    const Rect merchantHitArea(
        -kMerchantWidth * 0.5f,
        -kMerchantHeight * 0.5f,
        kMerchantWidth,
        kMerchantHeight);
    auto merchantHover = EventListenerMouse::create();
    merchantHover->onMouseMove =
        [merchantRoot, merchantOutline, merchantHitArea](Event* event) {
            auto* mouse = dynamic_cast<EventMouse*>(event);
            if (!mouse || !merchantRoot) {
                return;
            }
            const Vec2 local =
                merchantRoot->convertToNodeSpace(
                    mouse->getLocationInView());
            const bool inside =
                merchantHitArea.containsPoint(local);
            if (merchantOutline) {
                merchantOutline->setVisible(inside);
            }
        };
    merchantHover->onMouseDown =
        [this, merchantRoot, merchantHitArea](Event* event) {
            auto* mouse = dynamic_cast<EventMouse*>(event);
            if (!mouse || inventoryOpen_) {
                return;
            }
            if (merchantHitArea.containsPoint(
                    merchantRoot->convertToNodeSpace(
                        mouse->getLocationInView()))) {
                openInventory();
            }
        };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        merchantHover, merchantRoot);
    auto merchantClick =
        EventListenerTouchOneByOne::create();
    merchantClick->setSwallowTouches(true);
    merchantClick->onTouchBegan =
        [merchantRoot, merchantHitArea](Touch* touch, Event*) {
            return merchantHitArea.containsPoint(
                    merchantRoot->convertToNodeSpace(
                        touch->getLocation()));
        };
    merchantClick->onTouchEnded =
        [this, merchantRoot, merchantHitArea](Touch* touch, Event*) {
            if (merchantHitArea.containsPoint(
                        merchantRoot->convertToNodeSpace(
                            touch->getLocation()))) {
                openInventory();
            }
        };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(
        merchantClick, merchantRoot);

    const ui::BattleHudData hudData = makeHudData();
    hud_ = ui::BattleHud::create(
        hudData,
        [this] { openMap(); },
        [this] { openDeck(); },
        [] {});
    addChild(hud_, 100);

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
    avatarLayer_ = Node::create();
    priceLayer_ = Node::create();
    addChild(priceLayer_, 11);
    addChild(itemLayer_, 12);
    addChild(avatarLayer_, 13);
    priceLayer_->setVisible(false);
    itemLayer_->setVisible(false);
    avatarLayer_->setVisible(false);

    hint_ = ui::makeLabel(
        "",
        17.0f,
        Color4B(238, 229, 207, 245),
        Size(1040.0f, 82.0f));
    hint_->setHorizontalAlignment(TextHAlignment::CENTER);
    hint_->enableOutline(Color4B(8, 10, 10, 230), 2.0f);
    hint_->setPosition(
        Vec2(center.x, origin.y + 150.0f));
    addChild(hint_, 14);
    hint_->setVisible(false);

    auto clear = ui::makeMenuButton(
        "撤回本轮选择",
        Vec2(origin.x + 170.0f, origin.y + 70.0f),
        [this] { clearSelection(); },
        18.0f);
    auto skip = ui::makeMenuButton(
        "跳过本轮",
        Vec2(origin.x + 355.0f, origin.y + 70.0f),
        [this] { skipPurchase(); },
        18.0f);
    auto leave = ui::makeMenuButton(
        "前进",
        Vec2(origin.x + visible.width - 120.0f,
             origin.y + 70.0f),
        [this] { leaveShop(); },
        20.0f);
    clear->setVisible(networkMode_);
    skip->setVisible(networkMode_);
    shopMenu_ = Menu::create(clear, skip, leave, nullptr);
    shopMenu_->setPosition(Vec2::ZERO);
    shopMenu_->setVisible(false);
    addChild(shopMenu_, 15);

    roomMenu_ = ui::makeRibbonProceedButton(
        Vec2(origin.x + visible.width - 130.0f,
             origin.y + 120.0f),
        [this] { leaveShop(); });
    addChild(roomMenu_, 16);

    inventoryBack_ = ui::makeRibbonBackButton(
        Vec2(origin.x + 90.0f, origin.y + 72.0f),
        [this] { closeInventory(); });
    inventoryBack_->setVisible(false);
    addChild(inventoryBack_, 16);

    if (previewMode_) {
        return buildPreviewShop();
    }
    if (networkMode_) {
        scheduleUpdate();
        return buildNetworkShop();
    }
    return buildCoreShop();
}

void ShopScene::openInventory() {
    inventoryOpen_ = true;
    inventoryInputLockUntil_ =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(500);
    if (inventoryBoard_) {
        inventoryBoard_->setVisible(true);
    }
    if (itemLayer_) {
        itemLayer_->setVisible(true);
    }
    if (priceLayer_) {
        priceLayer_->setVisible(true);
    }
    if (avatarLayer_) {
        avatarLayer_->setVisible(true);
    }
    if (hint_) {
        hint_->setVisible(true);
    }
    if (shopMenu_) {
        shopMenu_->setVisible(true);
    }
    if (inventoryBack_) {
        inventoryBack_->setVisible(true);
    }
    if (roomMenu_) {
        roomMenu_->setVisible(false);
    }
}

void ShopScene::closeInventory() {
    inventoryOpen_ = false;
    if (inventoryBoard_) {
        inventoryBoard_->setVisible(false);
    }
    if (itemLayer_) {
        itemLayer_->setVisible(false);
    }
    if (priceLayer_) {
        priceLayer_->setVisible(false);
    }
    if (avatarLayer_) {
        avatarLayer_->setVisible(false);
    }
    if (hint_) {
        hint_->setVisible(false);
    }
    if (shopMenu_) {
        shopMenu_->setVisible(false);
    }
    if (inventoryBack_) {
        inventoryBack_->setVisible(false);
    }
    if (roomMenu_) {
        roomMenu_->setVisible(true);
    }
}

void ShopScene::openMap() {
    if (previewMode_) {
        ui::SceneNavigator::replace(
            MainMenuScene::createScene());
        return;
    }
    ui::SceneNavigator::push(
        AdventureMapScene::createScene(
            multiplayer_,
            localPlayerIsHost_,
            "返回商店"));
}

void ShopScene::openDeck() {
    const std::string characterId =
        currentCharacterId();
    std::vector<std::string> deck;
    if (previewMode_) {
        deck = previewDeck_;
    } else if (networkMode_) {
        const auto& chapter =
            ui::runtime::CoopNetworkRuntime::instance().chapter();
        for (const auto& item : chapter["masterDeck"]) {
            deck.push_back(
                item.is_string()
                    ? item.get<std::string>()
                    : item.value(
                          "definitionId",
                          std::string{}));
        }
    } else {
        auto& runtime =
            ui::runtime::AdventureRuntime::instance();
        const auto adventure = runtime.adventure();
        deck = adventure.masterDeck;
    }

    std::vector<ui::CardViewData> cards;
    for (std::size_t index = 0; index < deck.size(); ++index) {
        std::string id = deck[index];
        const bool upgraded =
            !id.empty() && id.back() == '+';
        if (upgraded) id.pop_back();
        const auto found = gameplayData().cards.find(id);
        if (found == gameplayData().cards.end()) {
            continue;
        }
        const auto& card = found->second;
        cards.push_back({
            characterId,
            "shop-deck-" + std::to_string(index),
            card.name + (upgraded ? "+" : ""),
            ui::cardTypeName(card.type),
            ui::cardDescription(card, upgraded),
            card.cost,
            card.target == TargetType::SingleEnemy,
            true,
            id,
            card.target == TargetType::SingleEnemy ||
                card.target == TargetType::AllEnemies,
        });
    }
    auto panel = ui::CardGridPanel::create(
        "牌组 · " + std::to_string(cards.size()) + " 张",
        "商店牌组 · 点击卡牌查看详情",
        ui::CardGridPanel::Mode::Browse);
    panel->setCloseHandler([panel] {
        panel->removeFromParent();
    });
    panel->setCards(cards);
    addChild(panel, 120);
}

bool ShopScene::buildPreviewShop() {
    slots_.clear();
    const auto& data = gameplayData();
    const auto averagePrice = [&](std::size_t index) {
        const auto& range = data.shop.prices[index];
        return (range[0] + range[1]) / 2;
    };

    std::size_t cardsAdded = 0;
    for (const auto& [id, card] : data.cards) {
        if (cardsAdded >= 6 ||
            data.starterOnlyCards.count(id) != 0) {
            continue;
        }
        const auto price =
            averagePrice(card.rarity == "RARE" ? 1 : 0);
        slots_.push_back({
            slots_.size(),
            "CARD",
            id,
            price,
            false,
            price <= previewGold_,
            price <= previewGold_ ? "" : "NOT_ENOUGH_GOLD",
        });
        ++cardsAdded;
    }
    std::size_t relicsAdded = 0;
    for (const auto& id : data.shopRelics) {
        if (relicsAdded >= 3) break;
        if (std::find(
                previewRelicIds_.begin(),
                previewRelicIds_.end(),
                id) != previewRelicIds_.end()) {
            continue;
        }
        const auto price = averagePrice(2);
        slots_.push_back({
            slots_.size(),
            "RELIC",
            id,
            price,
            false,
            price <= previewGold_,
            price <= previewGold_ ? "" : "NOT_ENOUGH_GOLD",
        });
        ++relicsAdded;
    }
    std::size_t potionsAdded = 0;
    for (const auto& [id, potion] : data.potions) {
        (void)potion;
        if (potionsAdded >= 3) break;
        const auto price = averagePrice(3);
        slots_.push_back({
            slots_.size(),
            "POTION",
            id,
            price,
            false,
            price <= previewGold_,
            price <= previewGold_ ? "" : "NOT_ENOUGH_GOLD",
        });
        ++potionsAdded;
    }
    rebuildItems();
    refreshHud();
    refreshHint();
    return true;
}

bool ShopScene::buildCoreShop() {
    auto& runtime =
        ui::runtime::AdventureRuntime::instance();
    if (runtime.adventure().phase != "SHOP") {
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(false, true));
        return true;
    }
    const auto view = runtime.controller().getShopView();
    slots_.clear();
    for (const auto& slot : view.slots) {
        slots_.push_back({
            slot.slotIndex,
            slot.type,
            slot.itemId,
            slot.price,
            slot.sold,
            slot.available,
            slot.disabledReason,
        });
    }
    rebuildItems();
    refreshHud();
    refreshHint();
    return true;
}

bool ShopScene::buildNetworkShop() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    if (!network.hasChapter()) {
        refreshHint();
        return true;
    }
    const auto& chapter = network.chapter();
    if (chapter.value("phase", std::string{}) != "SHOP") {
        syncNetworkShop();
        return true;
    }
    slots_.clear();
    const auto& shopView =
        chapter.value("shopView", nlohmann::json::object());
    for (const auto& item : shopView["slots"]) {
        slots_.push_back({
            static_cast<std::size_t>(
                std::max(0, item.value("slotIndex", 0))),
            item.value("type", std::string{}),
            item.value("itemId", std::string{}),
            item.value("price", 0),
            item.value("sold", false),
            item.value("available", false),
            item.value("disabledReason", std::string{}),
        });
    }
    rebuildItems();
    refreshHud();
    refreshHint();
    return true;
}

void ShopScene::rebuildItems() {
    if (!itemLayer_ || !avatarLayer_ || !priceLayer_) {
        return;
    }
    itemLayer_->removeAllChildren();
    avatarLayer_->removeAllChildren();
    priceLayer_->removeAllChildren();
    const Size visible =
        Director::getInstance()->getVisibleSize();
    const Vec2 origin =
        Director::getInstance()->getVisibleOrigin();
    const float startX =
        origin.x + visible.width * 0.5f -
        (static_cast<float>(kColumns) - 1.0f) *
            kSlotGapX * 0.5f;
    const float firstRowY = origin.y + 650.0f;
    const std::string characterId =
        currentCharacterId();

    for (std::size_t index = 0; index < slots_.size(); ++index) {
        const auto& slot = slots_[index];
        const float x =
            startX + static_cast<float>(index % kColumns) *
                         kSlotGapX;
        const float y =
            firstRowY -
            static_cast<float>(index / kColumns) * kSlotGapY;
        auto root = Node::create();
        root->setContentSize(Size(kSlotWidth, kSlotHeight));
        root->setPosition(Vec2(x, y));
        itemLayer_->addChild(root, 2);

        if (slot.sold) {
            continue;
        }
        const bool cardSlot = slot.type == "CARD";

        if (slot.type == "CARD") {
            const auto found =
                gameplayData().cards.find(slot.itemId);
            if (found == gameplayData().cards.end()) {
                continue;
            }
            const auto& card = found->second;
            auto* cardView = ui::CardView::create({
                characterId,
                "shop-" + std::to_string(slot.index),
                card.name,
                ui::cardTypeName(card.type),
                ui::cardDescription(card),
                card.cost,
                card.target == TargetType::SingleEnemy,
                slot.available,
                slot.itemId,
                card.target == TargetType::SingleEnemy ||
                    card.target == TargetType::AllEnemies,
                {},
            });
            if (cardView) {
                cardView->setCardScale(1.08f);
                cardView->setClickHandler(
                    [this, slotIndex = slot.index](
                        const std::string&) {
                        selectSlot(slotIndex);
                    });
                root->addChild(cardView, 2);
            }
        } else {
            auto frame = DrawNode::create();
            const auto outline = slotOutline();
            frame->drawPolygon(
                outline.data(),
                static_cast<int>(outline.size()),
                ui::toColor4F(Color4B(37, 29, 24, 235)),
                3.0f,
                ui::toColor4F(
                    slot.available
                        ? Color4B(200, 159, 83, 220)
                        : Color4B(106, 99, 88, 180)));
            root->addChild(frame, 0);
            std::string iconPath;
            if (slot.type == "RELIC") {
                iconPath = ui::AssetLibrary::relicArtwork(
                    slot.itemId);
            } else {
                iconPath = ui::AssetLibrary::potionArtwork(
                    slot.itemId);
            }
            auto icon = ui::AssetLibrary::createSprite(
                iconPath, Size(112.0f, 112.0f));
            if (icon) {
                icon->setPosition(Vec2(0.0f, 36.0f));
                root->addChild(icon, 2);
            }
            auto name = ui::makeLabel(
                itemDisplayName(slot.type, slot.itemId),
                18.0f,
                Color4B(244, 234, 210, 255),
                Size(kSlotWidth - 12.0f, 36.0f));
            name->setHorizontalAlignment(TextHAlignment::CENTER);
            name->setPosition(Vec2(0.0f, -27.0f));
            root->addChild(name, 2);
            auto description = ui::makeLabel(
                itemDescription(slot.type, slot.itemId),
                12.0f,
                Color4B(213, 205, 187, 235),
                Size(kSlotWidth - 16.0f, 58.0f));
            description->setHorizontalAlignment(
                TextHAlignment::CENTER);
            description->setVerticalAlignment(
                TextVAlignment::CENTER);
            description->setPosition(Vec2(0.0f, -76.0f));
            root->addChild(description, 2);
        }

        auto priceLabel = ui::makeLabel(
            "价格：" + std::to_string(slot.price),
            17.0f,
            Color4B(45, 31, 24, 255));
        priceLabel->enableOutline(
            Color4B(244, 239, 224, 255), 2.0f);
        priceLabel->setPosition(
            Vec2(x, y - 137.0f));
        priceLayer_->addChild(priceLabel, 2);

        auto unavailable = disabledReasonText(
            slot.disabledReason);
        if (!unavailable.empty()) {
            auto banner = ui::makeLabel(
                unavailable,
                13.0f,
                Color4B(226, 126, 103, 255),
                Size(kSlotWidth - 18.0f, 34.0f));
            banner->setHorizontalAlignment(TextHAlignment::CENTER);
            banner->setPosition(Vec2(0.0f, -106.0f));
            root->addChild(banner, 7);
        }

        const std::string detail =
            itemDisplayName(slot.type, slot.itemId) +
            "\n" + itemDescription(slot.type, slot.itemId) +
            "\n价格：" + std::to_string(slot.price) +
            (unavailable.empty()
                 ? ""
                 : " · " + unavailable);
        auto hover = EventListenerMouse::create();
        hover->onMouseMove =
            [this, root, detail, cardSlot](Event* event) {
                auto* mouse =
                    dynamic_cast<EventMouse*>(event);
                if (!mouse || !root) {
                    return;
                }
                const Vec2 local =
                    root->convertToNodeSpace(
                        mouse->getLocationInView());
                const bool inside = Rect(
                    -kSlotWidth * 0.5f,
                    -kSlotHeight * 0.5f,
                    kSlotWidth,
                    kSlotHeight).containsPoint(local);
                if (!cardSlot) {
                    root->setScale(inside ? 1.075f : 1.0f);
                }
                if (inside && hint_) {
                    hint_->setString(detail);
                }
            };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            hover, root);

        if (!cardSlot) {
            auto listener =
                EventListenerTouchOneByOne::create();
            listener->setSwallowTouches(true);
            listener->onTouchBegan =
                [root](Touch* touch, Event*) {
                    return Rect(
                        -kSlotWidth * 0.5f,
                        -kSlotHeight * 0.5f,
                        kSlotWidth,
                        kSlotHeight)
                        .containsPoint(
                            root->convertToNodeSpace(
                                touch->getLocation()));
                };
            listener->onTouchEnded =
                [this, root, slotIndex = slot.index]
                (Touch* touch, Event*) {
                    if (Rect(
                            -kSlotWidth * 0.5f,
                            -kSlotHeight * 0.5f,
                            kSlotWidth,
                            kSlotHeight)
                            .containsPoint(
                                root->convertToNodeSpace(
                                    touch->getLocation()))) {
                        selectSlot(slotIndex);
                    }
                };
            _eventDispatcher->addEventListenerWithSceneGraphPriority(
                listener, root);
        }
    }

    if (!networkMode_) {
        return;
    }
    const auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    const auto& chapter = network.chapter();
    const auto& selections =
        chapter["shopView"]["selections"];
    for (const auto& selection : selections) {
        if (selection.value("choice", std::string{}) != "BUY") {
            continue;
        }
        const int slotIndex =
            selection.value("slotIndex", -1);
        if (slotIndex < 0 ||
            slotIndex >= static_cast<int>(slots_.size())) {
            continue;
        }
        const std::uint32_t playerId =
            selection.value("playerId", 0U);
        const auto member = std::find_if(
            network.roomMembers().begin(),
            network.roomMembers().end(),
            [playerId](const ui::runtime::CoopRoomMember& item) {
                return item.playerId == playerId;
            });
        const std::string character =
            member != network.roomMembers().end() &&
                    member->characterId.has_value()
                ? (*member->characterId == "silent"
                       ? "silent"
                       : "ironclad")
                : "ironclad";
        const float x =
            startX +
            static_cast<float>(
                static_cast<std::size_t>(slotIndex) % kColumns) *
                kSlotGapX;
        const float y =
            firstRowY -
            static_cast<float>(
                static_cast<std::size_t>(slotIndex) / kColumns) *
                kSlotGapY;
        auto avatar = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterIcon(character),
            Size(42.0f, 42.0f));
        if (avatar) {
            avatar->setPosition(
                Vec2(x - 18.0f, y - 158.0f));
            avatarLayer_->addChild(avatar, 2);
            auto name = ui::makeLabel(
                playerId == network.localPlayerId()
                    ? "你"
                    : "队友",
                12.0f,
                Color4B(245, 233, 207, 255));
            name->setPosition(
                Vec2(x + 13.0f, y - 158.0f));
            name->enableOutline(Color4B(8, 9, 9, 220), 2.0f);
            avatarLayer_->addChild(name, 3);
        }
    }
}

void ShopScene::selectSlot(std::size_t index) {
    if (!inventoryOpen_) {
        return;
    }
    if (std::chrono::steady_clock::now() <
        inventoryInputLockUntil_) {
        return;
    }
    if (index >= slots_.size() || slots_[index].sold) {
        return;
    }
    if (previewMode_) {
        auto& slot = slots_[index];
        if (!slot.available) {
            if (hint_) {
                hint_->setString(
                    disabledReasonText(slot.disabledReason));
            }
            return;
        }
        previewGold_ -= slot.price;
        slot.sold = true;
        if (slot.type == "CARD") {
            previewDeck_.push_back(slot.itemId);
        } else if (slot.type == "RELIC") {
            previewRelicIds_.push_back(slot.itemId);
        } else if (slot.type == "POTION") {
            previewPotionIds_.push_back(slot.itemId);
        }
        const auto ownsRelic =
            [this](const std::string& id) {
                return std::find(
                           previewRelicIds_.begin(),
                           previewRelicIds_.end(),
                           id) != previewRelicIds_.end();
            };
        for (auto& item : slots_) {
            item.disabledReason.clear();
            if (item.sold) {
                item.available = false;
                item.disabledReason = "SHOP_ITEM_SOLD";
            } else if (item.price > previewGold_) {
                item.available = false;
                item.disabledReason = "NOT_ENOUGH_GOLD";
            } else if (item.type == "RELIC" &&
                       ownsRelic(item.itemId)) {
                item.available = false;
                item.disabledReason = "RELIC_ALREADY_OWNED";
            } else if (
                item.type == "POTION" &&
                previewPotionIds_.size() >=
                    static_cast<std::size_t>(
                        previewPotionCapacity_)) {
                item.available = false;
                item.disabledReason = "POTION_SLOTS_FULL";
            } else {
                item.available = true;
            }
        }
        rebuildItems();
        refreshHud();
        if (hint_) {
            hint_->setString("购买成功，售出位置保留为空槽。");
        }
        return;
    }
    if (networkMode_) {
        if (networkActionPending_) {
            return;
        }
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        const auto& chapter = network.chapter();
        const std::string shopId =
            chapter["shopView"].value(
                "shopId", std::string{});
        networkActionPending_ = true;
        const auto request = network.chapterAction(
            "SELECT_SHOP_ITEM",
            shopId,
            index);
        if (request.empty()) {
            networkActionPending_ = false;
            if (hint_) {
                hint_->setString(
                    network.localError().empty()
                        ? "无法提交商店选择"
                        : network.localError());
            }
        } else if (hint_) {
            hint_->setString("已提交选择，等待队友完成本轮购物。");
        }
        return;
    }

    auto& runtime =
        ui::runtime::AdventureRuntime::instance();
    const auto result =
        runtime.controller().tryBuyShopItem(index);
    if (result == "OK") {
        buildCoreShop();
        refreshHud();
    } else if (hint_) {
        hint_->setString(
            disabledReasonText(result).empty()
                ? result
                : disabledReasonText(result));
    }
}

void ShopScene::clearSelection() {
    if (!networkMode_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    const std::string shopId =
        network.chapter()["shopView"].value(
            "shopId", std::string{});
    network.chapterAction(
        "CLEAR_SHOP_SELECTION", shopId);
}

void ShopScene::skipPurchase() {
    if (!networkMode_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    const std::string shopId =
        network.chapter()["shopView"].value(
            "shopId", std::string{});
    network.chapterAction(
        "SKIP_SHOP_PURCHASE", shopId);
}

void ShopScene::leaveShop() {
    if (previewMode_) {
        ui::SceneNavigator::replace(
            MainMenuScene::createScene());
        return;
    }
    if (networkMode_) {
        auto& network =
            ui::runtime::CoopNetworkRuntime::instance();
        const std::string shopId =
            network.chapter()["shopView"].value(
                "shopId", std::string{});
        network.chapterAction("LEAVE_SHOP", shopId);
        if (hint_) {
            hint_->setString("已离店，等待队友完成商店。");
        }
        return;
    }
    auto& runtime =
        ui::runtime::AdventureRuntime::instance();
    if (runtime.controller().leaveShop()) {
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(false, true));
    }
}

void ShopScene::refreshHint() {
    if (!hint_) {
        return;
    }
    if (previewMode_) {
        hint_->setString(
            "商店预览：悬停查看效果，点击购买。离开商店返回主菜单。");
        return;
    }
    if (!networkMode_) {
        hint_->setString(
            "悬停商品查看效果，点击购买；商品售出后保留空槽。");
        return;
    }
    const auto& chapter =
        ui::runtime::CoopNetworkRuntime::instance().chapter();
    const std::string resolution =
        resolutionText(
            chapter["shopView"].value(
                "lastResolution", std::string{}));
    if (!resolution.empty()) {
        hint_->setString(resolution);
    } else if (chapter["shopView"].value(
                   "waitingForPartner", false)) {
        hint_->setString("已选择商品，等待队友完成本轮选择。");
    } else {
        hint_->setString(
            "双方选择不同商品后自动结算；同槽会提示重新选择。");
    }
}

void ShopScene::update(float) {
    if (!networkMode_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    syncNetworkShop();
}

void ShopScene::syncNetworkShop() {
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    if (!network.hasChapter()) {
        return;
    }
    const auto& chapter = network.chapter();
    const auto phase =
        chapter.value("phase", std::string{});
    if (phase == "MAP") {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            AdventureMapScene::createScene(
                true, localPlayerIsHost_));
        return;
    }
    if (phase == "VICTORY" ||
        phase == "DEFEAT" ||
        phase == "ABORTED") {
        unscheduleUpdate();
        ui::SceneNavigator::replace(
            ResultScene::createScene(
                phase == "VICTORY",
                true,
                localPlayerIsHost_,
                phase == "VICTORY"));
        return;
    }
    if (phase != "SHOP") {
        return;
    }
    const auto revision = static_cast<std::uint64_t>(
        chapter.value("revision", std::uint64_t{0}));
    if (revision != renderedRevision_) {
        renderedRevision_ = revision;
        networkActionPending_ = false;
        buildNetworkShop();
    } else {
        refreshHint();
    }
}

}  // namespace frontend
