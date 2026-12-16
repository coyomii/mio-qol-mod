# 技术文档：代码架构与实现细节

本文是 MIO QoL Mod 1.3.30 的完整技术说明，覆盖源码分层、DLL 加载、地址与签名验证、功能 Hook、配置持久化、双语界面、安装器、构建和发布。护符逐项数据与审核文本不在本文重复，分别见 [CHARMS.md](CHARMS.md) 和 [CHARM_TEXT_REVIEW.md](CHARM_TEXT_REVIEW.md)。

## 设计边界

- 目标平台：Windows x64，MIO 的指定游戏版本。
- 修改范围：只修改当前游戏进程的调用结果、少量代码页即时字节和临时对象状态。
- 持久化范围：只写入 modconfig/mio-qol/settings.ini；不修改存档、.gin 资源或 mio.exe。
- 依赖：MIO Mod Loader 1.0.2、MIO Modding API 0.1.1、MinHook 1.3.4。
- 失败原则：PE、RVA、入口签名、结构偏移或补丁原字节任一不匹配时，不启用任何 Hook。

## 项目结构

    mio-qol-mod/
    ├─ src/
    │  ├─ mod.cpp             DLL 入口、ModInit、初始化线程、隐藏 Loader 控制台
    │  ├─ runtime.h/.cpp      原子功能状态、日志、错误信息、INI 读写和语言解析
    │  ├─ game_hooks.h/.cpp   游戏 ABI、地址验证、17 个 Hook、3 个字节补丁、按键和面板
    │  └─ charm_texts.h/.cpp  42 条已审核护符说明的静态双语查找表
    ├─ installer/
    │  ├─ installer.cpp       原生 Win32 双语安装器与在线/离线运行环境安装
    │  ├─ *.rc.in             Mod 与私有运行环境资源模板
    │  ├─ generate_*.cmake    构建时生成资源脚本
    │  └─ installer.manifest  管理员权限、Per-Monitor V2 DPI 和长路径声明
    ├─ scripts/
    │  ├─ build.ps1           定位 Visual Studio、CMake、Ninja 并编译 x64
    │  ├─ package.ps1         生成 dist 文件和 SHA256SUMS
    │  └─ verify-game.ps1     离线校验游戏哈希、PE 信息和 31 个代码位置
    ├─ docs/                  技术文档、护符数据、文本审核表
    ├─ third_party/           带许可证的 MinHook 1.3.4 源码
    ├─ CMakeLists.txt         Mod、公开安装器和私有完整安装器的构建图
    ├─ mod.json               Loader 使用的 Mod 清单
    └─ README.md              用户说明

build、dist、.vcpkg-downloads 和 private-release 是生成物或私有材料，不属于公开 Git 历史。

## 运行架构

    MIO Mod Loader
      -> 加载 mio-qol.dll
      -> ModInit(id)
      -> 隐藏 Loader 控制台并保存 Mod ID
      -> 独立初始化线程
          -> Runtime::LoadSettings()
          -> GameHooks::Install()
              -> 找到 mio.exe 与 mio-modding-api.dll
              -> 校验 PE 时间戳和映像大小
              -> 解析 API 的方法、静态变量和成员偏移
              -> 校验 28 个函数入口与 3 个环境补丁字节
              -> 校验关键结构偏移
              -> 创建并一次性启用 16 个 MinHook
              -> 按当前设置应用风力/冰面字节
              -> Runtime::hooksReady = true

DllMain 只记录模块句柄、切换运行标志并禁用线程通知，不在 Loader 锁内做地址扫描或 Hook。真正的初始化从 ModInit 创建的线程执行，避免在 DLL 入口中调用复杂系统或游戏逻辑。

所有可切换状态都存放在 Runtime 命名空间的原子变量中。游戏逻辑 Hook、ImGui 帧 Hook 和设置保存可能处于不同调用点，使用原子变量可以避免普通数据竞争；Hook 安装错误字符串则由互斥锁保护。

## Hook 与辅助函数分工

17 个实际改写入口如下：

| 入口 | 用途 |
|---|---|
| trinket_slot_cost | 护符槽位原值除以 5 |
| Mio::has_trinket / Mio::has_trinket_equiped | 自我意识（HUD）护符常驻 |
| Loca::try_translate、Loca::translate | 替换 42 条护符说明 |
| mio_take_damage、mio_take_platform_damage | 取消受伤、伤害归零和平台恢复放行 |
| update_jump | 无限二段跳与环境残留清理 |
| update_hook、update_charge | 发夹、滑翔、贴墙三类能量消费归零 |
| update_spider、mio_movement | 风力和冰面状态清理 |
| Loot::spawn、spawn_death_coins_fx | 只放大战利品流程的最终金钱数量 |
| Array<Combat_hit>::push | 只放大玩家来源的战斗命中 |
| ImFontAtlas::Build | 简中字体注入 |
| ImGui::Render | 数字键处理、面板绘制和设置保存 |

另外 13 个经相同签名验证的游戏函数只作为绘图、字体、节点归属、伤害来源追踪或稳定点恢复的调用目标，不会安装跳板。风和冰使用 3 个单字节补丁；写入前后都验证原值或目标值，并用 VirtualProtect 临时开放代码页、FlushInstructionCache 刷新指令缓存。

## 版本兼容与失败回滚

当前支持版本的 mio.exe SHA-256 为：

    D59F30BA32B4859E1118E063CFB160620ABEF8CA6DE8CE5748DA6EFA1D4212DC

运行时先核对 PE 时间戳与 SizeOfImage，再要求 Modding API 返回的 RVA 等于本版本记录值，并比较每个目标入口前 16 字节。成员偏移也必须等于源码中验证过的值。三层校验通过后才调用 MH_Initialize、MH_CreateHook 和 MH_EnableHook。

如果任一步失败，已经创建但尚未整体启用的 Hook 会被移除，hooksReady 保持为 false，日志和面板错误状态记录原因。这样游戏升级后不会把旧函数签名强行套到新代码上。scripts/verify-game.ps1 提供启动游戏前的等价静态检查。

## 设置与语言

配置文件位置：

    MIO/modconfig/mio-qol/settings.ini

features 段保存护符除以 5、取消受伤、伤害归零、无限二段跳、零能耗、两个倍率索引、风/冰开关和面板可见性；ui 段的 language 保存 auto、zh-CN 或 en-US。非法倍率索引会在加载时回到默认值。

安装器选择语言时直接写同一配置项，因此安装器、游戏面板和护符说明使用同一语言来源。中文面板不携带字体文件，而是在游戏字体图集构建前从 Windows 字体目录选择可用简中字体并注册 24 px 字形。

## 安装器架构

安装器是静态 MSVC 运行库的原生 x64 Win32 单文件 EXE，资源中始终内嵌当前 mio-qol.dll 与 mod.json。它按以下顺序查找游戏：

1. 安装器所在目录及其父目录；
2. 当前工作目录；
3. Steam 注册表路径和 libraryfolders.vdf 中的各个库；
4. 用户在文件夹选择器中手动指定的目录。

安装和卸载前都会枚举进程并拒绝在 mio.exe 运行时操作。安装 Mod 时先写同目录临时文件，再以 MoveFileEx 的替换与写穿标志提交；现有 DLL 备份为 .pre-installer.bak。卸载只删除 mods/mio-qol/mio-qol.dll 与 mod.json，保留设置、备份和 Loader/API。

### 公开一键安装器

公开安装器不在仓库或 Release 中重新分发上游二进制，但对用户仍是单文件一键安装：

