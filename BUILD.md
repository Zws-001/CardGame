# Windows Build

## Prerequisites

- Visual Studio 2026 with the C++ desktop workload
- CMake 3.20 or newer
- Cocos2d-x v4 at `D:/cocos/cocos2d-x-git`

Cocos2d-x v4 supplies 32-bit Windows libraries, so the project must be generated
for the `Win32` platform.

## Configure

```powershell
cmake -S . -B build32 -A Win32 `
  -DCOCOS2DX_ROOT_PATH=D:/cocos/cocos2d-x-git
```

## Build

```powershell
cmake --build build32 --config Debug --parallel
```

## Run

```powershell
.\build32\bin\CardGame\Debug\CardGame.exe
```

The current milestone opens a 1280x720 Cocos2d-x window with the project
skeleton scene.

## CMake Presets

- `windows-x86-frontend`: 只构建 Cocos2d-x 前端，不要求 networking dependencies.
- `windows-x86-debug`: 同时构建前端、联机库和网络测试，使用
  `tools/vcpkg` 的 `x86-windows` triplet。

前端独立验证：

```powershell
cmake --preset windows-x86-frontend
cmake --build --preset windows-x86-frontend
```

完整工程验证：

```powershell
cmake --preset windows-x86-debug
cmake --build --preset windows-x86-debug
```

## Frontend Demo

运行前端专用构建：

```powershell
.\build32-frontend\bin\CardGame\Debug\CardGame.exe
```

当前静态演示流程：

```text
主菜单
├── 单机冒险 -> 角色选择 -> 冒险地图
│   ├── 普通战斗 -> 演示普通胜利 -> 选牌 -> 地图
│   └── Boss 战斗 -> 演示 Boss 胜利 -> 结算
└── 联机合作 -> 创建/加入房间 -> 准备 -> 战斗
```

战斗页支持：

- 点击手牌高亮。
- 攻击牌点击敌人选择目标。
- 不可用卡牌显示 Toast。
- 结束回合显示等待队友状态。
- 战斗日志持续更新。

这些操作当前只演示 UI 状态，不执行真实战斗规则。
