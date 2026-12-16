# Silic2：Hollow Orbit 太空恐怖竞技场

宗旨：在异变空间中高速移动、主动瞄准，通过短场战斗获得改变打法的武器能力。

## Crystal 本地试玩

双击 **Silic2 Crystal.app**，默认进入 **ASCENSION**。准备页按 **1 / 2 / 3** 选连续射击、近身散射或蓄力穿透，按 **Enter** 开局。以蓝色晶柱为地标，避开橙环，穿过敌人掉落的碎片来补充能量。按 **F** 使用当前装备的特殊能力。奔跑中按 Ctrl 滑铲，回收范围更大。

第一轮地面裂开时，留意钻出地面的**裂脊**。骨架可以穿过，橙色晶浪会伤人。浪到脚边前按 **空格** 起跳，或从两段浪之间穿过去。也可以趁它还没发动，击碎裂口上方的橙色晶核。遇到分路的追逐者，试着先往一侧跑，等它切向前方再折返。[敌人行为和应对](docs/crystal-enemy-expansion.md)

看到可强化提示时按 **E**，战斗暂停。点击卡片或按 **1 / 2 / 3** 选一项，**R** 每局可重抽一次，**Esc** 暂存当前三张卡。强化只对本局有效。准备页按 **Tab** 可以切到原有的 **ENDLESS**。两种模式都以存活时间计成绩，每 45 秒提速，3 分钟进入持续增援阶段。

战斗中按 Esc 暂停或继续。暂停中按 M 结束本局并返回准备页，结算后也可按 M 返回。死亡一秒后，按 R 重试同一种子或按 N 换种子。准备页按 Esc 退出。成品把镜头设置和战局记录保存在 `~/Library/Application Support/Silic2/`，没有中途存档。

独立应用只含 Crystal。工程开发版的默认地图保持不变。打包命令、试玩路线和测量条件见 [Crystal 验收记录](docs/acceptance/crystal-rc.md)。

## 工程中的竞技场

工程默认入口是 36×36 的太空遗构竞技场，有一把主武器、追击者和蓄力炮台。
表现方向是受活体侵蚀的巨大遗构：黑暗空域、骨化障碍、中空生物与粗粝工业声景。
90 秒停止生成敌人，清场获胜；第 45 秒开始一次四秒视听异变。
这一样片验证移动、主动瞄准、威胁识别和短局节奏。

Crystal 竞技场是一片约 200 米宽的板岩空地。140 米高的中央晶柱旁，一只蓝色巨眼在冷色云雾中微微颤动。
Crystal 按存活时间计成绩。追逐者最多同时在场 10 只。从 1 分 30 秒起，猎犬、帷膜鳐和悬炉逐步接管敌潮，3 分钟后停止增援追逐者。ASCENSION 还会遇到孵化者和幼体、会锁定落点的锚点和俯冲的袭扰者。上一版巨构地图保留为
`res/maps/crystal_megastructure_arena.json`。范围见[森林方案](plan/forest-crystal-arena.md)，
敌人调参与试玩方法见[Crystal 敌人与构筑](docs/crystal-enemy-expansion.md)。Hollow Orbit 仍是默认入口。

Crystal 的初始造型沿用程序生成的 Crimson Carapace，能量槽、弹迹与开放镜框呈冰蓝色，
按住右键开镜。瞄具在上一版缩小后的基础上横向加宽 35%，高度和瞄点中心不变。在无尽 Crystal 中，蓝色瞄点开镜时带有细暗边，面向亮晶面也能看清。
第一人称视野带有鱼眼弯曲，开镜时画面边缘的弯曲逐渐减弱。
默认武器不依赖外部模型或贴图，详见[程序步枪记录](docs/procedural-crimson-rifle.md)。

当前美术改造见[太空恐怖验收记录](docs/cosmic-horror-acceptance.md)，
原样片测试与人类试玩待办见[验收记录](docs/sample-acceptance.md)，范围以
[样片计划](plan/two-minute-sample.md)为准，协作入口见[团队索引](docs/agent-team.md)。

## GitHub 资源规则