1. 对 Loader 和 API 的 6 个运行文件核对精确大小与 SHA-256。
2. 若全部匹配，直接安装或更新本 Mod，不联网。
3. 若缺失或不匹配，通过 WinHTTP 从 MIO-Modding 官方 GitHub Release 下载固定的 Loader 1.0.2 单文件和 API 0.1.1 ZIP。
4. 下载后先校验 Release 文件 SHA-256；再用 Windows 自带的 System32/tar.exe 以隐藏、无控制台子进程解压 API。
5. 对解出的 5 个 API 文件再次逐个校验。
6. 将现有运行文件备份为 .pre-installer.bak，通过同目录临时文件提交；中途失败时恢复已经替换的文件。
7. 最后重新校验完整运行环境，成功后才写入本 Mod。

下载地址和哈希固定在 installer.cpp，不会接受服务器返回的任意版本。WinHTTP 会读取当前用户的系统代理；首次安装需要能访问 GitHub。该方式既满足新电脑点开即用，也不把上游无明确许可证声明的 Loader 二进制复制到本项目 Release。

### 私有完全离线安装器

配置 CMake 时开启 MIO_QOL_BUILD_PERSONAL_FULL_INSTALLER=ON，并把 MIO_QOL_RUNTIME_ROOT 指向已有完整运行环境，会额外构建 MIO-QoL-Personal-Full-Installer-v1.3.30.exe。该目标通过资源 ID 201–206 内嵌 Loader/API，完全离线安装；它只进入本地总备份，不进入 Git、GitHub 或公开 Release。

## 构建与产物

公开构建：

    ./scripts/build.ps1 -Configuration Release
    ./scripts/package.ps1

主要输出：

    build/release-vendored/mio-qol.dll
    build/release-vendored/MIO-QoL-Installer-v1.3.30.exe
    dist/mio-qol.dll
    dist/MIO-QoL-Installer-v1.3.30.exe
    dist/mod.json
    dist/SHA256SUMS.txt

私有离线目标的等价 CMake 配置为：

    cmake -S . -B build/personal -G Ninja -DCMAKE_BUILD_TYPE=Release -DMIO_QOL_BUILD_PERSONAL_FULL_INSTALLER=ON -DMIO_QOL_RUNTIME_ROOT=private-release/runtime
    cmake --build build/personal

公开 Release ZIP 只放公开安装器和校验清单；安装器会在需要时取得官方依赖。项目总备份则包含 .git 历史、所有源码与文档、公开产物、私有离线安装器和它使用的运行环境快照，因此即使工作目录被清理也能完整恢复。

## 功能实现总览

Mod 使用 MinHook 在当前 `mio.exe` 进程中安装 16 个 Hook：护符槽位读取、自我意识护符判定（两条查询路径）、两个本地化读取入口、普通战斗受伤、平台受伤、跳跃更新、发夹能量消费、统一能量更新、前置角色运动、玩家移动、战利品生成、母贝液滴特效生成、战斗命中入队、ImGui 字体图集构建和 ImGui 帧提交。另有 13 个经签名验证的游戏函数只用于绘图、字体选择、识别伤害来源或主动触发稳定点恢复，不会被改写。

所有功能都只改变当前进程中的调用结果或临时状态，不重写游戏资源和存档。

## 隐藏 Loader 控制台

官方 Mod Loader 会为日志创建一个控制台窗口。`ModInit` 进入后，Mod 立即调用 `GetConsoleWindow()` 取得该窗口，并用 `ShowWindow(..., SW_HIDE)` 隐藏它。这里只隐藏窗口，不调用 `FreeConsole`、不关闭标准输出句柄，也不修改 Loader 文件，因此 Loader 与 Mod 的日志逻辑仍能继续工作。

Loader 必须先完成一部分初始化才能加载本 DLL，所以控制台可能在启动早期短暂闪现；从本 Mod 获得执行权之后会保持隐藏。如果本 Mod 因缺失依赖而根本没有被加载，控制台也不会被它隐藏，便于查看启动错误。

## 自我意识（`HUD`）护符常驻

42 个护符中，`HUD`（简中「自我意识」）的唯一作用是启用屏幕上的玩家状态显示（生命、防护层、能量），不包含任何战斗数值。

游戏里有两条互不相同的护符查询路径，必须区分：

| 入口 | 真实 RVA | 查询对象 | 传入 ID |
|---|---:|---|---|
| `Mio::has_trinket` | `0x9CFAF0` | `Mio::Trinket::active_trinket_set` | 裸 ID，如 `HUD` |
| `Mio::has_trinket_equiped` | `0x9E1130` | 已装备列表 | 带前缀，如 `TRINKET:HUD` |

HUD 的显隐由第二条决定。`Game::update_camera` 每帧执行：

```text
rdi = mio->has_trinket_equiped("TRINKET:HUD")   ; 0x9E1130
rax = [game + 0x25118]                          ; game.hud (TNode<Hud>)
rax = [rax + 0x78]                              ; Hud*
xmm5 = rdi ? 1.0 : 0.0
xmm5 += [rax + 0x10]                            ; 向目标平滑
[rax + 0x10] = clamp(xmm5, 0.0, 1.0)            ; Hud::opacity
```

因此 Mod 同时改写两条查询路径：先调用原函数，原函数已返回 `true` 时直接放行；否则只在被查询的 ID 恰好是 `HUD` / `TRINKET:HUD` 且开关开启时返回 `true`。其余 41 个护符的答案完全不变，也不会往装备列表里插入任何东西，所以槽位计算、菜单和存档都保持原样。

- 入口 RVA：`Mio::has_trinket` = `0x9CFAF0`（43 字节）、`Mio::has_trinket_equiped` = `0x9E1130`（123 字节）。
- 两个入口都使用 16 字节硬签名校验，与其余目标同等强度。
- 默认开启，`Ctrl+1` 切换，状态写入 `force_self_awareness_hud`。
- 任一入口缺失或签名不符时只停用这一项，其余 Hook 继续安装。
- 启动后约 10 秒内会向 `modconfig/mio-qol/diagnostic.log` 写 20 行采样（`hooksReady`、两个 Hook 是否安装、强制命中次数、`Hud::opacity`），用于验证效果；不需要可删除该文件，最多写 400 行。

**注意**：Modding API 的 `methods.json` 中 `address` 字段比真实 RVA 小 `0x1000`（例如 `trinket_slot_cost` 记录为 `0x62C840`，实际是 `0x62D840`）。本项目常量一律使用真实 RVA，不能直接照抄 JSON。

## 打开地图时刷新迷雾

原版把"已探索但未提交"的迷雾攒在缓冲区里，只在存档点/调谐等少数时机调用
`Game::reveal_explored_fog_of_war(void)`（真实 RVA `0x5E3380`，32 字节）提交：

```text
bool Game::reveal_explored_fog_of_war() {
    reveal_buffered_fog();                       // 0xA275D0，合并缓冲区
    return [this + 0x24E98] >= 0x12D;            // 已探索格数达到阈值？
}
```

`reveal_buffered_fog` 入口先检查自己的 "有未提交迷雾" 标志，没有就立即返回，因此重复调用几乎零开销。

本 Mod 用 MinHook 挂住地图界面的每帧入口 `map_update_gameplay(void)`（真实 RVA `0xA2C1A0`，6959 字节），
在调用原函数**之前**执行一次 `reveal_explored_fog_of_war`，于是"打开地图"这个动作本身就会先把迷雾提交掉，再绘制地图。

