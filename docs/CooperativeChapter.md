# 联机整章接入

前端可把已有的房主或来宾请求发送器交给 NetworkBattleGateway。战斗仍使用原有的 BATTLE_START、BATTLE_UPDATE 和 BATTLE_END 消息。

- startChapter(roomRevision) 由房主在双方选角并准备后调用。CHAPTER_STATE 推送共享地图和当前接收者的进度。
- selectChapterNode(nodeId, chapterRevision) 由房主选择可达节点。战斗节点额外推送 BATTLE_START。其他节点直接推送更新后的 CHAPTER_STATE。
- chapterAction(action, chapterRevision, id, index) 处理个人选择。卡牌、遗物使用 id，商店商品和牌组中的卡牌使用从零开始的 index。
- action 支持 CHOOSE_CARD、CHOOSE_RELIC、SKIP_REWARD、REST、UPGRADE_CARD、UPGRADE_RELIC、REMOVE_CARD、SELECT_SHOP_ITEM、CLEAR_SHOP_SELECTION、SKIP_SHOP_PURCHASE、LEAVE_SHOP、CLAIM_POTION_REWARD、SKIP_POTION_REWARD、DISCARD_POTION。旧 BUY_ITEM 仅作为选择的别名。详见 [商店与药水](ShopPotions.md)。
- requestChapterSnapshot() 可主动取回自己的快照，回执的 payload.chapter 包含与 CHAPTER_STATE 相同的数据。遇到 STALE_STATE 可先刷新显示，再由玩家重新提交选择。
- CHAPTER_STATE 中的 waitingForPartner 指示当前玩家已处理完房间、仍在等队友。两人都结束当前房间后，房主才能继续选路。房间级 ROOM_STATE 仍用于大厅和单场战斗，整章界面使用 CHAPTER_STATE 判断阶段。

## 构建与验收

使用 CMake 和项目声明的 Asio、nlohmann_json 依赖。配置时启用 BUILD_TESTING，然后执行 ctest --test-dir <构建目录> -C Release --output-on-failure。使用 Debug 时将 Release 换成 Debug。

- CooperativeAdventureTest 覆盖房主选路权限、旧版本操作拒绝、独立奖励和跨房间进度。
- CoreNetworkFlowTest 包含同机 TCP 整章验收。在固定种子 55 下通过正常的出牌和结束回合指令完成一章，验证购买、休息、精英奖励和 Boss 终局。另有独立用例覆盖断线中止。

## 边界职责

Network 负责串行分发、身份绑定和请求回执去重。Core 负责阶段、版本和结算合法性。即使旧回执已不可用，过期的整章指令也不会再次修改金币、库存、奖励或地图。
Core 在新状态上完成双方进房、战斗结算和个人购买，再提交进度。战斗结束指令会同时提交战斗与冒险状态。测试覆盖这些操作的分配失败和安全重试。
收到 INTERNAL_ERROR 后可刷新双方状态。若确认要重试，重新发送应使用新的 requestId；Network 会对原 requestId 返回已缓存的原回执。

## 房主本地联机历史

默认房主后端在游戏工作目录下的 history/cooperative 保存通关、失败和中止记录。每局拥有自己的目录，即使种子相同也会分开保存。目录里有用于列表的 entry.json，以及含开局版本、种子、双方角色和已接受指令的 run.json。写入失败可由房主应用再次调用 saveChapterHistory() 检查和重试。录制暂存在内存中，进程崩溃时的续存未接入。

房主应用可用 CooperativeHistory 的 list、rename 和 play 接入历史列表。默认名称为记录时间（UTC）。play 根据选定玩家的视角逐步回调地图、战斗快照和过滤后的事件。它先验证版本、重放指令并核对双方最终状态，再开始发布画面。原始文件包含双方操作，应由房主保管。

## 双人敌方攻击目标

当前敌人的攻击意图都是单体攻击。双人房按战斗种子决定第一个敌人的开场目标；同一回合按敌人的固定位置交错分配，下一回合互换。击杀其他敌人不会改变剩余敌人的位置。该规则也用于目前精英和 Boss 的单体攻击。

快照的 intent.targetIds 给出即将被攻击的玩家。倒地后，尚未行动且原目标为倒地玩家的敌人，会先发 ENEMY_INTENT_CHANGED 再攻击活着的队友。只有一人存活时，所有攻击指向该玩家。单机仍只有一个目标。

联机历史使用独立的 CooperativeRulesVersion。旧联机记录请使用记录对应的旧版程序打开。单机复盘继续使用原来的规则版本。

无需监听端口也可验证规则。CooperativeChapterOfflineTest 直接在同一进程内调用房主后端，用两个玩家身份跑完整章，存档并回放。CombatBoundaries 校验同回合错开目标、下一回合换人、出牌者结束回合的先后次序以及倒地后的改目标事件。真实网络联调再运行 CoreNetworkFlowTest。
