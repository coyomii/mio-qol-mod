# MIO QoL Mod

一个面向 **MIO: Memories in Orbit** 的开源单机辅助 Mod。本 Mod 只修改当前进程内存，不修改游戏文件或存档。

> **原作者：fiufa**（<https://github.com/fiufa/mio-qol-mod>）
> 本仓库是 `fiufa/mio-qol-mod` 的个人修改版，遵循 MIT License；
> 上游已有功能（面板、1–9 开关、护符槽位 ÷5、42 条护符说明中文化等）均为原作者贡献。
> 本修改版新增/改动：Ctrl+1 自血量常驻、Ctrl+2 地图刷雾、Ctrl+3 传送、
> Ctrl+5 敌人血量、Ctrl+6 任意位置装卸护符，以及传送落地闪退修复。
> 运行依赖：[MIO Mod Loader](https://github.com/MIO-Modding/mod-loader) 1.0.2、
> [MIO Modding API](https://github.com/MIO-Modding/mio-modding-api) 0.1.1（MIO-Modding 组织）。

## 功能与按键
-将所有护符效果改写为实际效果。以增强式闪避 / Enhanced Dodge为例：
   - 原始简中：按 `<icon><Btn_parry></icon>` 闪避攻击的时机延长。
   - 建议简中：按 `<icon><Btn_parry></icon>` 闪避攻击的时机从 20 帧增加到 28 帧；与「非完美聚焦」同装时为 18 帧，以 1 秒 60 帧为基准。
- 强制常驻「自我意识 / Self-Awareness」（内部 ID `HUD`）：不占用调整元件栏位，也会在屏幕上显示秘奥的生命、防护层与能量等状态。默认开启。

  游戏用两条查询路径判断护符：`Mio::has_trinket`（查找 `active_trinket_set`，裸 ID）和 `Mio::has_trinket_equiped`（查找已装备列表，ID 形如 `TRINKET:HUD`）。HUD 的淡入淡出由 `Game::update_camera` 读取后者后写入 `Hud::opacity` 决定，所以本 Mod 同时改写这两条路径。

游戏内数字按键效果
- `Ctrl+0` ：将所有护符槽位消耗变为原本的1/5，默认常驻开启。
- `Ctrl+1` ：切换「自我意识」血量面板常驻（不装备该护符也显示），默认开启。
- `0`：隐藏或显示右上角状态面板；
- `1`：取消受伤判定。不扣血、不击退，也不播放受伤流程。会连平台复位判定一起跳过。如果角色在深渊或强制复位区持续下落，可直接长按 9 返回附近稳定点。此功能优先级高于“2：受到伤害归零。”
- `2`：受到伤害归零。保留一般受击反馈，但把伤害改为 0，并阻止该次攻击成为终结伤害。
- `3`：无限二段跳。
- `4`：能量消耗为 0。发夹的一次性消费，以及滑翔、贴墙的逐帧消费都会被抵消；
- `5`：循环玩家造成的伤害倍率：`0.5x → 1x → 1.5x → 2x → 3x → 5x`。影响斩击、钩斩、投射物、爆炸和相关内的持续伤害，直接修改 Boss 生命值的特殊脚本伤害不会改变。
- `6`：忽略风力。直接关闭 `mio_movement` 内部最终把风区推力、拉力和减速写入玩家速度的分支，并清除跨帧风区状态；不修改地图或存档。
- `7`：忽略冰面。同时清除地面冰材质位、滑行动画、制动和空气控制损失状态。
- `8`：循环金钱倍率：`1x → 2x → 3x → 5x → 10x → 20x → 50x`。只改变战利品生成流程最终产生的母贝液滴数量，不改变消耗。
- `9` ：长按约 1.5 秒：返回附近稳定点，**会扣除全部血量/护盾层**。它不是死亡回存档点；即使“取消受伤判定”开启也能正常生效。

主键盘数字键和小键盘数字键都支持。面板直接绘制在游戏自己的 ImGui 帧中，不创建额外窗口；护符 `/5` 常驻效果不显示在面板里。

所有开关、两个倍率和面板可见性都会保存到：

```text
MIO/modconfig/mio-qol/settings.ini
```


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

## 依赖

- [MIO Mod Loader](https://github.com/MIO-Modding/mod-loader) 1.0.2
- [MIO Modding API](https://github.com/MIO-Modding/mio-modding-api) 0.1.1
- [MinHook](https://github.com/TsudaKageyu/minhook) v1.3.4（官方源码位于 `third_party/minhook-1.3.4`）
- MSVC、CMake 和 Ninja

上游 Loader/API 二进制不包含在本仓库中。公开安装器检测到依赖缺失或版本不匹配时，会直接下载官方固定版本的 Release 文件，先核对文件大小和 SHA-256，再安装 Loader 1.0.2 与 API 0.1.1；因此新电脑只需运行一个安装器。依赖已经匹配时不会联网。

官方 Loader 1.0.2 会在游戏启动时创建日志控制台，并可能在当前用户的 `AppCompatFlags\Layers` 中写入默认 C 盘游戏路径的兼容性值；非默认安装目录不会使用该条路径。本 Mod 在 `ModInit` 被调用后立即隐藏控制台，但 Loader 初始化早于 Mod，因此窗口仍可能在启动时短暂闪现。Loader 仓库未声明许可证，本项目不修改或再分发它。

## 构建

在 PowerShell 中运行：

```powershell
./scripts/build.ps1 -Configuration Release
```

输出文件：

```text
build/release-vendored/mio-qol.dll
build/release-vendored/MIO-QoL-Installer-v1.3.1.exe
```

生成可发布文件和 SHA-256 清单：

```powershell
./scripts/package.ps1
```

发布目录为 `dist/`。安装器是原生 x64 单文件 EXE，默认跟随 Windows UI 语言，并可在界面中切换简体中文或 English；该选择会同时写入游戏内面板和 42 条护符说明所用的语言设置。安装器会自动查找 Steam 库，也允许手动选择 MIO 文件夹，并提供安装/更新和卸载按钮。卸载只删除活动 DLL 与清单，保留 `modconfig/mio-qol/settings.ini` 和备份。

公开安装器不重新分发上游二进制；它在需要时从 MIO-Modding 的官方 GitHub Release 下载并校验固定版本。第一次完整安装需要能够访问 GitHub，之后更新本 Mod 时若依赖校验通过则不再下载。项目总备份另含一个仅供作者自用、未上传 GitHub 的完全离线安装器。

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

Copyright (c) 2026 MIO QoL Mod contributors；原作为 fiufa 的
[MIO QoL Mod](https://github.com/fiufa/mio-qol-mod)。转载或再分发时请保留本声明，
并注明原作者 fiufa 与本修改版仓库地址。