- 只在 `map_update_gameplay` 被调用时执行，普通游戏帧不触发。
- 两个入口都做 16 字节签名校验：`5E3380` 用 `56 48 83 EC 20 48 89 CE E8 43 42 44 00 81 BE`，
  `A2C1A0` 用 `41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 28`。
- 任一入口校验失败时只停用本功能并写日志，不创建该 Hook。
- 开关 `live_map_reveal`，默认开启，`Ctrl+2` 切换；面板显示 `Ctrl+2 打开地图时刷新迷雾：开/关`。

## 快速菜单与"重置扣全血"

`Game` 里有一排每帧被状态机消费的请求位（1 字节 bool），调谐处互动就是置位它们：

| 字段 | 偏移 | 本 Mod 映射 |
|---|---|---|
| `open_trinkets_now` | `Game+0x27238` | 无消费点（不可用） |
| `open_travel_now` | `Game+0x2723B` | 无消费点（不可用） |

**实测结论：置位 `open_travel_now` 会导致游戏闪退，该路径已废弃。**
静态复核：这两个字节在 `.text` 中只有 `Game::Game()` 与拷贝构造各一处清零引用，没有任何消费点；调谐处开菜单走的是 `Game::open_menu(Game::Kind_menu)`（`0x5F0EF0`）状态机。

用被动探针 Hook `open_menu` 记录真实调谐操作，得到 `kind=4`（传送图）与 `kind=1`（护符界面）。v1.3.8 曾用这两个值在渲染钩子里调用 `open_menu`，但该函数必须在游戏的更新阶段执行；v1.3.12 起所有菜单状态写入已移除，`open_menu` 只保留为被动探针（日志里的 `open_menu kind=N`）。`Ctrl+4` 在 v1.3.19 也不再绑定。

长按 `9` 的稳定点恢复原本只消耗 1 层护盾。本 Mod 在调用 `mio_take_platform_damage(Mio*, Node2*)` 之前，把 `Mio::Life::shield_points`（`Mio+0x784`）与 `additional_shields`（`Mio+0x790`）清零，使同一条恢复路径带着 0 层护盾重生。
偏移同样通过 `GetVariableOffset("Mio","life")` / `("Mio::Life","shield_points")` / `("Mio::Life","additional_shields")` 校验（期望 `0x520` / `0x264` / `0x270`），不匹配则保留原版"只扣 1 层"的行为。

面板为两列布局：左列 `1`–`9`，右列 `Ctrl+0`–`Ctrl+2`。列宽按每行文本估算（CJK 记 15、ASCII 记 8），面板宽度随内容自适应；放不下两列时回退单列。

## 任意位置装卸护符（矩阵判断补丁）

`Tab_trinkets::ui_update`（RVA `0x1795E0`）每帧计算局部"可编辑"标志，三条条件在
`0x17ABE2`–`0x17AC06` 这 36 字节里：

```text
0x17ABE2  cmp dword [game+0x1528], 2     ; Mio::Checkpoint::state._value == 2 ?
0x17ABE9  jne  -> editable = 0
0x17ABEB  mov  rax, [game+0x1530]        ; checkpoint.node
0x17ABF2  test rax, rax ; je -> 0
0x17ABF7  mov  rax, [rax+0x78]           ; Checkpoint_node payload
0x17ABFB  cmp  byte [rax+1], 0           ; disable_trinket_swap
0x17ABFF  sete bl                        ; editable
0x17AC09  mov  [rsp+0x60], bl
```

注意编译器把 `game + 常数` 折叠成了 RIP 相对地址（`0x10F1118 = game + 0x1528`），所以按 `[reg+disp]` 搜索是找不到的。

整块替换（`SetExecutableBytes`，与风力/冰面补丁同一机制）：

| 位置 | 原字节（36） | 补丁后（36） | 作用 |
|---|---|---|---|
| `0x17ABE2` | `83 3D 2F 65 F7 00 02 75 19 48 8B 05 2E 65 F7 00 48 85 C0 74 0D 48 8B 40 78 80 78 01 00 0F 94 C3 EB 02 31 DB` | `BB 01 00 00 00 E9 1A 00 00 00` + `90` × 26 | `mov ebx,1 ; jmp 0x17AC06`，三条条件一起失效 |

原实现（v1.3.17）只 NOP 了 `cmp/jne` 并把 `sete bl` 改成 `mov bl,1`，留下了同一块内的
`test rax,rax ; je -> editable = 0`。`checkpoint.node` 只有在玩家与网点/调谐器交互过之后
才非空，于是"先调谐一次才生效"的残留依赖就来自这里。现在整块替换，既不读也不解引用
`checkpoint.node`。

静态复核：整个 `ui_update` 里解析到 `game+0x1528`（`Mio::Checkpoint::state._value`）和
`game+0x1530`（`checkpoint.node`）的 RIP 相对操作数各只有一处，都在被替换的块内，块后
没有任何代码继续使用 `rax` 里的节点指针。

只改 UI 自己的判断，`mio_body_anim` / `mio_movement` / `Game::update_checkpoints` 等所有其它读写检查点状态的代码不受影响。

**不要**用"改写 `checkpoint.state`"的方式：矩阵在更新阶段读取，渲染阶段才改写永远晚一帧；`mio_body_anim`（`0xA044AB`）每帧把非 3 的值写回 3，两边互相覆盖会让动画状态机每帧翻转（实测严重卡顿）。

## 传送（`Ctrl+3`，原生传送图）与崩溃记录

传送走游戏原生路径，Mod 只置位游戏自己的请求字节，从不直接调用 `Game::open_menu`。

`Game::open_menu` 全镜像只有 4 个调用点，传送图那个在 `Travel_map::pre_sim_update`（`0x17FBCD`）：

```asm
0x17FB9B  cmp  dword ptr [game+0x24E40], 0   ; Game.current_menu == 0 ?
0x17FBA2  sete al
0x17FBA5  cmp  byte  ptr [game+0x2723B], 0   ; Game.open_travel_now != 0 ?
0x17FBAC  setne cl
0x17FBAF  and  cl, al
0x17FBBA  mov  byte  ptr [game+0x2723B], 0   ; 消费请求
0x17FBC1  lea  rcx, [game]
0x17FBC8  mov  edx, 4
0x17FBCD  call Game::open_menu(4)
```

| 步骤 | 位置 | 说明 |
|---|---|---|
| 热键 | `HandleHotkeys`（`Ctrl+3`） | 仅当 `current_menu == 0` 时把 `Game+0x2723B` 置 1，写 breadcrumb 与日志 |
| 消费 | 游戏自己的 `Travel_map::pre_sim_update` | 由它调用 `open_menu(4)`，Mod 不参与 |
| 跟踪 | `HookMapUpdateGameplay` → `ServicePendingTravelMenu` | 字节被清 → 记录耗时与 `pre_sim_update` 调用次数；180 帧未清 → 由 Mod 清回 0 并记日志 |
| 观察 | 同上 | 每帧读 `Game.fast_travel.state._value`，变化时写日志 |
| 探针 | `HookTravelPreSimUpdate` | 只读计数，确认当前位置传送图节点是否在运行 |
| 落地守卫（1） | 代码洞 @`0x5F79BA` | `checkpoint.node` 为空时跳过 `node->payload->state = 0`，非空时与原生一致。跳回地址由**已通过签名校验的 load 地址**推出（`g_travelArrivalLoad + 0x12`），并校验紧随其后的 11 个指令字节与跳回目标的可执行页；v1.3.24–v1.3.30 误把 `g_game`（游戏对象，`base+0x10EFBF0`）当模块基址，导致 **原生传送** 落地跳到 `type_tab` 数据段而 execute 崩溃，v1.3.31 修复 |
| 落地守卫（2） | `HookUpdateFastTravels` | `state == 2 && checkpoint.node == 0` 时把 `dest_checkpoint` 清零一次，让游戏用 `find_checkpoint(id)` 重新校验；解析失败走游戏自带的安全分支 `0x5F8012 → 0x5F7A15` |

