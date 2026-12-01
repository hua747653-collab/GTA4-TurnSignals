# GTA4 Turn Signals 插件 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 一个独立 ASI 插件，给 GTA IV CE 1.2.0.59 加上手动左转灯、右转灯、双闪，零画质改动。

**Architecture:** 两个游戏 hook：灯函数 inline hook（屏蔽对侧灯）+ CGame::Process 每帧 tick（输入、状态机、native 调用）。纯逻辑（状态机、轻点判定、ini 解析、native 表查找、pattern 扫描）拆成可单元测试的类；hook 与游戏集成层保持薄。

**Tech Stack:** C++20，MinGW-w64 i686 GCC 16.2（`E:\Tools\mingw32`），MinHook 1.3.4（BSD-2，vendored），手写 pattern 扫描，无其它依赖。

**Spec:** `E:\Claude code Work Space\GTA4-TurnSignals\docs\superpowers\specs\2026-12-01-gta4-turn-indicators-design.md`

## Global Constraints

- 目标进程 GTAIV.exe 1.2.0.59（Win32/32 位），只支持 CE；产物必须是 `pei-i386`。
- 编译：`-m32 -std=c++20 -O2 -Wall -Wextra`，静态链接 `-static -static-libgcc -static-libstdc++`。
- 零渲染改动：禁止 hook D3D9、字体、文本、着色器。
- 灯语：indicator 每 400ms 翻转；轻点阈值 300ms；全部可在 ini 覆盖，默认即上述值。
- 默认键位：左 `0xDB`（`[`），右 `0xDD`（`]`）；双闪 = 两键都轻点。
- 下车/步行/乘客状态：灯必须熄灭，状态复位（华已定）。
- 不做：自动打灯、撞车双闪、WheelReset 方向盘补丁、车辆队列。
- 失败必须静默：任一 pattern 扫描失败 → 写日志、不装 hook、游戏照常运行。
- 许可 GPLv3；NOTICE 注明基于 ThirteenAG/GTAIV.EFLC.FusionFix e0590eb 的 turnindicators 模块。
- 回滚 = 删除 `plugins\GTA4.TurnSignals.asi`。
- ini 文件名固定 `GTA4.TurnSignals.ini`，与 asi 同目录。

## Review Focus

- **器皿边界：按住超过 300ms 的键松开不触发灯。** 用户按住键观察时会误以为灯坏了；TapDetector 的测试必须覆盖 299/300/301ms。
- **下车瞬间灯必须立刻灭。** 玩家开门下车后回到车旁，灯若还亮或残留半周期都是缺陷；Controller 的 `player_driving=false` 路径测试覆盖。
- **乘客座位按键不响应。** 只有驾驶位有权控制灯；`player_driving` 由"车 == FindPlayerVehicle"与驾驶位指针共同决定，逻辑层测试覆盖"非驾驶"分支。
- **左右切换不跳变。** 左灯闪到一半按右，必须闪完当前 on/off 周期再切，不能瞬间换边；Controller 测试覆盖。
- **ini 缺失/损坏不崩溃。** 删掉 ini、写乱内容、值超范围都必须回落默认值并继续运行；Settings 测试覆盖。

---

### Task 1: 仓库脚手架与冒烟 ASI

**Files:**
- Create: `.gitignore`, `build.bat`, `src/dllmain.cpp`, `src/log.h`, `src/log.cpp`
- Test: 编译产物检查（本任务无单测文件）

**Interfaces:**
- Consumes: 无
- Produces: `void Log(const char* fmt, ...)`（写 `GTA4.TurnSignals.log`，带时间戳，线程安全）；DLL 导出 `extern "C" void InitializeASI()`；`HMODULE g_module`。

- [ ] **Step 1: 初始化 git 仓库**

```bash
cd "E:/Claude code Work Space/GTA4-TurnSignals"
git init
```

- [ ] **Step 2: 写 `.gitignore` 与 `build.bat`**

`.gitignore` 内容：`build/`、`*.asi`、`*.log`、`*.ini`（ini 模板另放 `dist/`）。
`build.bat` 必须完成：创建 `build/`；编译 `third_party/minhook/src/*.c`（gcc，C 模式）；编译 `src/*.cpp` 与链接成 `build/GTA4.TurnSignals.asi`（g++，shared，static 运行时，`-I third_party/minhook/include`）；失败时 `exit /b 1`。

