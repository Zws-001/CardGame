# 后端交付要求

本文只说明后端在前端第 3 步需要交付的内容。公共契约以仓库内
`docs/SpireAdventure_API_Modular.md` 为唯一依据；若其他文档与它冲突，
以该文件为准。

## 1. 交付目标

后端需要把文档中的设计契约落成**可编译、可复用、无 UI 依赖**的公共头文件，
并提供一组固定战斗数据，使前端和联机模块无需依赖 `BattleEngine` 私有实现
即可开发和编译。

交付范围包括：

1. 公共 DTO。
2. 战斗命令和响应。
3. 战斗快照、事件和结算。
4. `IBattleGateway` 接口。
5. `BattleEngine` 公共接口。
6. 单机 Gateway 或等价的主线程回调适配层。
7. 固定战斗配置、初始快照和事件样例。
8. 最小构建与测试说明。

不得要求前端直接访问 `BattleEngine` 的私有状态、牌堆或效果解析器。

## 2. 必须提供的文件

建议按以下目录组织，文件名称可以由后端统一调整，但职责必须完整：

```text
src/
├── common/
│   ├── BattleTypes.h
│   ├── BattleCommand.h
│   ├── BattleSnapshot.h
│   ├── BattleEvent.h
│   ├── CommandResponse.h
│   ├── BattleSummary.h
│   ├── BattleConfig.h
│   └── ErrorCode.h
├── application/
│   ├── IBattleGateway.h
│   └── LocalBattleGateway.h
└── core/
    └── battle/
        └── BattleEngine.h
```

公共头文件不得包含：

- Cocos2d-x 类型。
- Sprite、Scene、Label 等 UI 类型。
- Socket、Asio 或网络线程类型。
- `BattleEngine` 私有成员。

网络层可以使用 `nlohmann::json` 做序列化，但前端公共 DTO 必须是普通 C++ 类型。

## 3. 公共基础类型

`BattleTypes.h` 至少需要提供：

```cpp
using PlayerId = std::uint32_t;
using EntityId = std::uint32_t;
using Revision = std::uint64_t;
using CardInstanceId = std::string;
using CardDefinitionId = std::string;

enum class BattlePhase {
    Initializing,
    Player,
    Enemy,
    Victory,
    Defeat,
    Aborted
};

enum class CardType {
    Attack,
    Skill,
    Power,
    Status,
    Curse
};

enum class TargetType {
    Self,
    SingleEnemy,
    AllEnemies,
    SingleAlly,
    AllAllies,
    None
};
```

同时需要定义文档中出现的状态、伤害、遗物、敌人意图等枚举。

## 4. 战斗命令

`BattleCommand.h` 必须提供：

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

要求：

- 目标和额外弃牌选择必须随同一个出牌命令提交。
- `playerId` 应允许由本地 Gateway 或房主会话注入，不能信任客户端自行提供的身份。
- `expectedRevision` 用于拒绝过期命令。

## 5. 战斗快照

`BattleSnapshot.h` 必须提供可完整刷新界面的战斗快照。

至少包含：

```cpp
struct BattleSnapshot {
    int round;
    BattlePhase phase;
    PlayerId selfPlayerId;
    std::vector<PlayerStateDTO> players;
    std::vector<EnemyStateDTO> enemies;
    std::vector<CardInstanceDTO> selfHand;
};
```

同时需要定义：

- `PlayerStateDTO`
- `EnemyStateDTO`
- `CardInstanceDTO`
- `IntentDTO`
- `StatusDTO`
- `RelicDTO`

字段必须覆盖文档 A.3 和 A.6：

- 生命、最大生命、格挡、能量、最大能量。
- 存活、回合结束、连接状态。
- 手牌、抽牌堆、弃牌堆、消耗堆和能力牌数量。
- 状态类型和层数。
- 遗物 ID、计数和激活状态。
- 敌人当前意图和关键数值。
- 当前接收者自己的手牌。

注意：

