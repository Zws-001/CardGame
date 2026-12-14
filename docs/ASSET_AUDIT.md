# 《杀戮尖塔2》联机版素材盘点

## 1. 审计结论

本轮完成了素材来源、版本、分类、尺寸、格式和用途的盘点。44 项代表性原作素材
已放入 `Resources/asset-library/`，用于课程项目学习、研究和同学协作。

素材清单保留 `usageScope: COURSE_PROJECT`，记录其用于当前课程项目的学习与
交流。

## 2. 研究来源

| 来源 | 版本/位置 | 用途 | 来源类型 |
|---|---|---|---|
| 本机游戏 | `D:\steam\steamapps\common\Slay the Spire 2` | 原始 PCK、角色、怪物、卡牌、遗物、地图与营火素材核验 | Mega Crit 游戏素材 |
| 游戏版本 | `v0.111.1`，commit `cc1f9462` | 与当前安装版本对齐 | 当前课程参考版本 |
| 游戏 PCK | `SlayTheSpire2.pck`，1,990,739,928 bytes | 使用 GDRE Tools 只读提取并分析导入纹理 | 本机游戏资源 |
| Spire Codex 网站 | <https://spire-codex.com> | 分类、ID、中文名称、数据接口和 CDN 路径 | 社区参考索引 |
| Spire Codex 仓库 | <https://github.com/ptrlrd/spire-codex> | 素材目录、渲染流程和索引结构 | 代码为 PolyForm Noncommercial 1.0.0 |
| Spire Codex API | <https://spire-codex.com/api> | 在发布限额内读取名称、ID 和图像路径 | 社区数据接口 |

本项目保留 Spire Codex 和 Mega Crit 的来源信息，用于课程项目的素材追踪与署名。

## 3. v0.111.1 素材规模

Spire Codex 主线 `v0.111.1` 图像索引统计：

| 类别 | 数量 | 格式 | 备注 |
|---|---:|---|---|
| 卡牌渲染 | 1,176 | WebP | 含基础卡和升级卡 |
| 动画 | 1,387 | 动态 WebP | 角色、怪物、卡牌特效等 |
| 怪物渲染 | 127 | WebP | 含皮肤、状态和 Boss |
| 怪物皮肤 | 52 | WebP | 同骨架不同皮肤 |
| 角色渲染 | 10 | WebP | 战斗、选择和休息姿态 |
| 角色形态 | 5 | WebP | 特殊形态 |
| 遗物渲染 | 344 | WebP | 含同遗物变体 |
| 药水 | 66 | WebP | 图标 |
| 场景背景 | 26 | WebP | 战斗、主菜单、Boss 和区域背景 |
| 原始素材/图集 | 5,838 | WebP/图集 | UI、图标、特效和 Atlas |

数据接口另有 595 条基础卡牌定义、298 条遗物定义和 115 条怪物定义。定义数量少于
渲染数量，是因为同一实体可能包含升级图、皮肤、形态和本地化变体。

## 4. 代表性素材验证

共抽取并验证 44 项代表性的本机/ CDN 素材。完整记录见：

- [catalog.json](assets/catalog.json)
- [curated-assets.csv](assets/curated-assets.csv)
- [relics.csv](assets/relics.csv)
- [cards.csv](assets/cards.csv)
- [monsters.csv](assets/monsters.csv)
- [characters.csv](assets/characters.csv)
- [backgrounds.csv](assets/backgrounds.csv)

验证结果：

| 类型 | 尺寸 | 格式/透明通道 |
|---|---|---|
| 遗物 | 256×256 | WebP / RGBA |
| 营火选项 | 256×169 | WebP / RGBA |
| 角色战斗和休息姿态 | 512×512 | WebP / RGBA |
| 角色头像图标 | 88×88 | WebP / RGBA |
| 怪物 | 512×512 | WebP / RGBA |
| 完整卡牌 | 400×520 | WebP / RGBA |
| 地图节点 | 约 61×90 至 89×72 | WebP / RGBA |
| 场景背景 | 1920×1080 | WebP；部分 RGB、部分 RGBA |

## 5. 宝箱素材

优先验证了 16 个遗物：

- 锚 / Anchor
- 灯笼 / Lantern
- 赤牛 / Akabeko
- 小血瓶 / Blood Vial
- 准备背包 / Bag of Preparation
- 金刚杵 / Vajra
- 苦无 / Kunai
- 冰淇淋 / Ice Cream
- 干瘪之手 / Mummified Hand
- 奥利哈钢 / Orichalcum
- 会员卡 / Membership Card
- 摆动球 / Pendulum
- 蛇之戒指 / Ring of the Snake
- 手里剑 / Shuriken
- 精致折扇 / Ornamental Fan
- 异蛇头骨 / Snecko Skull