- [ ] **Step 3: 写 `src/log.h` / `src/log.cpp`**

```cpp
void Log(const char* fmt, ...);   // 打开/追加 GTA4.TurnSignals.log（asi 同目录），std::mutex 保护，行首时间戳
```

stdio 的 `fopen`/`fprintf` 即可，不引第三方。

- [ ] **Step 4: 写 `src/dllmain.cpp` 冒烟版**

```cpp
extern HMODULE g_module;
extern "C" __declspec(dllexport) void InitializeASI();
BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_module = h; DisableThreadLibraryCalls(h); }
    return TRUE;
}
extern "C" void InitializeASI() { Log("InitializeASI called"); }
```

- [ ] **Step 5: 编译并检查 PE 架构**

Run: `build.bat && "E:/Tools/mingw32/bin/objdump.exe" -f build/GTA4.TurnSignals.asi | head -3`
Expected: 编译无错误；输出 `file format pei-i386`。

- [ ] **Step 6: 提交**

```bash
git add .gitignore build.bat src/
git commit -m "chore: scaffold project and smoke ASI"
```

---

### Task 2: pattern 扫描 + MinHook 引入

**Files:**
- Create: `src/memory.h`, `src/memory.cpp`, `tests/test_memory.cpp`, `tests/test_minhook.cpp`, `tests/test_main.h`, `tests/test_main.cpp`
- Create（第三方）: `third_party/minhook/`（TsXor/minhook v1.3.4 源码）

**Interfaces:**
- Consumes: 无
- Produces:
  - `const uint8_t* ScanPattern(const uint8_t* base, size_t size, const char* pattern);`（支持 `?` 通配，空串/非法串返回 nullptr）
  - `bool HookCreateAndEnable(void* target, void* detour, void** original);`（MinHook 封装，返回成功）
  - `bool HookInit(); void HookUninit();`

- [ ] **Step 1: 写失败的扫描测试**

`tests/test_main.h`：

```cpp
#pragma once
#include <cstdio>
extern int g_failures;
void TestMemory();
void TestMinHook();
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)
```

`tests/test_main.cpp`：

```cpp
#include "test_main.h"
int g_failures = 0;
int main() {
    TestMemory();
    TestMinHook();
    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
```

后续任务新增测试文件时，在 `test_main.h` 声明、在 `main` 中加一行调用。

`tests/test_memory.cpp`：

```cpp
#include "test_main.h"
#include "../src/memory.h"
#include <cstdint>
void TestMemory() {
    uint8_t buf[] = {0x11,0x22,0x33,0x44,0x55,0x66,0x77};
    CHECK(ScanPattern(buf, sizeof buf, "22 33 ? 55") == buf + 1);
    CHECK(ScanPattern(buf, sizeof buf, "22 33 ? 99") == nullptr);
    CHECK(ScanPattern(buf, sizeof buf, "") == nullptr);
    CHECK(ScanPattern(buf, sizeof buf, "6? 77") == nullptr); // 不支持半字节通配
}
```

- [ ] **Step 2: 跑测试确认编译失败（函数未定义）**

Run: `tests.bat`（本步创建 `tests.bat`，编译 `tests/*.cpp src/memory.cpp`）
Expected: 链接错误 `undefined reference to ScanPattern`。

- [ ] **Step 3: 实现 `src/memory.h/.cpp` 的扫描器**

`memory.h` 声明上述两个函数与 hook 封装；`memory.cpp` 用 `std::istringstream` 逐 token 解析十六进制字节/`?`，双循环暴力匹配；越界返回 nullptr。

- [ ] **Step 4: 引入 MinHook 并写 hook 测试**

从 `https://github.com/TsXor/minhook` 下载 v1.3.4 源码（网络被墙时用 `https://ghfast.top/` 前缀），解压到 `third_party/minhook/`，保留 `include/MinHook.h` 与 `src/*.c`。

`tests/test_minhook.cpp`：