- `BattleSnapshot` 不包含 `revision`。
- `revision` 由 `UpdateHandler` 与快照一起传递。
- 队友手牌只提供数量，不提供牌面。
- 不允许通过快照暴露抽牌堆顺序。

## 6. 战斗事件

`BattleEvent.h` 必须提供与文档 A.7 一致的可编译表示。

通用字段至少包括：

```cpp
struct BattleEvent {
    std::uint64_t eventId;
    BattleEventType type;
    // 对应事件类型的数据
};
```

后端可以选择：

- 为每种事件定义独立结构体；或
- 使用 `std::variant` 保存事件数据。

无论采用哪种方式，必须能明确读取文档中的字段，例如：

- `DAMAGE_DEALT`：来源、目标、原始伤害、格挡吸收、实际扣血、前后生命和格挡。
- `BLOCK_GAINED`：目标、增加量、旧格挡、新格挡。
- `ENERGY_CHANGED`：玩家、旧能量、新能量。
- `STATUS_APPLIED`：来源、目标、状态、增加层数、总层数。
- `RELIC_TRIGGERED`：玩家、遗物、计数。
- `ENEMY_INTENT_CHANGED`：敌人和最新意图。
- `CARD_PLAYED`、`CARD_DRAWN`、`CARD_DISCARDED`、`CARD_EXHAUSTED`。
- `ENTITY_DIED`、`BATTLE_FINISHED`。

事件要求：

- `eventId` 在战斗内单调递增。
- 同一事务内的事件顺序固定。
- 私有事件对非所属玩家隐藏卡牌内容，但保留事件编号。
- 前端使用事件播放动画和生成日志，不能根据事件重新计算规则。

## 7. 命令响应与结算

`CommandResponse.h` 必须明确区分：

- Core 内部结果 `CommandResult`。
- Gateway 返回给 UI 的 `CommandResponse`。

`CommandResponse` 至少包含：

```cpp
struct CommandResponse {
    std::string requestId;
    bool success;
    std::string errorCode;
    std::string message;
    Revision revision;
};
```

`BattleSummary.h` 至少包含：

- `battleId`
- 结果
- 原因
- 总回合数
- 战斗耗时
- 每名玩家最终生命、造成伤害、承受伤害和出牌数

失败响应必须满足：

- 不扣能量。
- 不移动卡牌。
- 不推进回合。
- 不增加 `revision`。
- 不推进随机数。

错误码必须使用文档 A.8 中的名称，不得自行创建同义错误码。

## 8. Gateway 接口

`IBattleGateway.h` 必须逐项实现文档 A.5.1：

```cpp
class IBattleGateway {
public:
    using ResultHandler =
        std::function<void(const CommandResponse&)>;

    using UpdateHandler = std::function<void(
        Revision revision,
        const BattleSnapshot& snapshot,
        const std::vector<BattleEvent>& events,
        std::uint64_t lastEventId)>;

    using FinishHandler =
        std::function<void(const BattleSummary&)>;

    virtual std::string playCard(
        const PlayCardCommand& command) = 0;

    virtual std::string endTurn(
        const EndTurnCommand& command) = 0;

    virtual void requestSnapshot() = 0;
    virtual void clearHandlers() = 0;

    virtual void setResultHandler(
        ResultHandler handler) = 0;

    virtual void setUpdateHandler(
        UpdateHandler handler) = 0;

    virtual void setFinishHandler(
        FinishHandler handler) = 0;

    virtual ~IBattleGateway() = default;
};
```

接口要求：

- `playCard` 和 `endTurn` 返回 `requestId`，不直接返回战斗结果。
- 结果、更新和结束通过回调异步交付。
- 所有 UI 回调必须在 Cocos 主线程执行。
- 必须先返回 `requestId`，再触发回调。
- `UpdateHandler` 必须携带 `revision` 和 `lastEventId`。
- `clearHandlers` 必须在场景退出后停止所有旧回调。
- 首次快照允许 `revision = 0`。

## 9. BattleEngine 公共接口

