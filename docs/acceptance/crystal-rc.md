# Silic2 · Crystal 本地试玩与验收

打开 **Silic2 Crystal.app** 可直接玩 [Crystal 竞技场](../../res/maps/starry_crystal_arena.json)。新玩法 **ASCENSION** 把三选一、移动回收和特殊能力放进无尽战斗。准备页按 **Tab** 可切换到 **ENDLESS**，保留五种敌人与原有操作。两种规则均以存活时间计分，3 分半只是观测点。原工程默认入口不变。

范围依据包括[晶场修订](../../plan/forest-crystal-arena.md)、[敌人与局内构筑](../crystal-enemy-expansion.md)、[操作与验收标准](../../plan/two-minute-sample.md)和本次用户对 Crystal 的修改。各轮对照见 [GAME_PROGRESS.md](../../GAME_PROGRESS.md)。

**RC10 · 0.1.10 · 候选版可试玩，待体验评审**　[本地应用](<../../artifacts/releases/Silic2-Crystal-RC10-arm64/Silic2 Crystal.app>) · [ZIP](../../artifacts/releases/Silic2-Crystal-RC10-arm64.zip) · [18 秒有声片段](../../artifacts/releases/Silic2-Crystal-RC10-arm64/Preview/Riftspine.mp4) · [同路线走位对照](../../artifacts/releases/Silic2-Crystal-RC10-arm64/Preview/trajectory.html) · [复测数据](crystal-rc/riftspine.json) · [文件清单](../../artifacts/releases/Silic2-Crystal-RC10-arm64/CHANGES.md)

## 第一次上手

在 Apple 芯片的 Mac 上双击应用。使用键鼠和立体声，不需要网络或开发工具。若想做无提示试玩，直接从游戏开始，跳过下方攻略。

默认种子 42。按 **1 / 2 / 3** 或点卡切换连射、散射、蓄力。第一局建议用 **1**，按 **Enter** 开始。准备页和选牌时都不计时。

| 时间 | 建议动作 | 留意这些反馈 |
| --- | --- | --- |
| 0:00–0:12 | 看向晶柱，先小幅横移，左键清掉正在切向侧面的追逐者，再回头看裂口。听见低鸣时观察骨兽从哪一侧破土。 | 地面的橙眼可以打碎。也可穿过蓝色尖端之间的缺口，或等 `SPACE  JUMP` 出现再按空格。骨兽的躯干可以穿过，危险在地面。 |
| 0:12–0:45 | WASD 移动，Shift 切换冲刺，右键开镜。持续绕圈，遇到拦截时反向跑。用 Ctrl 滑铲穿过掉落的晶片，按 F 看能量消耗与后退效果。 | 看左上角经验和时间。默认两次击杀或生存 18 秒就会有第一次强化。孵化者开口时连续打中核心三次可以阻止这次孵化。 |
| 首次可选 | 按 E 暂停选牌。Esc 暂存，稍后再按 E。每局能用 R 重抽一次，按数字或点卡选中。 | 观察卡面图标、稀有度、效果和代价。种子 42 用连射可选 Ricochet，看晶弹触壁后改向。想试风险牌，重抽后选 Redline，听到过热提示时松手。 |
| 0:45–1:30 | 观察四秒异变，保持横移。看到锚点的落点圈后再变向，轻按 C 翻滚，收尾可接空格起跳。 | 翻滚仍会受伤。留意侧后方袭扰者抬升时的声音，起势中两次直击可以打断。 |
| 1:30–2:15 | 看猎犬撑地的冲刺方向和鳐下方的箭头。对准悬炉开口处的亮囊连击。 | 悬炉裂缝逐一熄灭，第三次命中伴随碎裂声。未打断时离开三个橙色落点。 |
| 2:15–3:00 | 先跑外圈再向内切。空隙中补选手上的强化，路过晶片时观察 F 的冷却。 | 路线要随构筑变化。持有 Eclipse 时，进入外圈会提高伤害并关闭雷达，回内圈恢复。 |
| 3:00 起 | 看见 OVERRUN 后找空隙穿出，交替观察地面和头顶。 | 不再增援追逐者，其他敌人持续加入。没有自动结算。 |

阵亡后看最后一击、存活时间、实际损血、回收和强化次数。一秒后按 **R** 或松开左键再点，原种子和开局装备保留，局内成长清空。按 **N** 换种子重开。若第一局较短，按 **M** 回准备页，用 **2** 试贴近散射，或用 **3** 按住蓄力、配合 A / D 和 F 横移。两三局可组成一次 3–5 分钟的对照。

