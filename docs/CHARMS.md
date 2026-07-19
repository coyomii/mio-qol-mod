# MIO 护符（调整元件）静态资料表

本文针对当前本机版本的 `mio.exe`，把存档枚举中的 42 个护符逐一对应到简中本地化、英文内部 ID、原始带符号槽位成本，以及当前能够由静态资源或机器码证明的机制。

游戏原文与拟替换的简中/英文数值文本逐项对照见 [`CHARM_TEXT_REVIEW.md`](CHARM_TEXT_REVIEW.md)。该审核稿获确认前，Mod 不会修改游戏内描述。

## 版本指纹与证据口径

- `mio.exe` 大小：`42,417,056` bytes
- 文件最后写入时间（UTC）：`2026-07-06 16:37:29`
- SHA-256：`D59F30BA32B4859E1118E063CFB160620ABEF8CA6DE8CE5748DA6EFA1D4212DC`
- PE `TimeDateStamp`：`0x699C409F`
- PE `SizeOfImage`：`0x02904000`
- 42 项清单来源：`miscautogensave_entries.csv` 中 `TRINKETS` 的存档 ID `1..42`
- 名称与原文来源：`assetslocalockit_other.csv` 的 `EN - SOURCE` / `ZH S`
- 原始成本来源：当前 exe 的 `trinket_slot_cost(String const&)`（实际 RVA `0x62D840`）

证据标记：

- **✅ 代码确证**：当前指纹 exe 的字段、常量、公式和分支已经直接核对。
- **📦 资源确证**：名称、描述或枚举由游戏资源明确给出；未声称额外的隐藏数值。
- **◐ 部分确证**：实现分支已经定位，或部分常量已经确认，但仍有无法从本轮静态分析唯一确定的细节。

> **成本单位说明**：表中的“原始成本”是 Getter 返回的原始有符号整数，不擅自换算成 UI 中的“格”。正数消耗容量；负数反向增加可用容量。它们是原版值，不是本 Mod 修改后的值。

## 42 个存档护符

