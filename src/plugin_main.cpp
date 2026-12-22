// SPDX-License-Identifier: AGPL-3.0-or-later
// OptiScaler ASI plugin entry point: menu tab + INI settings ([Plugin.GenshinTweaks]).

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "hooks.h"
#include "optiscaler_plugin.h"

namespace
{
    const OptiPluginApi* g_api = nullptr;
    OptiPlugin* g_plugin = nullptr;

    constexpr const char* kKeyAntiCensor = "EnableAntiCensor";
    constexpr const char* kKeyCharFade = "DisableCharFade";
    constexpr const char* kKeyUnderwater = "DisableUnderwaterMask";
    constexpr const char* kKeyTouchScreen = "TouchScreen";
    constexpr const char* kKeyHideUid = "HideUID";
    constexpr const char* kKeyCameraMinDist = "EnableCameraMinDistance";
    constexpr const char* kKeyCameraMinDistValue = "CameraMinDistance";
    constexpr const char* kKeyForceFullscreen = "ForceFullscreen";

    // Mirrors of the persisted settings, touched only by the menu render thread
    // (loaded once in OptiPluginInit before the tab is registered).
    struct UiSettings
    {
        bool antiCensor = false;
        bool charFade = false;
        bool underwaterMask = false;
        bool touchScreen = false;
        bool hideUid = false;
        bool cameraMinDistance = false;
        float cameraMinDistanceValue = 1.0f;
        bool forceFullscreen = false;
    };
    UiSettings g_ui;
}

namespace GenshinTweaks
{
    void LogLine(int level, const char* fmt, ...)
    {
        char buffer[512];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buffer, sizeof(buffer), fmt, args);
        va_end(args);

        if (g_api && g_plugin && g_api->Log)
        {
            g_api->Log(g_plugin, static_cast<OptiLogLevel>(level), buffer);
        }
        else
        {
            char line[560];
            snprintf(line, sizeof(line), "[GenshinTweaks] %s\n", buffer);
            OutputDebugStringA(line);
        }
    }
}

namespace
{
    const char* ReadyText(bool ready)
    {
        return ready ? "ready" : "unavailable";
    }