> v1.3.31 修复：代码洞的跳回地址此前错误地用了 `g_game + 0x5F79CC`
> （`g_game` 是模块基址 `+0x10EFBF0` 的游戏对象），实际落在 `type_tab` 数据页，
> 只有走到非空节点分支的原生传送才会触发。现在改为从签名校验过的
> `g_travelArrivalLoad` 推导 `+0x12` 的目标，并校验 `0x5F79C1` 起 11 字节原样、
> 目标在可执行页内；任一不满足就停用该补丁并写日志。

实测数据（`initialized=1`、`count=18`、`capacity=32`）：传送表在正常游玩时已经是初始化好的，
`Checkpoint_info` 的 `id` / `map_world_pos` / `discovered` / `can_travel` 都能读出，可用于前置校验。

相关数据（`structs.json` 校验，并与 `Game::fast_travel_to` 反汇编一致）：

| 字段 | 偏移 |
|---|---|
| `Game.travel_map` | `Game+0x26EE8`（`TNode<Travel_map>`，载荷 `+0x78`） |
| `Travel_map.initialized` | 载荷 `+0x00` |
| `Travel_map.checkpoints` | 载荷 `+0x08`，`Array` = `{u32 count @0, u32 capacity @4, T* data @8}` |
| `Checkpoint_info` | 步长 `0x50`：`id` `+0x00`、`map_world_pos` `+0x18`、`in_game_object` `+0x28`、`discovered` `+0x38`、`can_travel` `+0x39`、`neighbors` `+0x40` |
| `Game.fast_travel` | `Game+0x24BA0`：`state._value` `+0x08`、`world_dest` `+0x0C`、`start_checkpoint` `+0x18`、`dest_checkpoint` `+0x20`、`fast_travel_id` `+0x28` |

`Game::update_fast_travels`（RVA `0x5F7900`）到达阶段（`state == 2`）会：校验 `dest_checkpoint` 非空 →
`Save_entry_id::get` → `Game::set_checkpoint` → `lock_mio_at_checkpoint` → 若 `fast_travel_id` 是特定 14 字符 id 再 `Mio::reset_health`。
`Game::fast_travel_to(String const&)`（RVA `0x5E33A0`）则先在 `Checkpoint_info.neighbors` 上做图搜索，
所以**传送表/邻接表未初始化完整时，传送会在游戏自己的代码里解引用空节点**——这正是崩溃记录器要抓的东西。

崩溃记录器（`runtime.cpp`）：`SetUnhandledExceptionFilter` 安装于 `ModInit`，内部只用静态缓冲与 Win32 文件 API，
不分配内存、不构造需要析构的对象；写完 `crash.log` 后调用上一个过滤器，保证游戏自带的崩溃上报仍然生效。

## Mod 自绘护符编辑器（原 `Ctrl+4`，v1.3.19 停用）

在被 `Ctrl+6` 取代之前，这个编辑器是唯一不依赖游戏 UI 的装卸路径，代码仍在 `game_hooks.cpp`，
由 `constexpr bool kEnableLoadoutEditor = false` 关闭。

实现要点：

- `kTrinketTable`：42 项 `{id, cost}` 常量表，`id` 为裸 ID（`GLIDE_STATIC` … `HUD`）；
- `EnsureTrinketIds()`：把每项拼成 `TRINKET:<ID>` 的 `GameString`，带 `isStatic = 1`，避免游戏释放静态内存；
- 已装判断走 `Mio::has_trinket_equiped` 的原始函数指针（绕过 `ForcedTrinketKind` 的强制生效，保证显示的是真实状态）；
- 装卸直接调用 `Mio::equip_trinket` / `Mio::unequip_trinket`（RVA `0x9E1560` / `0x9E1A10`，入口 16 字节签名校验）；
- 覆盖层用 `ImGui::GetForegroundDrawList()` + `AddRectFilled` / `AddText`，`↑ ↓ ← → Enter` 由 `ImGui::IsKeyPressed` 处理，不写存档、不改槽位。

停用原因：`Ctrl+6` 直接复用游戏矩阵后，自绘界面成为纯冗余（还额外抢输入、加一层绘制）。
恢复方式：把 `kEnableLoadoutEditor` 改为 `true` 并重新编译；`equip/unequip` 目标解析与 42 项表都还在初始化流程里。

## 护符 ID 的两种形式

游戏查护符时两种写法都会出现：`Mio::has_trinket`（快速哈希查询）的调用方传**带前缀**形式，例如 `Game::update_analyzer` 传 `"TRINKET:ANALYZER"`；`has_trinket_slow` / `has_trinket_equiped` 则两种都接受（内部判断前 8 字节是否为 `TRINKET:`）。

因此强制某个护符为"已装备"时必须同时匹配两种形式，否则会漏掉某些读取方——`Ctrl+5`（分析仪）最初失效就是因为只匹配了裸 ID `"ANALYZER"`。现在由 `ForcedTrinketKind()` 统一处理，`has_trinket` / `has_trinket_equiped` / `has_trinket_slow` 三个入口共用。

## 帧耗时实测（v1.3.17 诊断构建）

一次带 QPC 埋点的构建测得的每帧开销（全功能开启，60 FPS，`frameMs=16.65`）：
`Game::update_analyzer` 0.01 ms、`Hud::render` 0.04 ms、`reveal_explored_fog_of_war` 0.01 ms、
本 Mod 面板 0.13 ms，合计约 0.18 ms（约一帧的 1%）。据此确认"游戏卡顿"不会来自这些钩子，
并删除了 `Ctrl+2` 每帧刷雾的优化计划（收益仅 0.01 ms，不值得增加改动风险）。

## 护符槽位消耗为原值的 1/5

游戏通过统一的 `trinket_slot_cost(String const&)` 取得护符槽位值。替代函数先调用原函数，再对返回的整数执行 `originalCost / 5`。

菜单显示、装备合法性判断和已用槽位合计都会读取这个统一结果。负数的增槽护符也使用相同运算，所以符号保持不变；当前 42 个护符的原始值都是 5 的倍数，不会出现整数截断误差。

Hook 会始终安装，但功能状态默认开启，并可用 `Ctrl+0` 切换。关闭时直接返回原函数值，开启时返回 `originalCost / 5`；状态写入配置，并显示在面板的 `Ctrl+0 护符槽位消耗 /5` 一行。它不是一次性存档修改，卸载或禁用 Mod 后会重新使用原函数返回值。

## 护符具体数值说明

游戏会通过 `Loca::try_translate(String const&)` 和 `Loca::translate(String const&, Language, String const&)` 两条路径取得本地化文本。Mod 同时 Hook 两条路径，并先检查请求键是否精确属于 `ITEM_DESCRIPTION_TRINKET:<ID>` 的 42 项审核清单。

匹配时，Mod 按与游戏内面板共用的 `language=auto|zh-CN|en-US` 设置返回已经批准的简中或英文 UTF-8 文本；未匹配的键无条件调用原函数。替换字符串编译在 DLL 的只读静态存储期数据中，并把游戏字符串的静态标志设为 1，因此游戏不会尝试释放这块内存。该实现不修改 `.gin` 资源、原始本地化 CSV 或存档，卸载 Mod 后立即恢复原文。