| # | 内部 ID | 简中名 / 英文名 | 游戏原始简中描述 | 原始成本 | 当前版本的精确机制与未决项 | 证据 |
|---:|---|---|---|---:|---|---|
| 1 | `GLIDE_STATIC` | 萤火虫 / Firefly | 按 `<icon><Btn_glide></icon>` 使用滑翔翼时，可以在秘奥周围产生一片静态风暴，对敌人造成持续伤害。 | `40` | 仅在滑翔状态 `Glide.state == 1` 且秘奥存活时启用。每次对重叠目标造成 **50 raw damage**，同一目标随后有 **30 gameplay frames** 接触冷却；固定 60 Hz 下约每 0.5 s 一跳，即持续重叠约 **100 raw DPS**。 | ✅ |
| 2 | `HEAL_GROUND` | 感激 / Gratitude | 秘奥在地面短暂停留时，可以获得一个附加保护层，不可叠加。 | `40` | `heal_ground_time` 与初始 remaining 均为 **5.0 s**。在地面且当前没有附加保护层时倒计时，条件中断会重置；归零后请求增加 1 层附加保护。 | ✅ |
| 3 | `HOOK_SLASH` | 尖锐发夹 / Sharpened Hairpin | 对敌人使用「发夹」时，可以按 `<icon><Btn_slash></icon>` 切割敌人。 | `40` | 挂钩判定通过后约有 **4 gameplay frames** 可发动钩斩，其中约首 **1 帧**是精准窗口。`ATTACK_POWER` 等级 0..5 的普通钩斩为 **180 / 195 / 215 / 240 / 270 / 300 raw damage**；精准钩斩令 `modifier += 0.5`，即基准 **1.5x**，对应 **270 / 292.5 / 322.5 / 360 / 405 / 450**。之后仍会进入通用伤害护符加成函数。 | ✅ |
| 4 | `ALEXANDERS_FATE` | 亚历山大的命运 / Alexander's Fate | 死亡时不会失去「母贝液滴」。 | `30` | `mio_set_dead` 中有独立分支；资源明确其作用为死亡时跳过液滴损失。 | ◐ |
| 5 | `CARLO_HOOK` | 故障尾迹 / Glitch Trail | 对任意目标使用「发夹」之后，留下一条尾迹，可以对敌人造成伤害。 | `30` | 钩索激活期间每移动满 **1.0 世界距离单位**布置一个半径 **0.5** 的轨迹点；每个点保留 **120 gameplay frames**（60 Hz 下约 **2.0 s**）。接触每跳造成 **50 raw damage**，同一目标冷却 **30 gameplay frames**（约 0.5 s），即持续接触名义约 **100 raw DPS**。该冷却与 `GLIDE_STATIC` 共用。 | ✅ |
| 6 | `DECOY` | 残影 / Afterimage | 按 `<icon><Btn_hook></icon>` 使用「发夹」，产生一个诱饵，敌人会优先攻击此诱饵。经过短暂的延迟之后，诱饵就会爆炸。 | `30` | 诱饵经过 **120 gameplay frames** 后爆炸，固定 60 Hz 下为 **2.0 s**。爆炸的 `base+upgrade` 按 `ATTACK_POWER` 等级 0..5 为 **80 / 100 / 125 / 160 / 200 / 250 raw damage**，`modifier=1`、`acc_percent=1`；半径 **7.5**，爆炸参数 duration **0.583333 s**。 | ✅ |
| 7 | `ORB_BLOCK` | 碎裂闪避 / Splintering Dodge | 用 `<icon><Btn_parry></icon>` 闪躲攻击会生成一个能量碎片。 | `30` | 成功闪避攻击后生成 **1 个**能量碎片；战斗系统中的对应分支已定位。 | ◐ |
| 8 | `PACIFIC` | 阿丝玛的意志 / Asma's Will | 敌人不会攻击秘奥，除非秘奥率先发起攻击，头目除外。 | `30` | 非 Boss 敌人初始对秘奥保持非敌对；秘奥率先攻击后退出隐匿/和平状态。AI 敌对检查与目标检测均有对应分支。重新进入和平状态的全部边界条件尚未逐项运行时验证。 | ◐ |
| 9 | `SCRAP_ATTACK` | 母贝过载 / Nacre Overload | 每携带一点「母贝液滴」，都会提高对敌人造成的伤害。攻击每次击中敌人都会消耗液滴，但是敌人死亡之后，所有的液滴都会恢复。 | `30` | 令 `n = RESOURCE:PEARL_SHARDS`，每击的 `Damage.upgrade` 增量为 **`250 × n / (n + 5000)`**。该值是 raw damage 分量，不是直接百分比。每击消耗与击杀返还路径已定位，但本轮未唯一确认“每击消耗多少滴”。 | ✅ / ◐ |
| 10 | `TURBO_GLIDE` | 太阳帆 / Sunsail | 加快滑翔翼的速度，但也增加能量消耗。 | `30` | 滑翔速度向量标量由 **12 提高到 18（+50%）**；滑翔能量消耗同样乘 **1.5（+50%）**。 | ✅ |
| 11 | `VAMPIRE` | 附加镀层处理器 / Extra-Coating Processor | 每击败 3 个敌人，都会获得一个附加保护层，不可叠加。 | `30` | `kill_remaining` 重置为 **3**；没有现存附加保护层时，计数完成后增加 1 层。已有附加层时不叠加。 | ✅ |
| 12 | `BERSERKER` | 「手」之贪欲 / The Hand's Greed | 秘奥每失去一层保护，就会提高对敌人造成的伤害。 | `20` | `Damage.upgrade += 5 × 缺失保护层计数`；即每少 1 层增加 **5 raw damage**。代码还把一个特殊保护位图的置位数计入该缺失计数。 | ✅ |
| 13 | `BETTER_DODGE` | 增强式闪避 / Enhanced Dodge | 按 `<icon><Btn_parry></icon>` 闪避攻击的时机延长。 | `20` | 基础窗口为 **20 gameplay frames**，本护符增加 **8 帧**，变成 **28 帧**（固定 60 Hz 下约 0.467 s）。若同时装备 `KURO_CHARM`，则为 `10 + 8 = 18` 帧（约 0.300 s）。 | ✅ |
| 14 | `BIG_ENERGY_DRAIN` | 能量榨取 / Energy Leecher | 大幅增加攻击敌人时恢复的能量。 | `20` | 正常有效伤害命中原本恢复 **20** 能量；本护符额外增加 **90**，合计 110，再受 100 上限钳制。因此从空能量命中一次即可回满。 | ✅ |
| 15 | `COUNTER_ATTACK` | 应对措施 / Counter Measures | 按 `<icon><Btn_parry></icon>` 闪避一次攻击，可以对敌人造成“锁定目标”状态。 | `20` | 成功闪避后给攻击者施加 **5.0 s** 的 targeted 状态；同一敌人再次触发只把计时刷新为 5.0 s，不叠加第二层。 | ✅ |
| 16 | `DOUBLE_DAMAGES` | 完美状态 / Perfect State | 所有防护层都激活时，就会大幅提高对敌人造成的伤害。 | `20` | 当 `shield_points >= max_shield_points` 时执行 **`Damage.modifier += 0.30`**。最终公式为 `(base + upgrade) × modifier × acc_percent`；基准 modifier 为 1 时即把最终伤害从 1.0x 提到 **1.3x（+30%）**，与其他 modifier 加成按字段相加。 | ✅ |
| 17 | `ENERGY_EMPTY_ATTACK` | 愚蠢理想 / Foolish Ideal | 能量未充满时，就会提高对敌人造成的伤害。 | `20` | 当前能量严格小于 **100** 时，`Damage.upgrade` 增加进入函数时 `(base + upgrade)` 的 **50%**；能量为 100 时不触发。 | ✅ |
| 18 | `FOUNTAIN_OVERLOAD` | 高危凭证 / High-Risk Voucher | 可以在「母贝容器」购买一个附加保护层，不可叠加。 | `20` | 仅在普通防护层已满且当前没有附加层时开放购买；附加层不可叠加。价格按母贝容器 `Tier` 计：**Tier 0/1 = 10、Tier 2/3 = 15、Tier 4/5 = 20 母贝液滴**。若同时装备 `MAINTENANCE_EXPERT`，价格直接变为 **0**。 | ✅ |
| 19 | `GLIDE_BERSERKER` | 猛禽 / Bird of Prey | 使用滑翔翼时，对敌人造成的伤害暂时增加。 | `20` | 滑翔时启用共享 `dmg_boost`：每击 `Damage.upgrade` 增加初始 `(base + upgrade)` 的 **50%**；停止滑翔后保持 **2.0 s**。 | ✅ |
| 20 | `GOO_REVENGE` | 防御机制 / Defense Mechanism | 秘奥被击中时，在身边引发一次爆炸。 | `20` | 每次进入符合条件的受伤分支都会生成爆炸：**200 raw damage**、半径 **5**、爆炸实体 duration **1.0 s**。该护符分支没有独立冷却；被游戏拒绝的命中不会进入此分支。 | ✅ |
| 21 | `HEAVY_ATTACK` | 动能猛推 / Kinetic Thrust | 连击的最后一次攻击可造成更高伤害。 | `20` | 最后一击额外加入与当前 `ATTACK_POWER` 等级表相同的 raw damage。等级 0..5 对应 **60 / 75 / 95 / 120 / 150 / 180**；即该分量在同等级下再加一次。 | ✅ |
| 22 | `HOOK_BERSERKER` | 野猫 / Wild Cat | 使用发夹后，下一次攻击将变为重击，对敌人造成大量额外伤害。 | `20` | 挂钩进入指定状态后武装独立 buff；下一击的 `Damage.upgrade` 增加该击初始 `(base + upgrade)` 的 **50%**，随后由攻击状态消费。 | ✅ |
| 23 | `LAST_CHANCE` | 临时恢复 / Makeshift Recovery | 快速击败一个击中过秘奥的敌人，可以获得一个附加保护层，不可叠加。 | `20` | 敌人命中秘奥后，该来源获得 **5.0 s** 的复仇窗口；在窗口内击杀它可获得 1 层不可叠加的附加保护。对应来源再次命中会把窗口重置为 5.0 s。 | ✅ |
| 24 | `SHIELD_INC` | 防护涂层 / Protective Overlay | 获得一个附加保护层。 | `20` | 装备后增加 **1 层**保护上限/层数；`Mio::update_meta` 中有对应元数据更新分支。 | ◐ |
| 25 | `SPIDER_BERSERKER` | 黑寡妇 / Black Widow | 使用神行步时，对敌人造成的伤害暂时增加。 | `20` | 神行步状态中启用共享 `dmg_boost`：每击 `Damage.upgrade` 增加初始 `(base + upgrade)` 的 **50%**；离开状态后保持 **0.5 s**。 | ✅ |
| 26 | `STAGGER_ATTACK` | 高压放电 / High-voltage Discharge | 经过短暂的延迟之后，下一次攻击将会自动击晕目标。 | `20` | 状态结构中的三个常量已确认：**3.0 s** 的 triggered/arming 阈值、**5.0 s** 的 reload、**10.0 s** 的 active 窗。战斗命中处如何切换 `triggered`、`armed`、`active` 的完整事件顺序尚未最终闭环，因此不把这三者擅自简化成单一“冷却”。 | ◐ |
| 27 | `ANALYZER` | 分析仪 / Analyser | 显示敌人的剩余生命值。 | `5` | Boss/敌人 HUD 有对应显示路径；无额外数值机制。 | ◐ |
| 28 | `FAST_RECOVERY` | 降低延迟 / Reduced Latency | 被击中后会更快恢复。 | `5` | 受击硬直/恢复阈值从 **30 gameplay frames** 降为 **15 帧**；固定 60 Hz 下约从 **0.500 s** 降为 **0.250 s**，正好减半。 | ✅ |
| 29 | `KINETIC_CONVERSION` | 疼痛转化 / Pain Conversion | 受到伤害时恢复能量。 | `5` | 符合条件的战斗受伤后直接调用 `recharge_full`，不是恢复固定点数，也不按伤害量缩放：会**立即回满到 100**。 | ✅ |
| 30 | `LOOT_SUPER_SCRAPS` | 便携结晶器 / Portable Crystalliser | 将敌人掉落的一些「母贝液滴」转化为「结晶化母贝」。 | `10` | 确定性地每累计 **5 个**普通母贝液滴转化为 **1 个**结晶化母贝，即 20%；不是随机概率。未满 5 个的余数 0–4 会跨拾取保留。 | ✅ |
| 31 | `MAINTENANCE_EXPERT` | 维护式侵入 / Maintenance Hack | 在「母贝容器」修复防护镀层变为免费。 | `10` | `get_heal_cost` 直接返回 **0**，普通防护层维修免费；与 `FOUNTAIN_OVERLOAD` 同装时，购买附加保护层也免费。 | ✅ |
| 32 | `MORE_SCRAPS` | 高效拆解 / Effective Dismantlement | 敌人在死亡时会进一步掉落更多「母贝液滴」。 | `10` | 对带 spawn flag bit 2 的目标掉落，原数量 `N=0/1` 时变为 **`N+3`**，`N>=2` 时变为 **`2N`**。与 `LESS_SCRAPS` 同装时见下方对应行。 | ✅ |
| 33 | `ORB_RECOVERY` | 整理碎片 / Defragmentation | 被敌人击中会生成一个新的能量碎片。 | `10` | 敌人成功命中秘奥时生成 **1 个**能量碎片；平台伤害及被无敌帧拒绝的命中是否计入尚未逐项验证。 | ◐ |
| 34 | `QUICK_RECHARGE` | 「心」的偏爱 / The Heart's Favourite | 站在地面上时，加快能量恢复。 | `10` | 回充公式为 `100 / duration × 1/60` 每 gameplay frame。基础 duration **0.70 s**，本护符使用 **0.35 s**，即回充速率 **2 倍**。与 `SLOW_ENERGY` 同装时 duration 为 `0.35 + 0.70 = 1.05 s`。 | ✅ |
| 35 | `KURO_CHARM` | 非完美聚焦 / Imperfect Focus | 增加调整元件栏位的数量，但是用 `<icon><Btn_parry></icon>` 闪躲攻击的时机会缩短。 | `-5` | 原始成本 `-5`，因此反向提供容量。基础闪避窗口 **20 帧**被替换为 **10 gameplay frames**（约 0.167 s）；与 `BETTER_DODGE` 同装为 **18 帧**。 | ✅ |
| 36 | `LESS_SCRAPS` | 资源短缺 / Resources Shortage | 增加调整元件栏位的数量，但是击败敌人后掉落的「母贝液滴」较少。 | `-5` | 原始成本 `-5`。单独装备时，对 spawn flag bit 2 的目标掉落执行 **`max(1, trunc(0.85N))`**。与 `MORE_SCRAPS` 同装时：`N=0→2`、`N=1→3`、`N>=2→trunc(1.85N)`。 | ✅ |
| 37 | `SHIELD_DEC` | 轻量化躯壳 / Thinner Frame | 增加调整元件栏位的数量，但是移除一层防护。 | `-15` | 原始成本 `-15`；移除 **1 层**保护。 | 📦 / ◐ |
| 38 | `SLOW_ENERGY` | 拆分处理 / Split Process | 增加调整元件栏位的数量，但是能量恢复减慢。 | `-15` | 原始成本 `-15`。它给 recharge duration 增加 **0.70 s**：单独装备时从 0.70 变为 **1.40 s**，即回充速率减半；与 `QUICK_RECHARGE` 同装为 **1.05 s**。 | ✅ |
| 39 | `DAREDEVIL` | 于烬誓言 / Oath to Ember | 增加调整元件栏位的数量，但是在战斗中受到的伤害翻倍。 | `-25` | 原始成本 `-25`；游戏资源明确写为战斗伤害 **2 倍**，且 `mio_take_damage` 中分支已定位。本轮未再次独立解码乘数常量，因此证据级别保持为资源/部分代码确证。 | 📦 / ◐ |
| 40 | `GLASS_CANNON` | 缺陷核心 / Defective Core | 增加调整元件栏位的数量，但是完全关闭防护镀层。 | `-35` | 原始成本 `-35`；`Mio::update_meta` 中有对应分支，效果为完全禁用 Protective Coat。生命值/特殊附加层在所有边界场景中的交互尚未逐项验证。 | ◐ |
| 41 | `DRY_FOUNTAINS` | 母贝短缺 / Nacre Drought | 增加调整元件栏位的数量，但是「母贝容器」不能修复防护镀层。 | `-15` | 原始成本 `-15`；`Game::update_fountains` 中有干涸分支，容器不能执行防护镀层维修。 | ◐ |
| 42 | `HUD` | 自我意识 / Self-Awareness | 在屏幕上显示秘奥的状态。 | `5` | 启用玩家状态 HUD；无额外战斗数值机制。 | 📦 |

