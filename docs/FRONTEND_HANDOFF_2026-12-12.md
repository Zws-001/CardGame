# 《杀戮尖塔2》联机版前端交接说明

更新时间：2026-12-12（GitHub main/core 合并后）  
工作目录：`D:\2026\fans\tower\CardGame`  
当前可执行文件：`build32-frontend\bin\CardGame\Debug\CardGame.exe`

## 1. 当前完成情况

### 1.1 启动与全屏

- 游戏启动后直接从主显示器创建全屏窗口，不再使用“先创建普通窗口、再切换全屏”的流程。
- 已修复首次启动只渲染半屏、第二次启动才正常的问题。
- 设计分辨率为 `1600x1000`，使用 `ResolutionPolicy::NO_BORDER`。

关键文件：

- `Classes/AppDelegate.cpp`

### 1.2 地图与节点

- 使用原作场景背景、羊皮纸地图和节点素材。
- 节点圆圈范围内均可点击，不再只响应图标中心。
- 战斗内打开地图采用场景栈：
  - 点击战斗 HUD 的地图入口后，地图叠加在当前战斗场景上。
  - 战斗场景暂停但不会销毁。
  - 地图左下角显示“返回战斗”。
  - 点击“返回战斗”会恢复原 HP、手牌、能量、回合和敌人状态。

关键文件：

- `Classes/ui/SceneNavigator.cpp`
- `Classes/ui/scenes/AdventureMapScene.cpp`
- `Classes/ui/scenes/BattleScene.cpp`

### 1.3 战斗页面

- 已移除覆盖角色和敌人的大型信息框。
- 玩家和敌人使用独立立绘、贴地阴影、紧凑血条和状态区。
- 双人联机时两名玩家左右/上下同权排列，不区分主次。
- 背景、场景纵深和画面暗角已调整。
- 手牌支持动态奇偶居中、弧形排列、悬停抬起、选中弹出和出牌后向中间收拢。

关键文件：

- `Classes/ui/scenes/BattleScene.cpp`
- `Classes/ui/widgets/PlayerDisplay.cpp`
- `Classes/ui/widgets/EnemyDisplay.cpp`
- `Classes/ui/widgets/HandView.cpp`
- `Classes/ui/widgets/BattleCardView.cpp`

### 1.4 顶部 HUD

当前布局：

- 左侧：角色头像、HP/最大 HP、金币。
- 金币后：药水栏。
- 中左：当前房间类型图标、楼梯图标、楼层数字。
- 中央：低层级的回合标题。
- 右侧同一水平线：地图、牌组、设置入口。
- 主栏下方独立遗物栏，从左侧按获得顺序排列。

当前数据来源：

| 元素 | 数据字段 |
| --- | --- |
| 角色头像 | `AdventureSession::characterId()` |
| HP | `CoopRunSession::players()[0].hp/maxHp` → `BattleScene::playerHp_` |
| 金币 | `CoopRunSession::players()[0].gold` |
| 药水 | `CoopRunSession::players()[0].potions` |
| 药水槽数 | `CoopRunSession::players()[0].potionCapacity` |
| 牌组数量 | `CoopRunSession::players()[0].deck.size()` |
| 遗物 | `CoopRunSession::players()[0].relics` |
| 当前房间类型 | `MultiplayerMapSession::currentNodeId()` → `MapNodeData::type` |
| 楼层 | `MapNodeData::row + 1` |
| 幕数 | `BattleHudData::act`，当前为第一幕 |

房间类型映射在：

- `Classes/ui/BattleRoomInfo.h`

支持的节点：

- 普通战斗：`map_monster`
- 精英：`map_elite`
- Boss：`map_chest_boss`
- 营火：`map_rest`
- 宝箱：`map_chest`
- 商店：`map_shop`
- 未知事件：`map_unknown`

顶部 HUD 当前实现：

- `Classes/ui/widgets/BattleHud.cpp`
- `Classes/ui/widgets/BattleHud.h`

### 1.5 敌人意图与状态

- 已取消意图的黑色矩形文本框。
- 意图使用原作图标悬浮在敌人头部上方。
- 多意图使用 `;` 分隔，可同时展示多个图标。
- 多段攻击显示单次伤害和攻击次数，例如 `3×2`。
- 支持攻击、防御、强化、削弱、召唤、治疗、特殊行动和其他行动。
- 状态图标支持中毒、虚弱、易伤、力量、人工制品、脆弱、敏捷。
- 状态图标显示层数，无状态时不生成占位。
- 状态和意图均支持悬停提示。

