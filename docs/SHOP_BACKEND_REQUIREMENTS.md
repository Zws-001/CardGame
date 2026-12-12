# 商店与药水奖励后端需求

本文说明前端实现《杀戮尖塔 2》商店页面时，需要 Core 和联机层提供的数据与接口。

公共契约仍以 `docs/SpireAdventure_API_Modular.md` 为基准。该文档目前没有定义完整的
商店、药水和删牌契约，因此本文列出的内容属于正式接入前必须补齐的后端增量。

## 1. 已确定的产品规则

1. 商店商品数量、商品种类和商品内容全部由后端决定，前端不得写死商品列表。
2. 商品买走后不显示“已售出”文字或灰色商品，只保留一个空槽位。
3. 第一版不做商店删牌服务。原接口规范没有定义删牌流程，因此前端不显示删牌商品。
4. 双人联机使用同一份商店库存。
5. 两名玩家分别选择商品，头像显示在自己选择的商品下方。
6. 两人尚未全部选择时，不扣除金币、不修改背包、不标记售出。
7. 两人都完成后：
   - 选择不同商品：由后端原子结算两笔购买。
   - 选择同一商品：不可购买，提示不能选择同一商品，并清除双方选择后重新选择。
8. 战斗结束后的药水奖励必须由后端按掉率与药水池随机生成，前端只显示和领取。
9. 商店卡的悬浮关键词说明必须来自结构化卡牌数据，不能解析中文效果文本。

## 2. 当前缺口

### 2.1 公共接口文档

`SpireAdventure_API_Modular.md` 当前没有：

- 商店 DTO。
- `SHOP` 阶段定义。
- `getShop`、购买和离开商店接口。
- 药水定义、药水奖励及药水掉落规则。
- 商店删牌接口。

### 2.2 当前 Core 实现

当前 `ShopItem` 只有：

```cpp
struct ShopItem {
    std::string id;
    std::string type;
    int price = 0;
    bool sold = false;
};
```

当前实现只生成两张卡牌和一个遗物，缺少：

- 药水商品。
- 稳定槽位编号。
- 商品是否可用及禁用原因。
- 双人选择状态。
- 共享库存与原子购买。
- 药水奖励随机池。

当前战斗胜利后仍固定生成 `weak_potion`，属于后端占位逻辑，需要替换。

## 3. 商店数据契约

建议将当前 `ShopItem` 扩展为以下只读视图，或增加等价的公共 DTO：

```cpp
enum class ShopItemType {
    Card,
    Potion,
    Relic
};

struct ShopItemView {
    int slotIndex = -1;
    ShopItemType type = ShopItemType::Card;
    std::string itemId;
    int price = 0;
    bool sold = false;
    bool available = false;
    std::string disabledReason;
};

struct ShopSelectionView {
    PlayerId playerId = 0;
    int slotIndex = -1;
};

struct ShopView {
    std::string shopId;
    Revision revision = 0;
    std::vector<ShopItemView> slots;
    std::vector<ShopSelectionView> selections;
    bool waitingForPartner = false;
};
```

字段要求：

| 字段 | 要求 |
|---|---|
| `slotIndex` | 从 0 开始，商店打开期间不能因购买而重排 |
| `sold` | 为 true 时前端保留空槽，不显示商品 |
| `available` | 当前玩家是否可购买 |
| `disabledReason` | 例如 `NOT_ENOUGH_GOLD`、`POTION_SLOTS_FULL` |
| `price` | 后端权威价格，前端不计算折扣或涨价 |
| `itemId` | 卡牌、药水或遗物稳定 ID |
| `selections` | 双人当前选择，用于渲染商品下方头像 |

不允许由前端补足商品、补随机结果或创建虚构价格。

## 4. 商品定义

### 4.1 卡牌

卡牌内容通过 `CardDefinitionDTO` 和 `itemId` 获取，至少需要：

- 名称、费用、类型、稀有度。
- 卡图资源 ID。
- 完整效果描述。
- 结构化 `effects`。
- 该牌实际出现的关键词 ID 列表。

关键词来源要求：

- 状态类：中毒、易伤、虚弱、脆弱、力量、敏捷、格挡、人工制品等。
- 机制类：抽牌、弃牌、消耗、保留、随机打出、额外打出等。
- 前端可使用统一 `KeywordDefinitionDTO` 显示名称与说明。
- 不允许前端通过搜索中文效果文本判断关键词。

### 4.2 药水

需要新增或明确药水定义：

```cpp
struct PotionDefinitionDTO {
    std::string potionId;
    std::string name;
    std::string description;
    std::string assetId;
    std::vector<std::string> keywordIds;
};
```

后端商店快照只需提供药水 ID、槽位和价格；名称与说明应通过该定义读取。

### 4.3 遗物

遗物使用稳定 `relicId`，并应提供名称、说明和资源 ID。购买后加入当前玩家遗物列表。

## 5. 单机接口

在现有 `AdventureController` 上补齐或等价实现：

```cpp
ShopView getShop() const;
bool selectShopItem(std::size_t slotIndex);
bool clearShopSelection();
bool buyShopItem(std::size_t slotIndex);
bool leaveShop();
```

第一版单机可直接使用 `buyShopItem`，但建议保留统一的 `ShopView`，避免单机和联机使用两套商店结构。

购买成功后，返回的新快照必须同时反映：

