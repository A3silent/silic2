# Devil Daggers 怎样让玩家主动迎向危险

2026-12-17 · RIFT-RESEARCH · Crystal ASCENSION

**追兵逼玩家离开原地，远处的威胁给玩家一个赶往别处的理由。** 设计时可以问，玩家若一直边退边打，会错过什么机会？

## Sorath 公开确认的规则

- 生存时间计分，收集晶体能增强攻击。玩家可以绕圈移动，敌群会互相避让，声音有空间方位。[官方介绍](https://devildaggers.com/about)与[发行页](https://store.steampowered.com/app/422970/Devil_Daggers/)
- v3.2 调准了 Centipede 破土粒子的位置，让 Ghostpede 出土时弱点朝向场心，将 Gigapede 已毁节段的腿调暗，还提高了两类近身骷髅的声音优先级。这些改动分属不同敌人。[Sorath 更新公告，2021-10-26](https://store.steampowered.com/oldnews/?appgroupname=Devil+Daggers&appids=422970&enddate=1648796400&feed=steam_community_announcements&l=english)

## 玩家观察与战术

以下为玩家对可见行为的记录。官方资料不足以确认内部寻路算法和精确触发条件。

| 场上发生什么 | 玩家为什么要改变计划 |
| --- | --- |
| Squid I 旋转、向场心移动，定期放出成群骷髅。[日文攻略「第一イカ」](https://steamcommunity.com/sharedfiles/filedetails/?id=1556601947) | 先打掉源头能减少下一批。也有人故意留它多产一批，承担被包围的风险来换更多晶体。[V3 策略「Early Game」](https://steamcommunity.com/sharedfiles/filedetails/?id=1846108258) |
| Spider I 很少移动，却会吸走晶体并产卵。Thorn 在扬尘处长出，留在原地占住跑道。[日文攻略「蜘蛛」「茨」](https://steamcommunity.com/sharedfiles/filedetails/?id=1556601947) | 前者把散落的收益变成新敌人，值得主动接近。后者让玩家决定绕行还是花时间清出退路。[V3 生存指南「Spiders」「Thorn」](https://steamcommunity.com/sharedfiles/filedetails/?id=1248222759) |
| Centipede 出土后也会逼近玩家，再钻回地下。[V3 生存指南「Centipedes」](https://steamcommunity.com/sharedfiles/filedetails/?id=1248222759) | 巨物出现时，玩家仍可选择先避开它、赶去处理蜘蛛，回身利用巨物靠近的时机攻击腹部。[Braden 的实战策略「109–134」](https://steamcommunity.com/sharedfiles/filedetails/?id=1846108258) |

## Crystal 的原创试验建议

沿用[现有碎片、孵化与锚点规则](crystal-enemy-expansion.md)，只在 ASCENSION 试验。以下为设计提案，未做真人验证。

1. **让远处的目标值得接近。** 孵化者守住一片区域，少数追兵把人赶离原地。猎犬侧切到前方路口，扑空后停下，让变向奏效。玩家可以切入打断孵化并顺路滑铲回收，也可以放弃快消失的碎片，绕柱清理幼体。
2. **让裂脊巨物改变过路时机。** 地裂和定向低鸣先报出土点，骨脊沿已确定的路线拱起再下潜。低位波前留下可见缺口，玩家可提前移向缺口，或等待波前过去再折返。用同一组位置和时刻驱动预警、伤害与消退。先单独展示，再与孵化倒计时错开，避免锚点同时封死唯一出口。
3. **比较同一局面的三种走法。** 固定种子与预警前输入，比较一路绕圈、锁定后转向、提前切入打断三条路线。分别核对受伤来源、实际孵化数和碎片回收数。若一路绕圈既能避开全部威胁又能拿齐收益，或看懂预警仍无路可走，就要重排落点和时序。