GitHub 只交付源码、地图 JSON、shader、生成脚本、资源清单、提示词和文字验收记录。
模型、材质贴图、音频、截图和视频留在本地；构建产物也不上传。第三方构建依赖保留。
历史验收文档中的图片链接及资源哈希对应本地完整版本，源码克隆不包含这些媒体文件。
已有远端历史不在本次交付中重写，因此历史提交仍可能包含早期资源。

新克隆仓库先在根目录生成原 Crystal 几何及音频，再构建、运行或测试：

```bash
python3 tools/environment/generate_crystal_combat.py
python3 tools/audio/generate.py
```

四张 AI 贴图不由脚本重建；需从本地资源备份补入 `res/texture/crystal_combat/`，
缺失时 Crystal 使用程序化材质回退。其他旧图引用的贴图也需自行补齐。
当前 Crystal 需要本地备份 `res/models/tripo/forest/crystal_spire/` 下的晶柱部件、碰撞体、材质与
`res/texture/forest_arena/crystal_slate_albedo.png` 板岩贴图。归档巨构地图还要相应的
`res/models/tripo/` 模型、贴图和碰撞资源。以上命令无法重建导入素材。恢复说明见
[森林资源记录](res/models/tripo/forest/README.md)和[布局生成器](res/models/forest_arena/README.md)。
默认程序步枪无需外部模型或贴图。
资源文件已加入 `.gitignore`，后续提交不要使用 `git add -f` 纳入它们。

## 构建与启动

需要 C++17 编译器、Make、GLFW 和 OpenGL 3.3。macOS 使用 Apple Clang，
GLFW 可通过 Homebrew 安装；Windows 保留 MinGW-w64 和仓库库文件配置；
Linux 需要 GLFW/OpenGL 开发库。当前运行验收针对 M2 Mac，其他平台待验证。

请在仓库根目录运行，确保相对资源路径正确：

```bash
make -f Makefile.map -j8
./silic2

make -f Makefile.map BUILD=release -j8
./silic2-release --seed 42

# 森林巨晶竞技场（需要本地素材包）
./silic2-release res/maps/starry_crystal_arena.json --seed 42

# 上一版 Crystal 巨构地图
./silic2-release res/maps/crystal_megastructure_arena.json --seed 42

# 太空恐怖竞技场（也是默认地图）
./silic2-release res/maps/hollow_orbit_arena.json --seed 42

# 显式加载旧地图
./silic2-release res/maps/test_room.json --seed 42

make -f Makefile.map BUILD=debug test
make -f Makefile.map BUILD=release test
```

Windows 可执行文件带 `.exe`。默认地图是 `res/maps/hollow_orbit_arena.json`，
默认 seed 为 42，VSync 开启。场景分辨率 640×400，HUD 在后处理之后按逻辑
窗口尺寸布局、在 Retina framebuffer 绘制。可用 `--width 800 --height 600`
调整启动尺寸，`--vsync off` 关闭垂直同步，`--help` 查看命令。

## 操作

| 操作 | 按键 |
| --- | --- |
| READY 开始 | Enter |
| Crystal 准备页切换模式 | Tab |
| ASCENSION 开局装备或强化三选一 | 1 / 2 / 3 或鼠标左键 |
| 消耗能量使用当前装备的特殊能力 | F |
| 有待选强化时停表选牌 | E，R 每局重抽一次，Esc 暂存 |
| 准备页换种子或结算解锁后换种子重开 | N |
| 移动 / 瞄准 | WASD / 鼠标 |
| 开火 | 按住左键 |
| 开镜 | 按住右键 |
| 鱼眼总开关（腰射和开镜） | V |
| 降低 / 提高腰射鱼眼强度 | `[` / `]`，每次 0.05 |
| 切换奔跑 | Shift |
| 蹲下 / 滑铲 | Ctrl |
| 地面翻滚（朝移动方向，单按向前） | C |
| 跳跃 | Space |
| 暂停 / 恢复 | Esc，失去焦点自动暂停 |
| Crystal 暂停或结算时返回准备页 | M |
| Crystal 准备页退出 | Esc |
| 死亡 / 胜利后同 seed 重开 | 等待一秒后按 R 或重新单击左键 |