- 扣除后的金币。
- 新卡牌或遗物。
- 新药水及剩余槽位。
- 该槽位 `sold=true`。

## 6. 双人联机接口

当前 `BUY_ITEM` 是个人立即购买，不满足共享库存和双人选择规则。需要改成“选择意图”与“统一结算”两阶段。

建议新增章节动作：

```text
SELECT_SHOP_ITEM
CLEAR_SHOP_SELECTION
LEAVE_SHOP
```

可选择保留 `BUY_ITEM` 名称，但语义必须改成“提交本玩家选择”，不能立即扣款。

### 6.1 选择阶段

1. 玩家点击商品，发送 `SELECT_SHOP_ITEM` 和 `slotIndex`。
2. 后端记录该玩家的选择，并增加章节 revision。
3. 不扣金币、不改背包、不标记售出。
4. `CHAPTER_STATE` 向双方广播相同的商品库存、价格、售出状态和 `selections`。
5. 前端根据 `selections` 在商品下方显示两名玩家头像。

### 6.2 结算阶段

两人都有选择后自动结算：

```text
if selections[0].slotIndex == selections[1].slotIndex:
    result = SAME_SHOP_ITEM
    clear both selections
    no inventory/gold change

if selections[0].slotIndex != selections[1].slotIndex:
    validate both players can afford and receive their item
    if either invalid:
        reject whole transaction
        clear both selections
    else:
        commit both purchases atomically
        mark both slots sold
        clear both selections
```

要求：

- 任一方购买失败时不能只成功扣其中一人。
- 两个不同商品必须在同一 revision 提交。
- 旧 revision 的选择不得参与结算。
- 已售出槽位不可再次选择。

### 6.3 离开商店

每人分别提交 `LEAVE_SHOP`。两人都完成后，房主才能选择下一地图节点。

## 7. 药水奖励

战斗结束奖励必须由后端生成：

```cpp
struct PotionRewardView {
    bool present = false;
    std::string potionId;
};
```

要求：

1. 后端按照本局种子、节点 ID 和掉率决定是否掉落。
2. 掉落时从合法药水池中随机选择 `potionId`。
3. 前端只显示 `potionId` 对应药水，不能自行随机或固定为 `weak_potion`。
4. 玩家点击领取后再写入 `potionIds`。
5. 药水槽已满时不可领取，并返回明确状态。
6. 联机时药水奖励由各玩家自己的后端冒险状态生成，前端不得共享或复制给队友。

## 8. 前端所需状态

商店页面至少需要以下完整快照才能不写死：

- 当前金币。
- 商品槽位数及每个槽位的商品 ID、类型、价格、售出和可用状态。
- 商品定义、关键词定义、药水定义。
- 双人选择列表与等待状态。
- 当前章节 revision。
- 购买成功或失败原因。
- 对方是否已离开商店。

## 9. 错误码建议

| 错误码 | 含义 |
|---|---|
| `SHOP_NOT_ACTIVE` | 当前不在商店阶段 |
| `INVALID_SHOP_SLOT` | 槽位不存在 |
| `SHOP_ITEM_SOLD` | 商品已被买走 |
| `NOT_ENOUGH_GOLD` | 金币不足 |
| `POTION_SLOTS_FULL` | 药水栏已满 |
| `SHOP_SELECTION_ALREADY_SET` | 当前玩家已经选择商品 |
| `SAME_SHOP_ITEM` | 两人选择了同一商品 |
| `SHOP_TRANSACTION_REJECTED` | 双人购买无法原子完成 |
| `STALE_STATE` | 章节 revision 过期，需要刷新 |

## 10. 验收用例

1. 后端返回不同数量的商品，前端无需改代码即可显示。
2. 买走商品后原槽位留空，其他商品不重排。
3. 金币不足时商品提前标记不可用，或购买返回 `NOT_ENOUGH_GOLD`。
4. 药水栏满时药水商品不可购买。
5. 两人选择不同商品且都合法：两笔购买同时成功。
6. 两人选择相同商品：不扣金币、不发商品，双方重新选择。
7. 一人金币不足：整笔双人购买失败，另一人也不获得商品。
8. 商品售出后双方看到相同空槽和三件共享库存状态。
9. 战斗药水奖励由后端随机产生，同一固定种子可复现。
10. 商店卡悬浮时可显示卡牌内实际关键词说明，不依赖中文文本解析。

## 11. 明确不做

- 商店删牌服务。
- 蓝色商人手臂素材和对应交互。
- 前端本地随机生成商品。
- 前端固定生成战斗药水奖励。

## 12. 已知后端测试问题

`CooperativeAdventureTest` 的内存故障注入用例目前在
`CooperativeAdventure::completeBattle` 阶段触发未捕获的 `std::bad_alloc`，
MSVC CRT 随后显示 `abort() has been called`。

现象：

- 测试项：`CooperativeAdventureTest`
- 阶段：`complete-battle`
- 终止信息：`Uncaught exception: bad allocation`
- 前端不在该测试进程中执行游戏逻辑，前端代码未调用 `abort()`。

需要后端检查 `completeBattle` 在模拟分配失败时的异常安全：

1. 确认没有 `std::bad_alloc` 穿越 `noexcept` 函数或析构函数。
2. 确认战斗奖励、HP、牌组和章节 revision 不会部分提交。
3. 保留故障注入回滚测试，直到能够完整通过。

该问题修复前，完整测试集可能卡在 MSVC Debug Error 对话框。