## 已完整还原的关键叠加规则

### 伤害结构

当前 exe 的 `Damage` 结构为：

```text
float base;        // +0x00
float upgrade;     // +0x04
float modifier;    // +0x08
float acc_percent; // +0x0C
```

`add_trinket_damage_bonus(Mio*, Damage*)`（实际 RVA `0x9F2920`）进入时先保存 `initial = base + upgrade`，随后：

- `GLIDE_BERSERKER` / `SPIDER_BERSERKER` 共用一个 `Mio::Slash::Damage_boost`，所以两者不会各自再加一份；触发时用 `max(现有剩余时间, 2.0 或 0.5)`。
- 共享 damage boost 激活时：`upgrade += 0.5 × initial`。
- `HOOK_BERSERKER` 使用独立状态，激活时再执行 `upgrade += 0.5 × initial`。
- `ENERGY_EMPTY_ATTACK` 也是独立检查，能量 `< 100` 时再执行 `upgrade += 0.5 × initial`。
- 因三项都以函数入口保存的同一个 `initial` 计算，它们在该函数内是**加法叠加**，不是逐项复利相乘。
- `DOUBLE_DAMAGES` 修改的是另一个字段：满保护时 `modifier += 0.30`。

敌人受击路径中的最终公式已经确认为 **`(base + upgrade) × modifier × acc_percent`**。因此 `upgrade` 类加成先相加，`DOUBLE_DAMAGES` 的 `modifier +0.30` 再参与乘算；特殊脚本若绕过标准 `Combat_hit`/敌人受击路径，仍可能使用自己的伤害逻辑。

