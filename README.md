# GTA4 Turn Signals

为 GTA IV 完整版（Complete Edition 1.2.0.59）添加手动左转灯、右转灯和双闪的独立 ASI 插件。不需要安装 FusionFix，不修改任何画面。

Standalone ASI plugin for GTA IV Complete Edition 1.2.0.59: manual left/right turn indicators and hazard lights. No FusionFix required, no visual changes.

## 功能 / Features

- `[` 左转灯，`]` 右转灯（轻点一下开，再点一下关）
- 两个键在 300ms 内先后轻点 = 双闪开/关
- 手柄 LB / RB 同理（可在 ini 关闭）
- 下车自动熄灯
- 与汉化补丁、Ultimate ASI Loader、FusionFix 共存（若装了 FusionFix，请保持其 `TURNINDICATORS` 功能关闭，默认就是关闭的）
- 零画质改动；不 hook 渲染、字体或文本

## 支持环境 / Requirements

- **仅支持 GTA IV: The Complete Edition 1.2.0.59**（Steam app 12210）。旧版 1.0.7.0 / 1.0.8.0 和 1.1.x **不支持**（内存特征不同）。
- Windows 10 / 11（Complete Edition 本身的系统要求；插件只依赖系统自带的 UCRT / USER32 / KERNEL32，无需装运行库）。
- Steam 或 Rockstar Launcher 的 CE 版本均可。
- 32 位游戏进程；需要 ASI 加载器。游戏目录里已有 Ultimate ASI Loader（`dinput8.dll`）或 FusionFix 即可。
- 插件失效时会静默退出，不影响游戏本体。

## 安装 / Installation

1. 把 `GTA4.TurnSignals.asi` 和 `GTA4.TurnSignals.ini` 复制到游戏目录的 `plugins\` 下：
   `<游戏目录>\GTAIV\plugins\`
2. 如果杀毒软件（如火绒、Defender）拦截，把该 asi 或 `plugins` 目录加入信任区。
3. 启动游戏，上车即可使用。

## 配置 / Configuration

编辑 `GTA4.TurnSignals.ini`（与 asi 同目录），改完重启游戏生效：

```ini
[Keys]
; 0xDB = [ ，0xDD = ]
Left=0xDB
Right=0xDD
[Behavior]
BlinkIntervalMs=400
TapThresholdMs=300
EnableGamepad=1
```

键位使用 Windows 虚拟键码，支持 `0x` 前缀或十进制。ini 请保存为 UTF-8（不要用 UTF-16），否则插件会回落到默认值。

## 卸载 / Uninstall

删除 `plugins\GTA4.TurnSignals.asi`（和 ini）即可，不留任何其它改动。

## 排障 / Troubleshooting

看 `plugins\GTA4.TurnSignals.log`：

- `Ready:` 初始化成功。灯不亮时确认游戏窗口在前台、人在驾驶位、按键没被其它 mod 占用。
- `Pattern scan failed` 游戏版本不是 1.2.0.59，或 exe 被替换过。
- `Failed to hook ...` / `Failed to patch ...` 被杀软拦截或补丁地址异常，加信任区后重启游戏。
- 本插件只 hook 两个点（车辆灯函数、CGame::Process 调用点），与相机/画面类 mod 无交集；排查冲突时先单独启用本插件。

## 构建 / Building

需要 32 位 MinGW-w64（GCC 13+，C++17）。把 `MINGW_BIN` 指向含 `g++.exe` 的目录，或确保 `g++` 在 PATH 中：

```bat
set MINGW_BIN=C:\mingw32\bin
build.bat
tests.bat
```

产物在 `build\GTA4.TurnSignals.asi`。`dist\` 下有随包发布的 ini。

MinGW-w64 i686 is required (the game is 32-bit). Static runtime linking is used, so the plugin has no MinGW DLL dependencies.

## 许可 / License

GPLv3。基于 [ThirteenAG/GTAIV.EFLC.FusionFix](https://github.com/ThirteenAG/GTAIV.EFLC.FusionFix)（commit `e0590eb`）的 `turnindicators` 模块移植，详见 `NOTICE` 与 `LICENSE`。

内置 MinHook v1.3.4（BSD-2-Clause），见 `third_party/minhook/LICENSE.txt`。
