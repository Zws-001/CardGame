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
constexpr float kShelfWidth = 1100.f;
constexpr float kShelfHeight = 660.f;
constexpr float kMerchantWidth = 300.0f;
constexpr float kMerchantHeight = 350.0f;

std::string itemDisplayName(
    const std::string& type,
    const std::string& id) {
    if (type == "CARD") {
        const auto found = cardCatalog().find(id);
        return found == cardCatalog().end()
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
        const auto found = cardCatalog().find(id);
        return found == cardCatalog().end()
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

struct ShopPosition {
    Vec2 center;
    float priceY;
};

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
        scene->initWithOptions(true, true)) {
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
        data.hp = previewPlayer_.hp;
        data.maxHp = previewPlayer_.maxHp;
        data.gold = previewPlayer_.gold;
        data.deckCount =
            static_cast<int>(previewPlayer_.masterDeck.size());
        data.floor = 4;
        data.relicIds = previewPlayer_.relicIds;
        data.potionIds = previewPlayer_.potionIds;
        data.potionCapacity = previewPlayer_.potionCapacity;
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
    if (previewMode_) {
        const auto initBuyer = [](AdventureSnapshot& buyer, const PlayerConfig& player) {
            buyer.phase = "SHOP";
            buyer.characterId = player.characterId;
            buyer.hp = buyer.maxHp = player.maxHp;
            buyer.gold = 999;
            buyer.masterDeck = player.deck;
            buyer.relicIds = player.relics;
            buyer.potionCapacity = gameplayData().shop.capacity;
        };
        initBuyer(previewPlayer_, gameplayData().players.front());
        initBuyer(previewPartner_, gameplayData().players.back());
        previewStock_ = ShopSystem::generate(55, 4, previewPlayer_, &previewPartner_);
        previewTheirs_ = 0;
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
        Vec2(origin.x + 295.0f, origin.y + 70.0f),
        [this] { clearSelection(); },
        18.0f);
    auto skip = ui::makeMenuButton(
        "跳过本轮",
        Vec2(origin.x + 465.0f, origin.y + 70.0f),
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
        buildPreviewShop();
        openInventory();
        return true;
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
        deck = previewPlayer_.masterDeck;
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
        const auto found = cardCatalog().find(id);
        if (found == cardCatalog().end()) {
            continue;
        }
        const auto& card = found->second;
        cards.push_back({
            characterId,
            "shop-deck-" + std::to_string(index),
            card.name,
            ui::cardTypeName(card.type),
            ui::cardDescription(card),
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
    const auto view = ShopSystem::view(previewPlayer_, previewStock_, "preview", 0);
    for (const auto& s : view.slots)
        slots_.push_back({s.slotIndex, s.type, s.itemId, s.price, s.sold, s.available, s.disabledReason});
    rebuildItems();
    refreshHud();
    refreshHint();
    return true;
}

void ShopScene::previewChoice(int slot) {
    if (networkActionPending_) return;
    previewMine_ = slot;
    networkActionPending_ = true;
    // Let the item's click callback finish before replacing its node.
    scheduleOnce([this](float) { rebuildItems(); }, 0.f, "preview-mark");
    hint_->setString("模拟队友将在 2 秒后确认，可撤回本轮选择。");
    scheduleOnce([this](float) { settlePreview(); }, 2.f, "preview-checkout");
}

void ShopScene::settlePreview() {
    networkActionPending_ = false;
    const bool conflict = previewMine_ >= 0 && previewMine_ == previewTheirs_;
    if (!conflict) {
        if (previewMine_ >= 0) ShopSystem::buy(previewPlayer_, previewStock_, previewMine_);
        if (previewTheirs_ >= 0) ShopSystem::buy(previewPartner_, previewStock_, previewTheirs_);
    }
    const int previous = previewTheirs_;
    previewMine_ = previewTheirs_ = -1;
    for (std::size_t i = 0; i < previewStock_.size(); ++i) {
        if (static_cast<int>(i) != previous && ShopSystem::check(previewPartner_, previewStock_, i).empty()) {
            previewTheirs_ = static_cast<int>(i);
            break;
        }
    }
    buildPreviewShop();
    hint_->setString(conflict ? resolutionText("SAME_SHOP_ITEM") : "本轮已结算，可继续选择商品。");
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
    // Keep the backend indices (including sold slots) for both purchases and markers.
    const auto countType = [this](const char* type) {
        return static_cast<int>(std::count_if(slots_.begin(), slots_.end(),
            [type](const Slot& slot) { return slot.type == type; }));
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
    for (auto* layer : {itemLayer_, priceLayer_, avatarLayer_}) {
        layer->setScale(scale);
        layer->setPosition(shelfOrigin);
    }
    // Align the two rare cards under the first two of five common cards.
    const float split = kShelfWidth * 2.f / 5.f;
    int cardIndex = 0, relicIndex = 0, potionIndex = 0;
    std::vector<ShopPosition> positions;
    positions.reserve(slots_.size());
    const std::string characterId = currentCharacterId();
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

        if (cardSlot) {
            const auto found =
                cardCatalog().find(slot.itemId);
            if (found == cardCatalog().end()) {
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
            const auto path = relic ? ui::AssetLibrary::relicArtwork(slot.itemId)
                                    : ui::AssetLibrary::potionArtwork(slot.itemId);
            const float side = relic ? 78.f : 66.f;
            auto* icon = ui::AssetLibrary::createSprite(path, Size(side, side));
            if (icon) {
                icon->setOpacity(slot.available ? 255 : 135);
                root->addChild(icon, 2);
            } else {
                root->addChild(ui::makeLabel(itemDisplayName(slot.type, slot.itemId),
                    16.f, Color4B::WHITE), 2);
            }
        }

        auto* priceLabel = ui::makeLabel(std::to_string(slot.price), 21.f,
            slot.available ? Color4B(255, 246, 215, 255) : Color4B(244, 139, 116, 255));
        priceLabel->enableOutline(Color4B(24, 30, 26, 245), 2.f);
        auto* coin = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::uiArtwork("top_bar_gold"), Size(23.f, 23.f));
        if (coin) {
            coin->setPosition(x - priceLabel->getContentSize().width * .5f - 3.f, priceY);
            priceLayer_->addChild(coin, 2);
        }
        priceLabel->setPosition(x + (coin ? 14.f : 0.f), priceY);
        priceLayer_->addChild(priceLabel, 2);

        const auto unavailable = disabledReasonText(slot.disabledReason);

        const std::string detail =
            itemDisplayName(slot.type, slot.itemId) +
            "\n" + itemDescription(slot.type, slot.itemId) +
            "\n价格：" + std::to_string(slot.price) +
            (unavailable.empty()
                 ? ""
                 : " · " + unavailable);
        auto hover = EventListenerMouse::create();
        hover->onMouseMove =
            [this, root, detail, cardSlot, hit](Event* event) {
                auto* mouse = dynamic_cast<EventMouse*>(event);
                if (!mouse || !inventoryOpen_) return;
                const bool inside = hit.containsPoint(
                    root->convertToNodeSpace(mouse->getLocationInView()));
                if (!cardSlot) root->setScale(inside ? 1.075f : 1.f);
                if (inside && hint_ && !networkActionPending_) {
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
                [this, root, hit](Touch* touch, Event*) {
                    return inventoryOpen_ && hit.containsPoint(
                        root->convertToNodeSpace(touch->getLocation()));
                };
            listener->onTouchEnded =
                [this, root, hit, slotIndex = slot.index](Touch* touch, Event*) {
                    if (hit.containsPoint(root->convertToNodeSpace(touch->getLocation()))) {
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
    nlohmann::json previewSelections = nlohmann::json::array();
    if (previewMode_) {
        if (previewMine_ >= 0)
            previewSelections.push_back({{"choice","BUY"}, {"playerId",1}, {"slotIndex",previewMine_}});
        if (previewTheirs_ >= 0)
            previewSelections.push_back({{"choice","BUY"}, {"playerId",2}, {"slotIndex",previewTheirs_}});
    }
    const auto& selections = previewMode_ ? previewSelections : network.chapter()["shopView"]["selections"];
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
        const std::string character = previewMode_ ? (playerId == 1 ? "ironclad" : "silent") :
            member != network.roomMembers().end() &&
                    member->characterId.has_value()
                ? (*member->characterId == "silent"
                       ? "silent"
                       : "ironclad")
                : "ironclad";
        const auto& position = positions[slotIndex];
        const float x = position.center.x;
        const float markY = position.priceY - 31.f;
        const bool mine = playerId == (previewMode_ ? 1U : network.localPlayerId());
        const float markX = x + (mine ? -40.f : 40.f);
        auto avatar = ui::AssetLibrary::createSprite(
            ui::AssetLibrary::characterIcon(character),
            Size(32.f, 32.f));
        if (avatar) {
            avatar->setPosition(
                Vec2(markX - 16.f, markY));
            avatarLayer_->addChild(avatar, 2);
            auto name = ui::makeLabel(
                mine ? "你" : "队友",
                12.0f,
                Color4B(245, 233, 207, 255));
            name->setPosition(
                Vec2(markX + 17.f, markY));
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
        if (!slots_[index].available) {
            hint_->setString(disabledReasonText(slots_[index].disabledReason));
            return;
        }
        previewChoice(static_cast<int>(index));
        return;
    }
    if (networkMode_) {
        if (networkActionPending_) {
            return;
        }
        submitShopAction("SELECT_SHOP_ITEM", index);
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

void ShopScene::submitShopAction(const std::string& action, std::size_t index) {
    if (networkActionPending_) return;
    auto& network = ui::runtime::CoopNetworkRuntime::instance();
    networkError_.clear();
    network.clearError();
    const auto shopId = network.chapter().at("shopView").value("shopId", std::string{});
    networkRequestId_ = network.chapterAction(action, shopId, index, true);
    networkActionPending_ = !networkRequestId_.empty();
    networkRequestElapsed_ = 0;
    if (!networkActionPending_) networkError_ = "无法发送商店操作，请重试。";
    if (hint_) hint_->setString(networkActionPending_ ? "正在等待房主确认。" : networkError_);
}

void ShopScene::clearSelection() {
    if (previewMode_) {
        unschedule("preview-checkout");
        unschedule("preview-mark");
        networkActionPending_ = false;
        previewMine_ = -1;
        rebuildItems();
        refreshHint();
        return;
    }
    if (!networkMode_) {
        return;
    }
    submitShopAction("CLEAR_SHOP_SELECTION");
}

void ShopScene::skipPurchase() {
    if (previewMode_) {
        previewChoice(-1);
        return;
    }
    if (!networkMode_) {
        return;
    }
    submitShopAction("SKIP_SHOP_PURCHASE");
}

void ShopScene::leaveShop() {
    if (previewMode_) {
        ui::SceneNavigator::replace(
            MainMenuScene::createScene());
        return;
    }
    if (networkMode_) {
        submitShopAction("LEAVE_SHOP");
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
    if (networkMode_ && !networkError_.empty()) {
        hint_->setString(networkError_);
        return;
    }
    if (networkMode_ && networkActionPending_) {
        hint_->setString("正在等待房主确认。");
        return;
    }
    if (previewMode_) {
        hint_->setString(
            "联机商店预览 · 队友头像标记其选择，选中不同商品即可结算。");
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

void ShopScene::update(float delta) {
    if (!networkMode_) {
        return;
    }
    auto& network =
        ui::runtime::CoopNetworkRuntime::instance();
    network.pump();
    if (networkActionPending_) {
        networkRequestElapsed_ += delta;
        const auto response = network.takeChapterActionResult(networkRequestId_);
        if (response) {
            networkActionPending_ = false;
            networkRequestId_.clear();
            if (!response->success) {
                networkError_ = response->errorCode == "STALE_STATE"
                    ? "队友刚完成操作，请重新选择。" : disabledReasonText(response->errorCode);
                if (networkError_.empty()) networkError_ = "商店操作未成功，请重试。";
                network.requestChapterSnapshot();
            }
        } else if (networkRequestElapsed_ >= 6.0f) {
            networkActionPending_ = false;
            networkError_ = "正在重新同步商店，请稍后重试。";
            network.requestChapterSnapshot();
        }
    }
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
        buildNetworkShop();
    } else {
        refreshHint();
    }
}

}  // namespace frontend