    void DrawTab(void* /*userData*/)
    {
        if (!g_api) return;

        g_api->Section("Toggles");

        bool changed = false;

        bool antiCensor = g_ui.antiCensor;
        if (g_api->Checkbox("Anti-censor##EnableAntiCensor", &antiCensor))
        {
            g_ui.antiCensor = antiCensor;
            GenshinTweaks::SetAntiCensorEnabled(antiCensor);
            g_api->SetBool(g_plugin, kKeyAntiCensor, antiCensor);
            changed = true;
        }
        g_api->ItemTooltip(
            "CN client: load the international (uncensored) costume assets\n"
            "and story costume models instead of the censored ones.\n"
            "Applies to assets loaded after enabling: reopen the map or restart the game.");

        bool charFade = g_ui.charFade;
        if (g_api->Checkbox("Disable character fade##DisableCharFade", &charFade))
        {
            g_ui.charFade = charFade;
            GenshinTweaks::SetDisableCharFadeEnabled(charFade);
            g_api->SetBool(g_plugin, kKeyCharFade, charFade);
            changed = true;
        }
        g_api->ItemTooltip(
            "Keeps the active character fully visible when the camera gets close.\n"
            "Takes effect immediately.");

        bool underwater = g_ui.underwaterMask;
        if (g_api->Checkbox("Disable underwater mask##DisableUnderwaterMask", &underwater))
        {
            g_ui.underwaterMask = underwater;
            GenshinTweaks::SetDisableUnderwaterMaskEnabled(underwater);
            g_api->SetBool(g_plugin, kKeyUnderwater, underwater);
            changed = true;
        }
        g_api->ItemTooltip(
            "Clears the underwater screen mask every frame instead of letting\n"
            "the game draw it. Takes effect immediately.");

        bool touchScreen = g_ui.touchScreen;
        if (g_api->Checkbox("Mobile / touch UI mode##TouchScreen", &touchScreen))
        {
            g_ui.touchScreen = touchScreen;
            GenshinTweaks::SetTouchScreenEnabled(touchScreen);
            g_api->SetBool(g_plugin, kKeyTouchScreen, touchScreen);
            changed = true;
        }
        g_api->ItemTooltip(
            "Switches the game's input manager to the Mobile/TouchScreen mode\n"
            "(mobile UI layout). Takes effect within a frame; turning it off\n"
            "switches back to PC keyboard+mouse.");

        bool hideUid = g_ui.hideUid;
        if (g_api->Checkbox("Hide bottom-right UID##HideUID", &hideUid))
        {
            g_ui.hideUid = hideUid;
            GenshinTweaks::SetHideUidEnabled(hideUid);
            g_api->SetBool(g_plugin, kKeyHideUid, hideUid);
            changed = true;
        }
        g_api->ItemTooltip(
            "Hides the UID watermark in the bottom-right corner.\n"
            "Takes effect within a couple of seconds; turning it off restores the UID.");

        bool cameraMinDist = g_ui.cameraMinDistance;
        if (g_api->Checkbox("Modify minimum camera distance##EnableCameraMinDistance", &cameraMinDist))
        {
            g_ui.cameraMinDistance = cameraMinDist;
            GenshinTweaks::SetCameraMinDistanceEnabled(cameraMinDist);
            g_api->SetBool(g_plugin, kKeyCameraMinDist, cameraMinDist);
            changed = true;
        }
        g_api->ItemTooltip(
            "Overrides the game's minimum (closest) third-person camera distance.\n"
            "Smaller values let the camera zoom closer to the character.");

        if (g_api->Disabled) g_api->Disabled(!g_ui.cameraMinDistance);
        if (g_api->SliderFloat("Minimum camera distance##CameraMinDistance",
                &g_ui.cameraMinDistanceValue, 0.1f, 6.0f, "%.2f"))
        {
            GenshinTweaks::SetCameraMinDistanceValue(g_ui.cameraMinDistanceValue);
            g_api->SetFloat(g_plugin, kKeyCameraMinDistValue, g_ui.cameraMinDistanceValue);
            changed = true;
        }
        if (g_api->Disabled) g_api->Disabled(false);
        g_api->ItemTooltip(
            "Minimum camera distance written to the pipeline camera config (0.1 - 6.0).\n"
            "Takes effect on the next camera update.");

        bool forceFullscreen = g_ui.forceFullscreen;
        if (g_api->Checkbox("Force fullscreen at screen resolution##ForceFullscreen", &forceFullscreen))
        {
            g_ui.forceFullscreen = forceFullscreen;
            GenshinTweaks::SetForceFullscreenEnabled(forceFullscreen);
            g_api->SetBool(g_plugin, kKeyForceFullscreen, forceFullscreen);
            changed = true;
        }
        g_api->ItemTooltip(
            "For custom resolutions the game cannot apply: writes the game's\n"
            "Screenmanager registry values (same as genshin-resolution-tool) to\n"
            "the desktop resolution + fullscreen=1. Applies on the next game launch.\n"
            "Turning it off restores the previous registry values.");

        if (changed && g_api->SaveSettings)
            g_api->SaveSettings(g_plugin);

        g_api->Section("Status");

        if (!GenshinTweaks::g_InitDone.load(std::memory_order_acquire))
        {
            g_api->TextDisabled("Initializing hooks...");
            return;
        }

        if (!GenshinTweaks::g_GameSupported.load(std::memory_order_relaxed))
        {
            g_api->TextColored(1.0f, 0.45f, 0.45f, 1.0f,
                "Unsupported executable or game build");
            g_api->TextDisabled(
                "Targets Genshin Impact 7.3 (YuanShen.exe CN or GenshinImpact.exe global).\n"
                "Hooks are disabled for other builds to avoid crashes.");
            return;
        }

        const bool isOS = GenshinTweaks::g_GameRegion.load(std::memory_order_relaxed) == 1;
        g_api->Text(isOS ? "Game: GenshinImpact.exe 7.3 (global)" : "Game: YuanShen.exe 7.3 (CN)");

        char line[160];

        if (isOS)
        {
            g_api->TextDisabled("Anti-censor asset region: not needed on global client");
        }
        else
        {
            snprintf(line, sizeof(line), "Anti-censor asset region hook: %s",
                ReadyText(GenshinTweaks::g_AntiCensorRegionReady.load()));
            g_api->Text(line);
        }

        snprintf(line, sizeof(line), "Anti-censor story costume hook: %s",
            ReadyText(GenshinTweaks::g_AntiCensorStoryReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Character fade hook: %s",
            ReadyText(GenshinTweaks::g_CharFadeReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Underwater mask hooks: %s",
            ReadyText(GenshinTweaks::g_UnderwaterReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Mobile UI input switch: %s",
            ReadyText(GenshinTweaks::g_TouchInputReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Mobile UI cursor hook: %s",
            ReadyText(GenshinTweaks::g_TouchCursorReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Hide UID entries: %s",
            ReadyText(GenshinTweaks::g_HideUidReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Minimum camera distance hooks: %s",
            ReadyText(GenshinTweaks::g_CameraMinDistanceReady.load()));
        g_api->Text(line);

        snprintf(line, sizeof(line), "Force fullscreen registry control: %s",
            ReadyText(GenshinTweaks::g_ForceFullscreenReady.load()));
        g_api->Text(line);

        g_api->Spacing();
        g_api->TextDisabled("Settings are stored in [Plugin.GenshinTweaks] of OptiScaler.ini");
    }

    DWORD WINAPI InitThreadProc(LPVOID /*param*/)
    {
        // Let the loader finish OptiScaler's DllMain before scanning and patching code.
        Sleep(100);
        GenshinTweaks::InitHooks();
        return 0;
    }

    bool HasRequiredApi(const OptiPluginApi* api)
    {
        if (!api) return false;
        if (!OPTI_API_HAS(api, RegisterTab)) return false;
        if (!OPTI_API_HAS(api, Section)) return false;
        if (!OPTI_API_HAS(api, Checkbox)) return false;
        if (!OPTI_API_HAS(api, ItemTooltip)) return false;
        if (!OPTI_API_HAS(api, Text)) return false;
        if (!OPTI_API_HAS(api, TextDisabled)) return false;
        if (!OPTI_API_HAS(api, TextColored)) return false;
        if (!OPTI_API_HAS(api, Spacing)) return false;
        if (!OPTI_API_HAS(api, SliderFloat)) return false;
        if (!OPTI_API_HAS(api, GetBool)) return false;
        if (!OPTI_API_HAS(api, SetBool)) return false;
        if (!OPTI_API_HAS(api, GetFloat)) return false;
        if (!OPTI_API_HAS(api, SetFloat)) return false;
        if (!OPTI_API_HAS(api, SaveSettings)) return false;
        if (!OPTI_API_HAS(api, Log)) return false;
        return true;
    }
}

extern "C" __declspec(dllexport) bool OptiPluginInit(const OptiPluginApi* api, OptiPlugin* plugin)
{
    if (!api || !plugin || !HasRequiredApi(api)) return false;

    g_api = api;
    g_plugin = plugin;

    // Load saved toggles from [Plugin.GenshinTweaks] before any hook is installed.
    g_ui.antiCensor = api->GetBool(plugin, kKeyAntiCensor, false);
    g_ui.charFade = api->GetBool(plugin, kKeyCharFade, false);
    g_ui.underwaterMask = api->GetBool(plugin, kKeyUnderwater, false);
    g_ui.touchScreen = api->GetBool(plugin, kKeyTouchScreen, false);
    g_ui.hideUid = api->GetBool(plugin, kKeyHideUid, false);
    g_ui.cameraMinDistance = api->GetBool(plugin, kKeyCameraMinDist, false);
    g_ui.cameraMinDistanceValue = api->GetFloat(plugin, kKeyCameraMinDistValue, 1.0f);
    if (!(g_ui.cameraMinDistanceValue >= 0.1f && g_ui.cameraMinDistanceValue <= 6.0f))
        g_ui.cameraMinDistanceValue = 1.0f;
    g_ui.forceFullscreen = api->GetBool(plugin, kKeyForceFullscreen, false);

    GenshinTweaks::SetAntiCensorEnabled(g_ui.antiCensor);
    GenshinTweaks::SetDisableCharFadeEnabled(g_ui.charFade);
    GenshinTweaks::SetDisableUnderwaterMaskEnabled(g_ui.underwaterMask);
    GenshinTweaks::SetTouchScreenEnabled(g_ui.touchScreen);
    GenshinTweaks::SetHideUidEnabled(g_ui.hideUid);
    GenshinTweaks::SetCameraMinDistanceEnabled(g_ui.cameraMinDistance);
    GenshinTweaks::SetCameraMinDistanceValue(g_ui.cameraMinDistanceValue);
    GenshinTweaks::SetForceFullscreenEnabled(g_ui.forceFullscreen);

    GenshinTweaks::LogLine(1,
        "Loaded (API v%u, size %u): EnableAntiCensor=%d DisableCharFade=%d DisableUnderwaterMask=%d TouchScreen=%d HideUID=%d EnableCameraMinDistance=%d CameraMinDistance=%.2f ForceFullscreen=%d",
        api->version, api->size,
        static_cast<int>(g_ui.antiCensor),
        static_cast<int>(g_ui.charFade),
        static_cast<int>(g_ui.underwaterMask),
        static_cast<int>(g_ui.touchScreen),
        static_cast<int>(g_ui.hideUid),
        static_cast<int>(g_ui.cameraMinDistance),
        g_ui.cameraMinDistanceValue,
        static_cast<int>(g_ui.forceFullscreen));

    if (!api->RegisterTab(plugin, "Genshin Tweaks",
            "Genshin Impact 7.3 toggles: anti-censor, character fade, underwater mask, mobile UI, hide UID, camera distance, fullscreen resolution",
            &DrawTab, nullptr))
    {
        GenshinTweaks::LogLine(2, "RegisterTab failed");
    }

    // Hooks are installed on a worker thread: OptiPluginInit runs inside the loader lock.
    HANDLE thread = CreateThread(nullptr, 0, &InitThreadProc, nullptr, 0, nullptr);
    if (thread)
    {
        CloseHandle(thread);
    }
    else
    {
        GenshinTweaks::LogLine(3, "CreateThread failed (%lu), hooks not installed", GetLastError());
    }

    return true;
}