关键文件：

- `Classes/ui/widgets/EnemyDisplay.cpp`
- `Classes/ui/assets/AssetLibrary.cpp`

## 2. 重要坐标修复

手牌曾出现“左半部分无法悬停、右半部分和卡右侧空白可触发”的问题。

根因：

- `BattleCardView` 的各个绘图节点以 `(0, 0)` 为中心绘制。
- 卡牌节点曾设置锚点为 `(0.5, 0.5)`。
- 因此视觉卡牌相对节点命中坐标向左、向下偏移了约半张卡牌。

当前规则：

- `BattleCardView` 锚点为 `Vec2::ZERO`。
- 节点位置就是卡牌中心。
- 鼠标坐标使用 `EventMouse::getLocationInView()`。
- 命中框按卡牌旋转角做反向旋转后再判断。
- 命中框比整张卡牌略向内缩，避免透明边缘误触。

以后不要将 `BattleCardView` 改回 `(0.5, 0.5)`，除非同步改写全部绘图、点击、拖拽和悬停坐标。

## 3. 素材位置

正式运行素材：

- `Resources/asset-library/cards/`
- `Resources/asset-library/characters/`
- `Resources/asset-library/monsters/`
- `Resources/asset-library/relics/`
- `Resources/asset-library/map_nodes/`
- `Resources/asset-library/rest_site/`
- `Resources/asset-library/scenes/`
- `Resources/asset-library/ui/`

统筹路径：

- `Classes/ui/assets/AssetLibrary.cpp`
- `Classes/ui/assets/AssetLibrary.h`

素材目录说明：

- `docs/ASSET_AUDIT.md`
- `docs/assets/catalog.json`
- `docs/assets/*.csv`
- `docs/assets/preview.html`

部分 HUD/意图/状态素材由原作图集裁剪，提取脚本：

- `.asset-research/extract_hud_assets.py`

## 4. 数据接口

当前公共接口以以下文件为准：

- `docs/SpireAdventure_API_Modular.md`

如果前端需求与旧版接口文档冲突，以 `SpireAdventure_API_Modular.md` 的字段命名为准。

前端当前完全展示型数据结构仍用于演示：

- `Classes/ui/demo/DemoData.cpp`
- `Classes/ui/demo/CoopRunSession.cpp`
- `Classes/ui/demo/MultiplayerMapSession.cpp`

接入真实后端时优先替换这些数据来源，不要把新规则直接写进 UI 组件。

## 5. 构建与验证

构建目录：

```powershell
D:\2026\fans\tower\CardGame\build32-frontend
```

构建：

```powershell
cd "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
.\cmake.exe --build "D:\2026\fans\tower\CardGame\build32-frontend" --config Debug --parallel 4
```

测试：

```powershell
cd "D:\2026\fans\tower\CardGame\build32-frontend"
.\ctest.exe -C Debug --output-on-failure
```

当前测试：

- `UiStateMachineTest`
- `MultiplayerMapSessionTest`
- `CoopRunSessionTest`

最近一次结果为 3/3 通过。

## 6. 下一阶段任务：牌组、抽牌堆与弃牌堆重构

该任务尚未完成，参考图位于用户提供的五张实机截图中。

目标风格：

- 打开查看界面时，战斗背景压暗为近黑色。
- 顶部 HUD 和战斗底部仍隐约可见。
- 卡牌使用较大的原作卡框、费用徽章、名称横幅、类型条和独立描述区。
- 查看界面左侧使用大型返回箭头。
- 界面底部使用简短说明文字，不使用普通网页标题栏或白色矩形面板。

### 6.1 牌组查看

- 黑色半透明全屏遮罩。
- 卡牌网格通常每行 5 张，支持超过两行时滚动。
- 顶部提供排序条：
  - 获得顺序
  - 类型
  - 费用
  - 拼音顺序
- 底部左侧提供“查看升级”复选框。
- 左侧大型箭头返回战斗。
- 底部说明：“你在战斗中将会使用这里的所有卡牌。”
- 点击单张卡牌显示放大预览和详细说明。

建议实现：

