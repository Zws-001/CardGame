# 前端接入试验版

公共入口是 `application/IBattleGateway.h`。它只依赖普通 C++ 数据结构，前端通过该接口提交出牌和结束回合，注册结果、更新和终局回调。公共结构从原 `BattleEngine.h` 抽出，Core 与前端共用同一份定义。

## 单机接线

1. 在 Cocos 主线程用 `makeFrontendBattleConfig()` 和玩家 ID 1 创建 `LocalBattleGateway`，按 `IBattleGateway` 使用。
2. 注册三个回调并调用 `requestSnapshot()`。在场景的主线程 `update()` 里调用 `LocalBattleGateway::pumpCallbacks()`，即可拿到初始版本 0 的快照。首次同步事件列表为空，初始事件样例可单独从 `makeFrontendBattleSample()` 取得。
3. 提交出牌或结束回合会立即返回请求 ID。下一次 pump 执行命令。成功命令依次提交结果、快照和事件，终局再提交总结。失败只返回结果。回调在 pump 的调用线程执行，网关会拒绝在非创建线程调用。
4. 场景退出前调用 `clearHandlers()`，同时停止该场景定期调用 pump。清理会取消尚未执行的命令与回调。若在结果回调中清理，同一请求后续的更新和终局回调也会取消。

## 固定样例与测试

固定样例使用种子 55、一名 80 HP、3 能量的玩家、五张固定手牌及一个原创训练敌人。测试不依赖试玩 JSON，由独立的 `FrontendGatewayTest` 验证版本、回执关联、失败、结束回合、终局和场景退出。项目完成依赖配置与编译后，可用 `ctest --test-dir build -C Debug -R FrontendGatewayTest --output-on-failure` 执行。

## 联机接线

- 创建 `RemoteBattleGateway`，提交函数转发给现有 `NetworkClient::submit()`。保留房间消息的既有处理器，把战斗消息也交给适配器的 `receive()`。网络回调可持有适配器的弱引用。
- 前端仍通过原 `IBattleGateway` 注册回调和提交动作。无参 `requestSnapshot()` 由适配器附上最后处理的版本与事件游标。
- 在 Cocos 主线程每帧调用 `RemoteBattleGateway::pumpCallbacks()`。离开场景时清理回调、停止转发并释放该场景持有的适配器。当前已用本机 TCP 测试，实际 Cocos 场景仍待接线。

训练样例与正式冒险数据独立。