## 数字键 1：取消受伤判定

数字键 1 同时控制两个入口：

- 普通敌人攻击进入 `mio_take_damage`。
- 坠落、尖刺和击杀区等平台死亡进入 `mio_take_platform_damage`。

开启后，两个替代函数都在原函数执行前直接返回，因此扣血、击退、受伤动画和相应死亡流程都不会发生。关闭后，所有参数不经修改地传给原函数。

这也会跳过平台复位；长按数字键 9 的主动恢复使用独立放行标志，不受该开关阻挡。

## 数字键 2：受到的战斗伤害归零

`mio_take_damage` 以只读 `Damage_info` 接收普通攻击信息。开启后，Mod 复制一份局部对象，然后：

- 把 `damage` 改为 `0.0`；
- 设置游戏已有的 `Harmless` 标志；
- 清除可能直接终结角色的 `Finisher` 标志；
- 用副本调用原伤害函数。

因此一般受击流程仍由游戏执行，但生命值不会减少。平台死亡入口没有数值型 `Damage_info`，所以数字键 2 不处理坠落或击杀区；这类判定由数字键 1 处理。两项同时开启时，数字键 1 的提前返回优先。

## 数字键 3：无限二段跳

在每次 `update_jump(Mio*)` 执行前，Mod 读取游戏自身的 `falling` 标志与剩余空中跳跃次数。仅当 `falling == true`、功能已开启且次数恰好为 0 时，把次数补回 1。

随后仍调用原版更新函数，因此输入、速度、动画、音效和特效都由游戏处理。一次空中跳跃消耗机会后，后续满足上述条件的更新帧会再次补回 1。关闭功能时不会主动扣除已经补回的机会，避免误删原版本来合法的跳跃次数；它会在使用或落地后自然回到原版状态。

## 数字键 4：能量消耗为 0

能量消费分为两处：

- `update_hook(Mio*)` 负责发夹的一次性门槛检查与扣能。
- `update_charge(Mio*)` 在 `Mio::Glide::state == 1` 或 `Mio::Spider::state == 1` 时执行共用的逐帧扣能，分别对应滑翔和贴墙；同一函数还负责落地回充。

发夹 Hook 保存调用前的 `Mio::Charge::charge`，低于原生门槛 1 时临时设为 1，执行完整原函数后恢复保存值，因此只抵消消费，不跳过动作状态机、动画、命中或特效。

统一能量 Hook 则在调用 `update_charge` 前保存能量，并确保非抽能帧至少保留 1 点。原函数返回后：

- 如果能量增加，保留原函数结果，所以落地回充照常工作。
- 如果能量因滑翔或贴墙消费而下降，恢复到调用前的受保护值。
- 如果 `steal_this_frame` 或 `was_stolen` 表明该帧来自敌人抽能，则不恢复下降。

读取到非有限浮点数时两个 Hook 都不会临时改写，只调用原函数。

## 数字键 5：玩家造成的伤害倍率

游戏把战斗命中统一压入 `Array<Combat_hit>::push(Combat_hit)`。`Combat_hit` 中的伤害由四个浮点字段组成，原版最终公式为：

```text
(base + upgrade) × modifier × acc_percent
```

选中非 1x 倍率时，Mod 先复制整个 `Combat_hit`，只执行：

```cpp
copy.damage.modifier *= selectedMultiplier;
```

然后把副本交给原入队函数。只缩放 `modifier` 可以令最终结果准确乘以一次目标倍率，不会把基础、升级或累计百分比重复放大；调用者提供的原对象也不会被改写。

为了避免放大敌人对 Mio 的伤害，替代函数还会：

1. 只处理全局 `Game::combat.hits` 主队列，跳过同类型的其他数组。
2. 直接排除 victim 为 Mio 节点或其子节点的命中。
3. 先通过 `Combat_system::get_fighter` 查询 attacker；若已注册为 Fighter，再用 `get_real_damage_dealer` 追溯代理或生成物的真实攻击者。
4. 只有真实 Fighter 的 `root` 或 `node` 属于 Mio 时才缩放；查不到 Fighter 时，才以 attacker 是否属于 Mio 节点树作为保守兜底。

该入口覆盖普通斩击、钩斩以及进入 `Combat_hit` 管线的投射物、爆炸和持续伤害。绕过该队列、直接调用 Boss 生命值接口或直接改生命值的特殊脚本伤害不会被这个 Hook 看到；来源 Fighter 已销毁的延迟伤害也会保守地保持原值。

数字键 5 按 `0.5x、1x、1.5x、2x、3x、5x` 的顺序循环，索引以原子整数保存，默认值为 1x，因此第一次按下会切换到 1.5x。

## 数字键 6：忽略风力

游戏每帧先调用 `update_spider(Mio*)`，之后调用 `mio_movement(Mio*)`。后者会在函数内部重新搜索风区、重建 24 字节的 `Mio::Loco::Fan`，并在同一次调用的后半段把推/拉目标速度、加速度和减速摩擦写回玩家速度。因此只在函数调用前后清状态会被内部重建覆盖。

当前实现控制 `mio_movement` RVA `0x9EC160` 处栈门控赋值的立即数字节：

- 原版字节为 `0`，风区命中后会继续执行 RVA `0x9EF5A8..0x9EF859` 的最终速度修正。
- 开启忽略风力时把该立即数改为 `1`，原函数在 RVA `0x9EF594` 走已有的跳过分支，推力、拉力、滑翔风速和减速均不进入最终速度。
- 关闭时原子地恢复为 `0`，下一帧立即回到原版计算。

`update_jump`、`update_spider` 和 `mio_movement` 周围仍会清除跨帧 `Fan` 状态，避免开关刚打开时上一帧的风力摩擦继续作用一次。补丁只存在于当前进程，不修改地图、可执行文件或存档。

## 数字键 7：忽略冰面

冰面同样会在 `mio_movement` 内部重建。地面碰撞标志的第 2 位表示冰材质；RVA `0x9ECE6E` 和 `0x9ECE89` 的两条 `and esi, 4` 分别覆盖不同的接地路径，结果随后写入 `Mio::Loco::Ice::on_ice`，并在同一次函数调用后半段参与摩擦、控制和制动计算。

开启忽略冰面时，两条指令的掩码立即数都从 `4` 改为 `0`。指令结构和控制流保持不变，但两条路径提取到的冰面位恒为 0，因此后半段不会重新进入冰面逻辑。关闭时两个字节都恢复为 `4`。

作为跨阶段兜底，共用清理函数还会：

- 清除 `Mio::Loco::ground_flags` 的冰材质位 `0x4`；
- 清零 8 字节 `Mio::Loco::Ice`，覆盖 `on_ice`、`slide_pose`、`braking` 和 `air_control_loss`；
- 在 `update_jump` 前、`update_spider` 前后以及 `mio_movement` 前后执行。

这样开关刚打开时不会残留上一帧的冰面控制；关闭后字节和状态写入都停止，原函数会自然重新检测脚下材质。

## 数字键 8：金钱倍率

倍率按 `1x、2x、3x、5x、10x、20x、50x` 循环。实现没有修改存档余额，也没有把每个生成接口一概放大：

1. 进入 `Loot::spawn(...)` 时增加一个线程局部的“战利品生成深度”计数。
2. 原函数完成基础掉落、随机范围、`MORE_SCRAPS` / `LESS_SCRAPS` 等原版护符修正后，会调用 `Fx_system::spawn_death_coins_fx(..., count, ...)`。
3. 只有该调用发生在战利品生成上下文内时，才把最终 `count` 乘以所选倍率；使用 64 位中间值并钳制到 `uint32_t` 上限。
4. 离开 `Loot::spawn` 后立即减少线程局部计数。

