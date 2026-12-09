# CardGame Network 与 Data 对齐清单

公共契约以 docs/SpireAdventure_API_Modular.md 的 A、C.4、D 节为准。早期 API.md 和 BACKEND_REQUIREMENTS.md 用于核对字段和验收职责。本文记录当前 Core 集成的扩展，以及 Network 和 Data 交付时需要共同确认的部分。

## Network

| 对齐项 | 实际接线与待办 |
| --- | --- |
| 房间与协议 | 沿用 Protocol.h、RoomSession、JsonCodec、NetworkHost、NetworkClient 和 HostCommandDispatcher。房主装配时注入 NetworkBattleBackend。连接校验协议版本和双方 contentVersion，实际应用传同一内容版本，测试字符串仅用于样例。 |
| 房主身份与权限 | 由连接会话绑定 actor，访客自己的 payload 不作为身份来源。房主选择路径，领取奖励和商店操作用个人玩家身份。房主执行器串行调用 Core，保障出牌、结束回合、断线的先后顺序。 |
| 单场协议 | 保留 START_BATTLE_REQ、PLAY_CARD_REQ、END_TURN_REQ、SYNC_REQ 及 BATTLE_START、BATTLE_UPDATE、BATTLE_END。battleId 识别战斗，revision 和 lastEventId 各自按每场归零。房主提供个性化序列化快照及事件。 |
| 整章协议 | START_CHAPTER_REQ 传 expectedRoomRevision；CHAPTER_SELECT_NODE_REQ 传 nodeId、expectedRevision；CHAPTER_ACTION_REQ 传 action、expectedRevision，可含 id 或零基 index；CHAPTER_SYNC_REQ 返回 payload.chapter。CHAPTER_STATE 是按玩家发放的章节快照。详细动作及阶段见 docs/CooperativeChapter.md。 |
| 三类游标 | roomRevision 用于准备和开章，章节 revision 用于选路和个人操作，战斗 revision 用于出牌与回合。客户端同刻提交造成 STALE_STATE 时先刷新相应快照。 |
| 去重与长局 | 现有请求缓存按会话去重，同 requestId、同参数返回缓存结果，不同参数报 REQUEST_ID_CONFLICT。目前固定上限 1024，满后新操作停止。请评估长局缓存淘汰和重试策略，并验证记录淘汰后 Core 仍基于战斗 ID 或版本拒绝迟到动作。成功命令重发与收到 INTERNAL_ERROR 后重新提交是两个操作路径。 |
| 生命周期与隐私 | 断线或退出中止整章。原始复盘留在房主本机，不经房间广播。自己的牌面及个人奖励只发给本人，队友看到公开战斗状态和牌堆数量。正式双机还要验证中途退出、心跳超时、旧战斗消息和两个场景切换。 |

## Data

当前运行时读取工作目录下 data/cardgame.json，由 src/core/GameplayData.cpp 加载，构建时复制到构建目录。这是已通过验收的试玩内容版本 trial-3。正式版可先按此结构提供可运行数据，若要改为文档里的分表，需要和 Core 一起定映射及迁移版本。

| 内容 | 当前契约 |
| --- | --- |
| 顶层 | version、cards、players、encounters。宿主和客端要使用同一规则与内容版本，修改数值、牌表或遭遇时提升数据版本；旧记录用旧版本打开。 |
| 卡牌 | id、name、type、target、cost、destination、effects；每个 effect 有 type、amount、可选 hitCount；starterOnly 控制专属牌进入通用奖励池。可用枚举以 GameplayData.cpp 为准。无独立升级定义时，Core 由基础定义生成带 + ID 的升级牌。 |
| 角色 | 当前 players 的两项顺序为 engineer、pathfinder，含 playerId、characterId、hp、maxHp、energy、draw、deck、relics、nickname。房间传输兼容 ID 是 ironclad、silent。卡牌、角色和遗物 ID 要与 UI 资源目录一致。 |
| 敌人 | 遭遇按 ID 组织，配置含 id、name、hp、attacks、phaseThreshold、phaseBlock、phaseAttacks。地图和当前试玩要求 relay-yard、drone-yard、scrap-crossing、furnace-sentinel、vault-warden、signal-tower 六个非空遭遇。阶段规则和目标选择由 Core 维护。 |
| 遗物与内容差异 | 数据里的 relics 目前引用现有 ID，触发行为仍在 Core；reserve_plating 只在精英战后奖励池。卡牌扩充优先组合已有 EffectType。新增触发、状态或结算顺序时，先与 Core 约定实现；为前端提供显示名、描述、图标和效果关联。 |

## 联合验收

- [ ] 两台设备用同一内容包，一台建房、一台加入；不同内容版本被明确拒绝。
- [ ] 跨两场保留双方各自的金币、牌组和生命；一人先领奖时另一人仍能完成本人的操作。
- [ ] 同局出现迟到、重复或断线消息时，Core 不重复发奖或扣金币；长局超过目前请求缓存阈值后的行为有明确反馈。
- [ ] 用候选正式数据跑完整单机和联机路线，检查非法 ID、缺失遭遇、非法效果或目标、Boss 二阶段与精英奖励过滤。
- [ ] 用固定种子验证复盘和玩法数据版本；未兼容的旧版文件有清楚提示。
