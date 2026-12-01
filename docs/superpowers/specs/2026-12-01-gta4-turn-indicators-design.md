# GTA IV CE 转向灯插件 设计文档

日期：2026-12-01
状态：待华审批（builder check 已完成，问题已并入）
作者：Claude（与华共同讨论）

## 1. 意图与背景

华在玩 GTA IV 完整版（Steam 正版，Complete Edition），希望车辆有更丰富的灯光效果：**左转灯、右转灯、双闪**，全部由玩家手动控制，**不想要任何画质变化**。

调查结论：
- GitHub 上没有独立的 CE 转向灯模组；唯一成熟实现是 FusionFix（ThirteenAG/GTAIV.EFLC.FusionFix，GPLv3）内置的 `turnindicators` 模块。
- FusionFix 共 162 个设置项，95 个默认开启且大多涉及画面（TAA、AO、Bloom 等），做不到零画质变化，不适合华。
- 因此方案为：**从 FusionFix（commit e0590eb）移植转向灯模块，做成独立 ASI 插件**，只保留手动转向灯，不带任何渲染改动。

Builder check（施工方评审）已读完上游源码，确认了模块的真实结构，本文档已按结论修订（见 §4.1）。

## 2. 目标 / 非目标 / 反目标

### 目标
- 键盘手动控制：`[`（VK 0xDB）左转灯，`]`（VK 0xDD）右转灯。
- 双闪：**两个键在 300ms 内先后"轻点"（按下并在 300ms 内松开）**，切换开/关。
- 灯语沿用游戏原生判定：只改灯，不改画面；灯的变化通过 `SET_VEH_INDICATORLIGHTS` / `SET_VEH_HAZARDLIGHTS` 两个 native 完成。
- 零画质变化、零渲染 Hook。
- 与现有汉化补丁（GTA4.CHS.asi）和 Ultimate ASI Loader 共存。
- 配置外置：`GTA4.TurnSignals.ini`（键位、闪烁间隔、轻点阈值、手柄开关）。
- 失败静默：pattern 扫描失败或初始化异常时只写日志并放弃加载，绝不影响游戏本体。
- 回滚 = 删除 `plugins\GTA4.TurnSignals.asi`。

### 非目标（本期不做）
- 转向自动打灯（上游的 auto mode）。
- 撞车飞出挡风玻璃自动双闪（华已明确不要，NPC 车双闪也不要）。
- 上游的 5 个"方向盘回正"补丁（WheelReset，会改变原版驾驶手感，手动模式用不上）。
- 车辆队列（上游记录最近 5 辆车持续闪灯）。
- 警车爆闪、氛围灯、底盘灯等额外灯光。
- 任何图形、光影、材质改动。
- TLAD / TBoGT 专项测试（同引擎，理论可用，不作验收项）。

### 反目标（即使能工作也算失败）
- 改变任何画面的观感。
- 与汉化补丁抢 hook、抢内存、导致汉化文字丢失。
- 引入崩溃、掉帧、输入卡顿。
- 需要安装 FusionFix 或其它整套 mod 才能用。
- 下车后灯还亮着（华已选"下车自动熄灯"）。

## 3. 约束