`BattleEngine` 至少提供：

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
};
```

`BattleConfig` 至少包含：

- `battleId`
- `encounterId`
- 固定随机种子
- 玩家初始生命、能量、角色、永久牌组和遗物
- 敌人配置
- 本地只读卡牌定义

`snapshotFor(viewerId)` 必须只生成对应接收者可见的数据，不得修改状态。

## 10. 单机 Gateway

后端需要提供 `LocalBattleGateway`，或提供等价且可直接被前端使用的适配层。

要求：

1. 实现 `IBattleGateway` 的全部方法。
2. 直接调用 `BattleEngine`。
3. `playCard`、`endTurn` 先返回 `requestId`。
4. 结果、快照、事件和结算通过回调交付。
5. 回调切换到 Cocos 主线程。
6. 不要求前端直接持有 `BattleEngine`。

如果 `LocalBattleGateway` 由前端实现，后端必须提供稳定的主线程回调工具和明确的调用流程。

## 11. 固定验收数据

后端需要提供一套可直接构造的固定战斗数据，至少覆盖：

### 初始状态

- 一名玩家：铁甲战士，80 HP，3 能量。
- 一名敌人：邪教徒，固定生命。
- 第 1 回合，玩家阶段。
- 5 张固定手牌。
- 一个明确的敌人意图。
- `revision = 0`。

### 固定手牌

至少包含：

- 1 张攻击牌。
- 1 张格挡牌。
- 1 张需要目标选择的牌。
- 1 张费用高于剩余能量的牌，用于测试错误反馈。

### 固定事件序列

至少包含：

1. `CARD_PLAYED`
2. `ENERGY_CHANGED`
3. `DAMAGE_DEALT` 或 `BLOCK_GAINED`
4. `ENEMY_INTENT_CHANGED`
5. `TURN_ENDED`
6. `BATTLE_FINISHED`

### 固定响应

至少提供：

- 正常出牌成功。
- 能量不足。
- 无效目标。
- 版本过期。
- 战斗胜利或失败。

样例应提供 C++ 构造函数或固定测试代码。若额外提供 JSON，也必须与 C++ DTO 字段完全一致。

## 12. 类型与命名统一要求

公共类型只能保留一份权威定义，前端、后端和联机不得各自复制。

必须完成以下映射：

- Core 内部类型与 DTO 的名称映射。
- 状态 `map<enum, int>` 与 `StatusDTO[]` 的转换。
- Core 事件与 `BattleEvent` 的转换。
- `nlohmann::json` 与公共 DTO 的转换。

推荐使用 DTO 作为跨模块边界，Core 可以保留内部类型，但必须提供明确转换函数。

## 13. 第 3 步验收标准

后端交付完成后，以下条件必须全部成立：

- [ ] 前端只包含公共头文件即可编译。
- [ ] 前端无需包含 `BattleEngine` 私有实现。
- [ ] `IBattleGateway` 与实际 Gateway 完全一致。
- [ ] `LocalBattleGateway` 能在 Cocos 主线程交付回调。
- [ ] 固定初始快照可以刷新战斗界面。
- [ ] 固定事件可以生成战斗日志和动画。
- [ ] 正常、失败、版本过期和终局响应可区分。
- [ ] 联机层无需自行计算战斗规则。
- [ ] 前后端不存在重复且不同步的数据结构。
- [ ] 后端单元测试可以独立运行。
- [ ] 提交中包含公共头文件和固定样例的构建说明。

## 14. 交付时需要附带的说明

后端提交或 PR 描述中请写明：

```text
1. 公共头文件目录
2. BattleEngine 初始化方式
3. 固定随机种子和固定牌组的设置方式
4. LocalBattleGateway 的回调线程策略
5. DTO 与 Core 内部类型的转换位置
6. 构建命令
7. 单元测试命令
8. 尚未支持或仍可能变化的字段
```

## 15. 最重要的一句话

后端本阶段不需要完成全部卡牌、遗物和冒险内容；必须优先完成
**公共头文件、IBattleGateway、LocalBattleGateway 和一局固定可运行样例**。

## 16. 战斗界面需要补充确认的数据

以下内容会影响正式战斗界面，现有接口文档尚未完全覆盖：

### 16.1 抽牌堆和弃牌堆查看

当前 `BattleSnapshotDTO` 只有 `drawCount` 和 `discardCount`。若界面需要点击牌堆
查看内容或顺序，需要后端明确提供：

- 自己可见的弃牌堆卡牌列表。
- 抽牌堆内容是否允许可见。
- 若允许查看顺序，必须明确是否打乱显示、是否泄露随机顺序。
- 牌堆列表的数据版本，避免查看时与当前 `revision` 不一致。

建议由后端提供只读查询 DTO 或 `requestPileView` 接口，不把牌堆顺序直接加入
每次战斗快照。

当前代码核对结果：

- `BattleEngine` 内部确实维护 `hand`、`draw`、`discard`、`exhaust`、`power`
  五组 `CardInstance`。
- `BattleEngine::snapshotFor()` 只向 `BattleSnapshot.selfHand` 暴露当前手牌；
  `PlayerView` 的牌堆字段只有 `drawCount`、`discardCount` 等数量。
- `NetworkBattleBackend::view()` 序列化给客户端的仍只有这些数量字段，没有
  `selfDraw`、`selfDiscard` 或等价牌面数组。
- `DRAW_CARDS` 事件的 `drawnCards` 只表示本次抽到的牌，不能还原当前完整抽牌堆。

因此问题不是 Core 没有内部牌堆代码，而是公共快照/网络 JSON 尚未暴露当前玩家可查看的
牌堆卡牌列表。前端已经复用 `CardGridPanel` 完成抽牌堆查看界面；后端补齐字段后即可直接
显示真实牌面，无需重写 UI。

### 16.2 拖出卡牌和弃牌语义

需要后端确认从手牌拖到非目标区域时属于：

- 取消出牌，不改变牌堆；或
- 主动弃置一张牌，属于修改战斗状态的命令。

如果属于主动弃置，必须提供正式命令、合法性校验和 `CARD_DISCARDED` 事件。
前端不能仅通过移动卡片自行修改权威牌堆。

### 16.3 药水

当前公共契约没有药水状态和药水操作。若实现药水栏，需要增加：

- 三个槽位的药水状态。
- 药水 ID、名称、图标和描述配置。
- 使用、丢弃和目标选择命令。
- 药水产生的战斗事件。
- 药水与能量、格挡、伤害和状态的事件顺序。

药水不是现有基础功能时必须实现的内容，可以先仅保留视觉占位。

### 16.4 遗物和状态图标

后端提供稳定 ID 即可，但还需要与前端统一：

- 遗物 ID、显示名称、图标资源键。
- 状态 ID、显示名称、图标资源键、层数。
- 敌人意图 ID、显示名称和关键数值。

前端不在 UI 代码中硬编码规则文本。

### 16.5 动画所需事件

以下表现依赖后端事件，不应由前端推算：

- `DAMAGE_DEALT`：伤害、格挡吸收、实际扣血。
- `BLOCK_GAINED` / `BLOCK_REMOVED`：格挡变化及前后值。
- `STATUS_APPLIED` / `STATUS_CHANGED`：状态层数变化。
- `ENERGY_CHANGED`：能量变化。
- `RELIC_TRIGGERED`：遗物高亮和计数。
- `ENEMY_INTENT_CHANGED`：意图刷新。
- `ENTITY_DIED` / `BATTLE_FINISHED`：死亡和终局表现。

### 16.6 多敌人

`BattleSnapshotDTO.enemies` 已支持数组。前端会使用数组布局多个敌人：

- 敌人 ID 必须稳定。
- `targetIds` 必须能明确指向具体敌人。
- 敌人死亡后不得作为合法目标。
- 多敌人意图必须逐实体提供。

## 17. 客户端 `abort()` 崩溃记录（待 Core / 后端核查）

### 17.1 现象

Debug 版 `CardGame.exe` 曾弹出 Microsoft Visual C++ Runtime Library 的
“Debug Error!”窗口，进程信息为：

```text
D:\2026\fans\tower\CardGame\build32-frontend\bin\CardGame\Debug\CardGame.exe
abort() has been called
```

弹窗出现后进程不会自动退出，需要人工选择“中止”。事件日志中曾记录同一
Debug 客户端的 APPCRASH `0xc0000005`，偏移 `0x005eed54`，但当前弹窗本身
没有提供 C++ 异常类型或调用栈。

Windows Application 日志中已记录到以下多次崩溃：

| 时间（Asia/Shanghai） | 出错模块 | 异常码 | 模块偏移 | 进程 ID | Report ID |
|---|---|---|---:|---|---|
| 2026-12-12 12:59:53 | `VCRUNTIME140D.dll` | `0xc0000005` | `0x00015785` | `0xD310` | `feac19ea-d938-405f-943c-2c962db62bae` |
| 2026-12-13 00:08:48 | `CardGame.exe` | `0xc0000005` | `0x005eed54` | `0x7690` | `e0f02410-7d22-4add-b5e1-d55947826463` |
| 2026-12-13 00:09:16 | `CardGame.exe` | `0xc0000005` | `0x005eed54` | `0x13E0` | `cc10948f-9a72-4db6-91ee-f469de5f1b20` |
| 2026-12-13 00:09:32 | `CardGame.exe` | `0xc0000005` | `0x005eed54` | `0x8FA0` | `31e5d214-dcd2-4c79-8294-b40e3e7b5bd3` |

其中后三次为同一可执行文件时间戳 `0x6b1d7176`、同一异常码和同一偏移，
说明它们很可能来自相同的确定性异常路径；第一次故障在
`VCRUNTIME140D.dll` 中，仍需结合对应 dump 和符号确认是否由同一根因触发。

该问题在一次旧版 `CardGame.exe` 仍可能驻留时再次启动 Debug 客户端后出现。
关闭全部残留进程后，从干净状态启动可以正常进入主菜单，当前标准输出没有
断言文本。

### 17.2 当前故障结论

| 项目 | 状态 |
|---|---|
| 异常码 | 已确认 |
| 重复崩溃偏移 | 已确认 |
| 可能触发条件 | 已初步确定 |
| 具体故障函数 | 未定位 |
| 具体故障线程 | 未定位 |
| 第一次异常调用栈 | 缺失 |
| 访问冲突与 `abort()` 的关联 | 未确认 |
| 根本原因 | 未确认 |
| 修复状态 | 尚未修复 |

这份日志已经足够作为最后一轮 `abort()` 专项维护的主要依据。

目前最缺少的是原始崩溃版本的 PDB 调试符号、崩溃转储文件和第一次异常调用栈。
本次仅进行了日志分析，没有修改代码，也没有执行新的编译或复现测试。后续不会
通过屏蔽 `abort()`、关闭 Debug 检查或无条件吞掉异常来掩盖真正的故障。

补充归属边界：

- 前端 `Classes/` 目录没有主动调用 `std::abort()` 或 `std::terminate()`。
- 弹窗中的 `abort()` 是 MSVC 运行库在未捕获异常、断言或运行时终止后的提示，
  不能仅凭弹窗判断具体抛错模块。
- Core、Network 和 Application 层存在大量抛出 `invalid_argument`、
  `logic_error`、`runtime_error` 等异常的路径。

### 17.3 请后端协助确认

1. 在 Debug 构建中复现并保存 `abort()` 前的第一次异常、调用栈和触发线程。
2. 检查应用层调用 Core / Network 的边界是否存在未捕获异常；对外应返回明确错误，
   不应让异常越过模块边界触发 `std::terminate()`。
3. 确认残留客户端或重复实例不会共享、覆盖或破坏网络会话、Core 状态和本地文件。
4. 修复后提供：
   - 触发条件；
   - 根因文件与函数；
   - 修复提交；
   - 连续正常启动、关闭后重开以及重复启动的验证结果。
