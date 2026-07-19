# MIO QoL Mod

一个面向 **MIO: Memories in Orbit** 的开源单机辅助 Mod。

## 功能与按键

- 护符槽位消耗默认变为原始值的 `1/5`。`Ctrl+0` 可在游戏内开关（主键盘或小键盘 0 均可），状态会保存，但按要求不显示在面板上。它不修改存档；关闭或卸载 Mod 后使用原版数值。游戏当前的护符槽位值都是 5 的倍数，因此不会发生舍入；界面数值乘以 5 即为原始值。负数的增槽护符也按相同比例缩放并保留符号。
- `0`：隐藏或显示右上角状态面板；`Ctrl+0` 切换护符槽位消耗 `/5`。
- `1`：取消受伤判定。战斗攻击与平台死亡入口会在最前面返回，不扣血、不击退，也不播放受伤流程。
- `2`：受到的战斗伤害归零。保留一般受击反馈，但把伤害改为 0，并阻止该次攻击成为终结伤害。
- `3`：无限二段跳。空中跳跃计数耗尽时补回一次机会；原版按键、速度、动画和特效仍由游戏执行。
- `4`：能量消耗为 0。发夹的一次性消费，以及滑翔、贴墙的逐帧消费都会被抵消；能量低于原生门槛时保留 1 点以通过动作判定。落地回充仍可正常增加能量，敌人抽能不会被回滚。
- `5`：循环玩家造成的伤害倍率：`0.5x → 1x → 1.5x → 2x → 3x → 5x`。
- `6`：忽略风力。直接关闭 `mio_movement` 内部最终把风区推力、拉力和减速写入玩家速度的分支，并清除跨帧风区状态；不修改地图或存档。
- `7`：忽略冰面。让 `mio_movement` 内部两条冰面材质位提取恒为 0，同时清除地面冰材质位、滑行动画、制动和空气控制损失状态。
- `8`：循环金钱倍率：`1x → 2x → 3x → 5x → 10x → 20x → 50x`。只放大战利品生成流程最终产生的母贝液滴数量，不放大消费或死亡丢失流程。
- 长按 `9` 约 1.5 秒：调用游戏自带的平台恢复入口，返回附近稳定点。它不是死亡回存档点；即使“取消受伤判定”开启，本次手动恢复也会单独放行。

主键盘数字键和小键盘数字键都支持。面板直接绘制在游戏自己的 ImGui 帧中，不创建额外窗口；护符 `/5` 常驻效果按要求不显示在面板里。

所有开关、两个倍率和面板可见性都会保存到：

```text
MIO/modconfig/mio-qol/settings.ini
```

如果同时开启 1 和 2，1 优先。2 保留受击流程，因此不会替代平台坠落或击杀区逻辑；需要忽略这些判定时使用 1。

1 会连平台复位判定一起跳过。如果角色在深渊或强制复位区持续下落，可直接长按 9 返回附近稳定点。

5 作用于进入游戏统一 `Combat_hit` 队列、且能归属到 Mio 或其代理角色的伤害。普通斩击、钩斩、投射物、爆炸和该管线内的持续伤害都会缩放；绕过该队列、直接修改 Boss 生命值的特殊脚本伤害可能保持原值。

## 语言

安装器与游戏内面板共用同一个设置：

```ini
[ui]
language=auto
```

可选值为 `auto`、`zh-CN` 和 `en-US`。安装器默认跟随系统，也允许用户明确选择简体中文或 English；面板和 42 条护符数值说明都会读取同一项。手动安装且没有该项时同样默认为 `auto`：Windows UI 语言为中文时显示简体中文，其余显示英文。

简中模式会在游戏的 ImGui 字体图集构建前注册一个包含简体中文常用字形的系统字体，并用显式字体版本的 `AddText` 绘制面板；英文模式继续使用游戏当前字体。Mod 不分发或修改系统字体文件。

## 安全与兼容性

当前版本针对以下游戏文件完成入口、展开表、结构偏移与机器码签名校验：

```text
mio.exe SHA-256:
D59F30BA32B4859E1118E063CFB160620ABEF8CA6DE8CE5748DA6EFA1D4212DC
```

Mod 会核对 PE 时间戳、映像大小、Modding API 返回的 RVA、全局对象与结构偏移、28 个目标函数的入口字节，以及 3 个风/冰内部补丁字节。游戏更新导致任何一项不匹配时，全部 Hook 都会保持关闭并输出错误日志，避免盲目执行旧地址。

本 Mod 只修改当前进程内存，不重写护符资源或存档。

## 依赖

- [MIO Mod Loader](https://github.com/MIO-Modding/mod-loader) 1.0.2
- [MIO Modding API](https://github.com/MIO-Modding/mio-modding-api) 0.1.1
- [MinHook](https://github.com/TsudaKageyu/minhook) v1.3.4（官方源码位于 `third_party/minhook-1.3.4`）
- MSVC、CMake 和 Ninja

上游 Loader/API 二进制不包含在本仓库中。

官方 Loader 1.0.2 会在游戏启动时创建日志控制台，并可能在当前用户的 `AppCompatFlags\Layers` 中写入默认 C 盘游戏路径的兼容性值；非默认安装目录不会使用该条路径。本 Mod 在 `ModInit` 被调用后立即隐藏控制台，但 Loader 初始化早于 Mod，因此窗口仍可能在启动时短暂闪现。Loader 仓库未声明许可证，本项目不修改或再分发它。

## 构建

在 PowerShell 中运行：

```powershell
./scripts/build.ps1 -Configuration Release
```

输出文件：

```text
build/release-vendored/mio-qol.dll
build/release-vendored/MIO-QoL-Installer-v1.3.0.exe
```

生成可发布文件和 SHA-256 清单：

```powershell
./scripts/package.ps1
```

发布目录为 `dist/`。安装器是原生 x64 单文件 EXE，默认跟随 Windows UI 语言，并可在界面中切换简体中文或 English；该选择会同时写入游戏内面板和 42 条护符说明所用的语言设置。安装器会自动查找 Steam 库，也允许手动选择 MIO 文件夹，并提供安装/更新和卸载按钮。卸载只删除活动 DLL 与清单，保留 `modconfig/mio-qol/settings.ini` 和备份。

由于上游许可证限制，安装器不包含 Mod Loader 或 Modding API；检测不到这两个运行依赖时会停止安装并明确列出缺失文件。

安装前可离线校验当前游戏版本和 28 个目标函数入口：

```powershell
./scripts/verify-game.ps1 -GameDirectory "C:/Program Files (x86)/Steam/steamapps/common/MIO"
```

功能的具体实现见 [`docs/TECHNICAL.md`](docs/TECHNICAL.md)，42 个护符的中英名称、原始槽位和代码可确认效果见 [`docs/CHARMS.md`](docs/CHARMS.md)。已经人工批准并写入游戏的中英原文/替换文对照见 [`docs/CHARM_TEXT_REVIEW.md`](docs/CHARM_TEXT_REVIEW.md)。

## 安装布局

```text
MIO/
├─ winhttp.dll
└─ mods/
   ├─ mio-modding-api/
   │  ├─ mod.json
   │  ├─ mio-modding-api.dll
   │  ├─ methods.json
   │  ├─ structs.json
   │  └─ variables.json
   └─ mio-qol/
      ├─ mod.json
      └─ mio-qol.dll
```

## 许可证

本项目使用 MIT License。仅建议用于自己的单机游戏。
