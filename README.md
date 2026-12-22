# GenshinTweaks — OptiScaler Plugin for Genshin Impact 7.3

[中文](#中文) · [English](#english)

An OptiScaler plugin (`.asi`) that exposes seven client-side toggles for Genshin Impact 7.3 in the OptiScaler overlay menu: **anti-censor asset loading, character fade removal, underwater mask removal, mobile/touch UI mode, UID watermark hiding, minimum camera distance adjustment, and desktop-resolution fullscreen**.

| Menu toggle | Config key | Description |
|---|---|---|
| Anti-censor | `EnableAntiCensor` | Loads uncensored (global) costume assets on the CN client and redirects story costume paths |
| Disable character fade | `DisableCharFade` | Keeps the character opaque when the camera is close |
| Disable underwater mask | `DisableUnderwaterMask` | Disables the underwater screen mask |
| Mobile / touch UI mode | `TouchScreen` | Switches the input manager to Mobile/TouchScreen mode (mobile UI layout) |
| Hide bottom-right UID | `HideUID` | Hides the UID watermark in the bottom-right corner |
| Modify minimum camera distance | `EnableCameraMinDistance` + `CameraMinDistance` | Overrides the lower limit of the third-person camera distance (0.1–6.0) |
| Force fullscreen at screen resolution | `ForceFullscreen` | Forces the game to run fullscreen at the current desktop resolution |

> For learning and personal use only. This project does not include any game files.

---

<a name="中文"></a>
## 中文

### 功能简介

GenshinTweaks 通过 OptiScaler Plugin SDK 加载，在 OptiScaler 菜单的 **PLUGINS → Genshin Tweaks** 页签中提供以下七个开关，设置自动保存到 `OptiScaler.ini` 的 `[Plugin.GenshinTweaks]` 段：

1. **反和谐（`EnableAntiCensor`）**
   - 国服 `YuanShen.exe`：挂钩资源索引中的区域判定点，对琴、安柏、莫娜、罗莎莉亚的模型、皮肤、图标等资源改用国际服未和谐 bundle；同时重定向 9 个 `NPC_*_Edit` 剧情服装路径到原始版本。
   - 适用于国服/国际服客户端，涉及已加载资源，切换后需重开地图或重启游戏。

2. **反角色虚化（`DisableCharFade`）**
   - 挂钩 `PlayerPerspective`，镜头贴近角色时保持角色不透明，不再淡出虚化。即时生效。

3. **禁用下水遮罩（`DisableUnderwaterMask`）**
   - 接管 `UnderwaterPre/Main/Post` 三个阶段，改为每帧调用原生 `UnderwaterClear` 清空遮罩状态。即时生效。

4. **启用手机端 UI 模式（`TouchScreen`）**
   - 在每帧 `ChangeFOV` 中调用输入管理器的 `SwitchInputMode`：开启切到 Mobile/TouchScreen 模式，关闭切回 PC 键鼠模式；同时处理手机模式下的光标显示与恢复。即时生效。

5. **隐藏右下角 UID（`HideUID`）**
   - 通过 il2cpp `StringNew` / `FindGameObject` / `SetActive` 隐藏 `/BetaWatermarkCanvas(Clone)/Panel/TxtUID`，并周期性维持隐藏；关闭开关后恢复显示。

6. **镜头下限距离修改（`EnableCameraMinDistance` + `CameraMinDistance`）**
   - 在 `DistanceCollect` / `InitializeRadius` 钩子中临时改写 `PipelineCameraGlobalConfig` 的 `MinimumDistance`，调用原函数后恢复原值，只影响普通跟随镜头。
   - 滑块范围 0.1–6.0，默认 1.0；数值越小镜头可离角色越近。即时生效。

7. **按屏幕分辨率强制全屏（`ForceFullscreen`）**
   - 读取当前桌面分辨率，并写入游戏注册表 `HKCU\SOFTWARE\miHoYo\原神`（国际服为 `Genshin Impact`）下的 `Screenmanager Resolution Width` / `Height` 与 `Screenmanager Is Fullscreen mode`（`=1`），方式与 [genshin-resolution-tool](https://github.com/OrdosX/genshin-resolution-tool) 一致。
   - 写入发生在 `OptiPluginInit`（游戏读取显示设置之前）以及菜单开关切换时。游戏运行中切换后需重启游戏生效；关闭开关会恢复写入前的原值。

### 安装与使用

前置条件：Windows 10/11 x64、原神 7.3（`YuanShen.exe` 或 `GenshinImpact.exe`）、支持 Plugin SDK 的 [OptiScaler](https://github.com/optiscaler/OptiScaler)。

1. 将 `dist/GenshinTweaks.asi` 复制到 OptiScaler 的 `plugins` 目录（例如 `<游戏目录>/OptiScaler/plugins/`）。
2. 在 `OptiScaler.ini` 中确认已开启 ASI 插件加载：

   ```ini
   LoadAsiPlugins=true
   ```

3. 启动游戏，按 `Insert` 打开 OptiScaler 菜单，进入 **PLUGINS → Genshin Tweaks** 勾选需要的功能。状态区会显示各功能对应的 hook / 注册表状态，日志前缀为 `[GenshinTweaks]`。

也可以在 `OptiScaler.ini` 中直接配置：

```ini
[Plugin.GenshinTweaks]
EnableAntiCensor=false
DisableCharFade=false
DisableUnderwaterMask=false
TouchScreen=false
HideUID=false
EnableCameraMinDistance=false
CameraMinDistance=1.00
ForceFullscreen=false
```

### 目录结构

```
├── src/
│   ├── optiscaler_plugin.h      # OptiScaler Plugin SDK
│   ├── plugin_main.cpp          # OptiPluginInit / 菜单页签 / 配置读写
│   ├── hooks.h / hooks.cpp      # 功能钩子、开关门控与 Screenmanager 注册表
│   ├── patterns.h / patterns.cpp# 7.3 特征码与 PE 指纹校验
│   ├── scanner.h / scanner.cpp  # 特征码扫描与内存可读性检查
│   └── anticensor_region.S      # 反和谐资源区选择钩子（GNU as）
├── vendor/minhook/              # MinHook（BSD-2-Clause）
├── dist/
│   ├── GenshinTweaks.asi        # 已签名插件（v1.1.1）
│   └── GenshinTweaks-1.1.1.zip  # 插件 + 源码发布包
├── build.sh                     # llvm-mingw 交叉编译脚本
└── LICENSE                      # AGPL-3.0-or-later
```

### 构建

需要 llvm-mingw（UCRT）工具链：

```bash
./build.sh /path/to/llvm-mingw/bin
```

产物为 `dist/GenshinTweaks.asi`（PE32+ x64 DLL，仅导出 `OptiPluginInit`，依赖 `user32`、`ntdll`、`advapi32`、`kernel32` 与 UCRT）。

### 说明与许可

- 仅对原神 7.3 的 `YuanShen.exe` / `GenshinImpact.exe` PE 指纹启用钩子；其它版本会显示 Unsupported 且不安装任何钩子。
- 插件源码基于 FufuLauncher.UnlockerIsland 的实现移植，采用 AGPL-3.0-or-later；`src/optiscaler_plugin.h` 来自 OptiScaler Plugin SDK（MIT）；`vendor/minhook` 为 MinHook（BSD-2-Clause，见其中 `LICENSE.txt` 与 `vendor/OPTISCALER_PLUGIN_SDK_LICENSE`）。

---

<a name="english"></a>
## English

### Features

GenshinTweaks is loaded through the OptiScaler Plugin SDK and adds a **PLUGINS → Genshin Tweaks** tab to the OptiScaler overlay. All settings are persisted in the `[Plugin.GenshinTweaks]` section of `OptiScaler.ini`:

1. **Anti-censor (`EnableAntiCensor`)**
   - On the CN `YuanShen.exe`, hooks the asset-region decision so the censored models, costumes and icons of Jean, Amber, Mona and Rosaria resolve to the global uncensored bundles; also redirects nine `NPC_*_Edit` story-costume paths to their original versions.
   - Works on CN/OS clients. Because assets may already be loaded, re-enter the map or restart the game after toggling.

2. **Disable character fade (`DisableCharFade`)**
   - Hooks `PlayerPerspective` and forces the fade factor to `1.0` when the camera gets close to the character. Takes effect immediately.

3. **Disable underwater mask (`DisableUnderwaterMask`)**
   - Skips `UnderwaterPre/Main/Post` and calls the native `UnderwaterClear` every frame to keep the mask cleared. Takes effect immediately.

4. **Mobile / touch UI mode (`TouchScreen`)**
   - Calls the input manager's `SwitchInputMode` from the per-frame `ChangeFOV` hook: Mobile/TouchScreen mode when enabled, PC keyboard+mouse when disabled. Also manages cursor visibility for mobile mode. Takes effect immediately.

5. **Hide bottom-right UID (`HideUID`)**
   - Uses il2cpp `StringNew` / `FindGameObject` / `SetActive` to hide `/BetaWatermarkCanvas(Clone)/Panel/TxtUID` and periodically re-applies the hidden state. Restores the UID when turned off.

6. **Modify minimum camera distance (`EnableCameraMinDistance` + `CameraMinDistance`)**
   - Temporarily overrides `MinimumDistance` in `PipelineCameraGlobalConfig` inside the `DistanceCollect` and `InitializeRadius` hooks, then restores the original value after the native call. Only affects the normal follow camera.
   - Slider range 0.1–6.0 (default 1.0); lower values allow the camera to zoom closer to the character. Takes effect immediately.

7. **Force fullscreen at screen resolution (`ForceFullscreen`)**
   - Reads the current desktop resolution and writes it to the game's registry values under `HKCU\SOFTWARE\miHoYo\原神` (or `Genshin Impact` for the global client): `Screenmanager Resolution Width` / `Height` and `Screenmanager Is Fullscreen mode` (`=1`), matching [genshin-resolution-tool](https://github.com/OrdosX/genshin-resolution-tool).
   - Written during `OptiPluginInit` (before the engine reads display settings) and when the menu toggle changes. Toggling while the game is running applies on the next launch; disabling restores the previous values.

### Installation & Usage

Requirements: Windows 10/11 x64, Genshin Impact 7.3 (`YuanShen.exe` or `GenshinImpact.exe`), and [OptiScaler](https://github.com/optiscaler/OptiScaler) with Plugin SDK support.

1. Copy `dist/GenshinTweaks.asi` into OptiScaler's `plugins` directory (e.g. `<game dir>/OptiScaler/plugins/`).
2. Make sure ASI plugin loading is enabled in `OptiScaler.ini`:

   ```ini
   LoadAsiPlugins=true
   ```

3. Launch the game, press `Insert` to open the OptiScaler menu and open **PLUGINS → Genshin Tweaks**. The status lines report hook / registry readiness; log lines use the `[GenshinTweaks]` prefix.

Or configure `OptiScaler.ini` directly:

```ini
[Plugin.GenshinTweaks]
EnableAntiCensor=false
DisableCharFade=false
DisableUnderwaterMask=false
TouchScreen=false
HideUID=false
EnableCameraMinDistance=false
CameraMinDistance=1.00
ForceFullscreen=false
```

### Building

Requires the llvm-mingw (UCRT) toolchain:

```bash
./build.sh /path/to/llvm-mingw/bin
```

Output: `dist/GenshinTweaks.asi` (PE32+ x64 DLL, exports only `OptiPluginInit`; imports `user32`, `ntdll`, `advapi32`, `kernel32` and UCRT).

### Notes & License

- Hooks are only installed when the main module matches the Genshin 7.3 PE fingerprint of `YuanShen.exe` / `GenshinImpact.exe`; other builds show `Unsupported` and install no hooks.
- Portions of the hook logic are ported from FufuLauncher.UnlockerIsland and licensed under AGPL-3.0-or-later. `src/optiscaler_plugin.h` is from the OptiScaler Plugin SDK (MIT); `vendor/minhook` is MinHook (BSD-2-Clause, see its `LICENSE.txt` and `vendor/OPTISCALER_PLUGIN_SDK_LICENSE`).