# 商店与药水 · Core 接入说明

适用数据 trial-5-shop，单机规则 core-0.6-shop，双人规则 core-coop-0.7-shop。原地图版本保持不变。旧版历史文件保留，新规则拒绝直接重放版本不匹配的历史。修改商店或药水配置时同步更新数据版本。

## 单机

在 SHOP 阶段调用 AdventureController::getShopView()，按 slots 的 slotIndex 从 0 开始排列。sold 为真时保留空位。available 和 disabledReason 面向当前玩家。调用 tryBuyShopItem(index) 可取得 OK 或具体错误，之后重新读取 getSnapshot() 和 getShopView()。原 getShop()、buyShopItem(index)、leaveShop() 继续可用。单机关店后旧索引无效。

AdventureReplay::submit 是需要保存整局历史时的输入入口。保留原动作序号，新增 ClaimPotion、SkipPotion、UsePotion、DiscardPotion，序号依次为 13 至 16。药水槽从 0 开始，使用或丢弃后后续药水前移，应刷新背包。商品槽位则始终不移动。

## 双人商店

房主在 CooperativeAdventure 内生成唯一库存，双方各有独立的钱包和背包。通过 NetworkBattleGateway::chapterAction(action, expectedRevision, id, index) 提交。商店操作的 id 填入 shopView.shopId，index 为商品槽号。旧 BUY_ITEM 等同选择商品。不要把命令确认当成购买完成。

| action | 行为 |
|---|---|
| SELECT_SHOP_ITEM | 选择一个在售槽位。必须传 index |
| CLEAR_SHOP_SELECTION | 撤回尚未结算的选择或跳过 |
| SKIP_SHOP_PURCHASE | 只跳过本轮，可在下一轮再买 |
| LEAVE_SHOP | 取消本人未成交选择并离店，留店者可独自购买 |
| CLAIM_POTION_REWARD | 领取本人的药水 |
| SKIP_POTION_REWARD | 放弃本人的药水 |
| DISCARD_POTION | 战斗外丢弃本人指定 index 的药水 |

读取 CHAPTER_STATE.shopView。selections 中每人一条，choice 取 NONE、BUY、SKIP 或 LEFT。仅 BUY 的 slotIndex 有效。两人选择完成前只显示意向。shopView.waitingForPartner 表示购物意向仍等对方，顶层 waitingForPartner 表示已离开房间等待队友。双方均离店后房主才可选路。

每个被接受的操作仅推进一次章节 revision。双方同时提交相同版本时，先处理者有效，迟到操作返回 STALE_STATE。刷新快照，保留房主已接受的选择，等待玩家重新确认。不要自动重买。

| lastResolution | UI 处理 |
|---|---|
| 空字符串 | 还未成交或已撤回 |
| PURCHASED | 按双方新快照刷新金币、库存和背包 |
| SKIPPED | 无成交，可继续选购 |
| SAME_SHOP_ITEM | 同槽冲突，提示双方重新选择 |
| SHOP_TRANSACTION_REJECTED | 双方组合校验失败，无人扣款或收货，清空选择 |

同槽或组合校验失败会清空选择、推进版本并广播，因此回执为 OK，业务结果读取 lastResolution。非法槽号、已售出、旧版本等无效请求不改变状态。未配对时金额不足或满栏分别返回 NOT_ENOUGH_GOLD、POTION_SLOTS_FULL。双人提交先在副本中完整执行，随后整体提交。断线按既有章节中止处理，未完成交易不结算。

## 药水与战斗

普通战 40%、精英战 60%、最终首领胜利直接通关。房主按种子、节点、玩家 ID 和独立用途产生药水，个人掉落可以相同。读取 potionReward.present 和 potionReward.potionId，背包读取 potionIds、potionCapacity、potionSlotsFree。单机读取 getPotionReward()，操作为 claimPotionReward()、skipPotionReward()、discardPotion(index)。卡牌或遗物与药水可以任意顺序领取。若先处理主奖励而药水仍待处理，则进入 POTION_REWARD，必须领取或跳过才能继续。满栏不会自动放弃。

当前容量 3。行动阶段可使用本人药水，零能量，不限次数，不能传目标。治疗 15，护盾 12，力量和敏捷各加 2，能量加 2，抽牌 3，净化清除中毒、易伤和虚弱，再生持续本人 3 次回合结束、每次恢复 4。再生在结束回合的格挡效果之后、弃牌之前结算。重复使用再生分别计时。未使用的药水在战斗结算时带回冒险。战斗结束、本人死亡、已结束回合和旧版本均拒绝。