- 新建 `DeckOverlay` 或扩展 `CardGridPanel` 为战斗专用暗色模式。
- 不要在本次重构中改变 `CardView` 的公共坐标/锚点行为，锻造页仍使用该组件。
- 可新增 `BattleCollectionCardView`，或给 `CardGridPanel` 增加 `Theme::BattleDark`。

### 6.2 抽牌堆查看

- 黑底遮罩。
- 卡牌按横向单排居中展示；数量较多时滚动或分页。
- 左侧大型返回箭头。
- 底部说明：
  - “每回合开始时会从这里抽牌。”
  - “（点击查看时卡牌会以稀有度排序）”
- 卡牌顺序必须来自抽牌堆真实数组，不能按当前手牌复制。

### 6.3 弃牌堆查看

- 视觉结构与抽牌堆一致。
- 空牌堆时显示原作风格的烟雾提示：“我的弃牌堆是空的。”
- 非空时展示弃牌堆实际内容。
- 左侧大型返回箭头。

### 6.4 底部牌堆指示

战斗底部：

- 左下角抽牌堆：原作红色卡背图标 + 数量。
- 右下角弃牌堆：原作蓝灰卡背图标 + 数量。
- 当前 `PileView` 的简化卡图叠层只是过渡实现，后续需要替换。

建议新增素材：

- 抽牌堆卡背
- 弃牌堆卡背
- 大型返回箭头
- 空牌堆烟雾/提示底板

## 7. 已知技术问题与注意事项

1. `PlayerPanel`、`TeammatePanel`、`EnemyPanel` 仍保留在工程里，但战斗页已改用 `PlayerDisplay` 和 `EnemyDisplay`。清理前先全局搜索引用。
2. `CardView` 被锻造页和旧牌堆网格共用，修改它的锚点、尺寸或内部坐标会同时影响其他页面。
3. 当前战斗手牌、抽牌堆数量、弃牌堆数量和敌人状态仍有演示逻辑，接入后端后需改为状态快照驱动。
4. 当前地图数据中虽然有精英、商店的 UI 映射，但现有演示路线尚未加入精英和商店节点。
5. 全屏窗口首次启动的 `createWithFullScreen` 方案必须保留；不要改回 `createWithRect` 后再调用 `setFullscreen()`。
6. 任何鼠标悬停节点都应使用 `getLocationInView()`，不要使用 `getLocation()` 做节点空间转换。

## 8. 推荐下一步顺序

1. 抽取抽牌堆、弃牌堆卡背和大型返回箭头素材。
2. 为战斗页实现统一黑底 `CardCollectionOverlay`。
3. 先接牌组查看和排序条。
4. 再接抽牌堆和弃牌堆真实数组。
5. 最后替换战斗左下/右下牌堆指示。
6. 完成 1280×720、全屏、单人和双人回归测试。

## 9. 后端合并后的接入状态

### 9.1 后端代码可用性

后端代码本身可以使用，不能把当前编译问题理解为“后端接口不可用”。

本次已从 GitHub 合并：

- `GameCore`
- `CardGameNetwork`
- `CardGameBattleBackend`
- `IBattleGateway`
- `LocalBattleGateway`
- `RemoteBattleGateway`
- 单机冒险 `AdventureController`
- 双人整章 `CooperativeAdventure`
- Core / Network / FrontendGateway / CooperativeAdventure 测试

前端应直接使用：

- `src/common/BattleContracts.h`
- `src/application/IBattleGateway.h`
- `src/application/LocalBattleGateway.h`
- `src/application/RemoteBattleGateway.h`
- `src/core/AdventureController.h`

### 9.2 当前环境阻塞

`vcpkg` 从 GitHub 拉取 registry 时出现：

```text
fatal: unable to access 'https://github.com/microsoft/vcpkg/':
Recv failure: Connection was reset
```

这个问题影响依赖安装，不影响后端源码或接口约定。

已采用的解决方式：

- `nlohmann/json.hpp` 放入 `third_party/nlohmann/json/json.hpp`
- Asio 1.32.0 头文件放入 `third_party/asio/include/`
- CMake 优先查找系统包；找不到时回退到 `third_party/`
- Network 仍依赖 Asio 和 nlohmann-json，相关目标和测试未被删除

结论：后端源码和公共接口不是阻塞项，不需要后端重新交付。当前阻塞来自本机依赖获取和前端接线；正式客户端已经能够链接后端库。

### 9.3 正式接入要求