### 闪避窗口

窗口比较使用的是 `Tracked_any::elapsed_gameplay_frames()`，不是直接读取墙钟秒数：

| 组合 | 阈值 |
|---|---:|
| 无相关护符 | 20 帧 |
| 仅 `BETTER_DODGE` | 28 帧 |
| 仅 `KURO_CHARM` | 10 帧 |
| 两者同时装备 | 18 帧 |

按固定 60 Hz 换算分别约为 0.333 / 0.467 / 0.167 / 0.300 秒；暂停、慢动作或 gameplay frame 调度可能使墙钟时间不同。

### 能量回充与太阳帆

- 普通地面回充 duration：`0.70 s`。
- `QUICK_RECHARGE`：改用 `0.35 s`。
- `SLOW_ENERGY`：在当前 duration 上加 `0.70 s`。
- 两者同装：`1.05 s`，不是简单地“2 倍后再减半”。
- `TURBO_GLIDE`：滑翔目标速度 `12 → 18`，同时该状态下的能量消耗乘 `1.5`。

## Getter 中存在、但不属于 42 项存档清单的 ID

当前 `trinket_slot_cost` 还建立了以下映射，但它们不在本版本 `TRINKETS` 存档 ID `1..42` 中。它们可能是遗留、开发中或未投放内容，不能据此宣称玩家当前可以正常获得：