```cpp
#include "test_main.h"
#include "../src/memory.h"
#include <windows.h>
static int g_hook_calls = 0;
static int __cdecl Target(int x) { return x * 2; }
static int __cdecl Detour(int x) { ++g_hook_calls; return x * 3; }
void TestMinHook() {
    CHECK(HookInit());
    int (*orig)(int) = nullptr;
    CHECK(HookCreateAndEnable((void*)&Target, (void*)&Detour, (void**)&orig));
    CHECK(Target(5) == 15);
    CHECK(g_hook_calls == 1);
    CHECK(orig(5) == 10);
    HookUninit();
}
```

- [ ] **Step 5: 跑测试确认通过**

Run: `tests.bat`
Expected: 所有 CHECK 无 FAIL，进程退出码 0。

- [ ] **Step 6: 提交**

```bash
git add src/memory.* tests third_party tests.bat build.bat
git commit -m "feat: pattern scanner and MinHook wrapper"
```

---

### Task 3: ini 设置解析

**Files:**
- Create: `src/settings.h`, `src/settings.cpp`, `tests/test_settings.cpp`

**Interfaces:**
- Consumes: 无
- Produces:

```cpp
struct Settings {
    uint32_t left_key = 0xDB;
    uint32_t right_key = 0xDD;
    int blink_interval_ms = 400;
    int tap_threshold_ms = 300;
    bool enable_gamepad = true;
    bool debug_log = false;
};
Settings ParseSettings(const char* text);           // 从内存文本
Settings LoadSettings(const wchar_t* ini_path);     // 读文件，不存在→默认
```

- [ ] **Step 1: 写失败测试**

```cpp
void TestSettings() {
    Settings d = ParseSettings("");
    CHECK(d.left_key == 0xDB && d.right_key == 0xDD);
    CHECK(d.blink_interval_ms == 400 && d.tap_threshold_ms == 300);
    CHECK(d.enable_gamepad && !d.debug_log);

    Settings s = ParseSettings(
        "[Keys]\nLeft=0x41\nRight=66\n"
        "[Behavior]\nBlinkIntervalMs=250\nTapThresholdMs=0\nEnableGamepad=0\nDebugLog=1\n");
    CHECK(s.left_key == 0x41);
    CHECK(s.right_key == 66);
    CHECK(s.blink_interval_ms == 250);
    CHECK(s.tap_threshold_ms == 300);   // 0 非法 → 默认
    CHECK(!s.enable_gamepad && s.debug_log);

    Settings bad = ParseSettings("garbage\n[Behavior]\nBlinkIntervalMs=abc\nTapThresholdMs=-5\n");
    CHECK(bad.blink_interval_ms == 400 && bad.tap_threshold_ms == 300);
}
```

- [ ] **Step 2: 跑测试确认失败**

Run: `tests.bat`
Expected: 链接错误（ParseSettings 未定义）。

- [ ] **Step 3: 实现 `settings.cpp`**

逐行解析 `[Section]` 与 `key=value`；未知 key 忽略；整数支持 `0x` 前缀与十进制；数值合法性：`left/right ∈ [1,255]`、`blink ∈ [50,2000]`、`tap ∈ [50,1000]`，否则默认；布尔接受 `0/1`；键名大小写不敏感。

- [ ] **Step 4: 跑测试确认通过**

Run: `tests.bat`
Expected: 无 FAIL。

- [ ] **Step 5: 提交**

```bash
git add src/settings.* tests/test_settings.cpp
git commit -m "feat: ini settings parser with defaults"
```

---

### Task 4: 轻点检测器

**Files:**
- Create: `src/tap_detector.h`, `src/tap_detector.cpp`, `tests/test_tap.cpp`

**Interfaces:**
- Consumes: 无
- Produces:

```cpp
class TapDetector {
public:
    void Update(bool pressed, float dt_ms, int threshold_ms = 300);  // 每帧调用
    bool ConsumeTap();                       // 最近一次 Update 产生的 tap，消费一次
    void Reset();
private:
    bool prev_pressed_ = false;
    float hold_ms_ = 0.0f;
    bool tapped_ = false;
};
```

- [ ] **Step 1: 写失败测试**

