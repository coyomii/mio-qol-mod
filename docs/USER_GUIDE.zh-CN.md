# MIO QoL Mod 使用说明（个人构建 v1.3.30）

面向 [MIO: Memories in Orbit](https://store.steampowered.com/) 的单机辅助 Mod，基于上游 [fiufa/mio-qol-mod](https://github.com/fiufa/mio-qol-mod) v1.3.1（原作者 fiufa）。在保留上游全部功能的基础上，本构建新增了：

1. **「自我意识」常驻**（`Ctrl+1`）：不装备该护符也能一直显示血量面板。
2. **「分析仪」常驻**（`Ctrl+5`）：不装备该护符也显示敌人血量。
3. **打开地图时刷新迷雾**（`Ctrl+2`）：不用再专门跑调谐。
4. **随时打开原生传送图**（`Ctrl+3`）：野外可用，落地空指针已修。
5. **任意位置装卸护符**（`Ctrl+6`）：游戏原版矩阵，不需要网络门。
6. **长按 `9` 扣光全部护盾**后回到稳定点。

上游功能很多**不在面板里显示**，容易漏掉，本文把所有开关和隐藏特性都列出来。

---

## 一、安装与卸载

### 安装（替换 DLL，最省事）

1. 完全退出游戏（任务管理器里确认没有 `mio.exe`）。
2. 备份：把 `MIO\mods\mio-qol\mio-qol.dll` 复制一份改成 `mio-qol.dll.bak`。
3. 用新 `mio-qol.dll` 覆盖同名文件。
4. 启动游戏。Loader / Modding API / 设置都不用动。

### 安装（安装器）

运行 `MIO-QoL-Installer-v1.3.30.exe`，选择游戏目录（能自动找 Steam 库），点安装/更新。
安装器只在依赖缺失时才联网下载官方 Loader 1.0.2 与 Modding API 0.1.1。

### 卸载 / 回滚

把 `mio-qol.dll.bak` 改回 `mio-qol.dll`，或直接删除 `mods\mio-qol\mio-qol.dll`。
`modconfig\mio-qol\settings.ini` 会保留（想彻底还原可一起删）。

---

## 二、按键总表

主键盘数字键和小键盘数字键**都生效**。只有游戏窗口在前台时才响应。

| 按键 | 功能 | 默认 | 说明 |
|---|---|:--:|---|
| `0` | 显示/隐藏右上角面板 | 显示 | 只控制面板本身 |
| `Ctrl+0` | **护符槽位消耗 ÷5** | 开 | 面板显示 `Ctrl+0 护符槽位消耗 /5` |
| `1` | 忽略受伤判定 | 关 | 不扣血、不击退、不播受伤流程，连平台复位一起跳过 |
| `Ctrl+1` | **「自我意识」血量面板常驻** | 开 | 本构建新增 |
| `2` | 受到的战斗伤害归零 | 关 | 保留受击反馈，只把伤害改成 0 |
| `Ctrl+2` | **自动更新地图** | 开 | 本构建新增，打开地图时提交迷雾 |
| `Ctrl+3` | **随时打开游戏原生传送图** | 开 | 在游戏自己的更新阶段发起，落地空指针已修 |
| `Ctrl+6` | **任意位置装卸护符** | 开 | 游戏原版矩阵，补丁判断指令 |
| `3` | 无限二段跳 | 关 | 空中次数为 0 时补回 1 |
| `4` | 能量消耗为 0 | 关 | 发夹、滑翔、贴墙的消耗都抵消 |
| `5` | 玩家伤害倍率循环 | 1x | `0.5x → 1x → 1.5x → 2x → 3x → 5x` |
| `6` | 忽略风力 | 关 | 关闭风区推力/拉力/减速 |
| `7` | 忽略冰面 | 关 | 清除冰材质、滑行动画、制动损失 |
| `8` | 金钱倍率循环 | 1x | `1x → 2x → 3x → 5x → 10x → 20x → 50x` |
| `9` | 长按约 1.5 秒：返回附近稳定点 | — | **会扣除全部血量/护盾层**；面板上有进度百分比 |

面板里会实时显示每个开关的「开/关」和两个倍率的当前档位。

布局是两列：左边 `1`–`9` 和 `0`，右边 `Ctrl+0`、`Ctrl+1`、`Ctrl+2`、`Ctrl+3`、`Ctrl+5`、`Ctrl+6`。面板宽度按字号估算内容宽度，右列还会被夹在面板内、不会画出边框；窗口太窄时自动回退成单列。

---

## 三、各功能细节

### 1. 护符槽位 ÷5（`Ctrl+0`，默认开）

游戏通过 `trinket_slot_cost(String const&)` 统一取护符槽位值，Mod 把返回值除以 5。菜单显示、装备合法性、已用槽位合计都会跟着变。
负数的增槽护符同样 ÷5，符号不变；42 个护符原始值都是 5 的倍数，不会有取整误差。
**这就是"为什么所有护符占用都变成 1/5"的原因**，按 `Ctrl+0`（或面板里那一行）即恢复原价。

### 2. 「自我意识」常驻（`Ctrl+1`，默认开）

「自我意识」（内部 ID `HUD`）原版唯一作用是显示秘奥的生命/防护层/能量，不占任何战斗数值。
装上本 Mod 后，不装备它也会一直显示，省下槽位；它本身仍可正常装备/卸下，槽位计算和存档不受影响。

原理：游戏有两条查询路径 —— `Mio::has_trinket("HUD")` 查 `active_trinket_set`，`Mio::has_trinket_equiped("TRINKET:HUD")` 查已装备列表。HUD 的淡入淡出由 `Game::update_camera` 读后者后写 `Hud::opacity` 决定，所以两条路径都被改写。

### 3. 自动更新地图（`Ctrl+2`，默认开）

原版把"已探索但未提交"的迷雾攒在缓冲区里，只在存档点/调谐等少数时机调用 `Game::reveal_explored_fog_of_war()` 提交，所以常常要跑回调谐才看得到新区域。

本构建挂了地图界面的每帧入口 `map_update_gameplay()`：**每次打开地图，都会先把缓冲区里的迷雾提交一次**再绘制，于是刚走过的区域立刻出现在地图上，不用再专门跑调谐。

- 只在**打开地图时**才发生，正常走路、战斗时完全不触发，不影响帧率。
- 没有新迷雾时游戏内部会立刻返回，开销可忽略。
- `Ctrl+2` 可关闭该行为。

> 注：早期测试版曾用"每 2 秒定时提交"，现已改为按你的要求只在地图打开时提交。

### 4. 忽略受伤判定 / 伤害归零（`1` / `2`）

- `1` 同时拦普通攻击和平台死亡（坠落、尖刺、击杀区），开启后这两种都不再触发。
- `2` 只处理带数值的普通攻击：伤害改成 0、设置 `Harmless` 标志、清除 `Finisher` 标志，所以受击反馈保留但不会掉血，也不会被一击终结。
- 两个都开时，`1` 优先（直接提前返回）。

### 5. 无限二段跳（`3`）

在 `update_jump` 执行前，如果处于下落状态且剩余空中跳跃次数恰好为 0，就补回 1。输入、动画、音效仍由游戏处理。

### 6. 能量消耗为 0（`4`）

- 发夹：调用前把能量临时抬到 1，跑完原函数再还原，只抵消消耗，不跳动作状态机。
- 滑翔/贴墙：`update_charge` 前保存能量，若这一帧是消耗就还原；落地回充和敌人抽能不受影响。

### 7. 玩家伤害倍率（`5`）

只缩放战斗命中队列 `Array<Combat_hit>::push` 里的 `damage.modifier`，最终公式 `(base + upgrade) × modifier × acc_percent` 因此正好乘一次倍率。
会排除受害者是秘奥的命中，并追溯"真实伤害来源"，所以不会把敌人对你的伤害一起放大。
绕过该队列的特殊脚本伤害（例如直接改 Boss 血量）不会被放大。

### 8. 忽略风力（`6`）/ 忽略冰面（`7`）

两者都改 `mio_movement` 内部的立即数字节（风力门控 1 字节、冰面掩码 2 字节），并在 `update_jump`/`update_spider`/`mio_movement` 前后清理跨帧状态，避免开关瞬间残留一帧。
关闭时字节自动还原，不改地图、不改存档、不改 `mio.exe` 文件。

### 9. 金钱倍率（`8`）

只放大 `Loot::spawn` 调用链里最终生成的母贝液滴数量，商店消费、主动花费、死亡损失都不受影响。

### 10. 长按 9 返回稳定点（扣除全部血量）

按住约 1500 ms 后调用游戏自带的平台恢复入口，回到附近的稳定点（不是回存档点）。即使开着 `1`（忽略受伤判定）也能用，因为 Mod 只对这一帧放行。

**本构建改动**：原版这个操作只消耗 1 层护盾，现在会先把 `shield_points` 与 `additional_shields` 全部清零，再走同一个恢复流程，所以重置一次等于清空所有防护层。
清零只在内存里发生，重启游戏即恢复；但如果字段偏移与当前 `mio.exe` 不匹配，Mod 会退回原版"只扣 1 层"的行为并写日志。

### 10.0 传送（`Ctrl+3`，原生传送图）

`Ctrl+3` 打开的是**游戏原生的传送图**，不是 Mod 自绘界面；选中目的地、走传送过场、到点落地全部由游戏自己的逻辑完成。

Mod 不直接调用 `Game::open_menu`，而是**置位游戏自己的请求字节 `Game.open_travel_now`（`Game+0x2723B`）**——调谐处用的就是同一个字节。`Travel_map::pre_sim_update` 每帧检查它，满足条件时由**游戏自己**调用 `open_menu(4)` 并清掉该字节：

```asm
0x17FB9B  cmp  dword ptr [game+0x24E40], 0   ; current_menu == 0
0x17FBA5  cmp  byte  ptr [game+0x2723B], 0   ; open_travel_now
0x17FBB1  and  ...
0x17FBBA  mov  byte  ptr [game+0x2723B], 0   ; 消费请求
0x17FBCD  call Game::open_menu(4)            ; 由传送图节点自己打开
```

- 热键只在 `current_menu == 0` 时置位，菜单开着就只写日志、不改状态。
- Mod 每帧跟踪该字节：被游戏消费 → 记日志（含 `pre_sim_update` 调用次数）；180 帧内没被消费说明当前位置传送图节点没运行，Mod 会**把字节清回 0**，避免以后在意外时机弹出来。
- **绝不由 Mod 直接调用 `Game::open_menu`**：v1.3.21 这么试过，结果是 `current_menu` 被置位但菜单 UI 没建起来，之后连调谐和地图都进不去。

#### 落地时的两个额外修复

从野外发起传送时，`Mio::Checkpoint::node` 是空的（游戏默认你一定从检查点出发），到达阶段会踩两个坑，本 Mod 各打了一个补丁：

1. **到达复位**（`0x5F79BA`）会 `checkpoint.node->payload->state = 0`。节点为空时直接空指针崩，所以用代码洞加空值守卫：为空就跳过这次复位，非空时与原生逐字节一致。
2. **`fast_travel.dest_checkpoint`** 在这个时机可能是不可靠的值。Mod 在到达帧把它清零一次，交给游戏自己的 `find_checkpoint(fast_travel_id)` 重新解析：解析成功就用合法节点继续，失败就整段跳过到达逻辑（游戏自带的安全分支，`0x5F8012`）。日志里会看到 `arrival without checkpoint, dropping dest=…`，然后 `state 2 -> 0` 正常结束。

实测日志（成功落地）：

```text
travel: state=1 node=0000000000000000 dest=… id_size=27
travel: state 1 -> 2
travel: arrival without checkpoint, dropping dest=… (id_size=27)
travel: state 2 -> 0
```

历史结论（避免重复踩坑）：

- 直接置位 `Game.open_travel_now`（`Game+0x2723B`）会**闪退**——那是旧版本的误判：这个字节确实有消费点（`Travel_map::pre_sim_update`），但当时缺少落地阶段的空节点守卫，崩的是到达流程而不是菜单。
- v1.3.8 在**渲染钩子**里调用 `Game::open_menu(4)`：状态被翻转、音频错乱。
- v1.3.11 额外写 `game.next_menu`：菜单状态机死锁，地图/调谐都进不去。
- v1.3.12 起移除了所有菜单状态写入；v1.3.19 起 `Ctrl+4`（护符界面）也不再绑定，装卸护符统一由 `Ctrl+6` 负责。

> v1.3.31 修复：从网点使用**游戏原生传送**时落地会闪退（代码洞跳回地址误用了游戏对象基址，落到数据段）。现在两种传送路径（原生与 `Ctrl+3`）都正常；若仍闪退请查看 `crash.log`。

### 10.0.1 传送后闪退怎么查

如果按下目的地后游戏闪退，**先看 `MIO\modconfig\mio-qol\crash.log`**。本版装了一个崩溃记录器（`SetUnhandledExceptionFilter`，并且会继续调用游戏自带的崩溃处理），它会在崩溃时写下：

- 异常代码、出错地址（`mio.exe+RVA` / `mio-qol.dll+RVA`）
- 若为访问冲突：是读还是写、访问的目标地址
- 出错线程的寄存器，以及从栈上扫出的调用链（同样换算成 `模块+RVA`）
- 崩溃前最近 12 条行为记录（例如 `ctrl3: travel menu requested` → `travel: open_menu(4) in update phase` → `travel: state 1 -> 2`）
- 游戏状态快照：`menu current/next`、`fast_travel state/dest/dest_checkpoint`、`travel_map initialized/count`、`checkpoint state/node`

把这些内容发出来就能定位到具体函数；`crash.log` 在下次启动时不会覆盖，是追加写入的。

### 10.1 任意位置装卸护符（`Ctrl+6`，默认开）

游戏原版规定"装卸调整元件需与网络门调谐"。这个限制在 `Tab_trinkets::ui_update` 里就是一条判断：

```cpp
editable = checkpoint.state == 2                  // 必须停在检查点状态
        && checkpoint.node                        // 且有检查点节点
        && !checkpoint.node->disable_trinket_swap // 普通存档点为 true，调谐器为 false
```

三条条件在同一条 36 字节指令块里（`0x17ABE2`–`0x17AC06`）。本 Mod 用与风力/冰面补丁相同的方式**把整块换成"可编辑 = 真"**：

```text
mov ebx, 1        ; editable = true
jmp 0x17AC06      ; 跳过 xor ebx,ebx 那条分支
nop × 26
```

这样三条限制一起失效，而且**完全不读也不解引用检查点对象**，所以不需要先去网点/调谐：进游戏后按 `Ctrl+6`（默认开）就能在任何地方装卸。

- 入口 36 字节在安装时逐字节核对，不一致就停用本功能并写日志（面板显示 `N/A`）。
- `Ctrl+6` 关闭时字节自动还原为原版判断。
- 静态复核：整个 `Tab_trinkets::ui_update` 里只有这一处读 `checkpoint.state` / `checkpoint.node`，块后没有任何代码继续使用该指针。
- Mod 自绘的护符编辑器（原 `Ctrl+4`）已在 v1.3.19 停用，代码保留但不再绑定按键，详见 12 章。

> 历史：v1.3.15 曾尝试"菜单打开时把 `checkpoint.state` 改成 2"。但矩阵在更新阶段读、Mod 在渲染阶段改，永远晚一步；而且游戏每帧把它改回去，动画状态机来回翻转导致严重卡顿，v1.3.16 已彻底移除。v1.3.17 的两处补丁漏掉了同一块里的"节点为空即不可编辑"判断，导致必须先与网点调谐一次才生效；v1.3.18 改为替换整块判断，彻底不需要前置步骤。

### 11. 42 条护符说明替换

游戏内 42 个护符的描述文本会被替换成带精确数值的版本（例如"闪避窗口从 20 帧增加到 28 帧"）。
语言跟随 `settings.ini` 的 `ui\language`（`auto` / `zh-CN` / `en-US`），`auto` 跟随 Windows 显示语言。
不修改 `.gin` 资源、原始本地化文件或存档；卸载后立即恢复原文。

---

## 四、配置文件

路径：`MIO\modconfig\mio-qol\settings.ini`
所有开关在按下对应按键时立刻写回，下次启动自动读回。

```ini
[ui]
language=auto          ; auto / zh-CN / en-US

[features]
reduced_charm_cost=1                  ; Ctrl+0 护符槽位 ÷5
no_hit=0                              ; 1 忽略受伤判定
zero_damage=0                         ; 2 战斗伤害归零
infinite_double_jump=0                ; 3 无限二段跳
zero_energy_cost=0                    ; 4 能量消耗 0
outgoing_damage_multiplier_index=1     ; 5 倍率索引 0..5 → 0.5/1/1.5/2/3/5
ignore_wind=0                         ; 6 忽略风力
ignore_ice=0                          ; 7 忽略冰面
money_multiplier_index=0              ; 8 倍率索引 0..6 → 1/2/3/5/10/20/50
overlay_visible=1                     ; 0 面板显示
force_self_awareness_hud=1            ; Ctrl+1 自我意识常驻
live_map_reveal=1                     ; Ctrl+2 打开地图时刷新迷雾
force_analyzer_hud=1                  ; Ctrl+5 敌人血量常驻
force_trinket_edit=1                  ; Ctrl+6 任意位置装卸护符
travel_arrival_fix=1                  ; Ctrl+3 传送落地空指针守卫
```

手改 INI 也有效（改完重启游戏）。倍率索引超界会自动回到默认值。

---

## 五、排障

### 面板完全没出现

1. 确认 `mods\mio-qol\mio-qol.dll` 存在且是新的（对比 `SHA256SUMS.txt`）。
2. 看 Loader 控制台：正常应有 `Hooks installed: ...` 一行。
3. 若提示 `Unsupported mio.exe build` 或 `Method signature mismatch`，说明游戏更新了，见下一节。

### 面板出现但某个功能无效

面板会显示 `N/A` 的项目表示该入口在当前 `mio.exe` 上校验失败，Mod 自动停用了它（其余 Hook 照常工作）。看控制台里对应的 `... is unavailable on this build` 一行。

### 诊断日志

启动后约 10 秒内，Mod 会往 `modconfig\mio-qol\diagnostic.log` 写 20 行采样：

```text
diag sample=1 hooksReady=1 hasTrinket=1 hasTrinketEquiped=1 forceHud=1 forcedHits=0 hudOpacity=-1.000
```

- `hooksReady`：全部 Hook 是否装好。
- `hasTrinket` / `hasTrinketEquiped`：两条护符查询路径是否挂上。
- `forcedHits`：强制命中的累计次数（你卸下「自我意识」后走几步应大于 0）。
- `hudOpacity`：尝试读取的 `Hud::opacity`，`-1` 表示这次没读到（不影响功能）。

最多写 400 行，可随时删除该文件。

### 游戏更新后

本 Mod 对 `mio.exe` 的 PE 时间戳、映像大小、28 个函数入口的 16 字节签名、关键结构偏移都做了校验。任一不匹配时会**整体不装 Hook**（面板会显示错误），而不是拿旧地址乱改，这是有意的安全设计。
届时需要重新适配：更新 RVA 与签名、重新编译。上游 `docs/TECHNICAL.md` 有完整流程。

---

## 六、常见问题

**Q：为什么所有护符占用都变成 1/5 了？**
A：上游默认开启的功能，`Ctrl+0` 关闭（面板里现在也有这一行）。见"护符槽位 ÷5"。

**Q：为什么我把「自我意识」卸了还有血条？**
A：本构建新增的 `Ctrl+1`，默认开。

**Q：地图还需要去调谐吗？**
A：不需要了，`Ctrl+2` 默认开，每次打开地图都会把已探索区域补上。

**Q：换护符还要回调谐处吗？**
A：不用。`Ctrl+6`（默认开）让游戏原版的分配矩阵在任何位置都能装卸，也不需要事先与网点调谐过。传送见 `Ctrl+3`。

**Q：为什么之前有一版特别卡？**
A：v1.3.15 用"每帧改写检查点状态"的方式解锁矩阵，与游戏更新循环相互覆盖导致卡顿。v1.3.16 改为只补丁矩阵自身的判断指令，问题已消除。

**Q：长按 9 重置会掉血吗？**
A：会，而且本构建是**扣光全部护盾层**（原版只扣 1 层）。不想掉血就别用，或用 `1`/`2` 之类的开关避免死亡。

**Q：会改存档/游戏文件吗？**
A：只写 `modconfig\mio-qol\settings.ini` 和（可选）`diagnostic.log`；不修改存档、`.gin` 资源或 `mio.exe`。所有改动只存在于当前进程内存。

**Q：能联机吗？**
A：这是单机 Mod，不要用于任何联机/反作弊环境。

---

## 七、校验

`SHA256SUMS.txt` 内含各文件哈希。安装前可对比，防止文件损坏或被替换。

---

## 八、已停用功能（代码保留）

### 8.1 Mod 自绘护符编辑器（原 `Ctrl+4`，v1.3.19 停用）

这是本 Mod 自己画的一套护符装卸界面，不经过游戏 UI：

- 覆盖层列出全部 42 个护符，`↑ ↓` 选择、`← →` 跨 21 个跳转、`Enter` 装卸，顶部显示已用槽位；
- 内部直接调用 `Mio::equip_trinket(String const&)`（RVA `0x9E1560`）与 `Mio::unequip_trinket(String const&)`（RVA `0x9E1A10`），
  用 `Mio::has_trinket_equiped("TRINKET:<ID>")` 判断当前是否已装；
- 不写存档、不占槽位，装卸结果立即生效。

**为什么停用**：`Ctrl+6` 让游戏原版矩阵在任何位置都能编辑之后，它已经没有存在意义，而且它的覆盖层会额外占用输入与渲染。所以 v1.3.19 起不再绑定按键、面板里也删掉了这一行。

**如何恢复**（仅给改源码的人看）：在 `src/game_hooks.cpp` 里把 `constexpr bool kEnableLoadoutEditor = false;` 改成 `true`，重新编译；热键处理、覆盖层绘制、42 项 `kTrinketTable` 和 `equip/unequip` 解析都仍在代码里，打开开关即恢复原行为（`Ctrl+4` 打开编辑器）。
