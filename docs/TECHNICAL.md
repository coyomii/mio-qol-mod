# 技术文档：代码架构与实现细节

本文是 MIO QoL Mod 1.3.1 的完整技术说明，覆盖源码分层、DLL 加载、地址与签名验证、功能 Hook、配置持久化、双语界面、安装器、构建和发布。护符逐项数据与审核文本不在本文重复，分别见 [CHARMS.md](CHARMS.md) 和 [CHARM_TEXT_REVIEW.md](CHARM_TEXT_REVIEW.md)。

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
    │  ├─ game_hooks.h/.cpp   游戏 ABI、地址验证、15 个 Hook、3 个字节补丁、按键和面板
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
              -> 创建并一次性启用 15 个 MinHook
              -> 按当前设置应用风力/冰面字节
              -> Runtime::hooksReady = true

DllMain 只记录模块句柄、切换运行标志并禁用线程通知，不在 Loader 锁内做地址扫描或 Hook。真正的初始化从 ModInit 创建的线程执行，避免在 DLL 入口中调用复杂系统或游戏逻辑。

所有可切换状态都存放在 Runtime 命名空间的原子变量中。游戏逻辑 Hook、ImGui 帧 Hook 和设置保存可能处于不同调用点，使用原子变量可以避免普通数据竞争；Hook 安装错误字符串则由互斥锁保护。

## Hook 与辅助函数分工

15 个实际改写入口如下：

| 入口 | 用途 |
|---|---|
| trinket_slot_cost | 护符槽位原值除以 5 |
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

配置 CMake 时开启 MIO_QOL_BUILD_PERSONAL_FULL_INSTALLER=ON，并把 MIO_QOL_RUNTIME_ROOT 指向已有完整运行环境，会额外构建 MIO-QoL-Personal-Full-Installer-v1.3.1.exe。该目标通过资源 ID 201–206 内嵌 Loader/API，完全离线安装；它只进入本地总备份，不进入 Git、GitHub 或公开 Release。

## 构建与产物

公开构建：

    ./scripts/build.ps1 -Configuration Release
    ./scripts/package.ps1

主要输出：

    build/release-vendored/mio-qol.dll
    build/release-vendored/MIO-QoL-Installer-v1.3.1.exe
    dist/mio-qol.dll
    dist/MIO-QoL-Installer-v1.3.1.exe
    dist/mod.json
    dist/SHA256SUMS.txt

私有离线目标的等价 CMake 配置为：

    cmake -S . -B build/personal -G Ninja -DCMAKE_BUILD_TYPE=Release -DMIO_QOL_BUILD_PERSONAL_FULL_INSTALLER=ON -DMIO_QOL_RUNTIME_ROOT=private-release/runtime
    cmake --build build/personal

公开 Release ZIP 只放公开安装器和校验清单；安装器会在需要时取得官方依赖。项目总备份则包含 .git 历史、所有源码与文档、公开产物、私有离线安装器和它使用的运行环境快照，因此即使工作目录被清理也能完整恢复。

## 功能实现总览

Mod 使用 MinHook 在当前 `mio.exe` 进程中安装 15 个 Hook：护符槽位读取、两个本地化读取入口、普通战斗受伤、平台受伤、跳跃更新、发夹能量消费、统一能量更新、前置角色运动、玩家移动、战利品生成、母贝液滴特效生成、战斗命中入队、ImGui 字体图集构建和 ImGui 帧提交。另有 13 个经签名验证的游戏函数只用于绘图、字体选择、识别伤害来源或主动触发稳定点恢复，不会被改写。

所有功能都只改变当前进程中的调用结果或临时状态，不重写游戏资源和存档。

## 隐藏 Loader 控制台

官方 Mod Loader 会为日志创建一个控制台窗口。`ModInit` 进入后，Mod 立即调用 `GetConsoleWindow()` 取得该窗口，并用 `ShowWindow(..., SW_HIDE)` 隐藏它。这里只隐藏窗口，不调用 `FreeConsole`、不关闭标准输出句柄，也不修改 Loader 文件，因此 Loader 与 Mod 的日志逻辑仍能继续工作。

Loader 必须先完成一部分初始化才能加载本 DLL，所以控制台可能在启动早期短暂闪现；从本 Mod 获得执行权之后会保持隐藏。如果本 Mod 因缺失依赖而根本没有被加载，控制台也不会被它隐藏，便于查看启动错误。

## 护符槽位消耗为原值的 1/5

游戏通过统一的 `trinket_slot_cost(String const&)` 取得护符槽位值。替代函数先调用原函数，再对返回的整数执行 `originalCost / 5`。

菜单显示、装备合法性判断和已用槽位合计都会读取这个统一结果。负数的增槽护符也使用相同运算，所以符号保持不变；当前 42 个护符的原始值都是 5 的倍数，不会出现整数截断误差。

Hook 会始终安装，但功能状态默认开启，并可用 `Ctrl+0` 切换。关闭时直接返回原函数值，开启时返回 `originalCost / 5`；状态写入配置，但按要求不显示在面板中。它不是一次性存档修改，卸载或禁用 Mod 后会重新使用原函数返回值。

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

任一项不一致时，15 个 Hook 和 3 个内部补丁都不会启用，避免游戏更新后继续执行旧地址。