```cpp
void TestTap() {
    TapDetector t;
    t.Update(true, 100);  t.Update(false, 16);
    CHECK(t.ConsumeTap());          // 100ms 轻点
    CHECK(!t.ConsumeTap());         // 消费后清零

    t.Update(true, 290); t.Update(false, 16);
    CHECK(t.ConsumeTap());          // 290 仍算

    t.Update(true, 300); t.Update(false, 16);
    CHECK(!t.ConsumeTap());         // 恰好 300 不算（阈值内 = <300）

    t.Update(true, 301); t.Update(false, 16);
    CHECK(!t.ConsumeTap());         // 超时不算

    t.Update(true, 100); t.Update(true, 500); t.Update(false, 16);
    CHECK(!t.ConsumeTap());         // 持续按住不产生 tap

    t.Update(false, 16);
    CHECK(!t.ConsumeTap());         // 一直松着不产生
}
```

注：语义定为「按住时长 **<** 阈值才算轻点」，因此 300 恰好不触发；与设计文档的"≤300ms"取整差 1ms，以本测试为准（阈值取严格小于，避免边界抖动）。

- [ ] **Step 2: 跑测试确认失败**

Run: `tests.bat`
Expected: 链接错误。

- [ ] **Step 3: 实现 `tap_detector.cpp`**

按下沿时 `hold_ms_=0`；按住时累加 `dt_ms`；松开沿时若 `prev_pressed_ && hold_ms_ < threshold_ms` 则 `tapped_=true`（测试用默认 300）。

- [ ] **Step 4: 跑测试确认通过**

Run: `tests.bat`
Expected: 无 FAIL。

- [ ] **Step 5: 提交**

```bash
git add src/tap_detector.* tests/test_tap.cpp
git commit -m "feat: tap detector"
```

---

### Task 5: 转向灯状态机

**Files:**
- Create: `src/controller.h`, `src/controller.cpp`, `tests/test_controller.cpp`

**Interfaces:**
- Consumes: 无
- Produces:

```cpp
class LampSink {
public:
    virtual ~LampSink() = default;
    virtual void SetIndicator(bool on) = 0;
    virtual void SetHazard(bool on) = 0;
};

class TurnSignalController {
public:
    explicit TurnSignalController(int blink_interval_ms = 400);
    // player_driving=false 时执行一次熄灯复位并返回；taps 为本帧消费到的轻点
    void Update(bool player_driving, float dt_ms, bool left_tap, bool right_tap, LampSink& sink);
    int CurrentBlinker() const;   // 0 无 / 1 左 / 2 右
    bool HazardOn() const;
    void TurnOff(LampSink& sink);
private:
    int blink_interval_ms_;
    int current_blinker_ = 0;
    bool blinkers_active_ = false;
    bool blink_state_ = false;
    float blink_timer_ = 0.0f;
    bool should_stop_blinking_ = false;
    float final_blink_timer_ = 0.0f;
    int pending_blinker_ = 0;
    bool manual_hazard_ = false;
};
```

- [ ] **Step 1: 写失败测试（用 FakeSink 记录调用）**