因此倍率作用在所有原版掉落修正之后，同时不会误放大商店消费、主动花费、死亡丢失或单纯播放同类液滴特效的调用。

## 长按数字键 9：返回附近稳定点

按键必须连续按住 1500 ms，松开后才会重新武装。达到阈值后，Mod 调用游戏自带的两参数 `mio_take_platform_damage(Mio*, Node2*)`；这个重载内部会以固定平台恢复类型调用完整入口并回到附近稳定点，不走普通战斗扣血，也不是 `mio_teleport_to_checkpoint` 的存档点传送。

若数字键 1 正在阻止平台伤害，调用前会设置一个仅当前线程、仅本次调用有效的放行标志。完整平台伤害 Hook 只为这次主动恢复调用原函数，完成后立即清除标志。

## 游戏内按键与右上角面板

Mod 拦截 `ImGui::Render()`，在游戏提交当前帧之前：

1. 检测主键盘和小键盘的 `0..9`。0–8 使用按下边沿，9 使用连续按住时间；`Ctrl+0` 在 0 的同一按下边沿优先切换护符 `/5`，不会同时隐藏面板。只有 MIO 窗口位于前台时响应；失焦时同步锁存状态并清除长按进度。
2. 使用 `ImGui::GetMainViewport()` 的 `WorkPos` 和 `WorkSize` 计算右上角坐标。
3. 通过游戏自己的 `GetForegroundDrawList()`、`AddRectFilled()` 和 `AddText()` 绘制面板；简中时使用接收 `ImFont*` 的显式字体重载。

普通数字键 0 只切换面板可见性；`Ctrl+0` 切换护符 `/5`。该状态按用户要求不显示在面板中。

所有可切换状态都存入 `MIO/modconfig/mio-qol/settings.ini`，下一次启动时读回。

## 面板语言

安装器和 Mod 共用 `settings.ini` 的 `[ui] language`：

- `auto`：读取 `GetUserDefaultUILanguage()`；Windows UI 主语言为中文时使用简体中文，否则使用英文。
- `zh-CN`：固定简体中文。
- `en-US`：固定英文。

运行时不维护第二份语言状态。面板绘制和 42 条护符数值文本都调用同一个有效语言解析函数，所以安装器选择、面板和替换文本保持一致。手动安装缺少该键时按 `auto` 处理。

简中模式还 Hook `ImFontAtlas::Build()`。在原图集构建前，Mod 先检查图集中是否已有能同时显示“中”和“开”的字体；若没有，则按 `NotoSansSC-VF.ttf`、`msyh.ttc`、`Deng.ttf`、`simhei.ttf`、`simsun.ttc` 的顺序，从 Windows 字体目录选择首个可用文件，并用 ImGui 自带的 `GetGlyphRangesChineseSimplifiedCommon()` 注册 24 px 字体。构建完成后面板通过显式字体 `AddText` 重载绘制 UTF-8 文本。字体文件只读使用，不复制进 Mod，也不写入游戏资源。

## 兼容性保护

安装 Hook 前，Mod 会核对：

- `mio.exe` 的 PE 时间戳和映像大小；
- Modding API 返回的函数 RVA；
- 28 个 Hook/辅助函数入口的 16 字节机器码签名；
- 风力最终速度门控的 1 个立即数字节，以及冰面材质掩码的 2 个立即数字节；
- 全局 `game` 对象、`Mio`、`Mio::Loco::Ice`、`Mio::Loco::Fan`、`Combat_system`、`Combat_hit`、`Damage`、`Fighter` 和 `ImGuiViewport` 的关键偏移。

要求的 Hook 任一项不一致时，这些 Hook 和 3 个内部补丁都不会启用，避免游戏更新后继续执行旧地址。

## 建议阅读顺序

一个第一次接触本项目、但有一般 C++ 能力的人，可以按下面的顺序阅读：

1. README.md：先了解用户能看到的功能、按键和安装方式。
2. 本文：建立整体架构、生命周期、ABI 和安全边界。
3. src/mod.cpp：入口很短，可确认 Loader 怎样把控制权交给 Mod。
4. src/runtime.h 和 runtime.cpp：理解所有开关、默认值、INI 格式和语言选择。
5. src/game_hooks.cpp 的类型定义、常量和 Install：先理解游戏侧 ABI 与验证，再看各个 Hook。
6. src/game_hooks.cpp 的 HookTrinketSlotCost 到 HookPushCombatHit：逐项对应本文功能章节。
7. src/charm_texts.cpp：查看 42 条文本怎样以静态生命周期返回给游戏。
8. installer/installer.cpp：查看游戏发现、在线依赖修复、资源写入、备份与卸载。
9. CMakeLists.txt 和 scripts：最后理解可复现构建、打包和私有目标。

game_hooks.cpp 较长，但结构是有意集中设计：游戏结构、函数签名、RVA、签名、全局原函数指针和 Hook 安装必须同步审查。把这些内容分散到多个翻译单元会使一次游戏版本适配更容易漏改。

## 核心运行状态和配置键

Runtime 中的状态全部是进程内原子变量。LoadSettings 在 Hook 安装前读取，按键变化后 SaveSettings 立即写回。

| 运行变量 | INI 键 | 默认值 | 控制方式 | 说明 |
|---|---|---:|---|---|
| reducedCharmCost | reduced_charm_cost | 1 | Ctrl+0 | 护符槽位除以 5；不显示在面板 |
| noHit | no_hit | 0 | 1 | 普通和平台受伤入口直接返回 |
| zeroDamage | zero_damage | 0 | 2 | 普通战斗 Damage_info 副本归零 |
| infiniteDoubleJump | infinite_double_jump | 0 | 3 | 空中次数为 0 时补回 1 |
| zeroEnergyCost | zero_energy_cost | 0 | 4 | 发夹、滑翔、贴墙消费归零 |
| outgoingDamageMultiplierIndex | outgoing_damage_multiplier_index | 1 | 5 | 0..5 对应 0.5、1、1.5、2、3、5 倍 |
| ignoreWind | ignore_wind | 0 | 6 | 风力字节门控和 Fan 状态清理 |
| ignoreIce | ignore_ice | 0 | 7 | 两个冰面掩码和 Ice 状态清理 |
| liveMapReveal | live_map_reveal | 1 | Ctrl+2 | 打开地图时提交一次已探索迷雾 |
| forceSelfAwarenessHud | force_self_awareness_hud | 1 | Ctrl+1 | `has_trinket("HUD")` 与 `has_trinket_equiped("TRINKET:HUD")` 恒为真 |
| moneyMultiplierIndex | money_multiplier_index | 0 | 8 | 0..6 对应 1、2、3、5、10、20、50 倍 |
| overlayVisible | overlay_visible | 1 | 0 | 右上角面板显示状态 |
| uiLanguage | ui/language | auto | 安装器 | auto、zh-CN 或 en-US |

数字键 9 没有持久状态。它使用当前按住时间、是否已经触发和进度三个瞬时变量；松开、失焦或完成触发都会重置。

设置写入采用 Win32 Profile API。写文件失败不会改变当前进程已经切换的功能，但下次启动会回到磁盘中的旧值。倍率索引越界时，伤害倍率回到索引 1，金钱倍率回到索引 0。

## 游戏 ABI 和关键结构

本项目没有包含游戏官方头文件，而是只声明实际需要读取或复制的最小前缀结构。所有结构都在 x64 MSVC ABI 下工作。

