# CardGame 调试记录 · 2026-12-13

基于 main 的 af3f6d5，独立目录构建，VS 2026、Win32、默认 Debug 迭代器检查。保留原始 core 分支。

## 回滚测试

原始 CombatBoundaries 和 CooperativeAdventureTest 都在全局分配故障注入期间进入 terminate。将运行库报错输出到标准错误后，两项均在约半秒内结束。此前超时可能包括等待运行库对话框的时间，未取得协作者机器上的原始调用栈。

两个测试曾替换整个进程的 operator new。MSVC 调试迭代器会让某些不允许异常逃逸的库操作也产生分配。修改后仅在专用测试库中对副本生成、出牌消耗、双方发货、结算和发布前等可控位置注入 bad_alloc。生产库不启用注入。Release 继续逐次模拟分配失败。没有在正式客户端屏蔽错误。

## 回合切换

CoreNetworkFlowTest 旧版依据当前玩家的回执和更新就切换到对方，另一端仍可能落后。增加双方快照版本同步、终局等待和失败时的玩家、回合、版本及错误码。DelayedTurnOffline 通过真实 HostCommandDispatcher 故意延迟来宾快照，先验证旧指令被判 STALE_STATE，再验证同步后正常进入第二回合。未开启监听，真实 TCP 原始失败的错误码仍需现场确认。

## 客户端

修正 BattleScene 牌组查看路径中的悬空引用。原表达式 runtime.adventure().masterDeck[index] 的所属快照会在语句结束时销毁。现在保留整个快照直到遍历结束。同步修正 core_demo 对已移除的手动领取金币接口的引用，继续验证自动入账数额。

本地启动、关闭重开、同时开启第二实例，共三个进程的窗口标题均为 Spire Adventure，均响应且正常退出，退出码 0。未执行双实例并发存档或联机操作。未复现启动 abort，无法将其归因于上述悬空引用。链接时仍有 LNK4098 运行库冲突警告。再次发生时应保留首次异常类型、线程及带符号调用栈。

## 验证

Debug 完整构建通过，13 项离线测试通过。Release 复验两项异常回滚测试通过。TCP 程序已编译，未执行。仅运行离线用例的命令如下。

~~~powershell
ctest --test-dir verify13 -C Debug -E 'NetworkFlowTest|TcpSessionLoopbackTest|AsioCheck' --timeout 25 --output-on-failure
~~~