```cpp
struct FakeSink : LampSink {
    std::vector<bool> ind, haz;
    void SetIndicator(bool on) override { ind.push_back(on); }
    void SetHazard(bool on) override { haz.push_back(on); }
};

void TestController() {
    // 左灯开→400ms 翻转→再 400ms 翻转
    { FakeSink s; TurnSignalController c; 
      c.Update(true, 16, true, false, s);
      CHECK(c.CurrentBlinker() == 1);
      CHECK(!s.ind.empty() && s.ind.back() == true);
      c.Update(true, 400, false, false, s);
      CHECK(s.ind.back() == false);
      c.Update(true, 400, false, false, s);
      CHECK(s.ind.back() == true);
      CHECK(!c.HazardOn()); }

    // 再点一次左键 → 关灯
    { FakeSink s; TurnSignalController c;
      c.Update(true, 16, true, false, s);
      c.Update(true, 16, true, false, s);
      CHECK(c.CurrentBlinker() == 0);
      CHECK(s.ind.back() == false); }

    // 左右切换：先闪完当前 on/off 周期再切（上游需要两个 400ms tick）
    { FakeSink s; TurnSignalController c;
      c.Update(true, 16, true, false, s);     // 左开
      c.Update(true, 16, false, true, s);     // 点右 → 挂起
      CHECK(c.CurrentBlinker() == 1);         // 仍左
      c.Update(true, 400, false, false, s);   // 一个周期结束 → 关左灯，仍在左
      CHECK(c.CurrentBlinker() == 1);
      c.Update(true, 400, false, false, s);   // 停止完成 → 激活挂起的右灯
      CHECK(c.CurrentBlinker() == 2);
      CHECK(s.ind.back() == true); }

    // 双闪：同一帧两键都点 → 开；再点 → 关
    { FakeSink s; TurnSignalController c;
      c.Update(true, 16, true, true, s);
      CHECK(c.HazardOn());
      CHECK(s.haz.back() == true);
      CHECK(c.CurrentBlinker() == 0);
      c.Update(true, 16, true, true, s);
      CHECK(!c.HazardOn());
      CHECK(s.haz.back() == false); }

    // 双闪开时点左 → 双闪关，左灯开
    { FakeSink s; TurnSignalController c;
      c.Update(true, 16, true, true, s);
      c.Update(true, 16, true, false, s);
      CHECK(!c.HazardOn());
      CHECK(c.CurrentBlinker() == 1); }

    // 下车 → 熄灯复位
    { FakeSink s; TurnSignalController c;
      c.Update(true, 16, true, false, s);
      c.Update(false, 16, false, false, s);
      CHECK(c.CurrentBlinker() == 0 && !c.HazardOn());
      CHECK(s.ind.back() == false);
      CHECK(s.haz.back() == false);
      // 反复 Update(false) 不再重复调 sink
      size_t n = s.ind.size(); size_t h = s.haz.size();
      c.Update(false, 16, false, false, s);
      CHECK(s.ind.size() == n && s.haz.size() == h); }
}
```

- [ ] **Step 2: 跑测试确认失败**

Run: `tests.bat`
Expected: 链接错误。

- [ ] **Step 3: 实现状态机（按上游手动分支移植）**

规则：
- `player_driving=false`：仅当状态非空时 `TurnOff(sink)` 一次；空状态直接返回（不重复调 sink）。
- 同一帧两 tap：`manual_hazard_` 翻转，`sink.SetHazard`；开双闪时 `SetIndicator(false)` 并清左右状态。
- 单 tap 左：双闪开→关双闪；左灯闪→全关；右灯闪→`should_stop_blinking_=true`、`pending_blinker_=1`；否则立即开左。
- 单 tap 右：镜像。
- 闪烁：active 且未停止 → `blink_timer += dt`，≥间隔则翻转 `blink_state_` 并 `SetIndicator(blink_state_)`，timer 归零。
- 停止中：`final_blink_timer`/`blink_timer` 推进，闪完当前 on/off 后清状态；`final_blink_timer >= 2*间隔` 安全超时强制关。
- 挂起切换：`!blinkers_active_ && pending_blinker_ != 0` 时激活 pending（开灯并 `SetIndicator(true)`）。

- [ ] **Step 4: 跑测试确认通过**

Run: `tests.bat`
Expected: 无 FAIL。

- [ ] **Step 5: 提交**

```bash
git add src/controller.* tests/test_controller.cpp
git commit -m "feat: turn signal state machine"
```

---

### Task 6: native 调用层

**Files:**
- Create: `src/native_invoke.h`, `src/native_invoke.cpp`, `tests/test_native_resolve.cpp`

**Interfaces:**
- Consumes: 无
- Produces:

```cpp
// 解析器与游戏解耦，便于测试
void* ResolveNative(void** table, uint32_t table_size, uint32_t hash);
// 游戏内使用：
bool NativeTableInit(void** table_holder, uint32_t* size_holder);   // 由 init 传入扫描到的地址
void InvokeNative(uint32_t index, uint32_t hash, void* result, const uint32_t* args, int argc);
// 包装：
void N_SetIndicatorLights(uint32_t vehicle, bool on);   // index 2623, hash 0x71D72486
void N_SetHazardLights(uint32_t vehicle, bool on);      // index 2622, hash 0x24B42ED2
uint32_t N_GetPlayerId();                               // index 968
uint32_t N_ConvertToPlayerIndex(uint32_t id);           // index 304
bool N_GetPlayerChar(uint32_t player_index, uint32_t* ped); // index 964
bool N_GetCarCharIsUsing(uint32_t ped, uint32_t* veh);  // index 657
float N_Timestep();                                     // index 2942
```