- 单机从 `AdventureController::startAdventure()` 开始。
- 普通/精英/Boss 战通过 `createBattleConfig()` + `LocalBattleGateway`。
- `BattleScene` 不再用 `rebuildDemoHand()` 生成正式手牌。
- 每次更新必须使用快照刷新，不自行计算伤害、抽牌或敌人意图。
- 战斗结束后把 `BattleSummary` 交给 `AdventureController::completeBattle()`。
- 奖励牌进入 `masterDeck`，下一场 `createBattleConfig()` 会自动复制新牌组。
- 联机房间使用真实 `NetworkHost/NetworkClient`，不继续以 `roomMembers()` 模拟。
- 联机战斗统一通过 `RemoteBattleGateway`，只显示快照中的自己的手牌。
- 联机地图、奖励和等待状态以 `CHAPTER_STATE` 为准。

### 9.4 Network 长局请求缓存结论

当前实现仍是：

```cpp
static constexpr std::size_t MaxRequestsPerSession = 1024;
```

达到上限后返回：

```text
INVALID_PARAMETER
Session request limit reached
```

这不能满足长局要求，需要改为可淘汰缓存，例如：

- 已确认成功的旧 requestId 按会话 LRU 淘汰。
- 不可淘汰最近一次请求与当前战斗/章节 revision 附近的请求。
- 淘汰后重复旧 requestId 时，Core 仍必须通过 battleId、revision、chapter revision 拒绝重复结算。
- 测试覆盖：超过 1024 次操作后继续出牌；重发旧请求不重复扣费或发奖。

该缓存策略尚未实现，需作为 Network 后续任务完成。

### 9.5 本轮续接状态

- `CMakeLists.txt` 已同时保留 Cocos Win32 正式客户端入口与 Core、Network、BattleBackend、测试目标。
- 正式 `CardGame.exe` 已成功生成。
- 已为 Core、Network 和辅助测试目标显式指定 C++17，避免 Cocos 构建配置将测试重新降为标准 C++14。
- 工作区仍需保留现有未提交改动，不执行 reset、checkout 或覆盖性合并。

### 9.6 单机正式 Core 接入

新增：

- `Classes/ui/runtime/AdventureRuntime.h`
- `Classes/ui/runtime/AdventureRuntime.cpp`

该运行时统一持有：

- `AdventureController`
- 当前 Core 地图
- `LocalBattleGateway`
- 最近一次 `BattleSnapshot`
- 当前 Core revision

已接入的流程：

```text
选择角色
→ Core 地图
→ 选择战斗/精英/Boss 节点
→ LocalBattleGateway 出牌和结束回合
→ BattleSnapshot 刷新界面
→ 普通战斗奖励 / 精英遗物奖励
→ 返回 Core 地图
→ 下一场战斗继承新牌组
```

已接页面：

- `AdventureMapScene`：正式地图、可用节点、路线、金币、HP、遗物。
- `BattleScene`：正式手牌、费用、可打出状态、指定敌人、自身技能、结束回合、敌人意图和状态。
- `RewardScene`：普通战卡牌奖励和精英战遗物奖励。
- `RestSiteScene`：休息和锻造。
- `AdventureMapScene`：基础商店购买和离开商店。

角色 ID 映射：

| 房间/UI ID | Core ID |
| --- | --- |
| `ironclad` | `engineer` |
| `silent` | `pathfinder` |

Core 数据部署：

- 构建后自动复制 `data/cardgame.json` 到客户端 `Resources/data/`。
- `GameplayData` 依次从 `data/`、`Resources/data/`、`../data/` 查找数据文件。

实机冒烟已验证：

- 静默猎手正确映射为 Core 的 `pathfinder`。
- 正式地图可进入 Core 战斗。
- 两个敌人的地图遭遇正确载入。
- 指定敌人攻击会扣血、扣能量、增加弃牌堆数量。
- 自身技能第二次点击后由 Core 增加格挡。
- 结束回合后敌人行动，回合数、能量、抽牌和弃牌堆同步刷新。
- BattleSnapshot 返回后会替换等待提示，显示当前回合操作说明。
- 正式卡牌通过 `definitionId` 加载独立原作插画，不再回退为统一攻击图。
- 全体攻击牌可以从手牌直接拖到任意敌人后释放。
- 敌人死亡时播放爆裂、位移、缩放和淡出效果，动画结束后隐藏立绘、名称、血条与状态。
- 最后一名敌人死亡后会延迟 0.8 秒进入奖励页，保证死亡反馈完整播放。