遗物图标均为透明背景 `256×256` WebP，适合宝箱遗物卡和遗物栏。

预览：`.asset-research/restricted-preview/previews/treasure-relic-preview.jpg`

## 6. 营火素材

已整理：

- 铁甲战士休息姿态。
- 静默猎手休息姿态。
- “休息”选项图标。
- “锻造”选项图标。
- “愈合”选项图标。
- 营火选项底板。

营火选项图标由本机 PCK 的压缩纹理中提取 WebP 负载，尺寸为 `256×169 RGBA`；
角色休息姿态为 `512×512 RGBA`。

预览：`.asset-research/restricted-preview/previews/rest-site-preview.jpg`

## 7. 地图节点素材

已整理与页面需求一一对应的节点：

| 页面类型 | Spire Codex 文件 | 验证尺寸 |
|---|---|---:|
| 普通战斗 | `map_monster.webp` | 66×68 |
| 精英战斗 | `map_elite.webp` | 89×70 |
| 商店 | `map_shop.webp` | 69×72 |
| 宝箱 | `map_chest.webp` | 84×59 |
| 营火 | `map_rest.webp` | 61×90 |
| 未知事件 | `map_unknown.webp` | 73×72 |
| Boss | `map_chest_boss.webp` | 84×71 |

另有 `map_node_background.webp`、未知节点变体、角色位置标记和地图标记可用于
后续状态层。

预览：`.asset-research/restricted-preview/previews/map-node-preview.jpg`

## 8. 分类目录

已建立可入库目录：

```text
Resources/asset-library/
├── relics/
├── characters/
├── monsters/
├── cards/
├── scenes/
├── map_nodes/
├── rest_site/
├── treasure/
└── ui/
```

这些目录当前包含用于课程内部协作的代表性原作图片及授权说明。

原始研究缓存位于：

```text
.asset-research/
```

该目录保存原始 PCK 提取、工具和缓存，已加入 `.gitignore`。这不影响
`Resources/asset-library/` 中给同学共享的成品素材。

### 8.1 Core 卡牌美术映射

项目正式战斗使用的 20 个 Core 卡牌定义已逐项映射到本机原作卡面插画，完整表位于：

- `docs/assets/core-card-art-mapping.csv`

加载规则：

- 正式战斗优先通过 `definitionId` 获取 `Resources/asset-library/cards/<id>.png`。
- 升级牌去掉末尾 `+` 后使用同一张基础插画。
- 演示牌仍可通过中文卡名映射到旧版代表性素材。

## 9. 统一加载方案

页面接入阶段只允许通过统一素材目录和加载组件访问图片，禁止在场景代码中直接
拼接临时路径。计划接口如下：

```cpp
enum class AssetCategory {
    Relic,
    Character,
    Monster,
    Card,
    Scene,
    MapNode,
    RestSite,
    Treasure,
    Ui,
};

struct AssetDescriptor {
    std::string assetId;
    AssetCategory category;
    std::string bundledPath;
    std::string usageScope;
};
```

加载组件应：

1. 只解析 `Resources/asset-library/` 下的正式素材。
2. 缺少素材时显示明确占位提示，不读取 `.asset-research/`。
3. 按逻辑 ID 获取图片，不在页面中写文件名。
4. 缓存 Cocos `Texture2D`，统一处理缩放、九宫格和透明背景。
5. 记录缺图日志和素材来源。

页面接入时统一使用 `usageScope: COURSE_PROJECT` 的素材。

## 10. 后续接入顺序

1. 实现统一图片加载组件。
2. 实现浏览/选择双模式的 `CardGridPanel`。
3. 接入营火素材和锻造选牌。
4. 接入宝箱遗物图标。
5. 接入地图节点和全屏布局。
6. 接入战斗顶部资源栏、角色、怪物和卡牌素材。

## 11. 素材预览

需要网络的可视化预览：

```text
.asset-research/restricted-preview/preview.html
```

联系表：

```text
.asset-research/restricted-preview/previews/
├── treasure-relic-preview.jpg
├── rest-site-preview.jpg
├── map-node-preview.jpg
├── character-preview.jpg
├── monster-preview.jpg
└── scene-preview.jpg
```

以上预览与当前课程素材库同步，用于页面接入前的视觉核对。