- 战斗中 Esc 暂停或恢复，切走窗口会暂停。暂停中按 M 结束本局并回准备页。准备页按 N 换种子、Esc 退出。
- 鱼眼默认开启。V 开关，`[` 和 `]` 每次调 0.05，默认腰射 0.33，完全开镜 0.08。修改后写到 `~/Library/Application Support/Silic2/generalconfig.local.json`。开发版在工程目录使用独立设置。
- 独立版记录在 `~/Library/Application Support/Silic2/runs/`。成绩写入 `runs.jsonl`，战斗事件写入 `combat-events.jsonl`，新模式的强化决策写入 `ascension-events.jsonl`，穿越和打断记在 `rift-events.jsonl`。无中途存档，没有上传。重启应用后局号可以重复，按本次启动的日志区间核对。

## 2026-12-17 · RC10 空间压迫与反制

只在默认 ASCENSION 引入[裂脊和分路行为](../crystal-enemy-expansion.md#ascension-的新威胁)。参考 [Devil Daggers 公开材料](../devil-daggers-pressure-research.md) 中异质威胁的搭配和空间提示。敌人模型、动作、位置计算和六个音效由本项目实现。ENDLESS 保留原战斗，Hollow Orbit 沿用原工程入口。下方 RC8 的数据只作为历史对照。

### 在哪里能感到变化

- **先向同一侧跑，再折返。** 追逐者有人跟进，有人去抢前面的路。孵化者会守掉落区，幼体错开进攻，猎犬切弯。固定种子 42，前 45 秒在半径约 40 米处持续绕圈，追逐者直追占比从 98.9% 变为 60.2%，孵化者从 100% 变为 19.3%，幼体从 100% 变为 56.0%。至少一只追逐者距玩家 12 米内且双方视线畅通的时间从 5.6 秒变为 8.2 秒。折返路线的追逐者直追占比从 98.5% 变为 72.3%。三条路线玩家坐标和 ENDLESS 敌人轨迹前后相同。俯视回放记录移动决策，不含射击、伤害结算、拾取与裂脊，定义见[采样说明](../../GAME_PROGRESS.md#rift-01-至-03--第一次分路与破土动作)。
- **向晶柱看第一道浪。** 相同开局输入下，4.50 秒锁线，5.60 秒破土，8.07 秒放浪，9.63 秒站定被击中 8 点。9.30 秒按空格可越过。另一条路线在 7.27 秒第 4 次击中晶核时取消放浪。两种反制晶浪伤害都是 0，三条路线均保留其他敌人的伤害。视频前后各 9 秒，是跳跃和打断两次独立输入的实机画面，声音取自对应的实时音频回调，事件轴逐条相同。均为程序操作。
- **后续尝试迎面靠近裂缝。** 预警比较跑动与波速，迎面时能在发射前提示，顺向时稍后再跳。独立替换测试输入驱动，紧急提示持续约 0.20 秒按一次空格，三局共 19 次，18 次从上方越过，1 次从侧边移出。另有一次在 88.57 秒从射程外折回浪尾，提示时间不足以让该脚本响应。此驱动没有打进包内。下表是成品自带的常规回放，不采用额外的起跳输入。

### 从解压后的应用复测

| seed 42，正常伤害 | 存活秒数 | 击杀 | 选牌 | 晶浪命中和实伤 | 最后一击 |
| --- | ---: | ---: | ---: | --- | --- |
| Needler | 207.667 | 250 | 6 | 6 次，72 点 | 锚点脉冲 |
| Scatter Cannon | 193.900 | 201 | 6 | 6 次，72 点 | 锚点脉冲 |
| Rail Lance | 189.233 | 185 | 6 | 7 次，80 点 | 鳐扫线 |

- 以上路线用脚本瞄准、移动和选牌。游戏没有 210 秒终点。准备页、三种装备、暂停失焦、选牌和重抽、死亡再开、换种、返回与退出等 ASCENSION 38 项、ENDLESS 30 项通过。另做 240 秒保护观察，场上最多 52 个活体，仅用于确认后期敌种和画面。Debug、Release 测试和 78 个音源的独立重建检查通过。
- Apple M2、16 GB、macOS 27.2.1、OpenGL 4.1 Metal。从 ZIP 解压的 arm64 应用在隔离 HOME 和空工作目录运行。132 个文件含 120 个运行资源、7 份许可与说明，与原应用逐文件相同。静态 GLFW，仅依赖系统动态库，最低系统声明为 macOS 15.5。本机临时签名，未公证，其他机器未测。ZIP 共 11,652,337 字节，SHA-256 为 `53be8de0b295612d72778046fabc74098ae1554335ea338b3010b9f99b58247e`。
- 按本轮适量测试要求，保留 50 次完整重开和一次 30 秒压力场景。重开无残留，预热后末次比首次常驻内存多 160 KiB。隐藏窗口 1280×720，Retina 2560×1440，内部 640×400，关闭垂直同步。18 只追逐者、3 只哨兵、32 枚敌弹和 2,000 个环境粒子，20,104 帧，中位 1.43 ms，P95 2.08 ms，P99 2.55 ms，最大 42.68 ms。没有超过 50 ms 的帧。未重跑旧方案的三局长计时，不推算前台帧率。
- 三条开局均实录并回听了数字混音。破土左、下潜右，击碎晶核后无放浪和低鸣，音频记录无丢事件、截断或削波。五人操作、实体耳机和可读性待[现场评审](#真人评审记录)。刻意聚集 12 只猎犬时，晶柱侧面曾短时排队，约 4.27 秒后自行解除。当前优先判断晶浪会不会压过其他威胁，以及折返能否被玩家主动用来甩开截击者。

## 2026-12-15 · RC8 历史记录

**Silic2-Crystal-RC8-arm64** · 0.1.8 · 本地[应用](<../../artifacts/releases/Silic2-Crystal-RC8-arm64/Silic2 Crystal.app>) · [ZIP](../../artifacts/releases/Silic2-Crystal-RC8-arm64.zip) · [画面与原声](../../artifacts/releases/Silic2-Crystal-RC8-arm64/Preview/README.md) · [改动索引](../../artifacts/releases/Silic2-Crystal-RC8-arm64/CHANGES.md) · [校验清单](crystal-rc/build.json)

构建和复测均在 Apple M2 MacBook Air、16 GB、macOS 27.2.1、OpenGL 4.1 Metal 上进行。Apple Clang 17，SDK 15.5。应用声明最低 macOS 15.5，仅实测上述设备。静态链接 GLFW，动态依赖只取自系统，包含 7 份许可及说明。共 126 个文件，含 114 个运行资源，只有一张 Crystal 地图。ZIP 10,952,111 字节，解压后双击即可启动。仅本机临时签名，未公证，未测试跨机分发。

| 校验对象 | SHA-256 |
| --- | --- |
| ZIP | `38ad11049f7a16315f2af98fdbc109f6ec764d2ea5ec27637fab9ce62ac56cea` |
| 应用内相对路径与文件摘要 | `a2198df1878c5b4453ffbbc9c20bd7c34bfb07030eeddcdc0b6250cdd6a63091` |
| Contents/MacOS/Silic2 | `9cc288835d4db60c8a44e063825e54d3fb85039c8065c1c3db5d53d69ab56a90` |
| 编译输入与静态库 | `c623979288b9c02a259171f9a13eca5a8187648560c095c03ea1f83d48bf33d5` |

### 普通窗口与实际输入

用独立的空用户目录启动应用，未传验收参数。以下过程由桌面自动化操作键盘和鼠标，未作为真人反馈。详见[操作记录](../../artifacts/acceptance/rc/participant-dryrun-8/session.json)。

- 准备页三张卡均能点击，间隙不误选。第一局选散射，行进 59.04 米，发射 9 次，使用 1 次 F。18.002 秒获得首抽，未领取。27.027 秒被猎犬冲刺击倒。幼体咬击 40、近身接触 12.321、猎犬冲刺 47.679，合计损血 100。
- 按 R 重试保留种子 42 和散射。19.891 秒按 E、R、Esc，三次事件战斗时间相同。20.030 秒再打开，保留重抽的三张卡。长按第一张只选中一次 Eclipse，回到战斗没有误射。失焦后第一次点击可被用来激活窗口，选牌需在窗口获焦后进行。
- 经暂停和 M 返回，Tab 切换至 ENDLESS。再切回、按 N 换种子后开局，血量 100、强化 0/6。退出后重新打开，种子重置为 42，鱼眼保留上次设置 0.38。用方括号和 V 调回开启、0.33，再退出核对存盘。旧版 RC3 通过系统按名称启动时，在原本没有存档的默认位置生成过测试记录，已完整移至[隔离目录](../../artifacts/acceptance/rc/desktop-launchservices/Silic2/)，没有合并进试玩数据。

### 能改变路线的强化

[成品事件与触发样例](crystal-rc/ascension.json) · [调参与操作对照](crystal-rc/balance.json) · [装备、强化与预警](../crystal-enemy-expansion.md)

以下为成品 30 Hz 合成操作，正常 100 HP。三类装备在表内路线都选满六次。每组的两种偏好在第一次选择前使用同样的动作。此后角色会根据战局移动。表中 210 秒表示到达采样终点时仍存活，游戏没有强制终局。损血按实际扣除累计，可因治疗超过 100。

| 种子 42 | 秒 | 击杀 | 损血 / 恢复 | 回收 | F 次数 | 结果 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 连射，输出优先 | 210 | 251 | 77 / 0 | 155 | 25 | 存活 |
| 连射，机动与回收 | 210 | 246 | 43 / 42 | 172 | 29 | 存活 |
| 散射，输出优先 | 210 | 259 | 95.333 / 0 | 190 | 34 | 存活 |
| 散射，机动与回收 | 210 | 247 | 209 / 174 | 251 | 43 | 存活 |
| 蓄力，输出优先 | 204.033 | 223 | 100 / 0 | 153 | 35 | 扫线击倒 |
| 蓄力，机动与回收 | 210 | 230 | 88 / 48 | 157 | 35 | 存活 |

换成种子 867，输出优先的连射、散射、蓄力分别存活至 210、188.067、195.400 秒。散射死于悬炉齐射，蓄力死于扫线。另做两条 240 秒保护观察路线，采集所有威胁的动作，核对七类独立起势的时间、释放和中断。保护路线不参与存活比较。

**判断**　瞄准能跟上时，连射最稳定。回收使散射在高接触压力下仍有生存机会。蓄力的单次伤害高，错失出手机会会积累近身压力。可以在第二次有机会叠 Heavy Chamber 时，试试换另一张牌。八对同手牌、把转速限制在每秒 240°、加入 150 ms 反应延迟和瞄准抖动的蓄力路线中，六对换牌后活得更久，中位差约 24 秒。样本只覆盖该次决策。

**限制**　以上操作仍能找出视野外的敌人。另用相同 64 个种子、三种装备和两种偏好完成 384 局正常伤害 CPU 模拟。连射在精准追踪下全部撑到 210 秒。另做的 320 次反应和选择测试中，带上述转向限制的 48 局输出优先样本都在 12 秒内首抽，38 局达到 135 秒，15 局达到 180 秒，只有一局到 210 秒。不能据此推算玩家难度或偏好。试玩时重点观察第一次按 E、45 秒后转向、135 秒后是否还有机会主动打断。

### 原版无尽与后期压力

[ENDLESS 战斗数据](crystal-rc/combat.json) · [压力样本](crystal-rc/pressure.json) · [长局轨迹与检测方法](../../artifacts/acceptance/ascension/pressure4/README.md)

从准备页按 Tab 进入。下列六局按正常伤害结算。每格依次为存活秒数、击杀、打断悬炉次数、最后一击。

| 路线 | 种子 42 | 种子 867 |
| --- | --- | --- |
| 中心绕行 | 208.800 / 186 / 9 / 扫线 | 202.700 / 175 / 9 / 扫线 |
| 外圈冲刺 | 221.267 / 204 / 5 / 悬炉 | 214.967 / 195 / 4 / 扫线 |
| 开镜追踪 | 199.767 / 165 / 24 / 扫线 | 197.400 / 165 / 20 / 扫线 |

开镜路线打断较多，仍被扫线淘汰。看到地面箭头后要及时停止追踪、改变路线。另用保护观察检查 3 分钟停止增援追逐者后的强度。种子 42 在 210 秒时有 37 名，24 米内 23 名，覆盖八个方向。11 组图形路径与各自 CPU 复演的峰值、210 秒近身数量和方向分布全部一致。CPU 观察的 135 个种子峰值 35–41，中位 38。种子 42 与 18446744073709551615 各跑 720 秒，43,200 帧未见碰撞、生成或时序错误。

早期两条轨迹中，帷膜鳐在晶柱旁受阻超过 8 秒。让它在一次完整尝试后择路退离，原位置回测约 1.9 秒移出 1 米。新长局仍有最长 4.233 秒的受阻，按回放镜头重建时连续能看到的受阻最长 0.3 秒，随后恢复。悬炉会在等待攻击条件时停留，实测最长 4.5 秒。CPU 投影未涵盖透明混合，更换视角可能看到更久的停留。

### 画面与操作

- [35 组窗口与应用流程](crystal-rc/cases.json)保存了 521 张显示帧。在 1280×720、1260×540、800×600、640×480、540×720、320×320 六个尺寸检查准备、战斗、选牌、暂停、结算和重试。窄窗的三张卡改为竖排，最小尺寸阅读吃力，推荐使用默认窗口。战斗路线另用 960×600 回放。游戏 HUD 在鱼眼处理之后绘制。晶面上的准星使用暗色轮廓，地面箭头和橙圈区分扫线与落点。
- 本机从新测试配置启动至准备画面写盘，ASCENSION 约 660 ms、ENDLESS 约 685 ms。此值含启动、加载、GPU 读回及写盘，只有各一次样本。ASCENSION 种子 42 和 867 分别通过 38 和 34 项流程检查。另核对 Redline 过热、准备页退出，以及 ENDLESS 的 30 项流程、17 项开镜、5 项侧倾与 10 项通用状态检查。部分通用流程注入死亡，只用于验证状态切换。
- [地面与边界](../../artifacts/acceptance/rc/geometry8/traversal.log)在 30、60、144 Hz 和不规则步长合计 463,858 步。每套检查 48 个方向、4 种动作、两类障碍和两圈冲刺。编辑器 7 项测试通过。
- 实时移动路线开启音频，走完三圈，1,036.753 米，207.351 秒。192 次击杀，损血 100，最后一击为扫线。实际检查了 44 与 49 秒的[异变对照及结算图](../../artifacts/acceptance/ascension/review/rc8-spatial.jpg)。成品画面另校验三套第一人称形态、孵化者橙缝、侧翼姿态、晶柱多层透明与滑铲回收。独立工具完成 100 次开镜对齐和 72 组对比检查。
- 仅开发工程包含其他地图。Hollow Orbit 只作兼容对照。实际时钟下准备页相同，三张动态画面捕获时刻有别。在隔离的源码副本中固定相同时钟，运行 3.717 秒，四张截图与接手版本[逐字节一致](../../artifacts/acceptance/rc/geometry8/frame-clock/summary.json)，结算字段未变。

### 声音与定位

[ASCENSION 六次录音](crystal-rc/ascension-audio.json) · [ENDLESS 三次录音](crystal-rc/audio.json) · [实机片段索引](../../artifacts/releases/Silic2-Crystal-RC8-arm64/Preview/README.md)

72 个音源在隔离目录重新合成，与包内 PCM 和清单哈希逐一相符。以下为正式音频设备回调，48 kHz 立体声，采样点在系统音量之前。按事件编号和顺序核对，合并音、次要声音因优先级中止、暂停引起的静音单独处理。九次记录没有截断或事件溢出。

| 路线 | 秒 | 峰值（满幅为 1） | 核对内容 |
| --- | ---: | ---: | --- |
| ENDLESS 状态切换 | 5.00 | 0.217 | 暂停、恢复、重置、死亡 |
| ENDLESS 实际受伤流程 | 56.95 | 0.413 | 三次死亡、重开、翻滚、4 段静音 |
| ENDLESS 开镜 | 199.82 | 0.484 | 93 次威胁声与具体敌人相符 |
| ASCENSION 选牌 | 81.12 | 0.438 | 107 次敌人声、重抽静音、Redline 从预警到自伤间隔 0.70 秒 |
| 连射 | 212.05 | 0.533 | 167 次敌人声，外圈声层进出 3 次 |
| 散射 | 212.05 | 0.511 | 217 次敌人声，34 次主动能力 |
| 蓄力 | 206.07 | 0.492 | 164 次敌人声，205 次蓄力与发射 |
| 种子 4 连射 | 212.05 | 0.524 | 176 次敌人声，含抬升后被打断的袭扰者 |
| 种子 80 散射 | 203.65 | 0.567 | 321 次敌人声，两次低血量末发 |

六次 ASCENSION 的 1,152 个敌人提示都与事件一致。高频连射有合并，17 个次要效果让出声部，未抢占攻击预警。举例来说，散射路线录音 197.28 秒左侧袭扰者开始抬升，198.11 秒俯冲。种子 4 的翼声在 205.28 秒出现，约 0.13 秒后被打断，没有俯冲声。两段均可在预览中试听。

抽听时，靠近脉冲、齐射重音、散射蓄力和悬炉打断有区别。动作密集时更难从叠音中拣出猎犬和袭扰者的起势。软件复核还发现，急转时不能把记录在声音入队时的 `initial_pan` 直接当成扬声器的方位。按当前帧的听者方向独立复演，蓄力路线的八对锚点起势和落点与[左右声道输出](../../artifacts/acceptance/ascension/pan8/README.md)一致。未拔掉物理设备，实体耳机的方位和掩蔽感另行评审。

### 运行稳定性与帧时间

[ENDLESS 的已完成部分](crystal-rc/engineering.json)包含 150 次整局重开和 30 秒压力检查。锁屏时前台记录超时，没有完整计时局。未完成的长局测量不计为通过。早期构建的性能数据只作历史对照。

## RC10 快速复测

从工程根目录执行。下方复用与成品相同的隔离入口，`--offscreen-benchmark` 仅用于 50 次重开和 30 秒压力场景。无需外部音源或开发版可执行文件。

```sh
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
p=artifacts/releases/Silic2-Crystal-RC10-arm64
out=$(mktemp -d artifacts/acceptance/rift-check.XXXXXX)
ditto -x -k "$p.zip" "$out/standalone"
app="$out/standalone/Silic2 Crystal.app"
python3 -B tools/release/package_macos.py --verify "$app"
python3 -B tools/acceptance/run_local.py "$app" "$out/main" ascension-wake ascension-jump ascension-break ascension-flow ascension-needler ascension-scatter ascension-rail ascension-horde rc-flow
python3 -B tools/acceptance/check_riftspine.py "$app" "$out/main"
python3 -B tools/acceptance/check_ascension.py "$app" "$out/main"
python3 -B tools/acceptance/run_local.py "$app" "$out/audio" mix-jump mix-break mix-wake
python3 -B tools/acceptance/run_local.py "$app" "$out/bench" ascension-restarts ascension-stress --restart-cycles 50 --offscreen-benchmark
```

`ascension-wake`、`ascension-jump` 和 `ascension-break` 各走相同种子开局 13 秒，在自然伤害下只改变起跳或对准晶眼的输入。增加 `SILIC2_RIFT_BURST=1` 环境变量可录出第 4–13 秒的 270 帧，单条路线约占 2.8 GiB。录音另跑对应的 `mix-*`。完整本地复测记录在 `artifacts/acceptance/rift10/`。其中 `paths9/paths.csv` 与 `paths10/paths.csv` 是[路线驱动](../../tools/acceptance/pressure_routes.cpp)在两个版本上的输出。生成交互页可运行以下命令。

```sh
d=artifacts/acceptance/rift10
python3 -B "$d/compare.py" "$d/paths9/paths.csv" "$d/paths10/paths.csv" "$out/trajectory.html"
```

## 复测方法

以下是从源文件构建及可选的完整历史矩阵。实际执行的 RC10 范围见上方。

从工程根目录操作。macOS 开发机需要 C++17、Command Line Tools、Python 3、GLFW 和本地原始素材备份。静态库默认在 `/opt/homebrew/opt/glfw`，可用 `GLFW_PREFIX` 指定。音源可以用 `python3 -B tools/audio/generate.py` 从本地合成器重建。晶柱部件、碰撞体、贴图与板岩地面须从本地备份恢复，见 [README_CN](../../README_CN.md) 和[素材来源](../../tools/release/credits.md)。

```sh
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
make -f Makefile.map BUILD=debug -j4 all test
make -f Makefile.map BUILD=release -j4 all test ads-check procedural-rifle-check player-aura-check crystal-creature-check forest-translucency-check forest-probe forest-render-probe ads-weapon-check
python3 -B tools/audio/verify_assets.py
python3 -B tools/release/package_macos.py --audit-assets
./silic2-release res/maps/starry_crystal_arena.json --seed 42
```

关闭游戏后运行下面的独立导出。选择未使用的构建号以保留旧包。导出使用新的对象目录，静态链接 GLFW，生成本地图标和临时签名。验包核对架构、系统依赖、签名、大小写、资源清单与内容哈希。临时签名用于本机评审，未公证，未做商店或异机分发。

```sh
revision=100
python3 -B tools/release/package_macos.py --revision "$revision"
app="artifacts/releases/Silic2-Crystal-RC${revision}-arm64/Silic2 Crystal.app"
python3 -B tools/release/package_macos.py --verify "$app"
mkdir -p artifacts/acceptance
out=$(mktemp -d artifacts/acceptance/crystal-check.XXXXXX)
zip="artifacts/releases/Silic2-Crystal-RC${revision}-arm64.zip"
ditto -c -k --keepParent --norsrc "$app" "$zip"
ditto -x -k "$zip" "$out/unpacked"
copy="$out/unpacked/Silic2 Crystal.app"
python3 -B tools/release/package_macos.py --verify "$copy" > "$out/unpacked.json"
python3 -B tools/acceptance/run_local.py "$copy" "$out/rift" ascension-wake ascension-jump ascension-break
python3 -B tools/acceptance/check_riftspine.py "$copy" "$out/rift"
python3 -B tools/acceptance/run_local.py "$app" "$out/main" ascension-flow ascension-needler ascension-scatter ascension-rail ascension-horde alternate-needler alternate-scatter alternate-rail ascension-minimum ascension-compact ascension-small ascension-wide ascension-portrait
python3 -B tools/acceptance/run_local.py "$copy" "$out/repeat" ascension-flow ascension-needler ascension-scatter ascension-rail ascension-horde
python3 -B tools/acceptance/check_ascension.py "$app" "$out/main" --repeat "$out/repeat" --layouts --compare
python3 -B tools/acceptance/run_local.py "$app" "$out/main" rc-flow rifle-ads camera-lean flow crystal small-crystal minimum portrait compact wide crystal-center crystal-outer crystal-ads crystal-horde spatial-combat mix journey mix-crystal
python3 -B tools/acceptance/run_local.py "$copy" "$out/repeat" crystal-center crystal-outer crystal-ads crystal-horde rc-flow
python3 -B tools/acceptance/check_crystal.py "$app" "$out/main" --repeat "$out/repeat" --audio
python3 -B tools/acceptance/run_local.py "$app" "$out/seed867" crystal-center crystal-outer crystal-ads crystal-horde --seed 867
python3 -B tools/acceptance/check_crystal.py "$app" "$out/seed867" --seed 867 --routes-only
python3 -B tools/acceptance/run_local.py "$app" "$out/seed867" ascension-flow ascension-needler ascension-scatter ascension-rail ascension-horde --seed 867
python3 -B tools/acceptance/check_ascension.py "$app" "$out/seed867" --seed 867
for seed in 0 1 2 3 7 10 16 20261215 18446744073709551615; do
    python3 -B tools/acceptance/run_local.py "$app" "$out/edge-$seed" crystal-horde --seed "$seed" || break
done
python3 -B tools/audio/check_capture.py "$out/main/mix/mix.wav" --device --expect crystal_ambience crystal_player_shot pause resume reset player_death
python3 -B tools/audio/check_capture.py "$out/main/journey/mix.wav" --device --expect roll ui_confirm ui_select pause resume player_death
python3 -B tools/audio/check_capture.py "$out/main/mix-crystal/mix.wav" --device --expect crystal_ambience crystal_player_shot crystal_ray_fold ray_sweep crystal_hound_brace hound_dash censer_open censer_break censer_burst transform player_death --clips "$out/listen"
python3 -B tools/acceptance/run_local.py "$app" "$out/main" mix-offers mix-needler mix-scatter mix-rail
for name in mix-offers mix-needler mix-scatter mix-rail; do
    python3 -B tools/acceptance/check_ascension_mix.py "$app" "$out/main/$name" --clips "$out/main/$name/excerpts" || break
done
python3 -B tools/acceptance/run_local.py "$app" "$out/more" mix-alternate-needler --seed 4
python3 -B tools/acceptance/check_ascension_mix.py "$app" "$out/more/mix-alternate-needler" --seed 4
python3 -B tools/acceptance/run_local.py "$app" "$out/more" mix-alternate-scatter --seed 80
python3 -B tools/acceptance/check_ascension_mix.py "$app" "$out/more/mix-alternate-scatter" --seed 80
python3 -B tools/acceptance/run_local.py "$app" "$out/bench" restarts stress performance --restart-cycles 150 --offscreen-benchmark
python3 -B tools/acceptance/check_evidence.py --crystal --offscreen-benchmark --binary "$app/Contents/MacOS/Silic2" --restarts "$out/bench/restarts" --performance "$out/bench/performance" --stress "$out/bench/stress"
python3 -B tools/acceptance/run_local.py "$app" "$out/bench" ascension-restarts ascension-stress ascension-performance --restart-cycles 150 --offscreen-benchmark
python3 -B tools/acceptance/check_evidence.py --crystal --offscreen-benchmark --ascension --binary "$app/Contents/MacOS/Silic2" --restarts "$out/bench/ascension-restarts" --performance "$out/bench/ascension-performance" --stress "$out/bench/ascension-stress"
```

复跑时使用新的空目录。每一项都由程序在空工作目录和隔离 HOME 中直接进入包内可执行文件。默认 seed 为 42。高强度回放和音频录制按顺序运行，性能测量期间关闭编译和其他图形负载。

RC9 允许在 Crystal 的三个计时入口显式指定 `--offscreen-benchmark`。上面最后四条使用此选项，在隐藏的真实 OpenGL 窗口内测量。游戏程序和检查器均须带上该参数。查看前台窗口时，改用新输出目录，在四条命令中同时去掉此参数。前台计时需要保留游戏焦点，自动化重开的开销会落在后续一局的首帧。两类结果独立核对，不能混合。

用现成候选版时，直接对照本页的压缩包摘要和 `--verify` 输出。新构建的签名及版本号可能不同。以下为本机同包解压后的额外比对，需已完成上述 main 和 repeat 回放。它同时检查重复路线、用户界面及场景像素，不对其他硬件提出逐像素相同的要求。

```sh
shasum -a 256 "$zip"
python3 -B - "$out/main" "$out/repeat" <<'PY'
from pathlib import Path
import sys
def collect(directory):
    root = Path(directory)
    return {p.relative_to(root): p
            for case in ("rc-flow", "crystal-center", "crystal-outer", "crystal-ads", "crystal-horde",
                         "ascension-flow", "ascension-needler", "ascension-scatter", "ascension-rail", "ascension-horde")
            for p in (root / case).iterdir() if p.suffix in (".jsonl", ".ppm")}
main, repeat = map(collect, sys.argv[1:])
assert main.keys() == repeat.keys()
for key in main:
    assert main[key].read_bytes() == repeat[key].read_bytes(), key
print("identical logs and images", len(main))
PY
```

| 验证 | 证据范围 |
| --- | --- |
| `ascension-flow` / `mix-offers` | 准备页切换、选牌停表与重抽、失焦、暂存、键鼠选择、重试和新种子。种子 42 还会验证 Redline 预警、自伤、松手散热。 |
| `ascension-needler` / `ascension-scatter` / `ascension-rail` | 30 Hz 合成操作，开局使用不同装备。完整受伤、成长与选择过程。用 `alternate-*` 更换选牌优先级，首轮前操作相同。 |
| `ascension-horde` | 240 秒受保护的观察路线，核对七种带有独立前摇的敌人、掉落、回收和能力账目。不能用于评估真人存活率。 |
| `mix-needler` / `mix-scatter` / `mix-rail` / `mix-alternate-*` | 有伤害的定时回放，按角色与顺序把战斗记录和设备输出配对，检查选牌时的停播、恢复和音量。 |
| `rc-flow` / `journey` | 通过正式输入回调、正常受伤和三次死亡检查锁定、重试、失焦、返回与退出。后者同时录制音频。普通 `flow` 和 `rifle-ads` 会注入致死事件，只用于状态切换。 |
| `crystal-center` / `crystal-outer` / `crystal-ads` | 固定 30 Hz 的合成移动和瞄准，960×600 内部画面，正式生命值和攻击判定。回放比较逐局、战斗、路线三份 JSONL，不要求不同设备的截图或音轨字节相同。 |
| `crystal-horde` | 暂停时比较所有活体、攻击、预警和投射物，重开后观察约 212 秒。此模式保护观察角色，仅看终盘峰值、分布和渲染。 |
| `restarts` / `stress` / `performance` | 至少 50 次整局重置，重置前须有伤害、实体、弹体与声音。另以受保护角色承受 30 秒极端负载，观察三轮各 210 秒的完整分段。性能记录不含资源加载和截帧。 |
| `mix` / `journey` / `mix-crystal` | 游戏音频设备回调的立体声输出与同一时钟的事件。录音在系统音量与物理耳机前取得，不能验证具体耳机或使用者的空间判断。 |

使用实际玩家碰撞验证角色尺度与落点，需已构建 Release。以下命令适用于 zsh 或 bash。

```sh
clang++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Iinclude tools/acceptance/crystal_traversal.cpp \
  bin/macos/release/obj/engine/{map,mesh_asset,spatial_world,simple_json,collision,camera,game_config}.o \
  bin/macos/release/obj/player/player.o -L/opt/homebrew/lib -lglfw -o "$out/crystal-traversal"
map="$PWD/$app/Contents/Resources/res/maps/starry_crystal_arena.json"
"$out/crystal-traversal" "$map"
bin/macos/release/forest-arena-probe "$map" "$out/map"
bin/macos/release/forest-render-probe "$out/render" "$map" --verify
bin/macos/release/ads-weapon-check "$out/ads"
mkdir "$out/poses"
bin/macos/release/crystal-creature-check "$out/poses"
bin/macos/release/forest-translucency-check "$out/glass"
cmake -S tools/map_editor -B "$out/editor" -DCMAKE_BUILD_TYPE=Release
cmake --build "$out/editor" -j4
ctest --test-dir "$out/editor" --output-on-failure -j3
```

## 真人评审记录

**尚无本轮五人或实体耳机评审结果。** 同一台 Mac、同一副耳机、默认种子 42。请五位不了解代码的普通键鼠 FPS 玩家分别玩两局，只提供游戏内指引，试玩前不要展示本文的路线提示。第二局结束后留出选择时间，记录是否自行开始第三局。请以代号记录，勿写姓名或联系方式。

前两局都从默认 ASCENSION 进入，保留同一开局装备和种子，用 R 重试。不要提示强化的最优选法。另记第一次注意到 E 的时间、第一次选牌理由和选后做法。比较 ENDLESS 或换装备放到自选第三局之后，避免影响重玩意愿的观察。偶然触发的打断、拾取和连锁效果都要结合录像或当场观察解释。

在开发机组织评审时，可以从项目根目录用下列入口替代双击。将 A 换为本次代号，每次用新目录。工具原样启动成品，只隔离个人配置和日志。一次启动内玩完该玩家的所有局，按 Esc 暂停、M 返回、Esc 退出。在结算页可直接 M 返回。退出后 `session.json` 提供本次的实际伤害、威胁起势次数、打断时刻、装备、强化选项、回收与时长，单列中途退出。观察记录留空，需观察者填写。程序输入的验收记录和多次启动的混合记录不能用来评价单次试玩。

```sh
app="artifacts/releases/Silic2-Crystal-RC10-arm64/Silic2 Crystal.app"
python3 -B tools/acceptance/playtest.py "$app" artifacts/acceptance/rift10/players/A
```

| 代号 | 两局时间、阶段、实伤和死因 | 第一次变向与伤因原话 | 三招区分 | 第二局行为与主动打断 | 自选第三局 | 到 3:00 / 超 3:30 | 观察者判断 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| A | | | | | | | |
| B | | | | | | | |
| C | | | | | | | |
| D | | | | | | | |
| E | | | | | | | |

每局结束再问第一次改变路线的原因、最近一次受伤来自哪里、悬炉打开时选择做了什么。用本次日志和可见动作复核，偶然打断不算主动。五人中至少四人能说明主要伤因，至少四人能区分猎犬冲刺、鳐扫线、悬炉落点。至少三人第二局进入更后阶段且有对应行为改进，至少三人第二局主动打断，至少三人自选第三局。单看秒数不判改进。出现卡死、结算错记或重开残留要单独记为阻断。

两局之后再问第一次遇到骨兽时觉得哪里会伤人，是否发现橙眼和蓝边缺口。观察第一次绕圈折返时是否能甩开截击者。耳机评审重点听开局约 5 秒破土方位、约 9 秒低鸣与起跳时机、转身时左右来声是否跟随方位、45–49 秒异变是否盖住起势、同场多次开口能否听清打断、暂停和重开有无旧声音。记录实际秒数、听到的声音、当时动作和解释，分开写观察与推断。