| 内部 ID | 原始成本 |
|---|---:|
| `TANGLES` | `40` |
| `ORB_BERSERK` | `20` |
| `ORB_FINISHER` | `20` |
| `QUICK_ORB` | `20` |
| `SMALL_ENERGY_DRAIN` | `10` |
| `ELIXIR_OF_SKILL` | `5` |
| `ORB_RECYCLE` | `5` |

## 主要静态入口（当前 exe 实际 RVA）

| 函数 | RVA | 本文用途 |
|---|---:|---|
| `trinket_slot_cost(String const&)` | `0x62D840` | 42 项及遗留 ID 的原始 signed cost |
| `refresh_active_trinkets(Mio*)` | `0x9CC5C0` | 从装备/存档刷新 active set |
| `update_charge(Mio*)` | `0x9CF300` | 回充 duration、慢回能、太阳帆消耗 |
| `update_parry(Mio*)` | `0x9CFC70` | 20/10/+8 gameplay-frame 闪避窗口 |
| `update_trinkets(Mio*)` | `0x9DEFB0` | 临时伤害 buff、Vampire、Stagger、Heal Ground 等状态机 |
| `mio_movement(Mio*)` | `0x9EA150` | 普通/太阳帆滑翔速度 12/18 |
| `add_trinket_damage_bonus(Mio*, Damage*)` | `0x9F2920` | 伤害护符公式与叠加字段 |

以上 RVA 和数值只对文首指纹的 exe 作保证。游戏更新后应先重新校验 SHA-256、函数边界、字符串交叉引用和常量，再沿用本文结论。