| 类型 | 已验证大小或偏移 | 用途 |
|---|---|---|
| Vec3 | 12 字节 | 受击方向、掉落位置和速度参数 |
| GameString | 16 字节 | 指针、长度和静态标志 |
| DamageInfo | 32 字节 | 玩家受到伤害的只读输入副本 |
| Damage | 16 字节；modifier 位于 0x08 | 玩家造成伤害倍率 |
| CombatHit | 0x70 字节；damage 位于 0x38 | 战斗命中整体复制 |
| CombatHitArray | 16 字节 | 确认目标是全局主命中队列 |
| FighterPrefix | root 位于 0x08，node 位于 0x10 | 追踪真实伤害来源 |
| ImGuiViewportPrefix | WorkPos 0x18，WorkSize 0x20，DpiScale 0x28 | 面板定位与缩放 |
| ImFontAtlasPrefix | fonts 位于 0x48 | 查找或注入中文字体 |
| ImGuiIOPrefix | fonts 位于 0xA0 | 取得当前字体图集 |

Modding API 返回后还会逐项核对以下运行偏移：

| 所属结构 | 字段 | 期望偏移 |
|---|---|---:|
| Mio | jump | 0xB9C |
| Mio::Jump | remaining | 0x00 |
| Mio | loco | 0x8B8 |
| Mio::Loco | falling | 0x10 |
| Mio::Loco | ground_flags | 0x3C |
| Mio::Loco | ice | 0x104 |
| Mio::Loco::Ice | on_ice | 0x00 |
| Mio::Loco::Ice | air_control_loss | 0x04 |
| Mio::Loco | fan | 0x10C |
| Mio::Loco::Fan | active | 0x00 |
| Mio::Loco::Fan | friction | 0x14 |
| Tracked<bool> | _value | 0x08 |
| Mio | charge | 0x21D58 |
| Mio::Charge | charge | 0x00 |
| Mio::Charge | was_stolen | 0x08 |
| Mio::Charge | steal_this_frame | 0x09 |
| Game | mio | 0x60 |
| Game | combat | 0x24EA0 |
| Mio | node | 0x2F8 |
| Combat_system | hits | 0x38 |
| Combat_hit | victim_node | 0x08 |

全局 game 的静态变量 RVA 必须是 0x10EFBF0。代码先取得全局对象，再派生 Mio、Combat_system 和主 CombatHitArray；任何一级为空或偏移不匹配都会终止安装。

DamageInfo 标志中，Harmless 是 0x02，Finisher 是 0x10。伤害归零会设置前者并清除后者，而不是凭空新增游戏不认识的标志。

## 地址解析和 Hook 清单

安装阶段从 mio-modding-api.dll 取得三个导出：

- GetMethodOffset：由完整反编译签名取得方法 RVA。
- GetStaticVariableOffset：取得全局 game RVA。
- GetVariableOffset：取得结构字段偏移。

源码中的完整签名字符串必须和当前 API 数据库完全一致。得到 RVA 后仍会要求它等于本版本记录的值，并比较入口前 16 字节。因此 API 数据库被换成别的版本时，不会仅因为名字相同就通过。

17 个 Hook 的当前入口如下：

| Hook 目标 | RVA |
|---|---:|
| trinket_slot_cost | 0x62D840 |
| Mio::has_trinket | 0x9CFAF0 |
| Mio::has_trinket_equiped | 0x9E1130 |
| Game::reveal_explored_fog_of_war | 0x5E3380 |
| map_update_gameplay | 0xA2C1A0 |
| Loca::try_translate | 0x5B7470 |
| Loca::translate | 0x5B7510 |
| mio_take_damage | 0x9FA580 |
| mio_take_platform_damage 完整重载 | 0x9FBFB0 |
| update_jump | 0x9D02E0 |
| update_charge | 0x9CF300 |
| update_hook | 0x9DCC00 |
| update_spider | 0x9D9BC0 |
| mio_movement | 0x9EA150 |
| Loot::spawn | 0x5E7270 |
| Fx_system::spawn_death_coins_fx | 0xAFC780 |
| Array<Combat_hit>::push | 0x351970 |
| ImFontAtlas::Build | 0x498DD0 |
| ImGui::Render | 0x442C60 |

辅助调用目标包括两参数平台恢复、Fighter 查询、真实攻击者追踪、节点祖先判断、迷雾提交、ImGui 绘图与字体函数。它们也全部接受 RVA 和 16 字节签名验证，只是不交给 MinHook。

风力补丁字节位于 0x9EC164，原值 0x00，启用值 0x01。冰面补丁字节位于 0x9ECE70 和 0x9ECE8B，原值均为 0x04，启用值均为 0x00。开关关闭时恢复原值。SetExecutableByte 同时接受原值和当前目标值，若发现第三方组件写入了其他值，会拒绝覆盖。

## 对象所有权和线程边界

- ModInit 由 Loader 线程调用，但复杂初始化在新线程执行。
- 功能 Hook 在游戏自己的调用线程中执行，不创建每帧工作线程。
- g_allowForcedPlatformDamage 是 thread_local，确保长按 9 的一次放行不会影响其他线程的伤害判定。
- g_lootSpawnDepth 是 thread_local，确保只有同一线程、同一 Loot::spawn 调用链中的液滴数量被放大。
- DamageInfo 和 CombatHit 都先完整复制，再改副本并调用原函数；不修改调用者持有的只读对象。
- 护符替换字符串是 DLL 静态存储期对象，GameString 的静态标志告诉游戏不要释放其指针。
- 中文字体对象由游戏 ImFontAtlas 持有；Mod 只缓存指针和对应图集，不自行释放。
- 当前 Loader 模式下 DLL 在游戏进程生命周期内常驻。项目没有支持热卸载的 Unhook 入口；不要在游戏运行中手动卸载 DLL。

## 安装器运行环境清单

公开安装器固定校验以下文件。大小和哈希同时匹配才认为依赖可直接使用。

| 文件 | 字节数 | SHA-256 |
|---|---:|---|
| winhttp.dll | 374784 | 27ADA8E5EAB7F54695CECF116202E1E628778CE20700D2153090EBC303540913 |
| mio-modding-api.dll | 1157632 | 14FDF63C245D72CBF4C0CDA8F544ED289978E6A6E84CBB901DD76701FCE1CF68 |
| mod.json | 150 | 2AB875FE14564800F044CE8E3AF4DF9B200D62AA9118303E04335DDE39486C77 |
| methods.json | 7558136 | 4186C1007EB3C6C5EE5D8F98CEFAEDBBC650D2B54F734D4F5DC06DC72A224826 |
| structs.json | 5282508 | 4B9AFE9B03FB778993F18B98B99C4CFCDB02DFCF51779C2B43C840C297EC2256 |
| variables.json | 159407 | B3B40092551C8560BB0F4B96E92558B25CAF914BAE4993B174DD25D7F7CC2574 |

官方下载包本身也固定校验：

| Release 资产 | 字节数 | SHA-256 |
|---|---:|---|
| Loader 1.0.2 winhttp.dll | 374784 | 27ADA8E5EAB7F54695CECF116202E1E628778CE20700D2153090EBC303540913 |
| API 0.1.1 mio-modding-api.zip | 2152741 | D58085D1854F357CB0F550A9AAE820F0416B919AE06D4C782F2354FC1E0E8517 |

WinHTTP 首选当前用户的显式系统代理，否则使用 Windows 自动代理模式。GitHub Release 跳转由 WinHTTP 自动跟随。下载和解压都发生在随机临时目录；API 使用 Windows 自带 tar.exe，并通过 CREATE_NO_WINDOW 隐藏子进程。成功或失败后都会尝试清理临时目录。

