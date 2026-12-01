# GTA4 Turn Signals

给 GTA IV 完整版（Complete Edition 1.2.0.59）加手动左转灯、右转灯、双闪的独立 ASI 插件。不安装 FusionFix，不改任何画面。

## 功能

- `[` 左转灯，`]` 右转灯（轻点一下开，再点一下关）
- 两个键在 300ms 内各轻点一次 = 双闪开/关
- 手柄 LB / RB 同理（可在 ini 关闭）
- 下车自动熄灯
- 与汉化补丁、Ultimate ASI Loader 共存

## 安装

1. 把 `GTA4.TurnSignals.asi` 和 `GTA4.TurnSignals.ini` 复制到游戏目录的 `plugins\` 下：
   `D:\steam\steamapps\common\Grand Theft Auto IV\GTAIV\plugins\`
2. 首次运行前，在火绒里把 `GTA4.TurnSignals.asi` 加入信任区，避免被拦截。
3. 启动游戏，进游戏开车即可使用。

插件失效时会静默退出，不影响游戏本体；原因写在 `plugins\GTA4.TurnSignals.log`。

## 配置

编辑 `GTA4.TurnSignals.ini`（与 asi 同目录），改完重启游戏生效：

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

## 卸载

删除 `plugins\GTA4.TurnSignals.asi`（和 ini）即可，不留任何其它改动。

## 排障

- 灯不亮：看 `GTA4.TurnSignals.log`。
  - `Pattern scan failed`：游戏版本不是 1.2.0.59，或 exe 被替换过。
  - `Failed to hook ...`：被安全软件拦截，加信任区后重启游戏。
  - `Ready:`：初始化成功，问题在按键/输入；确认游戏窗口在前台。
- 与其它 mod 冲突：本插件只 hook 两个点（车辆灯函数、CGame::Process 调用点），排查时先单独启用本插件。

## 许可

GPLv3。基于 ThirteenAG/GTAIV.EFLC.FusionFix（commit e0590eb）的 `turnindicators` 模块移植，详见 `NOTICE` 和 `LICENSE`。
内置 MinHook v1.3.4，BSD-2-Clause，见 `third_party/minhook/LICENSE.txt`。