在地面轻按 C 可在 0.32 秒内翻滚最多 5.4 米，两次起滚至少间隔 1 秒。单按 C 向前翻，配合 WASD 可选择方向。翻滚会保留起滚时的镜头倾角，鼠标仍可自由转向。收尾时按住移动键会直接以跑速沿该方向移动，在最后 0.10 秒内轻按空格可在翻滚结束时立即起跳。翻滚中仍可瞄准、射击和受伤。

鱼眼默认开启。腰射强度默认 `0.33`，可在 `0.00–1.50` 之间调整；开启时完全开镜的强度为 `0.08`。
游玩中或暂停时都可以调节，暂停页会显示当前数值。

开发版在项目根目录保存 `generalconfig.local.json`。独立应用把同名设置文件保存在上述 Application Support 目录。启动前可以编辑其中的 `fisheye` 分组。

```json
{
  "fisheye": { "enabled": true, "hipStrength": 0.33 }
}
```

以后可以把其他设置加在与 `fisheye` 同级的位置。使用鱼眼热键时，游戏会保留其他字段。
如果启动时只有旧版 `fisheye.local.json`，游戏会自动迁移已保存的数值。

READY 阅读时间不计入战斗；暂停冻结战斗与表现。按住开火不能跳过结算锁。
无尽 Crystal 已禁用开发用的 G 自由飞行开关。
本阶段没有副武器、拾取、奖励构筑或 Boss。

## 地图编辑器

独立编辑器源码已纳入 `tools/map_editor`，克隆本仓库后即可构建。它与游戏共享
地图读写和空间模块，支持旧地图、原生坡道、静态 OBJ 模型导入、变换/吸附/复制、
碰撞及导航显示。编辑后另存，再从游戏加载该 JSON。
本机原来的相邻 `silic2_map_editor/build/map_editor` 入口仍然保留。

```bash
cmake -S tools/map_editor -B tools/map_editor/build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build tools/map_editor/build -j4
./tools/map_editor/build/map_editor res/maps/starry_crystal_arena.json
./silic2-release /absolute/path/to/your-map.json --seed 42
```

编辑器构建与快捷键见[编辑器使用说明](tools/map_editor/README_CN.md)；
格式见[地图格式](docs/map-format.md)及[v3 空间合同](docs/crystal-spatial-contract.md)。
另存会重写相对资源路径，但不会复制模型；分享地图时需要同时携带依赖的 OBJ。

## 可复现工程验收

```bash
./silic2-release res/maps/starry_crystal_arena.json --acceptance spatial-combat --vsync off --output /tmp/silic2-crystal-combat
./silic2-release --acceptance screenshots --output /tmp/silic2-screens
./silic2-release --acceptance flow --output /tmp/silic2-flow
./silic2-release --acceptance restarts --output /tmp/silic2-restarts
./silic2-release --acceptance performance --vsync off --output /tmp/silic2-perf
./silic2-release --acceptance stress --vsync off --output /tmp/silic2-stress
```

这些入口使用明确标记的合成输入，用于实际 GL、音频、生命周期和性能检查，
不代表玩家的命中率、难度或学习体验。保持窗口聚焦；性能测量时避免其他 GPU
预览及编译。输出 JSONL 和帧耗时 CSV；普通局默认写入 `artifacts/runs`，验收
默认写入 `artifacts/acceptance/<模式>`。50 次全系统重开不能由单模块 reset 替代。
五人试玩和耳机听感需要实际观察，记录模板在验收文档中。

## 模块与资产

- `src/engine`：主循环、地图、碰撞、渲染基础及验收入口。
- `src/game`、`src/enemy`、`src/player`：导演、导航、敌弹、统计及原有玩家/武器。
- `src/hud`：原创批量 5×7 字体、HUD、菜单及结算。
- `src/environment`、`src/character`：程序化遗构、异常天体、骨化场景与角色武器表现。
- `src/audio`：24 声部混音，8 个关键提示保留声部，预加载和空间播放。
- `res/audio`、`tools/audio`：31 个原创 WAV 及离线生成器，运行时不需要 Python。

音频依赖固定 miniaudio 0.11.25，采用 MIT No Attribution 选项；原文与校验见
[依赖来源](third_party/miniaudio/PROVENANCE.md)。GLFW、GLM、GLAD、stb_image 的
说明随源码保留。旧截图在 `res/screenshot`。