卡牌逐项映射表：

- `docs/assets/core-card-art-mapping.csv`

### 9.7 当前后端缺口

`BattleSnapshot` 目前只提供抽牌堆和弃牌堆数量：

```cpp
handCount
drawCount
discardCount
exhaustCount
powerCount
```

没有提供抽牌堆、弃牌堆内部的 `CardInstance` 列表。因此正式模式下：

- 牌组查看可以使用 `AdventureSnapshot::masterDeck`。
- 抽牌堆和弃牌堆查看目前只显示数量，不能展示真实牌面与顺序。

需要 Core 后续在快照中增加自己的抽牌堆、弃牌堆和消耗堆卡牌列表，至少包括：

- `instanceId`
- `definitionId`
- 当前费用
- 是否升级

### 9.8 自动化测试现状

本轮构建后测试程序均可生成，但后端现有测试仍有三项失败：

1. `CooperativeAdventureTest` 在 25 秒内未结束。
2. `CoreNetworkFlowTest` 返回 `Chapter end turn failed`。
3. `CardGameCombatTests` 断言失败并调用 `abort()`，Windows 弹出 “Debug Error!”。

上述问题位于 Core/Network 测试和实现，不应通过前端演示数据绕过。

### 9.9 战斗交互与地图界面更新

- 手牌拖动时卡牌会实时跟随鼠标，不再等到松手后才发生明显位移。
- 无目标技能和能力牌向上拖出即可释放，仍保留双击和拖到角色身上的操作。
- 全体攻击牌可以拖到任意敌人释放，也可向上拖出释放。
- Core 的伤害、格挡、抽牌、中毒、虚弱、易伤、力量、敏捷、金属化、壁垒、毒雾、格挡翻倍和格挡伤害均已写入具体卡牌说明。

牌组、抽牌堆、弃牌堆和锻造统一使用 `CardGridPanel`：

- 半透明暗色全屏遮罩，保留战斗 HUD 轮廓。
- 每行 5 张大卡，按角色颜色使用原作式红色或绿色卡框。
- 左侧原作返回箭头、右侧滚动条、底部操作提示。
- 支持鼠标滚轮和按住拖动滚动。
- 锻造第一次点击显示当前/升级后效果，第二次点击确认。

Core 地图改为三张原作羊皮纸纵向拼接的长卷：

- 使用 `map_top_overgrowth.png`、`map_middle_overgrowth.png`、`map_bottom_overgrowth.png`。
- 节点间距增大，不再压缩在单个视口内。
- 支持鼠标滚轮和按住地图上下拖动。
- 使用虚线路线、原作节点图标和右侧图例。
- 不使用矩形绘制地图纸张或节点面板。

抽牌堆和弃牌堆界面已经具备卡牌网格外观，但 Core 快照目前仍只提供数量，
需要后端补充实际牌面、顺序和类型，才能显示真实卡牌内容。

### 9.10 UI 与原作逐项比对后的修正

- 地图路线由低对比灰色改为更深的褐色虚线，通往可进入节点时使用深红色。
- 图例不再裁切羊皮纸，改用原作 `ui_atlas_1` 中的完整 `map_legend` 素材。
- 顶部角色、HP、金币、药水槽、房间、楼层、遗物和功能入口由 `BattleHud`
  统一渲染，战斗和地图共用同一个组件。
- 地图外围直接使用原色 `overgrowth` 场景，不再叠加白色淡化；地图纸使用原作
  上、中、下三段背景原图。
- 牌组网格的卡牌尺寸增大为五列布局，卡框继续使用角色原始红/绿色。
- 正式卡牌说明全部通过 `CardPresentation` 生成，避免战斗、地图牌组、锻造页
  使用不同的效果描述。

逐卡对照仍存在客观差异：Core 卡名和部分数值是课程项目自定义内容，无法全部
找到同名同数值的《杀戮尖塔2》原卡。映射表继续以 `exact`、`effect`、
`mechanic`、`closest` 标注匹配级别，不把近似映射标成完全一致。

### 9.11 战斗反馈时序