- [ ] **Step 1: 写失败的解析器测试**

用假表验证线性探测：size=8，放两个 hash，含冲突回绕；不存在的 hash 返回 nullptr；size=0 或 table=nullptr 返回 nullptr。

```cpp
void TestResolve() {
    void* tab[16] = {};
    uint32_t h1 = 0x24B42ED2, h2 = 0x71D72486;
    uint32_t i1 = h1 % 8, i2 = h2 % 8;
    tab[2*i1] = (void*)(uintptr_t)h1; tab[2*i1+1] = (void*)0x1111;
    tab[2*i2] = (void*)(uintptr_t)h2; tab[2*i2+1] = (void*)0x2222;
    CHECK(ResolveNative(tab, 8, h1) == (void*)0x1111);
    CHECK(ResolveNative(tab, 8, h2) == (void*)0x2222);
    CHECK(ResolveNative(tab, 8, 0x12345678) == nullptr);
    CHECK(ResolveNative(nullptr, 8, h1) == nullptr);
    CHECK(ResolveNative(tab, 0, h1) == nullptr);
}
```

（若两 hash 在 size=8 时同槽，测试需改 size/槽位使冲突成立；实现按上游"`tmpHash = (tmpHash >> 1) + 1` 再线性探测"算法。）

- [ ] **Step 2: 跑测试确认失败**

Run: `tests.bat`
Expected: 链接错误。

- [ ] **Step 3: 实现调用层**

`NativeContext`：`uint32_t stack[32]`、`arg_count`、`Push(T)`、`GetResult<T>()`。`InvokeNative`：先 `ResolveNative`，找不到写日志并返回；否则按 cdecl 把 context 指针传给 handler，读回结果。

- [ ] **Step 4: 跑测试确认通过**

Run: `tests.bat`
Expected: 无 FAIL。

- [ ] **Step 5: 提交**

```bash
git add src/native_invoke.* tests/test_native_resolve.cpp
git commit -m "feat: native invoker and hash table resolver"
```

---

### Task 7: 游戏集成（hook 安装 + 每帧 tick + 灯拦截）

**Files:**
- Create: `src/game.h`, `src/game.cpp`, `src/input.h`, `src/input.cpp`
- Modify: `src/dllmain.cpp`

**Interfaces:**
- Consumes: `ScanPattern`、`HookCreateAndEnable`/`HookInit`、`ParseSettings/LoadSettings`、`TapDetector`、`TurnSignalController`、`N_SetIndicatorLights`/`N_SetHazardLights`/`N_GetPlayerId`/`N_ConvertToPlayerIndex`/`N_GetPlayerChar`/`N_GetCarCharIsUsing`/`N_Timestep`
- Produces: 运行时行为；`GameSink : LampSink`（把 controller 的调用转成 native，绑定到玩家当前车）。

- [ ] **Step 1: 写 `src/input.h/.cpp`**

```cpp
struct InputFrame { bool left_down; bool right_down; };
InputFrame PollInput(const Settings& s);   // GetAsyncKeyState(VK) & 0x8000；手柄 XInputGetState 的 LB/RB 或上
```

XInput 用 `LoadLibraryW(L"xinput1_3.dll")` + `GetProcAddress("XInputGetState")`，失败则纯键盘。

- [ ] **Step 2: 写 `src/game.cpp` 集成逻辑**