## 从总存档恢复项目

总存档是唯一需要长期保留的文件，解压后会得到完整 mio-qol-mod 目录。恢复步骤：

1. 先用同名 .sha256.txt 中的值校验总 ZIP。
2. 完整解压，必须保留隐藏的 .git 目录。
3. 在仓库根目录运行 git status 和 git log --oneline --decorate。
4. v1.3.1 标签应指向发布提交 7f365ba；后续仅文档提交可能位于 main 更前方。
5. 检查 docs/TECHNICAL.md、docs/CHARMS.md 和 docs/CHARM_TEXT_REVIEW.md。
6. 若只想安装，运行 private-release 中的私有完全离线 EXE。
7. 若要重新编译，安装 Visual Studio C++ Build Tools 后执行 scripts/build.ps1。

总存档包含：

- 完整 Git 对象库、分支和标签；
- 本项目源码、MIT 许可证和第三方许可证；
- MinHook 1.3.4 的 vendored 源码；
- 三份 Markdown 文档；
- dist 中的公开安装器、DLL、清单、Release ZIP 和哈希；
- private-release 中的离线安装器、运行环境快照和哈希；
- 构建与版本验证脚本。

总存档有意不包含 build 和下载缓存，因为它们可由源码重建；private-release 的运行文件则不可省略，因为它们是离线恢复所需材料。

## 重新构建环境

最低实际需求：

- Windows x64；
- Visual Studio Build Tools，包含最新 x64/x86 MSVC 生成工具；
- Windows 10 或 Windows 11 SDK；
- 用于 Windows 的 C++ CMake 工具和 Ninja。

不需要另外安装 vcpkg 或 MinHook，MinHook 已位于 third_party。build.ps1 会通过 vswhere 找到最新 Visual Studio，调用 VsDevCmd 设置 x64 环境，并使用 VS 自带 CMake 与 Ninja。Release 目标使用 C++20、静态 MSVC 运行库、Unicode 和 UTF-8 源码选项。

构建后先运行 scripts/verify-game.ps1。只有当前 mio.exe 哈希、PE 和全部签名通过，才应进入游戏测试。package.ps1 会重新构建、复制公开产物并生成 SHA256SUMS。

私有离线目标需要 private-release/runtime 保持原布局。CMake 会在配置阶段检查 6 个文件是否都存在，再把它们作为 RCDATA 编入专用 EXE。

## 适配未来游戏版本

游戏更新后不要先删除旧签名或降低验证强度。建议流程：

1. 备份新旧 mio.exe、API JSON 和一份可测试存档。
2. 计算新 mio.exe SHA-256、PE 时间戳和 SizeOfImage。
3. 使用匹配新游戏版本的 MIO Modding API 数据库。
4. 逐个确认 game_hooks.cpp 中完整方法签名是否仍能被 GetMethodOffset 找到。
5. 反汇编每个旧目标，确认函数语义、参数 ABI 和返回值没有变化，再记录新 RVA 和前 16 字节。
6. 重新确认所有成员偏移；不要只根据字段名假定结构布局稳定。
7. 单独分析风力门控和两条冰面掩码。它们是函数内部字节，不由 API 命名，最容易随编译器优化变化。
8. 更新 scripts/verify-game.ps1，使离线验证和运行时验证使用同一组新常量。
9. 先只启用 Hook 安装和日志，再逐项测试 0 到 9、Ctrl+0、42 条护符文本和中文字体。
10. 完成公开/私有安装器测试后提升补丁版本，更新文档、提交、标签和 Release。

如果新版本把某个统一入口拆成多个入口，应增加明确的多点 Hook，不要用宽泛内存扫描匹配第一处相似指令。若函数签名或结构语义不能确认，应保持该功能禁用。

## 发布前测试矩阵

每次修改至少完成以下检查：

| 类别 | 检查 |
|---|---|
| 源码 | Release 编译无项目代码警告，git diff --check 通过 |
| 游戏版本 | verify-game.ps1 全部目标 PASS |
| 启动 | Loader、API、Mod 正常加载，控制台被隐藏，日志无 Hook 错误 |
| 面板 | 中英文、24 px 中文字体、右上角定位、主键盘和小键盘数字键 |
| 护符 | Ctrl+0 开关、菜单显示、合法性和总消耗一致；42 条说明逐项抽查 |
| 防护 | 取消受伤、伤害归零、平台伤害优先级、长按 9 放行 |
| 移动 | 二段跳、发夹、滑翔、贴墙、落地回充、敌人抽能、风和冰 |
| 战斗 | 六档玩家伤害倍率，确认敌人对玩家伤害未被放大 |
| 经济 | 七档掉落倍率，确认商店消费和死亡损失不变 |
| 配置 | 退出重开后所有开关、倍率、面板和语言恢复 |
| 安装器 | 无依赖假目录在线安装、已有依赖更新、错误哈希修复、卸载保留设置 |
| 私有包 | 离线安装器在无网络环境安装完整运行环境 |
| 存档 | Release ZIP 和总存档解压成功，内部 SHA 清单与 git fsck 通过 |

## 常见故障定位

### 启动时出现控制台

Loader 早于 Mod 执行，窗口可能短暂出现。若一直存在，先确认 mio-qol.dll 是否真正加载；Mod 没有加载时不可能隐藏 Loader 控制台。

### 面板不出现或所有功能无效

查看 Loader 控制台日志或调试输出。最常见原因是 API 未加载、游戏 PE 不匹配、方法 RVA 不匹配、结构偏移不匹配或入口签名变化。不要绕过这些检查。

### 安装器下载失败

确认能访问 GitHub，检查系统 HTTP 代理，并确认系统时间和 TLS 正常。安装器不会在哈希失败时继续安装。Windows 缺少 System32/tar.exe 时也会明确报错。

### 中文出现方框

检查 Windows 字体目录是否至少存在 Noto Sans SC、微软雅黑、等线、黑体或宋体之一。Mod 只读取系统字体，不随包携带字体。若字体图集已经由其他组件构建，需确认 ImFontAtlas::Build Hook 是否在首次构建前安装。

### 护符文本没有替换

只替换 ITEM_DESCRIPTION_TRINKET 命名空间下审核清单中的 42 个精确键。游戏语言设置不单独决定替换语言，实际语言取 settings.ini 的 ui/language。检查键名、配置和两个 Loca Hook 是否都已安装。

### 风或冰再次失效

先用 verify-game.ps1 检查三个内部字节。函数入口仍相同不代表内部优化布局不变；若字节变化，必须重新反汇编确认门控含义。

### 想彻底卸载

安装器的一键卸载只删除本 Mod，故意保留 Loader/API、settings.ini 和备份。若要恢复到完全未安装状态，应在游戏关闭后手动处理这些保留项，并先备份设置；不要在游戏运行时删除 DLL。

## 许可证和长期保存说明

本项目源码使用 MIT License。MinHook 按其 BSD 2-Clause 许可证保留在 third_party，并在 THIRD_PARTY_NOTICES.md 记录。MIO Mod Loader 仓库没有明确许可证，因此公开仓库和公开 Release 不复制其二进制；公开安装器只从上游官方 Release 按固定哈希取得。私有总存档中的完整离线运行环境仅作为作者个人恢复材料。

几年后如果上游仓库消失，私有离线安装器和 runtime 快照仍可恢复当前已验证环境；如果游戏版本变化，则必须按照上面的版本适配流程重新验证，不能把旧地址直接用于新 mio.exe。
