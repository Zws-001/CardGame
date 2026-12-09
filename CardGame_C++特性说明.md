# CardGame 的 C++ 特性与设计说明

适用版本为 CardGame Core map-0.9。项目通过 `CMakeLists.txt` 为 `GameCore` 声明 C++17 编译特性。以下均为当前源码中的实际用法。

## 1. STL 容器与迭代器

**使用场景**。战斗引擎用 `std::vector` 保存每位玩家的手牌、抽牌堆和弃牌堆。出牌时通过 `std::find_if` 按卡牌实例 ID 查找手牌。抽牌堆不足时，用移动迭代器把弃牌合入抽牌堆，再统一洗牌。

**为什么用**。牌堆长度随抽牌、弃牌和消耗变化，且牌序本身影响结算。向量保持顺序，可以从尾部取牌，并允许按迭代器定位并移除指定实例。按实例 ID 查找解决了同名卡牌多份时误打另一张的问题，移动迭代器则让合堆能移动卡牌对象。

**源码位置**。 `src/core/BattleEngine.h` 的玩家牌堆字段，`src/core/BattleEngine.cpp` 的 `applyPlayCard()` 和 `draw()`。

## 2. 类继承与虚函数多态

**使用场景**。房间基类 `AdventureRoom` 定义虚函数 `entryPhase()` 和 `onVictory()`，并提供虚析构。普通战斗、精英和最终战共享战斗入口，各自覆盖胜利后的阶段与金币收益。休息房和商人房实现各自的进入阶段。

**为什么用**。地图节点只保存房型和连接，冒险控制器拿到基类引用以后可以统一调用房间行为。普通战斗胜利进入卡牌奖励并获得 18 金币，精英胜利进入遗物奖励并获得 32 金币，最终战胜利进入通关状态。差异集中在相应的派生类，对外仍调用原有的选房和战斗结算接口。

**源码位置**。 `src/core/AdventureRoom.h`，`src/core/AdventureController.cpp` 的 `selectMapNode()` 和 `completeBattle()`。

## 3. 模板

**使用场景**。 `BattleReplay` 以战斗配置、出牌指令和结束回合指令的类型作为模板参数。 `verify()` 接收战斗引擎和计算状态摘要的可调用对象，逐步核对版本和状态。

**为什么用**。单机和双人战斗可以复用同一套记录与验证流程。复盘模块只需要引擎提供初始化、执行指令等操作，因此可以用真实战斗引擎重跑，也可以用替代引擎测试版本不符和状态分歧。

**源码位置**。 `src/core/replay/BattleReplay.h` 和 `src/demo.cpp` 的 `runBattle()`。

## 4. 异常处理与结算提交

**使用场景**。 `BattleEngine::initialize()` 用 `std::invalid_argument` 表达非法战斗配置。出牌和结束回合在状态副本上执行，通过 `transact()` 在成功后提交。它捕获结算中的标准异常并返回 `INTERNAL_ERROR`。

**为什么用**。输入拒绝和内部结算失败都需要保持状态一致。如果结算途中分配内存失败，当前权威状态、版本和随机数进度仍保持在上一条已成功的指令。测试用故障注入验证了出牌过程的多个失败点。

**源码位置**。 `src/core/BattleEngine.cpp` 的 `initialize()` 和 `transact()`，`tests/CombatTests.cpp` 的 `invalidConfigAndRollback()`。

## 5. C++17 类型安全联合体

**使用场景**。房主把战斗指令定义为 `std::variant<PlayCardCommand, EndTurnCommand>`，再通过 `std::visit` 注入已认证的玩家身份并分发指令。复盘也用 `std::variant` 区分出牌、结束回合和中止原因。

**为什么用**。两类指令的公共字段和专属字段不同。类型安全联合体让每条指令只携带所属类型的数据，房主仍可以用一个入口处理两类操作，编译器可以检查访问者是否涵盖所有类型。

**源码位置**。 `src/core/HostBattleSession.h`、`src/core/HostBattleSession.cpp` 和 `src/core/replay/BattleReplay.h`。