要求（按此实现，不展开成代码）：
- `GameSink::SetIndicator(bool)` → `N_SetIndicatorLights(current_vehicle_, on)`；`SetHazard` 同理。
- 全局 `TurnSignalController g_controller`、`GameSink g_sink`、两个 `TapDetector`、`Settings g_settings`。
- `TickDetour()`：判断玩家驾驶状态 → 轮询输入 → `TapDetector::Update`（阈值 `g_settings.tap_threshold_ms`）→ 取 taps → `g_controller.Update(driving, N_Timestep()*1000, ltap, rtap, g_sink)`。
- 驾驶判定：`vehicle = FindPlayerVehicle(0)`（函数指针，pattern `8B 44 24 04 85 C0 75 15 A1 ? ? ? ? 83 F8 FF 75 04 33 C0 EB 07`）；`N_GetPlayerId→N_ConvertToPlayerIndex→N_GetPlayerChar` 得 ped；`N_GetCarCharIsUsing(ped)` == vehicle 且 `*(uint32_t*)(vehicle + 0xF50) == ped` 才算驾驶。
- `LightDetour(void* pVehicleStruct, void* edx, int light, float a3, int a4, int a5)`：若 `pVehicleStruct == FindPlayerVehicle(0)` 且 blinker 生效：左灯时 light ∈ {55,57} 直接 return；右灯时 light ∈ {54,56} 直接 return；否则调原函数（MinHook 的 trampoline，`__fastcall` 签名）。
- 初始化线程：等待 `FindWindowW(L"GTAIV", ...)` 或 3 秒；用 `GetModuleFileNameW(g_module, ...)` 取 asi 所在目录，拼 `GTA4.TurnSignals.ini` 后 `LoadSettings`；`HookInit`；扫描 5 个 pattern（见 spec §5.2），任一失败 → `Log` 并返回；安装两个 hook；`NativeTableInit` 用扫描到的两个全局地址。
- 日志：命中/失败逐项写。

- [ ] **Step 3: 更新 `dllmain.cpp`**

`InitializeASI` 中 `std::thread(InitThread).detach()`（`CreateThread` 亦可）；`DllMain` 的 PROCESS_DETACH 调 `HookUninit()`。

- [ ] **Step 4: 编译**

Run: `build.bat`
Expected: exit 0，无警告（`-Wall -Wextra`）。

- [ ] **Step 5: 提交**

```bash
git add src/dllmain.cpp src/game.* src/input.*
git commit -m "feat: game hooks and per-frame tick"
```

- [ ] **Step 6: 人工冒烟（需华配合或由执行者在本机跑）**

把 `build/GTA4.TurnSignals.asi` 与 `dist/GTA4.TurnSignals.ini` 复制到 `D:\steam\steamapps\common\Grand Theft Auto IV\GTAIV\plugins\`（asi 放 `plugins\` 根，ini 同目录），启动游戏，按 spec §7 第 2、3 条逐项验证；日志无错误。**先在火绒里把该 asi 加入信任区。**

---

### Task 8: 打包、文档与收尾

**Files:**
- Create: `dist/GTA4.TurnSignals.ini`, `README.md`, `LICENSE`, `NOTICE`
- Create: `docs/superpowers/plans/`（本文件已存在）

**Interfaces:**
- Consumes: 全部
- Produces: 可安装产物与说明

- [ ] **Step 1: 写 `dist/GTA4.TurnSignals.ini` 模板**

内容与 spec §5.7 一致，逐项加中文注释（键位、间隔、阈值、手柄、日志）。

- [ ] **Step 2: 写 README.md**

中文：功能、安装（复制两个文件到 `plugins\`）、按键说明、ini 说明、火绒信任区、回滚（删 asi）、排障（看 `GTA4.TurnSignals.log`；pattern 失败说明游戏版本不符）。

- [ ] **Step 3: 写 LICENSE（GPLv3 全文）与 NOTICE**

NOTICE 写明：本项目基于 ThirteenAG/GTAIV.EFLC.FusionFix commit e0590eb 的 `source/turnindicators.ixx` 逻辑移植；MinHook 版权与 BSD-2 许可证全文（`third_party/minhook/LICENSE.txt` 原样保留并在 NOTICE 引用）。

- [ ] **Step 4: 生成构建产物并核对**

Run: `build.bat`
Expected: `build/GTA4.TurnSignals.asi` 存在；`objdump -f` 显示 `pei-i386`；`objdump -p | grep "DLL Name"` 只出现 KERNEL32 / UCRT /（可选）xinput1_3。

- [ ] **Step 5: 最终提交**

```bash
git add -A
git commit -m "docs: packaging, license, readme"
```

- [ ] **Step 6: 交给华做游戏内验收**

按 spec §7 全部条目执行；验收通过后按需把 asi/ini 安装进游戏目录（安装前确认火绒信任区）。