- 游戏：GTAIV.exe 1.2.0.59（CE，Win32，32 位进程），Steam app 12210。
- 加载器：Ultimate ASI Loader v4.68（dinput8.dll），从游戏根目录和 `plugins\` 加载 `.asi`（Win32 DLL）。
- 汉化：`plugins\GTA4.CHS.asi`，内存 hook 切换 gxt/字体。本插件不 hook 文本、字体、D3D9，无重叠；装好后需实测共存。
- Steam DRM 加密 `GTAIV.exe` 的 `.text` 前约 0xF0000 字节；插件必须**延迟初始化 + pattern 重试**，扫不到特征绝不 hook。
- 火绒（当前 6.0.13.3）：自编译未签名 DLL 可能被拦截；装到游戏目录后加入信任区，首次运行前手动扫描。
- Rockstar Launcher 带 Overlay V3（hook DirectX 9）——本插件不碰 D3D9，无冲突。
- 许可：代码源自 FusionFix（GPLv3）。本项目整体 GPLv3，附 LICENSE 与 NOTICE（注明基于 ThirteenAG/GTAIV.EFLC.FusionFix commit e0590eb 的 turnindicators 模块）。

## 4. 方案对比（已由华选定方案 B）

| 方案 | 做法 | 问题 |
|---|---|---|
| A. 装 FusionFix 关画质项 | 整包装上，逐项关视觉选项 | 95 个默认项要关，仍有控制不到的渲染改动；与"零画质变化"冲突 |
| **B. 独立 ASI 插件（选定）** | 只移植 turnindicators 的手动模式 + native 调用层 | 要自己搭构建链、处理加载时机、自己维护 pattern |
| C. 脚本层实现 | 用 IV-SDK/ScriptHook 写脚本 | CE 脚本生态不成熟；脚本层调用 native 时序不可控 |

### 4.1 Builder check 结论（已并入设计）

上游模块真实结构（与初稿猜测不同）：

1. **灯态拦截 hook**（`sub_A3FF30`，特征 `55 8B EC 83 E4 ? 8B 45 ? 83 EC ? 8B 80`）每盏灯调一次（light = 54~57），作用是在左/右转向时**屏蔽对侧灯**——因为 native 只是"开/关 indicator 灯组"，左右侧由这个 hook 决定。
2. **输入 + 状态机**不在上述 hook 里，而在 FusionFix 每帧的 `onGameProcessEvent`（挂 `CGame::Process` 调用点）。独立插件必须自己装这个每帧 hook。
3. 上游的 5 个 WheelReset hook + 1 个 FlyThroughWindscreen hook 是模块级无条件安装，但手动模式用不上、且会改变原版手感/行为 → **全部删除**。
4. 上游手动输入是**松开时判定 tap**（按住超过 300ms 不触发），双闪要求两键都是 tap。本插件照此实现。

## 5. 技术设计

### 5.1 模块结构

```
GTA4.TurnSignals.asi  (Win32 DLL, 导出 InitializeASI 供 UAL 调用)
├── DllMain            # DisableThreadLibraryCalls；导出 InitializeASI 时起初始化线程
├── InitThread         # 等待游戏窗口就绪 → 读 ini → pattern 扫描（带重试）→ 装 hook → 解析 native 表
├── HookLight          # sub_A3FF30 inline hook：拦截 4 个灯位，屏蔽对侧
├── HookTick           # CGame::Process 调用点 hook：每帧状态机 + 输入
├── NativeInvoke       # 从 FusionFix natives.ixx 移植的调用层（哈希表查找）
├── Game               # FindPlayerVehicle / CVehicle 偏移 / 本地玩家判定
├── Input              # GetAsyncKeyState（键盘）+ XInput（手柄）边沿与 tap 判定
├── Settings           # ini 解析
└── Logging            # GTA4.TurnSignals.log（仅排障）
```

### 5.2 初始化与 pattern 集合

1. DllMain 只做 `DisableThreadLibraryCalls`。UAL 会调用导出 `InitializeASI`；在其中起初始化线程（FusionFix 用 CallbackHandler 等游戏就绪，我们简化为等待 `FindWindow` 找到 GTA IV 窗口 + 模块可读）。
2. 初始化线程 delay 约 2s 后开始扫描，失败每 500ms 重试，至多 20 次；全失败写日志退出。
3. 需要的 pattern（全部来自 FusionFix e0590eb，CE 分支）：
   - 灯函数：`55 8B EC 83 E4 ? 8B 45 ? 83 EC ? 8B 80` → hook 目标。
   - 主循环调用点：`E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9` → 第一个 CALL 换成我们的 tick（MakeCALL，保存原目标）。
   - `scrEngine::ms_dwNativeTableSize`：`8B 35 ? ? ? ? 85 F6 75 06 33 C0 5E C2 04 00 53 57 8B 7C 24 10`（备选 `8B 3D ? ? ? ? 85 FF 75 04 33 C0 5F C3`），取第 2 字节起的全局指针。
   - `scrEngine::ms_pNatives`：`8B 1D ? ? ? ? 8B CF 8B 04 D3 3B C7 74 19 8D 64 24 00 85 C0`（备选 `8B 1D ? ? ? ? 8B CE 8B 04 D3 3B C6 74 17 85 C0`）。
   - `FindPlayerVehicle` 函数地址：`8B 44 24 04 85 C0 75 15 A1 ? ? ? ? 83 F8 FF 75 04 33 C0 EB 07`。
4. hook 安装：灯函数用 inline hook（5 字节相对跳转 + trampoline）；主循环用"替换 CALL"方式（保存原 call 目标，tick 完再调原函数），与 FusionFix 的 `injector::MakeCALL` 等价。

### 5.3 每帧 tick（HookTick）

FusionFix 的 `CGameProcessHook` 在 `CTimer::ms_bUserPause && CTimer::ms_bScriptPause`（指针非空）且两者均 false 时执行事件。本插件不移植 pause 指针，改为更简单的门控：

- 每次 tick 调 `FindPlayerVehicle(0)` 拿到玩家当前车指针；为空（步行/过场）时**执行一次收尾**（若此前有灯态：关 indicator、关 hazard、重置状态），然后返回。
- 非空时：用 native `GET_PLAYER_ID` → `CONVERT_INT_TO_PLAYERINDEX` → `GET_PLAYER_CHAR` 拿玩家 ped，`GET_CAR_CHAR_IS_USING(ped)` 拿 ped 所在车；与 `FindPlayerVehicle` 一致且驾驶员偏移 `0xF50` 指向玩家 ped，才算"玩家在驾驶"，否则（乘客/过场）不响应。
- 计时用 native `TIMESTEP`（游戏帧时间，暂停/卡顿时行为与上游一致）。

### 5.4 状态机（手动模式精简版）

状态：`off` / `left` / `right` / `hazard`，灯组闪烁由 `blink_state` + `blink_timer` 以 400ms 切换，通过 `SET_VEH_INDICATORLIGHTS(veh, bool)` 写。

输入判定（键盘 + 手柄同逻辑，手柄可用 ini 关闭）：

- 每个键维护 `pressed / press_time`；按下沿开始计时，按住时累加 `TIMESTEP*1000`。
- **松开且按住时长 ≤ 300ms = tap**。按住超过 300ms 的松开不算。
- 两键都在同一帧或先后 300ms 内完成 tap → `hazard = !hazard`，`SET_VEH_HAZARDLIGHTS(veh, hazard)`；开双闪时关掉左右灯、重置左右状态。
- 单独 tap 左键：若双闪开→关双闪；若左灯闪→关左灯；若右灯闪→先闪完当前周期再切左；否则立即开左灯。
- 单独 tap 右键：镜像逻辑。
- 切换左右时沿用上游的"停止当前→下一周期开新的"节奏（`should_stop_blinking` + `pending_blinker`），避免灯态跳变。

### 5.5 灯态拦截（HookLight）

`sub_A3FF30(pVehicleStruct, edx, light, a3, a4, a5)` 每盏灯调用。逻辑：

- 若 `pVehicleStruct` 是玩家当前车（用 game pool `GetIndex` 与 `FindPlayerVehicle` 对比，等价上游队列查找，但只存当前一辆）：
  - `current_blinker == left` 时，`light` 为 55 / 57（右前/右后）→ 直接 return，不调原函数；
  - `current_blinker == right` 时，`light` 为 54 / 56（左前/左后）→ return；
  - 其余照常调原函数。
- 非玩家车 → 照常调原函数（不改 NPC 行为）。

### 5.6 Native 调用层

移植 `natives.ixx` 的 `NativeContext` + `GetNativeHandler(hash)`（先读 size、再读表指针、再复核 size，防表重建竞态）+ `Invoke<Index, Hash, R, Args...>`。

实现顺序上**优先调用游戏自带的查询函数**：pattern `56 8B 35 ? ? ? ? 85 F6 75 06` 的第二个匹配即 `GetNativeAddress(hash)`（stdcall），与 FusionFix 一致；手写哈希表遍历仅作兜底。2026-12-01 实机验证：CE 1.2.0.59 的 native 表布局与手写遍历不一致（按 hash%size 落槽找不到对应 hash），走游戏函数后正常。

需要的 native（索引 / hash）：

| 用途 | 索引 | Hash |
|---|---|---|
| `GET_PLAYER_ID` | 968 | 见上游枚举 |
| `CONVERT_INT_TO_PLAYERINDEX` | 304 | 见上游枚举 |
| `GET_PLAYER_CHAR` | 964 | 见上游枚举 |
| `GET_CAR_CHAR_IS_USING` | 657 | 见上游枚举 |
| `TIMESTEP` | 2942 | 见上游枚举 |
| `SET_VEH_HAZARDLIGHTS` | 2622 | `0x24B42ED2` |
| `SET_VEH_INDICATORLIGHTS` | 2623 | `0x71D72486` |

Hash 值在实现时从上游 `NativeHashes` 枚举复制，不手算。调用全部发生在游戏主线程（tick 与灯 hook 内），符合 native 调用要求。

### 5.7 配置（GTA4.TurnSignals.ini）

```ini
[Keys]
Left=0xDB          ; [
Right=0xDD         ; ]
[Behavior]
BlinkIntervalMs=400
TapThresholdMs=300
EnableGamepad=1
DebugLog=0
```

ini 缺失或解析失败 → 全部默认值 + 日志，不崩溃。手柄读 XInput（XInputGetState，动态加载 xinput1_3.dll），与游戏自身输入层无关；若 RGL `-useNativeInputSupport` 造成干扰，关掉 `EnableGamepad` 即回退纯键盘。

### 5.8 与汉化/加载器的共存

- 只 hook 两个游戏函数：`sub_A3FF30`（灯）与 `CGame::Process` 调用点；不碰文本、字体、D3D9。
- 初始化线程晚于 UAL 加载，pattern 重试可避开 Steam DRM 解密竞态。
- 验证：进中文存档，确认字幕/菜单中文正常，再测转向灯。

## 6. 构建环境

- MinGW-w64 i686（win32/posix 线程均可），GCC 16.2，C++20；静态链接 `-static -static-libgcc -static-libstdc++`；产出 32 位 DLL 改后缀 `.asi`。
- 已就绪：`E:\Tools\mingw32`（WinLibs i686-ucrt-posix-dwarf，GCC 16.2.0，sha256 校验通过）。
- 工程：CMake 或 Makefile + `build.bat`，不依赖第三方库（safetyhook/injector 的等价功能手写；native 调用层手写）。
- 注：手写 inline hook 需要自己处理 trampoline（复制 ≥5 字节完整指令、修正 rel32/rel8、恢复执行）。实现阶段优先用最简单的实现，保证正确性。

## 7. 验证计划

1. 静态：编译 `-Wall -Wextra` 无警告；`objdump -f` 确认 `pei-i386`；导入只有 KERNEL32/XInput/UCRT 系统项。
2. 启动：冷启动游戏，日志显示所有 pattern 命中、两个 hook 安装成功；主菜单正常。
3. 功能：
   - 左键轻点 → 左灯闪；再轻点 → 关。
   - 右键同理。
   - 左灯闪时轻点右键 → 左灯闪完当前周期切右。
   - 两键 300ms 内各轻点一次 → 双闪开；再来一次 → 关。
   - 按住键超过 300ms 松开 → 不触发。
   - 下车/步行 → 灯立即熄灭；再上车无残留。
4. 共存：中文文字正常；存档读取正常；连续游玩 1 小时无崩溃。
5. 回滚：删除 asi → 游戏一切如常。
6. 火绒：安装后跑一次快速扫描，确认无拦截记录。

## 8. 风险与对策

| 风险 | 影响 | 对策 |
|---|---|---|
| Steam 更新游戏版本 | pattern 失配 | 延迟+重试扫描，失配静默退出；升级后重新适配 |
| 自写 inline hook 出错 | 崩溃 | trampoline 长度保守（≥5 字节完整指令）；先做最小可运行版本再迭代 |
| native 表定位失败 | 灯不亮 | 用上游同款 pattern；日志明确区分"hook 失败"与"native 查找失败" |
| 火绒误杀 | 插件不加载 | 加信任区；首次运行前手动扫描 |
| 与未来新 mod 冲突 | 崩溃 | 只 hook 两个点；README 给排查方法 |

## 9. 交付物

- 源码仓库 `E:\Claude code Work Space\GTA4-TurnSignals\`（git 初始化）
- 构建产物 `GTA4.TurnSignals.asi` + `GTA4.TurnSignals.ini`
- README（安装、配置、回滚、排障）
- LICENSE（GPLv3）+ NOTICE（来源声明）

## 10. 已定事项清单（供华审阅时核对）

| 事项 | 决定 | 谁定的 |
|---|---|---|
| 手动 vs 自动打灯 | 只手动 | 华（最初需求） |
| 下车灯态 | 自动熄灯 | 华 |
| 撞车自动双闪 | 不做 | 华 |
| 方向盘回正补丁 | 不做，保持原版手感 | Claude（默认） |
| 按键手感 | 松开轻点判定（≤300ms），双闪=两键都轻点 | Claude（对齐上游） |
| 手柄 | 支持（XInput 直读），可 ini 关闭 | Claude（原提案） |
| 架构 | 两个 hook（灯函数 + 主循环） | Claude（按上游） |
| 灯语节奏 | 400ms 闪烁，切换时先闪完当前周期 | Claude（对齐上游） |