- 伤害事件不会立即套用最终 BattleSnapshot。
- 每个伤害演出播放 `0.24` 秒后才扣除对应目标的 HP 和格挡。
- 伤害事件间隔为 `0.76` 秒，状态、格挡、治疗等其他事件间隔为 `0.46` 秒。
- 所有演出完成后才应用最终快照、刷新新手牌和恢复操作。
- 格挡蓝色覆盖仍位于原血条的空血区域，不额外在血条下方绘制第二条。
- 玩家与敌人的状态图标统一位于血条下方；玩家手牌数量位于状态图标下方。

### 9.12 胜利奖励流程

- 普通战斗和精英战斗不再自动把金币加入冒险状态。
- `AdventureController` 新增待领取金币、待领取药水、`claimGoldReward()` 和
  `claimPotionReward()`。
- 战斗胜利页第一层显示可逐项点击的金币、药水、卡牌奖励。
- 金币和药水只有点击后才进入真实冒险状态，未领取时会随“跳过”放弃。
- 点击卡牌奖励后进入三选一卡牌界面，显示原作卡面、名称、费用、类型和具体效果。
- 卡牌选择页保留顶部 HUD；可以直接跳过或返回搜刮列表。
- 精英奖励沿用同一流程，点击遗物奖励后进入遗物选择页。
- Core 快照新增 `potionIds`，战斗和地图 HUD 会同步显示已领取药水。

### 9.13 联机正式流程接入

联机入口已从演示状态切换为真实 TCP 会话：

- `MultiplayerScene` 创建或加入真实房间，默认端口为 `7777`。
- `RoomScene` 读取 `ROOM_STATE`，使用 `SELECT_CHARACTER_REQ` 和
  `READY_REQ`；只有房主在两名玩家都准备后可开始整章。
- `AdventureMapScene` 读取每人独享的 `CHAPTER_STATE`，房主通过
  `CHAPTER_SELECT_NODE_REQ` 推进共享路线。
- 战斗使用 `RemoteBattleGateway`，手牌、费用、玩家列表、敌人、
  意图和状态均来自后端战斗快照；队友只显示公开状态和手牌数。
- `RewardScene` 使用 `CHOOSE_CARD`、`CHOOSE_RELIC` 和 `SKIP_REWARD`。
- `RestSiteScene` 使用 `REST` 和 `UPGRADE_CARD`；锻造面板读取
  `CHAPTER_STATE.masterDeck`。当前后端没有 `MEND` 动作，因此没有伪造
  队友愈合入口。
- 战斗结束后等待 `BATTLE_END` 与后续 `CHAPTER_STATE`，再按
  `phase` 进入奖励、营火、地图或结算页，不再回到本地模拟联机。
- `COMMAND_RES`、`SYNC_RES` 和本地错误已转发给
  `RemoteBattleGateway`，避免请求回执和断线重同步被吞掉。

当前构建入口：

```text
D:\2026\fans\tower\CardGame\build32-frontend\bin\CardGame\Debug\CardGame.exe
```

本机界面冒烟已进入“房间 · 房主”页面。继续开始真实房间时，Windows
防火墙弹出了 `game Module` 的公共/专用网络访问授权提示；该提示属于
系统安全权限，前端没有自动处理。允许该程序访问后，才能在同一台机器
启动房主与加入者，或在两台设备上完成端到端联机验收。

尚未在正式联机流程中接入的页面：

- 商店：单机和联机已接入共享 `ShopScene`，读取 `ShopView/shopView`；
  支持商品槽、空槽、悬停说明、双方选择头像、撤回、跳过和离店。
- 宝箱和未知事件：当前 Core 的整章地图没有向这两个房间阶段推进；
  前后端补齐房间动作后再接入，不使用演示奖励替代。
- 联机战斗药水请求：Core 和 `RemoteBattleGateway` 已实现，但
  `NetworkClient`、`NetworkHost` 与 `HostCommandDispatcher` 尚未注册
  `USE_POTION_REQ` / `DISCARD_POTION_REQ`，真实 TCP 仍不可用。

本轮 `ctest` 仍记录到两个后端测试失败：

- `CooperativeAdventureTest`：在 `complete-battle` 故障注入点抛出未捕获
  `bad allocation`。
- `CoreNetworkFlowTest`：返回 `Chapter end turn failed`。

这两个失败均位于后端测试/实现，不应通过前端模拟数据绕过；前端正式
联机接线不依赖这两个失败用例作为通过条件，但整章两端验收需要后端先修复。

