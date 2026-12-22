// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <windows.h>

// Globals shared with anticensor_region.S
extern "C"
{
    extern volatile uint8_t g_AntiCensorActive;
    void AntiCensorCompareRegion();
    extern void* AntiCensorOriginalComparison;
    extern void* AntiCensorSelectBundle;
}

namespace GenshinTweaks
{
    // Desired states (persisted in OptiScaler.ini under [Plugin.GenshinTweaks])
    extern std::atomic<bool> g_EnableAntiCensor;
    extern std::atomic<bool> g_DisableCharFade;
    extern std::atomic<bool> g_DisableUnderwaterMask;
    extern std::atomic<bool> g_TouchScreen;
    extern std::atomic<bool> g_HideUid;
    extern std::atomic<bool> g_EnableCameraMinDistance;
    extern std::atomic<float> g_CameraMinDistance;
    extern std::atomic<bool> g_ForceFullscreen;

    // Hook / capability status, read by the plugin tab
    extern std::atomic<bool> g_GameSupported;
    extern std::atomic<int> g_GameRegion; // -1 unknown, 0 CN (YuanShen.exe), 1 OS (GenshinImpact.exe)
    extern std::atomic<bool> g_InitDone;
    extern std::atomic<bool> g_AntiCensorRegionReady;
    extern std::atomic<bool> g_AntiCensorStoryReady;
    extern std::atomic<bool> g_CharFadeReady;
    extern std::atomic<bool> g_UnderwaterReady;
    extern std::atomic<bool> g_TouchInputReady;
    extern std::atomic<bool> g_TouchCursorReady;
    extern std::atomic<bool> g_HideUidReady;
    extern std::atomic<bool> g_CameraMinDistanceReady;
    extern std::atomic<bool> g_ForceFullscreenReady;

    void SetAntiCensorEnabled(bool enabled);
    void SetDisableCharFadeEnabled(bool enabled);
    void SetDisableUnderwaterMaskEnabled(bool enabled);
    void SetTouchScreenEnabled(bool enabled);
    void SetHideUidEnabled(bool enabled);
    void SetCameraMinDistanceEnabled(bool enabled);
    void SetCameraMinDistanceValue(float value);
    void SetForceFullscreenEnabled(bool enabled);

    // Installs all hooks. Blocking (pattern scans + MinHook); call from a worker thread.
    void InitHooks();

    // Implemented in plugin_main.cpp: forwards to the OptiScaler log.
    // Levels match OptiLogLevel: 0 debug, 1 info, 2 warn, 3 error.
    void LogLine(int level, const char* fmt, ...);
}