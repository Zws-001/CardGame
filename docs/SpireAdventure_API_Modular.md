# SpireAdventure — 前端、后端、联机接口规范

| 属性 | 约定 |
|---|---|
| 版本 | V1.1（模块划分设计稿，网络协议仍为 v=1） |
| 游戏 | 参考《杀戮尖塔》初代的课程项目 |
| 前端 | Cocos2d-x / C++17 |
| 后端 | 纯 C++17 GameCore |
| 联机 | TCP + Asio / Host-Client / UTF-8 JSON |
| 范围 | 单机完整一章、局域网双人合作战斗 |

本文件以此前 API.md 与开发设计规范为基础重新组织。前端、后端、联机分别有独立章节，公共契约仅定义一次。以下为待团队确认的接口约定，不是已经完成的程序。V1.1 是文档修订版本，并不表示网络协议升级。

## 阅读导航

- [A. 公共契约（三方必读）](#a-公共契约三方必读)
- [B. 前端接口（Cocos2d-x）](#b-前端接口cocos2d-x)
- [C. 后端接口（纯-C-游戏核心）](#c-后端接口纯-c-游戏核心)
- [D. 联机接口（TCP-JSON）](#d-联机接口tcp-json)
- [E. 集成与验收](#e-集成与验收)

## A. 公共契约（三方必读）

### A.1 职责边界

| 模块 | 负责 | 不负责 | 交付物 |
|---|---|---|---|
| 前端 UI | 场景、输入、选目标、动画、快照显示 | 扣血、抽牌、TCP、JSON 解析 | Scene/View、Mock 测试界面 |
| 后端 Core | 战斗规则、卡牌、遗物、敌人、冒险、随机数 | Sprite、网络收发、线程调度 | GameCore、公共 DTO、测试 |
| 联机 Network | 房间、连接、编码、消息队列、身份、幂等、广播 | 自行计算伤害或改变战斗内部对象 | HostServer、Client、NetworkBattleGateway、协议测试 |
| 应用层 Application | 连接 UI 与 Core/Network，统一回调 | 重复实现游戏规则 | IBattleGateway、RoomController、LocalBattleGateway |

```mermaid
flowchart TD
  UI[前端 BattleScene] --> G[公共 IBattleGateway]
  G --> L[LocalBattleGateway 单机]
  G --> H[HostBattleGateway 房主本地]
  G --> N[NetworkBattleGateway 加入者]
  N -->|TCP JSON| S[HostServer]
  H --> D[统一房主命令分发器]
  S --> D
  D --> E[BattleEngine]
  L --> E
  E --> M[纯 C++ 状态与效果]
```

房主本地不需要连接自己的 TCP。房主和加入者必须经过同一个权威命令分发器。依赖方向：UI → 公共接口；Core → common；Network → common/Core 的公开接口。Core 不得依赖 Cocos2d-x、Asio 或 UI。

### A.2 数据及命名约定


| 项目 | 约定 |
|---|---|
| JSON 字段 | lowerCamelCase |
| 消息、错误码、枚举 | UPPER_SNAKE_CASE |
| C++ 类 / 函数 | PascalCase / lowerCamelCase |
| playerId / entityId | 正整数；战斗内共享唯一实体编号空间 |
| definitionId | 稳定字符串，角色卡牌使用角色前缀 |
| instanceId | 战斗内唯一字符串 |
| requestId | 每连接会话内唯一字符串 |
| revision / roomRevision | 独立非负递增整数 |
| 时间 | 毫秒，timestamp 为 Unix epoch ms |
| 数值 | HP、能量、格挡、状态为整数；力量和敏捷允许负值 |
| 空值 | 空数组 []、空对象 {}；仅明确允许的字段可为 null |

联机采用双方共享玩家阶段：各自独立生命、能量、牌堆和遗物；共同攻击敌人；所有存活玩家结束回合后敌方行动一次。首版不实现断线重连、整章联机；这些属于项目扩展而非原版规则。

## A.3. 公共数据模型

#### A.3.1 CharacterDTO

```json
{"characterId":"ironclad","name":"铁甲战士","maxHp":80,"baseEnergy":3,"drawPerTurn":5,"starterRelicIds":["burning_blood"],"starterDeck":[{"definitionId":"ironclad_strike","count":5},{"definitionId":"ironclad_defend","count":4},{"definitionId":"ironclad_bash","count":1}]}
```

| 字段 | 类型 | 含义 |
|---|---|---|
| characterId, name | string | 角色 ID、名称 |
| maxHp, baseEnergy, drawPerTurn | integer | 最大生命、基础能量、抽牌数量 |
| starterRelicIds | string[] | 初始遗物 |
| starterDeck | object[] | definitionId:string、count:integer |

角色：ironclad（80 HP，10 张初始牌）；silent（70 HP，12 张初始牌：打击5、防御5、中和1、生存者1）。两者基础能量3、抽牌5；蛇之戒指首回合额外抽2张。联机可配置进阶牌组。

#### A.3.2 CardDefinitionDTO

```json
{"definitionId":"ironclad_bash","name":"痛击","characterId":"ironclad","type":"ATTACK","rarity":"BASIC","cost":2,"targetType":"SINGLE_ENEMY","description":"造成8点伤害，给予2层易伤。","destination":"DISCARD","imagePath":"cards/ironclad/bash.png","effects":[{"type":"DAMAGE","amount":8},{"type":"APPLY_STATUS","statusId":"vulnerable","amount":2}]}
```

| 字段 | 类型 | 含义 |
|---|---|---|
| definitionId/name/characterId | string | 定义 ID、名称、角色 |
| type | enum | ATTACK、SKILL、POWER、STATUS、CURSE（后二者预留） |
| rarity | enum | BASIC、COMMON、UNCOMMON、RARE |
| cost | integer | 非负基础费用；X 费暂不支持 |
| targetType | enum | SELF、SINGLE_ENEMY、ALL_ENEMIES、NONE；SINGLE_ALLY、ALL_ALLIES 预留 |
| description/imagePath | string | 展示描述、资源路径 |
| destination | enum | DISCARD、EXHAUST、POWER_ZONE |
| effects | EffectDTO[] | 按顺序执行 |

静态定义保存在本地配置，通过 contentVersion 确保两端一致；不在每次同步重复发送。

#### A.3.3 CardInstanceDTO

```json
{"instanceId":"p1-c0005","definitionId":"ironclad_bash","ownerId":1,"upgraded":false,"currentCost":2,"playable":true,"unplayableReason":null}
```

| 字段 | 类型 | 含义 |
|---|---|---|
| instanceId, definitionId | string | 实例唯一 ID、静态定义 ID |
| ownerId | integer | 所属玩家 |
| upgraded | boolean | 升级标记（首版 false） |
| currentCost | integer | 当前实际费用 |
| playable | boolean | 基础可出牌条件是否满足 |
| unplayableReason | string/null | 不可使用原因 |

同名卡共享 definitionId，不共享 instanceId。playable 不替代目标及额外选择校验。

#### A.3.4 EffectDTO

| type | 附加字段 | 语义 |
|---|---|---|
| DAMAGE | amount:int | 普通攻击 |
| MULTI_DAMAGE | amount:int, hitCount:int | 多段分别计算 |
| GAIN_BLOCK | amount:int | 给出牌者格挡 |
| DRAW_CARD | amount:int | 抽牌 |
| DISCARD_CARD | amount:int | 弃置指定手牌 |
| APPLY_STATUS | statusId:string, amount:int | 施加状态 |
| MULTIPLY_POISON | multiplier:int | 中毒乘法 |
| DOUBLE_BLOCK | 无 | 自身格挡翻倍 |
| BLOCK_DAMAGE | 无 | 格挡作为基础攻击伤害 |
| CONDITIONAL_DAMAGE | condition:string, amount:int | 条件攻击，首版 TARGET_POISONED |

对 DAMAGE/MULTI_DAMAGE/CONDITIONAL_DAMAGE 使用卡牌指定敌方目标；GAIN_BLOCK、DRAW_CARD、DISCARD_CARD、DOUBLE_BLOCK 作用于自身；APPLY_STATUS 对力量、金属化、壁垒、毒雾默认自身，对中毒、易伤、虚弱默认敌方目标。死亡目标不继续接受后续攻击。催化剂示例：

```json
{"definitionId":"silent_catalyst","name":"催化剂","characterId":"silent","type":"SKILL","rarity":"UNCOMMON","cost":1,"targetType":"SINGLE_ENEMY","description":"中毒翻倍。消耗。","destination":"EXHAUST","imagePath":"cards/silent/catalyst.png","effects":[{"type":"MULTIPLY_POISON","multiplier":2}]}
```

#### A.3.5 StatusDTO

```json
{"statusId":"poison","stacks":5}
```

| statusId | stacks 语义 |
|---|---|
| poison | 自身回合开始扣血，绕过格挡，随后减1 |
| strength | 攻击基础伤害修正 |
| dexterity | 卡牌基础格挡修正 |
| vulnerable | 攻击承伤 ×1.5，持续回合数 |
| weak | 攻击输出 ×0.75，持续回合数 |
| metallicize | 自身回合结束获得格挡 |
| barricade | 大于0保留跨回合格挡 |
| noxious_fumes | 自身回合开始对敌人施毒 |

易伤、虚弱在受影响单位回合结束衰减，当前自身回合刚获得的不立即衰减。攻击伤害为 max(0,floor((基础伤害+力量)×虚弱倍率×易伤倍率))；中毒不受这些倍率及格挡影响。

#### A.3.6 RelicDTO

```json
{"relicId":"shuriken","counter":2,"active":true}
```

relicId:string、counter:integer（非负）、active:boolean。计数和结算由房主维护，同一阶段遗物按获得顺序触发。每回合攻击计数在该玩家新回合初始化时重置。

#### A.3.7 PlayerStateDTO

```json
{"playerId":1,"characterId":"ironclad","nickname":"Player1","hp":72,"maxHp":80,"block":5,"energy":2,"maxEnergy":3,"alive":true,"turnEnded":false,"connected":true,"handCount":4,"drawCount":5,"discardCount":1,"exhaustCount":0,"powerCount":0,"statuses":[{"statusId":"strength","stacks":2}],"relics":[{"relicId":"burning_blood","counter":0,"active":true}]}
```

| 字段 | 类型 | 说明 |
|---|---|---|
| playerId | integer | 同时作为玩家实体 ID |
| characterId, nickname | string | 角色、昵称 |
| hp,maxHp,block,energy,maxEnergy | integer | 当前/最大生命、格挡、当前能量、回合补充基准 |
| alive,turnEnded,connected | boolean | 存活、结束回合、连接 |
| handCount,drawCount,discardCount,exhaustCount,powerCount | integer | 牌堆计数 |
| statuses | StatusDTO[] | 当前状态 |
| relics | RelicDTO[] | 当前遗物 |

hp 在 0..maxHp；alive 等价 hp>0。能量允许因效果超过 maxEnergy。所有计数非负。

#### A.3.8 EnemyStateDTO / IntentDTO

```json
{"entityId":101,"definitionId":"guardian","name":"守护者","hp":260,"maxHp":300,"block":10,"alive":true,"statuses":[{"statusId":"poison","stacks":5}],"intent":{"type":"ATTACK","damage":12,"hitCount":2,"targetIds":[1],"block":0,"effects":[],"description":"对玩家1造成两次12点伤害"}}
```

敌人字段：entityId:int、definitionId/name:string、hp/maxHp/block:int、alive:bool、statuses:StatusDTO[]、intent:IntentDTO|null（死亡时为 null）。

| IntentDTO 字段 | 类型 | 说明 |
|---|---|---|
| type | enum | ATTACK、DEFEND、BUFF、DEBUFF、ATTACK_DEFEND、ATTACK_DEBUFF、SPECIAL、NONE |
| damage | integer | 每段预估伤害，已计算力量、虚弱、易伤，未扣格挡 |
| hitCount | integer | 攻击次数，无攻击为0 |
| targetIds | integer[] | 行动目标 |
| block | integer | 预计获得格挡 |
| effects | EffectDTO[] | 其他预计效果 |
| description | string | 展示文本 |

首版每次敌方攻击只指定一个玩家，避免多个目标受到不同修正却共享 damage 字段。目标死亡时重新选择存活玩家并更新意图；虚弱、易伤、形态切换等改变预测时立即刷新。

### A.4 公共 C++ 类型与指令

以下为头文件契约草案，非独立可编译代码。

#### A.4.1 common/BattleTypes.h

```cpp
#pragma once
#include <cstdint>
#include <string>
#include <vector>
using PlayerId = std::uint32_t;
using EntityId = std::uint32_t;
using Revision = std::uint64_t;
using CardInstanceId = std::string;
using CardDefinitionId = std::string;
enum class BattlePhase { Initializing, Player, Enemy, Victory, Defeat, Aborted };
enum class CardType { Attack, Skill, Power, Status, Curse };
enum class TargetType { Self, SingleEnemy, AllEnemies, SingleAlly, AllAllies, None };
```

#### A.4.2 common/BattleCommand.h

```cpp
struct PlayCardCommand {
    PlayerId playerId;
    int round;
    CardInstanceId cardInstanceId;
    std::vector<EntityId> targetIds;
    std::vector<CardInstanceId> discardChoices;
    Revision expectedRevision;
};
struct EndTurnCommand {
    PlayerId playerId;
    int round;
    Revision expectedRevision;
};
```

playerId 由本地 Gateway 或房主会话注入，不信任网络请求自行提供的身份。

#### A.4.3 common/CommandResult.h

```cpp
struct CommandResult {
    bool success;
    std::string errorCode;
    std::string message;
    Revision revision;
    std::vector<BattleEvent> events;
};
struct CommandResponse {
    std::string requestId;
    bool success;
    std::string errorCode;
    std::string message;
    Revision revision;
};
```

CommandResult 是核心内部结果；CommandResponse 是 Gateway 对 UI 的请求关联结果，不重复交付事件。事件统一经状态更新回调交付。

### A.5 应用层公共 Gateway 与房间接口

#### A.5.1 application/IBattleGateway.h

```cpp
#pragma once
#include <functional>
#include <string>
class IBattleGateway {
public:
    using ResultHandler = std::function<void(const CommandResponse&)>;
    using UpdateHandler = std::function<void(Revision, const BattleSnapshot&,
                                             const std::vector<BattleEvent>&,
                                             std::uint64_t lastEventId)>;
    using FinishHandler = std::function<void(const BattleSummary&)>;
    virtual std::string playCard(const PlayCardCommand& command) = 0;
    virtual std::string endTurn(const EndTurnCommand& command) = 0;
    virtual void requestSnapshot() = 0;
    virtual void clearHandlers() = 0;
    virtual void setResultHandler(ResultHandler handler) = 0;
    virtual void setUpdateHandler(UpdateHandler handler) = 0;
    virtual void setFinishHandler(FinishHandler handler) = 0;
    virtual ~IBattleGateway() = default;
};
```

LocalBattleGateway 直接调用 BattleEngine；NetworkBattleGateway 编码 TCP JSON 请求。两者均异步向主线程交付回调，保证请求 ID 先返回；更新回调携带版本和事件游标。同步恢复时传空事件数组。房主可使用本地 Gateway 接入相同命令分发器与广播路径。

#### A.5.2 RoomController

```cpp
class RoomController {
public:
    std::string createRoom(const CreateRoomConfig& config);
    std::string joinRoom(const std::string& hostIp, std::uint16_t port,
                  const std::string& nickname);
    std::string selectCharacter(const std::string& characterId);
    std::string setReady(bool ready);
    std::string startBattle(const std::string& encounterId, Revision expectedRoomRevision);
    std::string leaveRoom();
    void setRoomStateHandler(std::function<void(const RoomSnapshot&)> handler);
    void setResultHandler(std::function<void(const RoomCommandResponse&)> handler);
};
```

房间操作异步交付结果，不能在 UI 线程阻塞等待 connect/accept。房主与加入者统一使用此接口。

#### A.5.3 回调补充约定

- RoomCommandResponse 必须包含 requestId、success、errorCode、message，以及适用的 roomRevision；createRoom/joinRoom 等方法均返回请求 ID，异步交付结果。RoomSnapshot 对应 D.3 的 ROOM_STATE payload。
- 房间控制器另需提供战斗开始及断线通知订阅，传递 battleId、encounterId、初始快照与版本；场景退出注销订阅。建议使用 clearHandlers 或 RAII 订阅句柄。
- 所有回调均在主线程且在请求 ID 返回后执行；先响应再更新。房主本地 Gateway 走统一分发器，不能绕过广播。
- CommandResponse 用于请求确认；事件只经 UpdateHandler 交付一次。首次快照 revision=0 必须接受，使用 hasSnapshot 区分未初始化。

### A.6 BattleSnapshotDTO

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| round | integer | 是 | 从1开始 |
| phase | enum | 是 | INITIALIZING、PLAYER、ENEMY、VICTORY、DEFEAT、ABORTED |
| selfPlayerId | integer | 是 | 当前接收者 |
| players | PlayerStateDTO[] | 是 | 所有玩家公共状态 |
| enemies | EnemyStateDTO[] | 是 | 所有敌人公共状态 |
| selfHand | CardInstanceDTO[] | 是 | 接收者手牌 |

selfHand 长度必须等于自己的 handCount；不公开队友手牌或抽牌堆顺序。单机用同样结构，players 只有一人。状态快照是事实依据，动画不能反向修改它。事件内的旧值、新值仅供表现层使用。

## A.7. 战斗事件

通用结构：eventId 为战斗内递增正整数，type 为枚举，data 为对象。事件有序交付，队友私有字段省略但保留事件编号。客户端不得用事件重新执行业务规则。

| type | data 字段（除特别注明均必填） | UI 行为 |
|---|---|---|
| BATTLE_STARTED | encounterId:string | 入场 |
| TURN_STARTED | round:int, playerId:int | 回合提示 |
| TURN_ENDED | round:int, playerId:int | 等待状态 |
| PHASE_CHANGED | phase:string | 操作权限 |
| CARD_PLAYED | playerId:int, cardInstanceId:string, definitionId:string | 出牌动画 |
| CARD_DRAWN | playerId:int, count:int, cards:CardInstanceDTO[]（本人可见） | 抽牌 |
| CARD_DISCARDED | playerId:int, count:int, cardInstanceIds:string[]（本人可见） | 弃牌 |
| CARD_EXHAUSTED | playerId:int, cardInstanceId:string, definitionId:string | 消耗 |
| CARD_POWER_APPLIED | playerId:int, cardInstanceId:string, definitionId:string | 能力生效 |
| DECK_SHUFFLED | playerId:int, count:int | 洗牌 |
| DAMAGE_DEALT | 见本节后续示例 | 伤害飘字 |
| BLOCK_GAINED | targetId:int, amount:int, oldBlock:int, newBlock:int | 格挡显示 |
| BLOCK_REMOVED | targetId:int, amount:int, oldBlock:int, newBlock:int | 格挡减少 |
| ENERGY_CHANGED | playerId:int, oldValue:int, newValue:int | 能量刷新 |
| HP_HEALED | targetId:int, amount:int, oldHp:int, newHp:int | 治疗飘字 |
| STATUS_APPLIED | sourceId:int/null, targetId:int, statusId:string, amount:int, totalStacks:int | 状态图标 |
| STATUS_CHANGED | targetId:int, statusId:string, oldStacks:int, newStacks:int | 层数更新 |
| STATUS_REMOVED | targetId:int, statusId:string | 移除图标 |
| RELIC_TRIGGERED | playerId:int, relicId:string, counter:int | 遗物高亮 |
| ENEMY_INTENT_CHANGED | entityId:int, intent:IntentDTO/null | 意图更新 |
| ENTITY_DIED | entityId:int | 死亡动画 |
| BATTLE_FINISHED | result:string, reason:string | 结算动画 |

#### A.7.1 DAMAGE_DEALT

```json
{"eventId":26,"type":"DAMAGE_DEALT","data":{"sourceId":1,"targetId":101,"damageType":"ATTACK","rawDamage":12,"blockedDamage":5,"hpDamage":7,"oldHp":100,"newHp":93,"oldBlock":5,"newBlock":0}}
```

| 字段 | 类型 | 含义 |
|---|---|---|
| sourceId | integer/null | 来源，无法归属的共享中毒为 null |
| targetId | integer | 受伤实体 |
| damageType | enum | ATTACK、POISON、HP_LOSS |
| rawDamage | integer | 格挡前伤害 |
| blockedDamage | integer | 格挡吸收值 |
| hpDamage | integer | 实际扣血，不超过旧HP |
| oldHp,newHp,oldBlock,newBlock | integer | 前后数值 |

#### A.7.2 格挡、遗物、意图事件示例

```json
{"eventId":27,"type":"BLOCK_GAINED","data":{"targetId":1,"amount":5,"oldBlock":3,"newBlock":8}}
```
```json
{"eventId":28,"type":"RELIC_TRIGGERED","data":{"playerId":1,"relicId":"shuriken","counter":0}}
```
```json
{"eventId":29,"type":"ENEMY_INTENT_CHANGED","data":{"entityId":101,"intent":{"type":"ATTACK","damage":8,"hitCount":2,"targetIds":[1],"block":0,"effects":[],"description":"造成两次8点伤害"}}}
```

遗物触发后产生的属性变化通过独立事件表达。

#### A.7.3 CARD_DRAWN

本人接收：

```json
{"eventId":30,"type":"CARD_DRAWN","data":{"playerId":2,"count":2,"cards":[{"instanceId":"p2-c009","definitionId":"silent_strike","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null},{"instanceId":"p2-c010","definitionId":"silent_defend","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null}]}}
```

队友接收：

```json
{"eventId":30,"type":"CARD_DRAWN","data":{"playerId":2,"count":2}}
```

### A.8. 错误码

| code | 说明 |
|---|---|
| OK | 成功 |
| INVALID_JSON | JSON 解析失败 |
| INVALID_MESSAGE | 信封结构错误 |
| UNKNOWN_MESSAGE_TYPE | 未知消息类型 |
| INVALID_PARAMETER | 参数非法 |
| VERSION_MISMATCH | 协议版本不一致 |
| CONTENT_VERSION_MISMATCH | 内容版本不一致 |
| UNAUTHORIZED | 会话无权限 |
| PORT_UNAVAILABLE | 本机监听失败 |
| ROOM_NOT_FOUND | 房间不存在 |
| ROOM_FULL | 房间已满 |
| ROOM_CLOSED | 房间关闭 |
| ALREADY_JOINED | 已加入房间 |
| INVALID_CHARACTER | 角色不存在 |
| INVALID_ENCOUNTER | 战斗配置不存在 |
| NOT_READY | 未全部准备 |
| NOT_HOST | 非房主 |
| BATTLE_NOT_FOUND | 战斗不存在 |
| BATTLE_FINISHED | 已结束 |
| INVALID_PHASE | 阶段或回合不匹配 |
| PLAYER_DEAD | 玩家已死亡 |
| TURN_ENDED | 玩家已结束回合 |
| NOT_YOUR_CARD | 卡牌不在自己的手牌中 |
| CARD_UNPLAYABLE | 卡牌不可使用 |
| NOT_ENOUGH_ENERGY | 能量不足 |
| INVALID_TARGET | 目标非法 |
| INVALID_CHOICE | 额外选择非法 |
| STALE_STATE | 版本过期 |
| REQUEST_ID_CONFLICT | 同 ID 不同请求内容 |
| REQUEST_TIMEOUT | 请求超时，本地错误 |
| DISCONNECTED | 网络断开，本地错误 |
| INTERNAL_ERROR | 内部错误 |

失败响应不扣能量、不移动卡牌、不推进回合。内部异常不可继续安全结算时中止战斗并记录日志，不发送伪造成功状态。

## B. 前端接口（Cocos2d-x）

### B.1 前端交付边界

前端只依赖 A 部分的 DTO 与应用层接口，不需要知道 JSON 信封、Socket 或 Core 内部牌堆。单机与联机复用 BattleScene。推荐先实现 MockBattleGateway，以固定快照和事件模拟出牌、失败及回合推进。

| 输入 | 输出 |
|---|---|
| CardDefinitionDTO 本地只读配置 | 卡牌图片、费用、描述 |
| BattleSnapshotDTO、revision | 玩家、敌人、手牌、格挡、能量、意图 |
| BattleEvent[] | 动画与日志 |
| CommandResponse | 请求成功、失败提示、等待状态 |
| RoomSnapshot | 房间、角色、准备状态 |
| 玩家点击、选目标、选弃牌 | PlayCardCommand / EndTurnCommand |

禁止前端直接扣血、扣费、洗牌或改写权威快照。动画可以使用临时显示值，但最终必须回到快照值。

### B.2 ui/scenes/BattleScene.h

```cpp
class BattleScene : public cocos2d::Scene {
public:
    void initialize(std::shared_ptr<IBattleGateway> gateway);
    void onCardSelected(const CardInstanceId& cardId);
    void onTargetSelected(EntityId targetId);
    void onEndTurnClicked();
    void onCommandResult(const CommandResponse& result);
    void onBattleUpdate(Revision revision, const BattleSnapshot& snapshot,
                        const std::vector<BattleEvent>& events,
                        std::uint64_t lastEventId);
    void refreshUI(const BattleSnapshot& snapshot);
    void playBattleEvents(const std::vector<BattleEvent>& events);
    void onExit() override;
private:
    std::shared_ptr<IBattleGateway> gateway_;
    BattleSnapshot currentSnapshot_;
    Revision currentRevision_ = 0;
    bool hasSnapshot_ = false;
    std::string pendingRequestId_;
    std::uint64_t lastEventId_ = 0;
};
```

场景退出注销回调并取消待交付的旧场景任务；主线程执行时检查订阅是否仍有效，避免悬空 this。

### B.3 前端组件

| 类 | 方法 | 参数 |
|---|---|---|
| CardView | setCard | CardInstanceDTO、CardDefinitionDTO |
| CardView | setPlayable/setSelected | bool |
| HandView | refresh | CardInstanceDTO[] |
| PlayerView | refresh | PlayerStateDTO |
| EnemyView | refresh/updateIntent | EnemyStateDTO / IntentDTO |
| EnergyView | updateEnergy | current, maximum |
| RelicView | refresh | RelicDTO[] |
| StatusView | refresh | StatusDTO[] |
| BattleLogView | appendEvent | BattleEvent |
| TurnButton | setEnabled | bool |

```mermaid
sequenceDiagram
 participant UI as BattleScene
 participant G as Gateway
 participant E as BattleEngine
 participant R as EffectResolver
 UI->>G: playCard(command)
 G-->>UI: requestId
 G->>E: 验证并提交命令
 E->>R: 执行效果
 R-->>E: 结算完成
 E-->>G: Result + Snapshot + Events
 G-->>UI: onCommandResult
 G-->>UI: onBattleUpdate
 Note over UI: 刷新状态，播放动画
```

### B.4. 前端集成

| 页面 | 操作 | 接口 |
|---|---|---|
| MainMenuScene | 开始单机 | startAdventure |
| CharacterSelectScene | 选择角色 | startAdventure / SELECT_CHARACTER_REQ |
| AdventureMapScene | 地图、选择路线 | getMap / selectMapNode |
| MultiplayerScene | 创建、加入房间 | createRoom / JOIN_REQ |
| RoomScene | 角色、准备、开始 | SELECT_CHARACTER_REQ / READY_REQ / START_BATTLE_REQ |
| RoomScene | 更新成员 | ROOM_STATE |
| BattleScene | 初始化 | BATTLE_START / 本地快照 |
| BattleScene | 出牌 | Gateway.playCard / PLAY_CARD_REQ |
| BattleScene | 结束回合 | Gateway.endTurn / END_TURN_REQ |
| BattleScene | 刷新状态 | BATTLE_UPDATE / UpdateHandler |
| BattleScene | 动画和日志 | BattleEvent |
| BattleScene | 状态恢复 | SYNC_REQ |
| RewardScene | 选择或跳过 | getReward / chooseCardReward / skipReward |
| ResultScene | 结果 | BATTLE_END / FinishHandler |

点击卡牌→选择目标或弃牌→提交命令→显示等待→接收结果及快照→刷新UI、播放事件。前端可以预判能量不足并灰显，但最终合法性由 Core 确认。牌面配置通过 definitionId 查找；不由 UI 根据描述文本解析效果。

### B.5 UI 操作状态机

IDLE → SELECT_CARD → SELECT_TARGET / SELECT_DISCARD → PENDING → IDLE；结束回合后进入 WAITING，终局进入 FINISHED。收到成功结果后需等待相应或更新 revision 的快照才允许下一次操作。失败时恢复选择；STALE_STATE 时先同步，不自动重新出牌。收到旧 battleId 的消息忽略；场景退出调用 clearHandlers 并取消旧回调任务。

前端验收：无需实际联网即可通过 MockGateway 验证手牌布局、能量不足、无效目标、队友等待、动画和终局界面；再用真实 Gateway 替换 Mock。

## C. 后端接口（纯 C++ 游戏核心）

### C.1 后端交付边界

Core 提供权威战斗规则，输入类型化指令和配置，输出 CommandResult、BattleSnapshot 和 BattleSummary。房主主线程独占修改，Core 不处理连接和 UI。单机调用同一引擎。建议独立构建 GameCore 与 GameTests。

### C.2 core/battle/BattleEngine.h

```cpp
class BattleEngine {
public:
    void initialize(const BattleConfig& config);
    CommandResult playCard(const PlayCardCommand& command);
    CommandResult endTurn(const EndTurnCommand& command);
    BattleSnapshot snapshotFor(PlayerId viewerId) const;
    BattlePhase getPhase() const;
    Revision getRevision() const;
    bool isFinished() const;
    void abortBattle(const std::string& reason);
private:
    BattleState state_;
};
```

| 方法 | 职责 |
|---|---|
| initialize | 由配置创建战斗及第一回合 |
| playCard | 验证并执行原子出牌命令 |
| endTurn | 验证并推进回合 |
| snapshotFor | 生成指定玩家的可见快照 |
| getPhase/getRevision/isFinished | 只读查询 |
| abortBattle | 结束战斗并记录中止原因 |

### C.3 内部模块接口（新增建议）

这些接口供 Core 开发者使用，UI 和 Network 不得直接调用。以下签名为设计契约，相关类型及 include 由 Core 成员落实。

```cpp
class IEffect {
public:
    virtual void apply(EffectContext& ctx) const = 0;
    virtual ~IEffect() = default;
};
class IRelic {
public:
    virtual void onEvent(const BattleEvent& event, RelicContext& ctx) = 0;
    virtual ~IRelic() = default;
};
class IEnemyAI {
public:
    virtual EnemyIntent chooseIntent(const EnemyContext& ctx) = 0;
    virtual ~IEnemyAI() = default;
};
class DeckManager {
public:
    void initialize(const std::vector<CardInstance>& cards, std::mt19937& rng);
    std::vector<CardInstance> draw(int count, std::mt19937& rng);
    bool containsInHand(const CardInstanceId& id) const;
    void discardHand();
};
```

| 模块 | 输入 | 输出 / 副作用 |
|---|---|---|
| ConfigRepository | 角色、卡牌、敌人、遗物配置 ID | 只读定义；启动时检查引用与 contentVersion |
| EffectFactory / EffectResolver | EffectDTO、EffectContext | 按顺序执行效果，生成事件 |
| DamageCalculator | 基础伤害、攻击者、目标 | 修正伤害、吸收格挡、实际扣血 |
| DeckManager | 实例、抽取数量、权威随机数 | 牌堆及抽牌结果 |
| RelicDispatcher | 事件、所属玩家 | 有序触发遗物，施毒前修正使用专门钩子 |
| EnemyAI | 当前战斗状态 | 下一意图、行为状态 |
| BattleEngine | 指令、BattleConfig | CommandResult、快照、战斗总结 |

BattleConfig 至少包含 battleId、encounterId、玩家初始 HP/角色/永久牌组/遗物、敌人配置及房主生成的随机种子。BattleSummary 包含 battleId、result、reason、totalRounds、durationMs 和每位玩家最终 HP、伤害及出牌统计，对应 D.6 的结算结构。初始化配置非法应在创建战斗前拒绝；initialize 的 void 签名约定非法配置抛出异常，由应用层捕获。

### C.4 游戏规则与配置契约

以下取自此前开发设计规范，并统一为本文件的 ID 与 DTO 命名。敌人数值、双人规则为课程适配，不宣称完整复刻原版。


#### C.4.1 原版卡牌和角色配置

铁甲战士 80 HP、3 能量、5 抽牌；初始 5 Strike、4 Defend、1 Bash，燃烧之血。静默猎手 70 HP、3 能量、5 抽牌；初始 5 Strike、5 Defend、1 Neutralize、1 Survivor，蛇之戒指（首回合额外抽2）。首场奖励保证出现专属机制牌。联机预设牌组额外加入 Barricade/Entrench 或 Deadly Poison/Catalyst，以展示流派（课程适配）。

| ID | 费用 | 类型 | 效果（未升级） |
|---|---:|---|---|
| ironclad_strike / silent_strike | 1 | Attack | 6 伤害 |
| ironclad_defend / silent_defend | 1 | Skill | 5 格挡 |
| ironclad_bash | 2 | Attack | 8 伤害，2 易伤 |
| ironclad_iron_wave | 1 | Attack | 5 格挡，5 伤害 |
| ironclad_pommel_strike | 1 | Attack | 9 伤害，抽1 |
| ironclad_shrug_it_off | 1 | Skill | 8 格挡，抽1 |
| ironclad_cleave | 1 | Attack | 全体敌人8伤害 |
| ironclad_inflame | 1 | Power | 2力量 |
| ironclad_metallicize | 1 | Power | 回合结束获得3格挡 |
| ironclad_barricade | 3 | Power | 保留格挡 |
| ironclad_entrench | 2 | Skill | 格挡翻倍 |
| ironclad_body_slam | 1 | Attack | 当前格挡为基础伤害 |
| silent_neutralize | 0 | Attack | 3伤害，1虚弱 |
| silent_survivor | 1 | Skill | 8格挡，选择弃1张其他手牌 |
| silent_deadly_poison | 1 | Skill | 5中毒 |
| silent_poisoned_stab | 1 | Attack | 6伤害，3中毒 |
| silent_bane | 1 | Attack | 7伤害，若仍存活且中毒再攻击7 |
| silent_catalyst | 1 | Skill/Exhaust | 中毒翻倍，消耗 |
| silent_noxious_fumes | 1 | Power | 自己回合开始全体敌人2中毒 |
| silent_backflip | 1 | Skill | 5格挡，抽2 |
| silent_leg_sweep | 2 | Skill | 11格挡，2虚弱 |
| silent_dagger_spray | 1 | Attack | 全体敌人两次4伤害 |

合计24个角色专属定义ID（打击和防御分角色）。配置统一采用 A.3.2 的 CardDefinitionDTO，不使用旧版 id/character/target 字段。
卡牌定义只读，运行时实例有唯一 instanceId、definitionId、ownerId；同一张定义可以出现多份。文本由配置生成或校验，网络传 ID，不传任意可执行效果。

#### C.4.2 战斗规则

永久牌组与战斗牌堆分离。战斗开始复制并洗牌；抽牌堆空则洗弃牌堆，两者均空则停止；手牌最多10。普通牌进弃牌堆，消耗牌进消耗堆，能力牌进入独立已生效区。结束回合弃置手牌。Survivor 若除自己外无牌，允许不提供弃牌目标。所有选择随同一个命令提交并先校验。

普通攻击 D=max(0,floor((base+strength)*weakMultiplier*vulnerableMultiplier))，虚弱0.75，易伤1.5；每段独立计算；格挡吸收后剩余扣血。卡牌格挡 max(0,base+dexterity)，直接遗物格挡与金属化不加敏捷。中毒在受影响单位回合开始扣当前层数HP，绕过格挡，然后层数减1。力量、敏捷持续本场；虚弱/易伤在受影响者回合结束衰减，当前自身回合新加的不立即衰减。格挡在自身下一回合开始清除，壁垒例外。死亡单位不接受后续普通效果。中毒翻倍为直接设置总层数，本项目不额外触发异蛇头骨。数值设上限并防止整数溢出。

开战：复制牌组，初始化战斗状态，清理初始格挡，触发开战遗物，再抽首回合手牌（含额外抽牌）。常规玩家回合：清格挡（壁垒例外）→ 中毒及存活判定 → 重置能量 → 持续能力 → 抽牌 → 接收命令。出牌：验证 → 扣费并移到结算区 → 顺序效果 → 移到目的牌堆/能力区 → CardPlayed 遗物 → 清空事件队列 → 判定结束 → 发布结果。单个效果造成死亡时立即更新存活及意图；胜负在命令结算边界统一判定。结束回合：金属化等能力 → 遗物（奥利哈钢）→ 弃手牌 → 状态衰减 → 敌人阶段。敌人开始清格挡并结算中毒，若存活执行已公布意图，随后衰减状态并准备下一意图。所有敌人死亡获胜；所有玩家死亡失败；同时死亡定义为失败。固定事件优先级，等优先级按获得顺序；事件队列设最大处理次数防无限触发。

#### C.4.3 遗物

| ID | 触发 | 效果 |
|---|---|---|
| burning_blood | 胜利 | 恢复6 HP |
| ring_of_the_snake | 开战 | 首回合额外抽2 |
| anchor | 开战 | 10格挡 |
| bag_of_preparation | 开战 | 首回合额外抽2 |
| vajra | 开战 | 1力量 |
| kunai | 出牌 | 每回合每3张攻击+1敏捷 |
| shuriken | 出牌 | 每回合每3张攻击+1力量 |
| ornamental_fan | 出牌 | 每回合每3张攻击+4格挡 |
| snecko_skull | 施毒前 | 合格的施毒额外+1 |
| orichalcum | 回合结束 | 格挡为0则+6 |

每位玩家独立记录攻击计数；一张多段攻击计为一张。遗物通过事件监听实现；施毒修正用 BeforePoisonApplied，而不是事后递归再次施毒。

#### C.4.4 敌人与冒险（课程适配）

邪教徒50HP：首回合仪式，之后攻击6，回合结束力量+3（首回合跳过）。大颚虫42HP：攻击11、攻击7且格挡5、力量3且格挡6，按固定循环初版实现。红虱虫15HP：攻击6/力量3，首次攻击导致HP损失后格挡5。守护者180HP：攻击形态交替蓄力格挡9和重击20；累计损失30HP立即获得20格挡并切换当前意图，防御形态攻击9、8×2后回攻击形态并重置阈值。意图包含类型、攻击数值、次数、目标；虚弱或力量变化、形态变化必须刷新意图。

原创 DAG：起点→邪教徒→（大颚虫→休息点 / 两只红虱虫→遗物宝箱）→守护者→结算。普通战斗后从角色池选一张牌或跳过，保留HP和永久牌组；休息恢复最大HP的30%，宝箱提供遗物。进入下一节点验证邻接关系及前一节点完成。胜负可回菜单或重新开始。

## C.5. 单机冒险接口

```cpp
class AdventureController {
public:
    bool startAdventure(const std::string& characterId);
    AdventureSnapshot getSnapshot() const;
    MapDTO getMap() const;
    bool selectMapNode(int nodeId);
    BattleConfig createBattleConfig() const;
    bool completeBattle(const BattleSummary& summary);
    RewardDTO getReward() const;
    bool chooseCardReward(const CardDefinitionId& cardId);
    bool skipReward();
    bool rest();
    bool claimTreasure();
    bool isFinished() const;
};
```

#### C.5.1 AdventureSnapshot

```json
{"adventureId":"adventure_001","characterId":"ironclad","chapter":1,"currentNodeId":2,"hp":65,"maxHp":80,"phase":"MAP","masterDeck":[{"definitionId":"ironclad_strike","upgraded":false,"count":5},{"definitionId":"ironclad_defend","upgraded":false,"count":4},{"definitionId":"ironclad_bash","upgraded":false,"count":1}],"relicIds":["burning_blood"],"availableNodeIds":[3,4]}
```

adventureId/characterId:string；chapter/currentNodeId/hp/maxHp:int；phase:MAP、BATTLE、REWARD、REST、TREASURE、VICTORY、DEFEAT；masterDeck:object[]（definitionId:string、upgraded:bool、count:int）；relicIds:string[]；availableNodeIds:int[]。

#### C.5.2 MapDTO

```json
{"mapId":"chapter_01","startNodeId":1,"nodes":[{"nodeId":1,"type":"START","nextNodeIds":[2]},{"nodeId":2,"type":"BATTLE","encounterId":"cultist","nextNodeIds":[3,4]},{"nodeId":3,"type":"BATTLE","encounterId":"jaw_worm","nextNodeIds":[5]},{"nodeId":4,"type":"BATTLE","encounterId":"double_louse","nextNodeIds":[6]},{"nodeId":5,"type":"REST","nextNodeIds":[7]},{"nodeId":6,"type":"TREASURE","nextNodeIds":[7]},{"nodeId":7,"type":"BOSS","encounterId":"guardian","nextNodeIds":[]}]}
```

仅允许选择 availableNodeIds 中的节点；分支不可返回。普通战斗胜利生成奖励，奖励领取或跳过后解锁后续节点。失败结束冒险；Boss 胜利结束章节。休息恢复最大生命的30%（向下取整），宝箱奖励仅领取一次。

#### C.5.3 RewardDTO

```json
{"rewardId":"reward_001","type":"CARD_CHOICE","choices":["ironclad_barricade","ironclad_body_slam","ironclad_shrug_it_off"],"maxSelections":1,"canSkip":true}
```

rewardId:string、type:CARD_CHOICE、choices:string[]、maxSelections:int、canSkip:bool。仅当前奖励允许操作，不可重复领取；奖励卡加入永久牌组，下一场战斗复制永久牌组并洗牌。战斗中的消耗不删除永久牌组卡牌。

### C.6 后端验收约束

非法命令不改变状态、不增加 revision、不推进随机数；成功改变状态的指令只增加一次 revision。每名玩家独立结算回合结束效果；所有存活玩家结束后敌方阶段仅执行一次。快照生成不得改变游戏状态。Core 测试应使用固定随机种子与预设牌堆，验证效果顺序、状态衰减、遗物触发、牌堆边界及奖励持久化。

## D. 联机接口（TCP JSON）

网络成员负责此部分全部消息、拆帧、线程、房间管理、身份校验、请求幂等与同步，不得在网络层重新计算战斗规则。房主本地接口与远端消息复用同一命令路径；A 部分为共同数据契约。

### D.1. 传输协议

TCP 是字节流，必须拆帧，不得假设一次 recv 对应一条消息。

| 字段 | 长度 | 定义 |
|---|---:|---|
| Length | 4 字节 | uint32，大端，JSON UTF-8 字节数，不含头 |
| Payload | N 字节 | JSON 对象，1 ≤ N ≤ 262144 |

精确读取头，再读取 N 字节；长度越界直接断开；合法长度但 JSON 无效时返回 ERROR（如无法关联请求），不得修改游戏状态。发送端使用串行写队列，确保帧不交错。

#### D.1.1 请求信封

```json
{"v":1,"type":"PLAY_CARD_REQ","requestId":"p2-17","roomId":"room_001","battleId":"battle_001","payload":{}}
```

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| v | integer | 是 | 协议版本固定 1 |
| type | string | 是 | 消息类型 |
| requestId | string | 请求必填 | 会话唯一 |
| roomId | string | 条件 | 加入房间后的业务消息必填 |
| battleId | string | 条件 | 已创建战斗的相关消息必填 |
| payload | object | 是 | 业务数据 |

心跳、JOIN_REQ、未分配房间的错误响应例外；广播无 requestId。响应沿用对应请求 ID。

#### D.1.2 通用响应

```json
{"v":1,"type":"COMMAND_RES","requestId":"p2-17","roomId":"room_001","battleId":"battle_001","payload":{"ok":true,"errorCode":"OK","message":"","revision":12}}
```

ok:boolean、errorCode:string、message:string 必填；战斗响应包含 revision，房间响应包含 roomRevision（尚未创建对象时可省略）。失败不增加版本。成功命令先返回响应，再发布状态；同一连接发送有序。

#### D.1.3 广播

```json
{"v":1,"type":"BATTLE_UPDATE","roomId":"room_001","battleId":"battle_001","payload":{"revision":12,"snapshot":{},"events":[],"lastEventId":0}}
```

以上空 snapshot 仅示意信封，实际必须符合A.6 与 D.5 节。

### D.2. 接口总览

| 编号 | 请求 | 响应/通知 | 方向 |
|---|---|---|---|
| SYS-01 | PING | PONG | 双向 |
| ROOM-01 | createRoom | 本地结果 | 房主本地 |
| ROOM-02 | JOIN_REQ | JOIN_RES | 加入者→房主 |
| ROOM-03 | LEAVE_REQ | COMMAND_RES | 玩家→房主 |
| ROOM-04 | — | ROOM_STATE | 房主→双方 |
| ROOM-05 | — | ROOM_CLOSED | 房主→双方 |
| PLAYER-01 | SELECT_CHARACTER_REQ | COMMAND_RES | 玩家→房主 |
| PLAYER-02 | READY_REQ | COMMAND_RES | 玩家→房主 |
| BATTLE-01 | START_BATTLE_REQ | COMMAND_RES | 房主本地 |
| BATTLE-02 | — | BATTLE_START | 房主→双方 |
| BATTLE-03 | PLAY_CARD_REQ | COMMAND_RES | 玩家→房主 |
| BATTLE-04 | END_TURN_REQ | COMMAND_RES | 玩家→房主 |
| SYNC-01 | — | BATTLE_UPDATE | 房主→双方 |
| SYNC-02 | SYNC_REQ | SYNC_RES | 玩家→房主 |
| RESULT-01 | — | BATTLE_END | 房主→双方 |
| SYS-02 | — | ERROR | 接收方→发送方 |

下文完整信封与 payload 示例均为有效 JSON；独立 payload 示例需套用D.1 节信封。房主本地操作也走统一命令分发器，不要求连接自身 TCP。

### D.3. 房间与玩家接口

#### D.3.1 ROOM-01 创建房间（本地调用）

前置：未加入房间；监听端口可用。参数与结果：

```json
{"nickname":"Player1","port":9000,"roomName":"AdventureRoom"}
```
```json
{"ok":true,"errorCode":"OK","message":"","roomId":"room_001","roomName":"AdventureRoom","hostIp":"192.168.1.100","port":9000,"playerId":1,"maxPlayers":2,"roomRevision":1}
```

IP 为示例；实际显示局域网地址。端口范围1..65535；绑定失败返回 PORT_UNAVAILABLE，不创建房间。

#### D.3.2 ROOM-02 JOIN_REQ / JOIN_RES

前置：TCP 已建立，房间处于 LOBBY，有空位。昵称1..20个 Unicode 字符；contentVersion 必须相同。

```json
{"v":1,"type":"JOIN_REQ","requestId":"join-001","payload":{"nickname":"Player2","contentVersion":"1.0.0"}}
```
```json
{"v":1,"type":"JOIN_RES","requestId":"join-001","roomId":"room_001","payload":{"ok":true,"errorCode":"OK","message":"","playerId":2,"hostId":1,"roomName":"AdventureRoom","roomRevision":2}}
```
```json
{"v":1,"type":"JOIN_RES","requestId":"join-001","payload":{"ok":false,"errorCode":"ROOM_FULL","message":"房间人数已满"}}
```

身份由房主分配并绑定 TCP 会话。成功后发布 ROOM_STATE。

#### D.3.3 ROOM-03 LEAVE_REQ

```json
{"v":1,"type":"LEAVE_REQ","requestId":"p2-003","roomId":"room_001","payload":{}}
```
```json
{"v":1,"type":"COMMAND_RES","requestId":"p2-003","roomId":"room_001","payload":{"ok":true,"errorCode":"OK","message":"","roomRevision":5}}
```

大厅退出移除成员并更新状态；战斗退出中止本场战斗。房主退出关闭房间。尽可能发送结果再关闭连接。

#### D.3.4 ROOM-04 ROOM_STATE

```json
{"v":1,"type":"ROOM_STATE","roomId":"room_001","payload":{"roomRevision":6,"roomName":"AdventureRoom","hostId":1,"phase":"LOBBY","maxPlayers":2,"members":[{"playerId":1,"nickname":"Player1","characterId":"ironclad","ready":true,"connected":true},{"playerId":2,"nickname":"Player2","characterId":"silent","ready":false,"connected":true}]}}
```

roomRevision:int、roomName:string、hostId:int、phase:enum、maxPlayers:int、members:object[]。成员含 playerId:int、nickname:string、characterId:string|null、ready:bool、connected:bool。phase 为 LOBBY、IN_BATTLE、FINISHED、CLOSED。成员、角色、准备状态或房间阶段变化时广播。

#### D.3.5 ROOM-05 ROOM_CLOSED

```json
{"v":1,"type":"ROOM_CLOSED","roomId":"room_001","payload":{"reason":"HOST_LEFT","message":"房主已退出房间"}}
```

释放连接和房间资源并返回大厅。

#### D.3.6 PLAYER-01 SELECT_CHARACTER_REQ

```json
{"v":1,"type":"SELECT_CHARACTER_REQ","requestId":"p2-004","roomId":"room_001","payload":{"characterId":"silent"}}
```
```json
{"v":1,"type":"COMMAND_RES","requestId":"p2-004","roomId":"room_001","payload":{"ok":true,"errorCode":"OK","message":"","roomRevision":7}}
```

仅 LOBBY；characterId 必须存在；允许同角色；切换角色取消准备，广播 ROOM_STATE。

#### D.3.7 PLAYER-02 READY_REQ

```json
{"v":1,"type":"READY_REQ","requestId":"p2-005","roomId":"room_001","payload":{"ready":true}}
```
```json
{"v":1,"type":"COMMAND_RES","requestId":"p2-005","roomId":"room_001","payload":{"ok":true,"errorCode":"OK","message":"","roomRevision":8}}
```

ready:boolean；仅 LOBBY，准备前需选择合法角色。无实际变化不增加版本；仍可返回成功。

### D.4. 战斗接口

#### D.4.1 BATTLE-01 START_BATTLE_REQ

仅房主、两名玩家已连接且准备、合法 encounterId、expectedRoomRevision 一致。

```json
{"v":1,"type":"START_BATTLE_REQ","requestId":"p1-006","roomId":"room_001","payload":{"encounterId":"coop_guardian","expectedRoomRevision":8}}
```
```json
{"v":1,"type":"COMMAND_RES","requestId":"p1-006","roomId":"room_001","battleId":"battle_001","payload":{"ok":true,"errorCode":"OK","message":"","revision":0}}
```

初始化角色、牌组、遗物、敌人；房主随机洗牌、执行战斗开始效果及第一回合初始化。房间切换 IN_BATTLE，发布 ROOM_STATE 和 BATTLE_START。

#### D.4.2 BATTLE-02 BATTLE_START

payload 包含 revision（初始0）、encounterId:string、snapshot:BattleSnapshotDTO、events:BattleEvent[]、lastEventId:int。结构与D.5 节 BATTLE_UPDATE 相同，另含 encounterId。收到后创建 BattleScene。实际状态不可为空。

#### D.4.3 BATTLE-03 PLAY_CARD_REQ

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| round | integer | 是 | 当前回合，起始1 |
| cardInstanceId | string | 是 | 具体手牌实例 |
| targetIds | integer[] | 是 | 指定目标 |
| discardChoices | string[] | 是 | 弃牌选择 |
| expectedRevision | integer | 是 | 客户端快照版本 |

完整攻击请求：

```json
{"v":1,"type":"PLAY_CARD_REQ","requestId":"p1-007","roomId":"room_001","battleId":"battle_001","payload":{"round":1,"cardInstanceId":"p1-c005","targetIds":[101],"discardChoices":[],"expectedRevision":0}}
```

防御牌 payload（自身目标自动确定）：

```json
{"round":1,"cardInstanceId":"p1-c008","targetIds":[],"discardChoices":[],"expectedRevision":1}
```

群攻 payload（房主枚举所有存活敌人）：

```json
{"round":2,"cardInstanceId":"p1-c012","targetIds":[],"discardChoices":[],"expectedRevision":5}
```

生存者 payload：

```json
{"round":2,"cardInstanceId":"p2-c012","targetIds":[],"discardChoices":["p2-c004"],"expectedRevision":6}
```

SINGLE_ENEMY 必须恰有一个存活敌人 ID；SELF、NONE、ALL_ENEMIES 必须传空数组。弃牌选择须属于当前手牌、不能选择正在使用的牌、不可重复；生存者若是唯一手牌，允许空选择。其余不要求弃牌的卡必须传空数组。

成功与失败：

```json
{"v":1,"type":"COMMAND_RES","requestId":"p2-010","roomId":"room_001","battleId":"battle_001","payload":{"ok":true,"errorCode":"OK","message":"","revision":7}}
```
```json
{"v":1,"type":"COMMAND_RES","requestId":"p2-010","roomId":"room_001","battleId":"battle_001","payload":{"ok":false,"errorCode":"NOT_ENOUGH_ENERGY","message":"当前能量不足","revision":6}}
```

校验顺序：战斗存在→身份→幂等查重→战斗未结束→回合阶段→玩家存活→未结束回合→版本→卡牌归属及可用性→能量→目标→额外选择。所有检查通过才扣费并移牌；依次执行效果、触发遗物、更新意图、处理死亡及胜负；卡牌进入 DISCARD/EXHAUST/POWER_ZONE；最终发布事件和快照。非法命令不改变状态或随机数进度。

#### D.4.4 BATTLE-04 END_TURN_REQ

```json
{"v":1,"type":"END_TURN_REQ","requestId":"p1-011","roomId":"room_001","battleId":"battle_001","payload":{"round":2,"expectedRevision":7}}
```
```json
{"v":1,"type":"COMMAND_RES","requestId":"p1-011","roomId":"room_001","battleId":"battle_001","payload":{"ok":true,"errorCode":"OK","message":"","revision":8}}
```

每位玩家独立结束回合，结算其回合结束效果、弃置未保留手牌、衰减状态，标记 turnEnded。所有存活玩家结束后才进入敌方阶段；中毒先结算，死亡敌人不行动；按固定敌人顺序执行意图；再进入下一回合，清除未保留格挡、恢复能量、处理回合开始效果及抽牌。战斗结束时停止后续行动。整个成功命令只增加一次 revision。

```mermaid
flowchart TD
 P[PLAYER] --> A[一名玩家结束回合]
 A --> Q{所有存活玩家已结束?}
 Q -->|否| P
 Q -->|是| E[ENEMY: 中毒 / 意图 / 衰减]
 E --> F{战斗结束?}
 F -->|是| R[VICTORY / DEFEAT]
 F -->|否| N[下一回合初始化]
 N --> P
```

### D.5. 状态同步

#### D.5.1 SYNC-01 BATTLE_UPDATE

每次成功修改权威战斗状态后，房主向各玩家发送定制快照。下面是静默猎手使用致命毒药后收到的完整示例；其联机预设牌组共14张（原版12张加致命毒药和催化剂）。

```json
{
  "v": 1,
  "type": "BATTLE_UPDATE",
  "roomId": "room_001",
  "battleId": "battle_001",
  "payload": {
    "revision": 1,
    "lastEventId": 3,
    "snapshot": {
      "round": 1,
      "phase": "PLAYER",
      "selfPlayerId": 2,
      "players": [
        {
          "playerId": 1,
          "characterId": "ironclad",
          "nickname": "Player1",
          "hp": 80,
          "maxHp": 80,
          "block": 0,
          "energy": 3,
          "maxEnergy": 3,
          "alive": true,
          "turnEnded": false,
          "connected": true,
          "handCount": 5,
          "drawCount": 5,
          "discardCount": 0,
          "exhaustCount": 0,
          "powerCount": 0,
          "statuses": [],
          "relics": [{"relicId":"burning_blood","counter":0,"active":true}]
        },
        {
          "playerId": 2,
          "characterId": "silent",
          "nickname": "Player2",
          "hp": 70,
          "maxHp": 70,
          "block": 0,
          "energy": 2,
          "maxEnergy": 3,
          "alive": true,
          "turnEnded": false,
          "connected": true,
          "handCount": 6,
          "drawCount": 7,
          "discardCount": 1,
          "exhaustCount": 0,
          "powerCount": 0,
          "statuses": [],
          "relics": [{"relicId":"ring_of_the_snake","counter":0,"active":true}]
        }
      ],
      "enemies": [
        {
          "entityId": 101,
          "definitionId": "guardian",
          "name": "守护者",
          "hp": 300,
          "maxHp": 300,
          "block": 0,
          "alive": true,
          "statuses": [{"statusId":"poison","stacks":5}],
          "intent": {
            "type": "ATTACK", "damage": 20, "hitCount": 1,
            "targetIds": [1], "block": 0, "effects": [],
            "description": "对玩家1造成20点伤害"
          }
        }
      ],
      "selfHand": [
        {"instanceId":"p2-c001","definitionId":"silent_strike","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null},
        {"instanceId":"p2-c002","definitionId":"silent_defend","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null},
        {"instanceId":"p2-c003","definitionId":"silent_neutralize","ownerId":2,"upgraded":false,"currentCost":0,"playable":true,"unplayableReason":null},
        {"instanceId":"p2-c004","definitionId":"silent_survivor","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null},
        {"instanceId":"p2-c005","definitionId":"silent_defend","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null},
        {"instanceId":"p2-c014","definitionId":"silent_catalyst","ownerId":2,"upgraded":false,"currentCost":1,"playable":true,"unplayableReason":null}
      ]
    },
    "events": [
      {"eventId":1,"type":"CARD_PLAYED","data":{"playerId":2,"cardInstanceId":"p2-c013","definitionId":"silent_deadly_poison"}},
      {"eventId":2,"type":"ENERGY_CHANGED","data":{"playerId":2,"oldValue":3,"newValue":2}},
      {"eventId":3,"type":"STATUS_APPLIED","data":{"sourceId":2,"targetId":101,"statusId":"poison","amount":5,"totalStacks":5}}
    ]
  }
}
```

上例事件编号从1开始仅为独立示意；实际战斗开始事件也参与编号，后续事件继续递增。

| 字段 | 类型 | 说明 |
|---|---|---|
| revision | integer | 当前权威版本 |
| lastEventId | integer | 此快照已涵盖的最后事件号，初始无事件为0 |
| snapshot | BattleSnapshotDTO | 完整可见状态 |
| events | BattleEvent[] | 本次事务产生的有序事件 |

#### D.5.2 SYNC-02 SYNC_REQ / SYNC_RES

```json
{"v":1,"type":"SYNC_REQ","requestId":"p2-020","roomId":"room_001","battleId":"battle_001","payload":{"lastRevision":8,"lastEventId":24}}
```

响应 payload：ok:boolean、errorCode:string、message:string、revision:int、snapshot:BattleSnapshotDTO、lastEventId:int；成功时完整返回最新状态，不重放已错过的动画。失败时不要求 snapshot。SYNC_REQ 是只读操作，不改变 revision。

```json
{"v":1,"type":"SYNC_RES","requestId":"p2-020","roomId":"room_001","battleId":"battle_001","payload":{"ok":false,"errorCode":"BATTLE_NOT_FOUND","message":"战斗不存在"}}
```

成功响应的 snapshot 结构与D.5.1 完全一致。客户端收到成功同步后替换状态并将事件游标设为 lastEventId。普通更新仅接受当前 battleId 且 revision 大于当前版本；重复事件按 eventId 去重。初次 BATTLE_START 可接受 revision=0。

### D.6. 结算与心跳

#### D.6.1 RESULT-01 BATTLE_END

```json
{"v":1,"type":"BATTLE_END","roomId":"room_001","battleId":"battle_001","payload":{"revision":35,"result":"VICTORY","reason":"ALL_ENEMIES_DEAD","totalRounds":8,"durationMs":185000,"players":[{"playerId":1,"characterId":"ironclad","finalHp":36,"damageDealt":174,"damageTaken":50,"cardsPlayed":18},{"playerId":2,"characterId":"silent","finalHp":42,"damageDealt":126,"damageTaken":28,"cardsPlayed":21}]}}
```

| 字段 | 类型 | 说明 |
|---|---|---|
| revision | integer | 最终战斗版本 |
| result | enum | VICTORY、DEFEAT、ABORTED |
| reason | enum | ALL_ENEMIES_DEAD、ALL_PLAYERS_DEAD、PLAYER_DISCONNECTED、PLAYER_LEFT、HOST_CLOSED |
| totalRounds,durationMs | integer | 总回合数、时长 |
| players | object[] | 每人统计：playerId:int、characterId:string、finalHp/damageDealt/damageTaken/cardsPlayed:int |

个人伤害只统计可明确归属的实际扣血；共享中毒无法归属时不计入个人。最终状态先通过 BATTLE_UPDATE 发布，之后 BATTLE_END，房间置为 FINISHED。前端按 battleId 去重结算。断线端可根据本地错误直接进入 ABORTED。

#### D.6.2 SYS-01 PING / PONG

```json
{"v":1,"type":"PING","requestId":"ping-001","payload":{"timestamp":1796562000000}}
```
```json
{"v":1,"type":"PONG","requestId":"ping-001","payload":{"timestamp":1796562000000}}
```

| 配置 | 默认值 |
|---|---:|
| 心跳间隔 | 5000 ms |
| 无有效消息超时 | 15000 ms |
| 连接超时 | 5000 ms |
| 业务请求超时 | 10000 ms |

心跳不影响版本，PONG 原样回显 timestamp。计时使用单调时钟判断超时。首版不实现重连，断线时大厅移除成员、战斗中止。

#### D.6.3 SYS-02 ERROR

```json
{"v":1,"type":"ERROR","payload":{"errorCode":"INVALID_JSON","message":"无法解析消息"}}
```

仅用于无法正常关联请求的协议异常；可关联请求时优先使用对应响应类型。长度异常直接断开。

### D.7. 并发与一致性

#### D.7.1 线程模型

```mermaid
flowchart TD
 N[Asio 网络线程] -->|解析后的入站消息| Q[线程安全入站队列]
 Q --> M[Cocos 主线程]
 M --> E[唯一权威 BattleEngine / RoomController]
 E -->|不可变消息值| O[Asio 出站队列]
 O --> N
```

网络线程负责 accept/connect/async_read/async_write、拆帧、JSON 解析、心跳；主线程独占权威房间/战斗状态、UI 和动画。网络线程不得直接修改 Sprite/Scene/BattleState。每帧限制处理数量（例如100）；队列设容量上限，溢出时中止异常连接而非默默丢弃业务消息。所有 socket 写操作经同一个 io_context 串行写队列。

```cpp
#include <queue>
#include <mutex>
#include <utility>
template<typename T>
class MessageQueue {
    std::queue<T> queue_;
    std::mutex mutex_;
public:
    void push(T message) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::move(message));
    }
    bool tryPop(T& message) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) return false;
        message = std::move(queue_.front());
        queue_.pop();
        return true;
    }
};
```

以上队列是最小示例，实际增加容量、停止标记和异常处理。退出时取消异步操作、关闭 socket、停止 io_context、join 网络线程；不得让网络回调访问已销毁对象。

#### D.7.2 revision 校验

```mermaid
sequenceDiagram
 participant A as 玩家1
 participant H as 房主
 participant B as 玩家2
 A->>H: PLAY_CARD_REQ rev=5
 B->>H: PLAY_CARD_REQ rev=5
 Note over H: 先执行A，revision=6
 H-->>A: COMMAND_RES OK
 H-->>A: BATTLE_UPDATE rev=6
 H-->>B: BATTLE_UPDATE rev=6
 H-->>B: STALE_STATE rev=6
 B->>H: 玩家确认后用新requestId提交rev=6
```

房间与战斗版本独立。每次成功修改状态的命令仅递增一次；不变操作不递增。首版严格版本校验，过期请求失败不产生事件。客户端先同步新快照，再由玩家确认重试；不能盲目自动重新出牌。

#### D.7.3 幂等性

```cpp
struct ProcessedRequest {
    std::string requestId;
    std::string requestFingerprint;
    PlayerId playerId;
    CommandResponse response;
};
```

使用会话身份及 requestId 作为键；指纹包含 type、roomId、battleId、规范化 payload。先查重再校验版本。同 ID 同内容返回缓存响应，不重播事件、不增加版本；同 ID 不同内容返回 REQUEST_ID_CONFLICT。缓存保留至本会话结束，至少覆盖本场战斗；设置每会话请求数量上限。超时重发同一请求必须使用原 ID；被拒绝后基于新版本提交属于新命令，使用新 ID。

#### D.7.4 客户端等待状态

同一客户端最多一个待确认战斗命令。成功响应到达后，等待至少对应 revision 的快照才解除等待；失败可立即解除，STALE_STATE 时先恢复快照。动画和状态分离；即使跳过动画也必须呈现最终状态。旧 battleId 的消息全部忽略。


### D.8 联机模块内部 C++ 接口（新增建议）

| 类型 | 方法 | 责任 |
|---|---|---|
| FrameCodec | encode / readHeader | 长度前缀编码及合法性检查 |
| TcpSession | asyncRead / enqueueWrite / close | 单连接收发、串行写入 |
| HostServer | listen / stop / sendTo | 监听及会话管理 |
| Client | connect / send / disconnect | 客户端通信 |
| HostCommandDispatcher | dispatch / publish | 会话身份注入、查重、调用 Core、生成各玩家快照 |
| NetworkBattleGateway | playCard / endTurn / requestSnapshot | 实现 A.5 的 UI 接口 |

```cpp
struct InboundMessage {
    std::string sessionId;
    std::string jsonText;
};
class HostCommandDispatcher {
public:
    void dispatch(const InboundMessage& message);
    void dispatchLocal(const std::string& requestId,
                       const PlayCardCommand& command);
    void dispatchLocal(const std::string& requestId,
                       const EndTurnCommand& command);
    void onDisconnected(const std::string& sessionId);
};
```

以上方法仅为边界签名。dispatch 与 dispatchLocal 必须进入同一主线程命令队列；本地房主身份固定为会话中的 hostId。解析后的 JSON 业务字段转换为 A.4 的纯 C++ 指令，不把 JSON 传入 BattleEngine。发往不同接收者的快照和事件按各自身份过滤。

### D.9 联机生命周期及联调顺序

```mermaid
sequenceDiagram
 participant U as 加入者 UI
 participant N as NetworkBattleGateway
 participant H as 房主分发器
 participant C as BattleEngine
 U->>N: playCard(command)
 N-->>U: requestId
 N->>H: PLAY_CARD_REQ
 H->>H: 身份 / 幂等 / 参数校验
 H->>C: playCard(typedCommand)
 C-->>H: CommandResult
 H-->>N: COMMAND_RES
 H-->>N: BATTLE_UPDATE（按接收者过滤）
 N-->>U: ResultHandler
 N-->>U: UpdateHandler
```

关闭连接时不等待对端无限响应；主线程发出停止请求，由网络线程取消操作并释放连接，退出时 join。战斗中断线按 ABORTED 处理；本期没有自动重连。网络开发应先完成两台电脑的 JOIN/PING，再接入 Mock Core，最后接入真实 Core。


## E. 集成与验收

### E.1 四人分工与交接

| 人员 | 负责模块 | 首次交付 | 对接对象 |
|---|---|---|---|
| A | 前端 | MockGateway 战斗界面与场景流程 | A.3–A.7 / B |
| B | 后端战斗、卡牌 | BattleEngine、DeckManager、效果测试 | A.4 / C.2–C.4 |
| C | 后端遗物、敌人、冒险 | 遗物、AI、AdventureController、配置 | C.3–C.5 |
| D | 联机 | TCP 帧、房间、Gateway、同步 | A.5 / D |

先冻结公共契约与配置 ID，再并行开发；前端使用 MockGateway，网络使用 Mock Core，后端独立运行单元测试；最后通过真实 Gateway 接入并做双设备测试。公共头文件的变更由三方共同评审。

### E.2. 验收测试

| 编号 | 测试项 | 预期结果 |
|---|---|---|
| API-001 | 创建房间 | 监听成功并显示地址 |
| API-002 | 加入房间 | 分配玩家 ID |
| API-003 | 第三人加入 | ROOM_FULL |
| API-004 | 配置版本不同 | CONTENT_VERSION_MISMATCH |
| API-005 | 选择角色 | 双方角色一致，切换取消准备 |
| API-006 | 准备同步 | 双方状态一致 |
| API-007 | 未准备开始 | NOT_READY |
| API-008 | 正常出牌 | 正确扣费、效果与快照 |
| API-009 | 能量不足 | 不改变状态 |
| API-010 | 使用队友卡牌 | NOT_YOUR_CARD |
| API-011 | 攻击死亡敌人 | INVALID_TARGET |
| API-012 | 催化剂 | 中毒翻倍且进入消耗堆 |
| API-013 | 单方结束 | 等待另一方 |
| API-014 | 双方结束 | 敌方阶段仅执行一次 |
| API-015 | 同时出牌 | 串行结算 |
| API-016 | 重复请求 | 只执行一次 |
| API-017 | 旧版本 | STALE_STATE |
| API-018 | 完整同步 | 恢复正确快照 |
| API-019 | TCP 粘包 | 正确读取多帧 |
| API-020 | TCP 拆包 | 正确重组完整帧 |
| API-021 | 非法 JSON | 拒绝且不崩溃 |
| API-022 | 断线 | 战斗中止，提示原因 |
| API-023 | 战斗胜利 | 双方一致结算 |
| API-024 | 单机奖励 | 后续战斗包含奖励牌 |
| API-025 | 两牌堆均空 | 正常结束抽牌 |
| API-026 | 同请求ID不同内容 | REQUEST_ID_CONFLICT |
| API-027 | 私有抽牌事件 | 不泄露队友牌面 |
| API-028 | Boss 状态切换 | 即时更新意图 |
| API-029 | 场景退出后收到消息 | 不访问已销毁场景 |
| API-030 | 终局后出牌 | BATTLE_FINISHED |

单元测试覆盖 Core，协议测试覆盖序列化及拆帧，联调测试至少使用两台实际设备。记录输入、预期、实际、是否通过及 Git commit。以上均为待执行验收项，不代表已通过。

### E.3 目录与版本管理

```text
SpireAdventure/
├── docs/
│   ├── API.md
│   └── Architecture.md
├── Classes/
│   ├── common/
│   │   ├── BattleTypes.h
│   │   ├── BattleCommand.h
│   │   ├── BattleSnapshot.h
│   │   ├── BattleEvent.h
│   │   ├── CommandResult.h
│   │   └── ErrorCode.h
│   ├── application/
│   │   ├── IBattleGateway.h
│   │   ├── LocalBattleGateway.h
│   │   ├── NetworkBattleGateway.h
│   │   ├── AdventureController.h
│   │   └── RoomController.h
│   ├── core/
│   │   ├── battle/
│   │   ├── cards/
│   │   ├── effects/
│   │   ├── relics/
│   │   └── model/
│   ├── network/
│   │   ├── Protocol.h
│   │   ├── JsonCodec.h
│   │   ├── FrameCodec.h
│   │   ├── MessageQueue.h
│   │   ├── TcpSession.h
│   │   ├── HostServer.h
│   │   └── Client.h
│   └── ui/
│       ├── scenes/
│       ├── views/
│       └── widgets/
├── Resources/config/
│   ├── characters.json
│   ├── cards.json
│   ├── relics.json
│   ├── enemies.json
│   └── maps.json
├── third_party/
├── Tests/
│   ├── BattleTest.cpp
│   ├── CardEffectTest.cpp
│   ├── ProtocolTest.cpp
│   └── NetworkTest.cpp
├── CMakeLists.txt
└── README.md
```

| 版本 | 范围 | 状态 |
|---|---|---|
| V1.0 | 基础接口、房间、战斗、同步 | 设计稿 |
| V1.1 | 卡牌升级、更多状态 | 预留 |
| V1.2 | 断线重连、整章联机 | 预留 |

任何不兼容的网络字段变更必须调整协议版本；卡牌配置变更同步更新 contentVersion。公共头文件、序列化代码、文档及测试随同一个 PR 更新。保留真实成员 Git 提交记录；依照课程要求注明第三方库/素材许可及 AI 生成代码对应模块并提交相关对话记录。

### E.4 本次整理及未验证事项

基于 API.md 和 SlayTheSpire_Development_Design.md 重排，并保留原有消息名称、网络协议版本、DTO 与游戏规则。新增模块责任表、房主本地 Gateway 边界、内部接口建议、房间请求 ID 及回调注销约定；统一旧开发设计中的卡牌定义 ID 与遗物 ID。上述新增签名属于设计建议，需团队确认。没有生成 CMakeLists.txt、完整 C++ 工程或运行测试；尚未进行编译和双设备联调。