- 前端统一调用 IBattleGateway::usePotion，LocalBattleGateway 和 RemoteBattleGateway 均已实现。单机也可以直接调用 BattleEngine::usePotion。PotionCommand 依次传玩家、回合、药水索引、战斗版本和 discard。discard 为真仅丢弃。快照 selfPotions 只包含接收者自己的药水。
- 双人 Core 已提供 NetworkBattleBackend::applyPotion(actor, battleId, round, expectedRevision, index, discard)，并支持历史录制。actor 必须取自已认证连接。现有 Network 的 BattleAction 只有 PlayCard 和 EndTurn，远程适配器已提交下表所列请求，实际 TCP 使用或丢弃药水仍需 Network 注册消息和房主分发。沿用请求去重和 BATTLE_UPDATE，禁止用章节版本替代战斗版本。接收端 RemoteBattleGateway 已读取 potionIds 和药水事件。
- 商店和战后奖励复用既有章节消息。前端演示工程仍未接入这些接口。此版没有新增图像文件。

## Network 对接清单

| 战斗请求类型 | payload 字段 | 房主调用 applyPotion 的 discard |
|---|---|---|
| USE_POTION_REQ | round、index、expectedRevision | false |
| DISCARD_POTION_REQ | round、index、expectedRevision | true |

三个字段都必须为整数，round 从 1 开始，index 从 0 开始，expectedRevision 使用战斗版本。禁止由请求指定玩家或目标。战斗外丢弃仍走 CHAPTER_ACTION_REQ 的 DISCARD_POTION。

1. NetworkClient::usesBattle 和 NetworkHost 本机发送入口需为这两类请求设置当前 battleId。
2. HostCommandDispatcher 需识别两种战斗请求，验证 battleId 和会话身份，在进入 END_TURN_REQ 分支前单独处理。通过 BattleBackend 增加等价分发入口，转交 NetworkBattleBackend::applyPotion。不要把用药解释成结束回合。
3. 复用 requestId 去重、COMMAND_RES 和 BATTLE_UPDATE。成功时向各自接收者发布独立快照，失败时不重复消耗。客户端从 snapshot.potionIds 读取自己的背包。
4. CooperativeChapterOfflineTest 用模拟传输测试两种请求和重复回执。它未覆盖真实 TCP 分发。

## Data 与构建

data/cardgame.json 中 shop.solo、shop.duo、shop.prices 均按普通卡、稀有卡、遗物、药水排列，区间含两端。默认单机 7～11 件，双人 12～16 件。不同角色以 30%／30%／40% 为目标，按稀有度取整并从剩余池补位。同角色合并。双人只排除双方都持有的遗物，已持有者单独禁购。候选耗尽时减少商品，避免重复和无限重抽。角色池归属仅用于商店抽样。

通过 gameplayData() 按商品 ID 查 cards、potions、relics，按 keywordIds 查 keywords。图像 assetId 是逻辑资源标识，仍需前端绑定。已有角色初始遗物 field_kit 和 spare_pouch 未在本次改动中调整。

依赖 C++17、CMake、Asio、nlohmann_json。工作区双击 Build-CardGame-Core.cmd 执行 Release 离线测试，传 Debug 可验证另一配置。单独构建时先配置依赖，再编译以下目标并限定 CTest 范围。运行目录使用构建目录，必须有 data/cardgame.json。

~~~powershell
cmake --build build --config Release --target ShopPotionTest CooperativeAdventureTest CooperativeChapterOfflineTest CardGameCombatTests FrontendGatewayTest CardGameCoreDemo
ctest --test-dir build -C Release --output-on-failure -R '^(ShopPotionTest|CooperativeAdventureTest|CooperativeChapterOfflineTest|CombatBoundaries|FrontendGatewayTest|CoreDemo|AdventureReplayRoundTrip|AdventureHistoryTest)$'
~~~

离线验收不启动 TCP。ShopPotionTest 检查商品池、重复种子、满栏及药水效果。CooperativeAdventureTest 检查中断回滚、共享结算和重发。CooperativeChapterOfflineTest 使用真实 Core 与模拟请求检查双人整章存档和重放。
