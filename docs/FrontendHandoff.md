# CardGame 前端接入与对齐清单

公共契约以 docs/SpireAdventure_API_Modular.md 的 A、B、C.5 节为准。本文结合早期 API.md、BACKEND_REQUIREMENTS.md 和当前可编译实现，列出 Cocos 侧的接线工作与需要共同确认的差异。构建时链接 GameCore，联机另链接 CardGameBattleBackend。

## 战斗界面

1. 公共头文件用 src/common/BattleContracts.h、src/common/CommandResponse.h 和 src/application/IBattleGateway.h。各模块共用公共类型。原文档中拆分的若干 DTO 头文件在当前实现已合并，按实际路径引用。
2. 单机用 LocalBattleGateway，构造参数是 BattleConfig 和当前玩家 ID。联机用 RemoteBattleGateway，将提交函数绑定到来宾的 NetworkClient::submit 或房主本地请求入口，并转发收到的战斗消息。用 makeFrontendBattleConfig() 及 FrontendGatewayTest 先验证固定样例。正式进入房间使用 AdventureController::createBattleConfig()。
3. 注册结果、更新和终局三个回调后调用 requestSnapshot()。主线程每帧 pumpCallbacks()，退出场景调用 clearHandlers() 并停止消息转发。远端 receive() 可以由网络线程调用，UI 更新在 Cocos 主线程进行。
4. 打出牌时发送当前 round、cardInstanceId、目标 ID、额外弃牌实例 ID 和 expectedRevision。结束回合发送当前 round 和 expectedRevision。返回的 requestId 对应一次 UI 操作。失败回执用于恢复按钮及提示，最终数值以快照为准。目标和弃牌选择须随同一次出牌提交。
5. UpdateHandler 同时给 revision、快照、事件、lastEventId。快照只含自己的牌面，队友只显示牌堆计数及公开战斗状态。事件按 eventId 播放，战斗切换时重置去重游标；牌可能分两段抽取，中间有洗牌事件。敌人意图优先用最新快照。现有事件类型字段为字符串，状态为枚举到层数的映射，UI 据此转为展示文本。
6. 正式单机战斗结束后将 BattleSummary 交给 AdventureController::completeBattle 一次，再按阶段切换页面。联机端使用房主发送的结果，下一步以 CHAPTER_STATE 为准。

## 地图与房间

- 单机以 getMap()、getSnapshot() 和 availableNodeIds 绘制分支，用 selectMapNode(nodeId) 进入；地图坐标用 floor、column，连线用 next。13 层含 Boss；房间阶段显示奖励、休息、商店或终局。
- 普通战调 getReward() 后可选牌或跳过；精英战调 getRelicReward() 后可选遗物或跳过。休息房四个按钮对应 rest、upgradeCard、upgradeRelic、removeCard，成功后离开房间。商店以 getShop() 中的索引购买，售出仍有对应条目但按钮应禁用，leaveShop() 离开。
- 联机用 NetworkBattleGateway 的 startChapter、selectChapterNode、chapterAction、requestChapterSnapshot；消息及字段见 docs/CooperativeChapter.md。共享地图由房主选择路径，个人奖励由本人选择。waitingForPartner 为真时显示等待，队友处理完后再允许推进；ROOM_STATE 的 FINISHED 仅表示单场结束。整章结算读 CHAPTER_STATE 的 phase。
- 大厅兼容角色 ID 是 ironclad / silent，冒险及历史数据是 engineer / pathfinder。前端统一映射到工程师、探路者的名称及素材。战斗快照内的自有牌实例以 definitionId 查询数据文本，保留带 + 的升级显示。角色、牌面、遗物和状态的显示资源需要与 Data 提供的 ID 对齐。

## 历史复盘

- 主菜单的「种子复盘」按结束时间列出本地记录。名称默认显示北京时间，改名只影响标题。同种子多局以各自的记录 ID 区分。
- 单机通过 AdventureRuntime 收集已接受的操作。通关、战败或战斗中退出时，用 AdventureReplay 重建并校验，写到工作目录下的 `history/solo`。联机由房主后端写到 `history/cooperative`。
- 打开记录时在后台校验并按进入关卡的指令划分步骤。地图可任选已走过的关卡，进入后显示当时的初始状态。「下一步」执行一条记录中的指令，出牌附带的弃牌和结束回合触发的敌方行动都随该指令结算。关卡结束自动返回复盘地图。
- 联机通过 CooperativeHistory::playSteps 分别读取房主和队友视角。两种视角共用操作序号。复盘使用只读快照和原有场景，不接入实战网关。
- 复盘顶部的地图仅展示截至当前关卡的路线，关闭后回到原步骤。牌组、药水、遗物跟随当前视角，战斗中可以查看该玩家的抽牌堆和弃牌堆。抽牌堆沿用后端提供的浏览顺序，不显示实际抽取顺序。

## 验收

- [ ] 单机从选角、地图、战斗到奖励、商店、休息和 Boss，后续战斗能抽到此前奖励牌。
- [ ] 失败出牌、旧版本、场景退出分别有清楚反馈，动画不引起重复扣血或重复结算。
- [ ] 双机进入整章，两人各领或跳过奖励后进入下一房；只显示自己的手牌。
- [ ] 两种历史记录均可打开。重复种子显示多条记录，改名后仍可复盘，版本不兼容能给出可理解的提示。
