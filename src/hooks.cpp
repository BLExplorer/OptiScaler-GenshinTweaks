// SPDX-License-Identifier: AGPL-3.0-or-later
// Game hooks for the Genshin 7.3 toggles.
// Logic ported from FufuLauncher.UnlockerIsland:
//   - AntiCensor/AntiCensor.cpp + AssetRegion.asm     -> EnableAntiCensor
//   - Visual/Visual.cpp (hk_PlayerPerspective)        -> DisableCharFade
//   - UnderwaterMask/UnderwaterMask.cpp               -> DisableUnderwaterMask
//   - Core/Hooks.cpp (TrySwitchTouchScreen, SetCursor) -> TouchScreen
//   - HideUI/HideUI.cpp (UpdateHideUID)               -> HideUID
//   - CameraDistance/CameraDistance.cpp (global min)  -> EnableCameraMinDistance
//   - Registry Screenmanager width/height/fullscreen  -> ForceFullscreen
//     (same values as OrdosX/genshin-resolution-tool)

#include "hooks.h"

#include "MinHook.h"
#include "patterns.h"
#include "scanner.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>

// ---------------------------------------------------------------------------
// Toggle state and status
// ---------------------------------------------------------------------------
extern "C"
{
    volatile uint8_t g_AntiCensorActive = 0;
    void* AntiCensorOriginalComparison = nullptr;
    void* AntiCensorSelectBundle = nullptr;
}

namespace GenshinTweaks
{
    std::atomic<bool> g_EnableAntiCensor{false};
    std::atomic<bool> g_DisableCharFade{false};
    std::atomic<bool> g_DisableUnderwaterMask{false};
    std::atomic<bool> g_TouchScreen{false};
    std::atomic<bool> g_HideUid{false};
    std::atomic<bool> g_EnableCameraMinDistance{false};
    std::atomic<float> g_CameraMinDistance{1.0f};
    std::atomic<bool> g_ForceFullscreen{false};

    std::atomic<bool> g_GameSupported{false};
    std::atomic<int> g_GameRegion{-1};
    std::atomic<bool> g_InitDone{false};
    std::atomic<bool> g_AntiCensorRegionReady{false};
    std::atomic<bool> g_AntiCensorStoryReady{false};
    std::atomic<bool> g_CharFadeReady{false};
    std::atomic<bool> g_UnderwaterReady{false};
    std::atomic<bool> g_TouchInputReady{false};
    std::atomic<bool> g_TouchCursorReady{false};
    std::atomic<bool> g_HideUidReady{false};
    std::atomic<bool> g_CameraMinDistanceReady{false};
    std::atomic<bool> g_ForceFullscreenReady{false};

    // -----------------------------------------------------------------------
    // Screenmanager registry (same values as genshin-resolution-tool):
    //   HKCU\SOFTWARE\miHoYo\原神 | Genshin Impact
    //     "Screenmanager Resolution Width_h..."
    //     "Screenmanager Resolution Height_h..."
    //     "Screenmanager Is Fullscreen mode_h..."
    // -----------------------------------------------------------------------
    namespace FullscreenRegistry
    {
        constexpr size_t kRegNameMax = 512;

        struct ScreenState
        {
            bool valid = false;
            wchar_t widthName[kRegNameMax] = {};
            wchar_t heightName[kRegNameMax] = {};
            wchar_t fullscreenName[kRegNameMax] = {};
            DWORD width = 0;
            DWORD height = 0;
            DWORD fullscreen = 0;
        };

        ScreenState g_saved;
        bool g_written = false;

        HKEY OpenKey()
        {
            const bool isOs = GetModuleHandleW(L"GenshinImpact.exe") != nullptr;
            const wchar_t* paths[2] = {
                isOs ? L"SOFTWARE\\miHoYo\\Genshin Impact" : L"SOFTWARE\\miHoYo\\原神",
                isOs ? L"SOFTWARE\\miHoYo\\原神" : L"SOFTWARE\\miHoYo\\Genshin Impact"};

            for (const wchar_t* path : paths)
            {
                HKEY key = nullptr;
                if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ | KEY_SET_VALUE, &key) == ERROR_SUCCESS)
                    return key;
            }
            return nullptr;
        }

        bool ReadState(HKEY key, ScreenState& state)
        {
            state = {};
            for (DWORD index = 0;; ++index)
            {
                wchar_t name[kRegNameMax] = {};
                DWORD nameLength = kRegNameMax - 1;
                DWORD type = 0;
                DWORD value = 0;
                DWORD valueSize = sizeof(value);
                const LONG result = RegEnumValueW(key, index, name, &nameLength, nullptr, &type,
                    reinterpret_cast<BYTE*>(&value), &valueSize);
                if (result == ERROR_NO_MORE_ITEMS) break;
                if (result != ERROR_SUCCESS || type != REG_DWORD ||
                    valueSize != sizeof(value) || nameLength == 0)
                    continue;
                name[nameLength] = L'\0';

                if (wcsncmp(name, L"Screenmanager", 13) != 0) continue;

                if (wcsstr(name, L"Width") && state.widthName[0] == L'\0')
                {
                    wcscpy(state.widthName, name);
                    state.width = value;
                }
                else if (wcsstr(name, L"Height") && state.heightName[0] == L'\0')
                {
                    wcscpy(state.heightName, name);
                    state.height = value;
                }
                else if (wcsstr(name, L"Fullscreen") && state.fullscreenName[0] == L'\0')
                {
                    wcscpy(state.fullscreenName, name);
                    state.fullscreen = value;
                }
            }

            state.valid = state.widthName[0] != L'\0' &&
                state.heightName[0] != L'\0' &&
                state.fullscreenName[0] != L'\0';
            return state.valid;
        }

        bool WriteDword(HKEY key, const wchar_t* name, DWORD value)
        {
            return RegSetValueExW(key, name, 0, REG_DWORD,
                reinterpret_cast<const BYTE*>(&value), sizeof(value)) == ERROR_SUCCESS;
        }

        bool GetScreenResolution(int& width, int& height)
        {
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) &&
                mode.dmPelsWidth > 0 && mode.dmPelsHeight > 0)
            {
                width = static_cast<int>(mode.dmPelsWidth);
                height = static_cast<int>(mode.dmPelsHeight);
                return true;
            }
            width = GetSystemMetrics(SM_CXSCREEN);
            height = GetSystemMetrics(SM_CYSCREEN);
            return width > 0 && height > 0;
        }

        bool CheckAvailable()
        {
            HKEY key = OpenKey();
            if (!key) return false;
            ScreenState state;
            const bool ok = ReadState(key, state);
            RegCloseKey(key);
            return ok;
        }

        bool Apply()
        {
            HKEY key = OpenKey();
            if (!key)
            {
                LogLine(2, "ForceFullscreen: miHoYo registry key not found");
                return false;
            }

            ScreenState current;
            if (!ReadState(key, current))
            {
                RegCloseKey(key);
                LogLine(2, "ForceFullscreen: Screenmanager registry values not found");
                return false;
            }

            int width = 0, height = 0;
            if (!GetScreenResolution(width, height))
            {
                RegCloseKey(key);
                LogLine(2, "ForceFullscreen: failed to query screen resolution");
                return false;
            }

            if (!g_saved.valid)
            {
                g_saved = current;
                g_saved.valid = true;
            }

            const bool ok =
                WriteDword(key, current.widthName, static_cast<DWORD>(width)) &&
                WriteDword(key, current.heightName, static_cast<DWORD>(height)) &&
                WriteDword(key, current.fullscreenName, 1);
            RegCloseKey(key);
            if (!ok)
            {
                LogLine(2, "ForceFullscreen: failed to write Screenmanager registry values");
                return false;
            }

            g_written = true;
            LogLine(1, "ForceFullscreen: registry set to %dx%d fullscreen=1 (was %lux%lu fullscreen=%lu); applies on next game launch",
                width, height,
                static_cast<unsigned long>(current.width),
                static_cast<unsigned long>(current.height),
                static_cast<unsigned long>(current.fullscreen));
            return true;
        }

        void Restore()
        {
            if (!g_written || !g_saved.valid) return;

            HKEY key = OpenKey();
            if (key)
            {
                const bool ok =
                    WriteDword(key, g_saved.widthName, g_saved.width) &&
                    WriteDword(key, g_saved.heightName, g_saved.height) &&
                    WriteDword(key, g_saved.fullscreenName, g_saved.fullscreen);
                RegCloseKey(key);
                LogLine(ok ? 1 : 2, "ForceFullscreen: registry restore %s (%lux%lu fullscreen=%lu)",
                    ok ? "ok" : "failed",
                    static_cast<unsigned long>(g_saved.width),
                    static_cast<unsigned long>(g_saved.height),
                    static_cast<unsigned long>(g_saved.fullscreen));
            }
            g_written = false;
            g_saved = {};
        }
    }

    void SetAntiCensorEnabled(bool enabled)
    {
        g_EnableAntiCensor.store(enabled, std::memory_order_relaxed);
        // Single-byte flag read directly by AntiCensorCompareRegion in asm.
        g_AntiCensorActive = enabled ? 1 : 0;
    }

    void SetDisableCharFadeEnabled(bool enabled)
    {
        g_DisableCharFade.store(enabled, std::memory_order_relaxed);
    }

    void SetDisableUnderwaterMaskEnabled(bool enabled)
    {
        g_DisableUnderwaterMask.store(enabled, std::memory_order_relaxed);
    }

    void SetTouchScreenEnabled(bool enabled)
    {
        g_TouchScreen.store(enabled, std::memory_order_relaxed);
    }

    void SetHideUidEnabled(bool enabled)
    {
        g_HideUid.store(enabled, std::memory_order_relaxed);
    }

    void SetCameraMinDistanceEnabled(bool enabled)
    {
        g_EnableCameraMinDistance.store(enabled, std::memory_order_relaxed);
    }

    void SetCameraMinDistanceValue(float value)
    {
        if (!std::isfinite(value)) value = 1.0f;
        g_CameraMinDistance.store(std::clamp(value, 0.1f, 6.0f), std::memory_order_relaxed);
    }

    void SetForceFullscreenEnabled(bool enabled)
    {
        const bool wasEnabled = g_ForceFullscreen.exchange(enabled, std::memory_order_relaxed);
        if (enabled)
        {
            if (!wasEnabled || !FullscreenRegistry::g_written)
                FullscreenRegistry::Apply();
        }
        else if (wasEnabled || FullscreenRegistry::g_written)
        {
            FullscreenRegistry::Restore();
        }
    }
}

namespace
{
    using namespace GenshinTweaks;

    // =======================================================================
    // 1. Anti-censor (反和谐)
    // =======================================================================
    struct StoryCostume
    {
        uint64_t alternatePath;
        uint64_t originalPath;
    };

    // GameObject path hashes of the CostumeWic NPC prefabs and their original counterparts.
    constexpr StoryCostume kStoryCostumes[] = {
        {0x1E91FA4EA48DB9D3ULL, 0xAD3D81DEF51B4749ULL}, // Qin
        {0xC7FBE4A6386B2C69ULL, 0x2BB46CB9359AB870ULL}, // Qin_Edit
        {0x28B9BDBA44299875ULL, 0x7E999FDC86B491EEULL}, // Ambor
        {0xAECE0AEBB5773524ULL, 0xD5CEFFD774380F19ULL}, // Ambor_Edit
        {0xB46BB98D8E58A4ABULL, 0xD5F630DDB3E67B91ULL}, // Mona
        {0xA2B19315F1310CD0ULL, 0xD0E5D223982333ADULL}, // Mona_Edit
        {0x351CB3BE114A99E1ULL, 0x41F28DF079507D61ULL}, // Rosaria
        {0x3D6E90F61DA6D6D3ULL, 0xD1625B3345113A22ULL}, // Rosaria_Edit
        {0x126BC0C034BC3EF1ULL, 0x5D75F13AFB5A7CFAULL}, // PhantomQin_10241_Edit
    };

    using ResourceIdentifierLookup = uint64_t (*)(void*, uint64_t, const void*);
    ResourceIdentifierLookup g_originalResourceIdentifier = nullptr;

    uint64_t ResolveStoryCostume(void* index, uint64_t assetPath, const void* method)
    {
        if (!g_originalResourceIdentifier) return 0;
        if (!g_AntiCensorActive)
            return g_originalResourceIdentifier(index, assetPath, method);

        for (const auto& costume : kStoryCostumes)
        {
            if (assetPath != costume.alternatePath) continue;

            // The lower 32 bits are the bundle ID. Keep the asset name and
            // bundle ID from the same native lookup.
            const auto original = g_originalResourceIdentifier(index, costume.originalPath, method);
            if (static_cast<uint32_t>(original) != 0) return original;
            break;
        }
        return g_originalResourceIdentifier(index, assetPath, method);
    }

    void InitAntiCensor()
    {
        const bool isCn = Offsets::IsOS == false;

        if (isCn)
        {
            // CN client: the asset index picks between CN and international bundles.
            auto* decision = Game73::RegionDecision.Resolve();
            if (Game73::AssetReader.Resolve() && Game73::HashRead.Resolve() && decision)
            {
                auto* comparison = decision + 0x12; // cmp [rip+region], ecx
                AntiCensorSelectBundle = comparison + 6; // je, followed by native first-entry fallback
                const MH_STATUS status = MH_CreateHook(comparison,
                    reinterpret_cast<LPVOID>(&AntiCensorCompareRegion), &AntiCensorOriginalComparison);
                if (status == MH_OK)
                {
                    g_AntiCensorRegionReady.store(true);
                    LogLine(1, "AntiCensor: CN asset-region hook created");
                }
                else
                {
                    LogLine(2, "AntiCensor: failed to create asset-region hook (%s)", MH_StatusToString(status));
                }
            }
            else
            {
                LogLine(2, "AntiCensor: unsupported CN asset index reader");
            }
        }

        // Both clients: remap story costume NPC prefabs to their uncensored paths.
        auto* lookup = Game73::ResourceIdentifier.Resolve();
        if (lookup && Game73::PackResource.Resolve())
        {
            const MH_STATUS status = MH_CreateHook(reinterpret_cast<LPVOID>(lookup),
                reinterpret_cast<LPVOID>(&ResolveStoryCostume),
                reinterpret_cast<LPVOID*>(&g_originalResourceIdentifier));
            if (status == MH_OK)
            {
                g_AntiCensorStoryReady.store(true);
                LogLine(1, "AntiCensor: story costume hook created");
            }
            else
            {
                LogLine(2, "AntiCensor: failed to create story costume hook (%s)", MH_StatusToString(status));
            }
        }
        else
        {
            LogLine(2, "AntiCensor: unsupported story costume resource lookup");
        }
    }

    // =======================================================================
    // 2. Character fade (反角色虚化)
    // =======================================================================
    using tPlayerPerspective = void (WINAPI*)(void*, float, void*);
    tPlayerPerspective g_originalPlayerPerspective = nullptr;

    void WINAPI HookPlayerPerspective(void* a1, float a2, void* a3)
    {
        // The second argument is the camera fade/transparency value applied
        // when the camera gets close to the active character. Force it opaque.
        if (g_DisableCharFade.load(std::memory_order_relaxed)) a2 = 1.0f;
        if (g_originalPlayerPerspective) g_originalPlayerPerspective(a1, a2, a3);
    }

    void InitCharFade()
    {
        auto* address = Game73::PlayerPerspective.Resolve();
        if (!address)
        {
            LogLine(2, "CharFade: PlayerPerspective entry unsupported");
            return;
        }

        const MH_STATUS status = MH_CreateHook(reinterpret_cast<LPVOID>(address),
            reinterpret_cast<LPVOID>(&HookPlayerPerspective),
            reinterpret_cast<LPVOID*>(&g_originalPlayerPerspective));
        if (status == MH_OK)
        {
            g_CharFadeReady.store(true);
            LogLine(1, "CharFade: PlayerPerspective hook created");
        }
        else
        {
            LogLine(2, "CharFade: failed to create PlayerPerspective hook (%s)", MH_StatusToString(status));
        }
    }

    // =======================================================================
    // 3. Underwater mask (禁用下水遮罩)
    // =======================================================================
    using MaskFunction = void (__fastcall*)(void*, float);
    using ClearFunction = void (__fastcall*)(void*);

    MaskFunction g_origUnderwaterPre = nullptr;
    MaskFunction g_origUnderwaterMain = nullptr;
    MaskFunction g_origUnderwaterPost = nullptr;
    ClearFunction g_underwaterClear = nullptr;

    inline bool UnderwaterDisabled()
    {
        return g_DisableUnderwaterMask.load(std::memory_order_relaxed) &&
            g_underwaterClear != nullptr;
    }

    void __fastcall HookUnderwaterPre(void* self, float deltaTime)
    {
        if (UnderwaterDisabled())
        {
            if (self) g_underwaterClear(self);
            return;
        }
        if (g_origUnderwaterPre) g_origUnderwaterPre(self, deltaTime);
    }

    void __fastcall HookUnderwaterMain(void* self, float deltaTime)
    {
        if (UnderwaterDisabled())
        {
            if (self) g_underwaterClear(self);
            return;
        }
        if (g_origUnderwaterMain) g_origUnderwaterMain(self, deltaTime);
    }

    void __fastcall HookUnderwaterPost(void* self, float deltaTime)
    {
        if (UnderwaterDisabled())
        {
            if (self) g_underwaterClear(self);
            return;
        }
        if (g_origUnderwaterPost) g_origUnderwaterPost(self, deltaTime);
    }

    void InitUnderwaterMask()
    {
        auto* pre = Game73::UnderwaterPre.Resolve();
        auto* main = Game73::UnderwaterMain.Resolve();
        auto* post = Game73::UnderwaterPost.Resolve();
        auto* clear = Game73::UnderwaterClear.Resolve();
        if (!pre || !main || !post || !clear)
        {
            LogLine(2, "UnderwaterMask: entries unsupported");
            return;
        }

        g_underwaterClear = reinterpret_cast<ClearFunction>(clear);
        LogLine(1, "UnderwaterMask: clear function RVA 0x%llX",
            static_cast<unsigned long long>(Game73::UnderwaterClear.Selected().rva));

        bool ok = true;
        MH_STATUS s = MH_CreateHook(pre, reinterpret_cast<LPVOID>(&HookUnderwaterPre),
            reinterpret_cast<LPVOID*>(&g_origUnderwaterPre));
        if (s == MH_OK) LogLine(1, "UnderwaterMask: Pre hook created");
        else { ok = false; LogLine(2, "UnderwaterMask: Pre hook failed (%s)", MH_StatusToString(s)); }

        s = MH_CreateHook(main, reinterpret_cast<LPVOID>(&HookUnderwaterMain),
            reinterpret_cast<LPVOID*>(&g_origUnderwaterMain));
        if (s == MH_OK) LogLine(1, "UnderwaterMask: Main hook created");
        else { ok = false; LogLine(2, "UnderwaterMask: Main hook failed (%s)", MH_StatusToString(s)); }

        s = MH_CreateHook(post, reinterpret_cast<LPVOID>(&HookUnderwaterPost),
            reinterpret_cast<LPVOID*>(&g_origUnderwaterPost));
        if (s == MH_OK) LogLine(1, "UnderwaterMask: Post hook created");
        else { ok = false; LogLine(2, "UnderwaterMask: Post hook failed (%s)", MH_StatusToString(s)); }

        if (ok) g_UnderwaterReady.store(true);
    }

    // =======================================================================
    // 4. Hide bottom-right UID (隐藏右下角 UID)
    // Ported from FufuLauncher.UnlockerIsland HideUI/UpdateHideUID.
    // =======================================================================
    using tStringNew = void* (WINAPI*)(const char*);       // il2cpp string new
    using tFindGameObject = void* (WINAPI*)(void*);        // FindGameObject(Il2CppString*)
    using tSetActive = void (WINAPI*)(void*, bool);        // GameObject.SetActive

    tStringNew g_stringNew = nullptr;
    tFindGameObject g_findGameObject = nullptr;
    tSetActive g_setActive = nullptr;

    void* g_hiddenUidObject = nullptr;
    bool g_uidHiddenByPlugin = false;
    ULONGLONG g_lastHideUidCheck = 0;

    void HideUidTick()
    {
        if (!g_setActive) return;

        const bool want = g_HideUid.load(std::memory_order_relaxed);
        if (!want)
        {
            if (g_uidHiddenByPlugin)
            {
                if (g_hiddenUidObject && Scanner::IsReadable(g_hiddenUidObject, 0x10))
                    g_setActive(g_hiddenUidObject, true);
                g_uidHiddenByPlugin = false;
                g_hiddenUidObject = nullptr;
            }
            return;
        }

        const ULONGLONG now = GetTickCount64();
        if (g_lastHideUidCheck != 0 && now - g_lastHideUidCheck < 2000) return;
        g_lastHideUidCheck = now;

        void* foundObject = nullptr;
        if (g_stringNew && g_findGameObject &&
            Scanner::IsReadable(reinterpret_cast<const void*>(g_stringNew), 1) &&
            Scanner::IsReadable(reinterpret_cast<const void*>(g_findGameObject), 1) &&
            Scanner::IsReadable(reinterpret_cast<const void*>(g_setActive), 1))
        {
            void* pathString = g_stringNew(GameStrings::UIDPathWatermark);
            if (pathString) foundObject = g_findGameObject(pathString);
        }
        // Inactive objects are invisible to FindGameObject, so fall back to the
        // object hidden on the previous tick (the watermark canvas persists).
        if (!foundObject && g_hiddenUidObject && Scanner::IsReadable(g_hiddenUidObject, 0x10))
            foundObject = g_hiddenUidObject;

        if (foundObject && Scanner::IsReadable(foundObject, 0x10))
        {
            g_setActive(foundObject, false);
            g_hiddenUidObject = foundObject;
            g_uidHiddenByPlugin = true;
        }
    }

    void InitHideUid()
    {
        g_stringNew = reinterpret_cast<tStringNew>(Game73::StringNew.Resolve());
        g_findGameObject = reinterpret_cast<tFindGameObject>(Game73::FindGameObject.Resolve());
        g_setActive = reinterpret_cast<tSetActive>(Game73::SetActive.Resolve());

        if (g_stringNew && g_findGameObject && g_setActive)
        {
            g_HideUidReady.store(true);
            LogLine(1, "HideUID: il2cpp string/FindGameObject/SetActive resolved");
        }
        else
        {
            LogLine(2, "HideUID: il2cpp entries unsupported (string=%d find=%d setActive=%d)",
                g_stringNew != nullptr, g_findGameObject != nullptr, g_setActive != nullptr);
        }
    }

    // =======================================================================
    // 5. Editable minimum camera distance (镜头下限距离)
    // Same PipelineCameraGlobalConfig + Collect/InitializeRadius hooks as
    // UnlockerIsland CameraDistance, writing MinimumDistance instead of the
    // upper limits.
    // =======================================================================
    using CollectFn = void (__fastcall*)(void*, double, void*, void*, void*, void*);
    using InitializeRadiusFn = void (__fastcall*)(void*, double, void*, void*, void*);
    using IsRadiusModeFn = bool (__fastcall*)(const void*, int, void*);

    CollectFn g_origDistanceCollect = nullptr;
    InitializeRadiusFn g_origInitializeRadius = nullptr;
    IsRadiusModeFn g_isRadiusMode = nullptr;

    struct SavedMinDistance
    {
        uint8_t* config = nullptr;
        float value = 0.0f;
        bool written = false;
    };

    void RestoreMinDistance(SavedMinDistance& saved)
    {
        if (saved.written && saved.config)
        {
            *reinterpret_cast<float*>(saved.config + Offsets::CameraDistance::MinimumDistance) = saved.value;
        }
        saved.written = false;
        saved.config = nullptr;
    }

    bool ApplyMinDistance(void* self, void* state, SavedMinDistance& saved)
    {
        if (!g_EnableCameraMinDistance.load(std::memory_order_relaxed)) return false;
        if (!self || !state || !g_isRadiusMode) return false;
        if (!Scanner::IsReadable(state, Offsets::CameraDistance::StateRadiusMode + 0x14)) return false;

        auto* input = static_cast<uint8_t*>(state);
        if (*reinterpret_cast<int*>(input + Offsets::CameraDistance::StateMode) != 0 ||
            *reinterpret_cast<int*>(input + Offsets::CameraDistance::StateBlend) != 0 ||
            !g_isRadiusMode(input + Offsets::CameraDistance::StateRadiusMode, 0, nullptr))
            return false;

        const uint32_t globalOffset = Offsets::CameraDistance::GlobalConfig.Get();
        auto* selfBytes = static_cast<uint8_t*>(self);
        if (!Scanner::IsReadable(selfBytes + globalOffset, sizeof(uint8_t*))) return false;
        auto* global = *reinterpret_cast<uint8_t**>(selfBytes + globalOffset);
        if (!global ||
            !Scanner::IsReadable(global + Offsets::CameraDistance::MinimumDistance, sizeof(float)))
            return false;

        // The native minimum is in (0, 6); anything else means the layout is not
        // the 7.3 pipeline config and must not be touched.
        const float current = *reinterpret_cast<float*>(global + Offsets::CameraDistance::MinimumDistance);
        if (!std::isfinite(current) || current <= 0.0f || current >= 6.0f) return false;

        float desired = g_CameraMinDistance.load(std::memory_order_relaxed);
        if (!std::isfinite(desired)) desired = 1.0f;
        desired = std::clamp(desired, 0.1f, 6.0f);

        saved.config = global;
        saved.value = current;
        saved.written = true;
        *reinterpret_cast<float*>(global + Offsets::CameraDistance::MinimumDistance) = desired;
        return true;
    }

    void __fastcall HookDistanceCollect(void* self, double dt, void* state, void* extra,
                                        void* context, void* method)
    {
        SavedMinDistance saved;
        ApplyMinDistance(self, state, saved);
        if (g_origDistanceCollect)
            g_origDistanceCollect(self, dt, state, extra, context, method);
        RestoreMinDistance(saved);
    }

    void __fastcall HookInitializeRadius(void* self, double dt, void* state,
                                         void* extra, void* method)
    {
        SavedMinDistance saved;
        ApplyMinDistance(self, state, saved);
        if (g_origInitializeRadius)
            g_origInitializeRadius(self, dt, state, extra, method);
        RestoreMinDistance(saved);
    }

    void InitCameraMinDistance()
    {
        auto* collect = Game73::DistanceCollect.Resolve();
        auto* radius = Game73::InitializeRadius.Resolve();
        auto* mode = Game73::IsRadiusMode.Resolve();
        if (!collect || !radius || !mode || !Game73::DistanceWrite.Resolve() ||
            !Game73::DistanceConfig.Resolve() || !Game73::RadiusWrite.Resolve())
        {
            LogLine(2, "CameraMinDistance: entries unsupported (collect=%d radius=%d mode=%d)",
                collect != nullptr, radius != nullptr, mode != nullptr);
            return;
        }

        g_isRadiusMode = reinterpret_cast<IsRadiusModeFn>(mode);

        MH_STATUS status = MH_CreateHook(collect, reinterpret_cast<LPVOID>(&HookDistanceCollect),
            reinterpret_cast<LPVOID*>(&g_origDistanceCollect));
        if (status != MH_OK)
        {
            LogLine(2, "CameraMinDistance: Collect hook failed (%s)", MH_StatusToString(status));
            return;
        }

        status = MH_CreateHook(radius, reinterpret_cast<LPVOID>(&HookInitializeRadius),
            reinterpret_cast<LPVOID*>(&g_origInitializeRadius));
        if (status != MH_OK)
        {
            MH_RemoveHook(collect);
            g_origDistanceCollect = nullptr;
            LogLine(2, "CameraMinDistance: InitializeRadius hook failed (%s)", MH_StatusToString(status));
            return;
        }

        g_CameraMinDistanceReady.store(true);
        LogLine(1, "CameraMinDistance: Collect + InitializeRadius hooks created");
    }

    // =======================================================================
    // 6. Force fullscreen at screen resolution (强制全屏且分辨率与屏幕一致)
    // Uses the same Screenmanager registry values as OrdosX/genshin-resolution-tool.
    // Applied early in OptiPluginInit (before the engine reads PlayerPrefs) and when
    // the menu toggle is enabled; the game applies it on its next launch.
    // =======================================================================
    void InitForceFullscreen()
    {
        if (FullscreenRegistry::CheckAvailable())
        {
            g_ForceFullscreenReady.store(true);
            LogLine(1, "ForceFullscreen: Screenmanager registry values found");
        }
        else
        {
            LogLine(2, "ForceFullscreen: Screenmanager registry values unavailable (run the game once to initialize)");
        }
    }

    // =======================================================================
    // 7. Mobile / touch UI mode (启用手机端 UI 模式)
    // =======================================================================
    using SwitchInputMode = bool (*)(void*, int, int, void*);
    using tChangeFov = void (WINAPI*)(void*, float);
    using tSetCursor = HCURSOR (WINAPI*)(HCURSOR);

    SwitchInputMode g_switchInputMode = nullptr;
    uint8_t** g_inputModules = nullptr;
    tChangeFov g_originalChangeFov = nullptr;
    tSetCursor g_originalSetCursor = nullptr;

    std::atomic<bool> g_gameUpdateInit{false};
    std::atomic<bool> g_touchScreenInit{false};
    std::atomic<HCURSOR> g_pcGameCursor{nullptr};
    thread_local int g_cursorShowBalance = 0;

    void RestoreTouchCursorVisibility()
    {
        while (g_cursorShowBalance > 0)
        {
            ShowCursor(FALSE);
            --g_cursorShowBalance;
        }
    }

    void TrySwitchTouchScreen(bool enabled)
    {
        // The settings callbacks dereference their page. Use the manager's
        // Mobile/TouchScreen and PC/KeyboardWithMouse pairs directly.
        if (!g_inputModules || !g_switchInputMode) return;
        if (!Scanner::IsReadable(g_inputModules, sizeof(void*))) return;

        uint8_t* modules = *g_inputModules;
        if (!modules) return;

        const uint32_t slot = Offsets::CameraTweaks::InputManagerSlot.Get();
        if (!Scanner::IsReadable(modules + slot, sizeof(void*))) return;

        void* manager = *reinterpret_cast<void**>(modules + slot);
        if (!manager) return;

        // Mobile/TouchScreen = (0, 0), PC/KeyboardWithMouse = (1, KeyboardMouseMode = 2)
        const int pair = enabled ? 0 : 1;
        const int mode = enabled ? 0 : Offsets::KeyboardMouseMode;
        if (!g_switchInputMode(manager, pair, mode, nullptr)) return;

        g_touchScreenInit.store(enabled, std::memory_order_relaxed);
        if (!enabled) RestoreTouchCursorVisibility();
        LogLine(1, "TouchScreen: switched to %s UI", enabled ? "mobile/touch" : "PC keyboard+mouse");
    }

    void WINAPI HookChangeFov(void* self, float value)
    {
        if (!g_gameUpdateInit.load(std::memory_order_relaxed))
            g_gameUpdateInit.store(true, std::memory_order_relaxed);

        HideUidTick();

        const bool want = g_TouchScreen.load(std::memory_order_relaxed);
        if (g_touchScreenInit.load(std::memory_order_relaxed) != want)
            TrySwitchTouchScreen(want);

        if (g_originalChangeFov) g_originalChangeFov(self, value);
    }

    HCURSOR WINAPI HookSetCursor(HCURSOR cursor)
    {
        const bool touchMode = g_touchScreenInit.load(std::memory_order_relaxed);

        if (!touchMode && cursor && cursor != LoadCursorW(nullptr, IDC_ARROW))
            g_pcGameCursor.store(cursor, std::memory_order_relaxed);

        const HCURSOR pcCursor = g_pcGameCursor.load(std::memory_order_relaxed);
        if (touchMode && pcCursor)
            cursor = pcCursor;

        HCURSOR previous = g_originalSetCursor ? g_originalSetCursor(cursor) : nullptr;

        if (touchMode && !cursor && previous && g_originalSetCursor)
        {
            g_originalSetCursor(previous);
            cursor = previous;
        }

        if (touchMode)
        {
            CURSORINFO info{sizeof(info)};
            if (cursor && GetCursorInfo(&info) && !(info.flags & CURSOR_SHOWING))
            {
                int count = -1;
                int attempts = 0;
                while (count < 0 && attempts < 8)
                {
                    count = ShowCursor(TRUE);
                    ++g_cursorShowBalance;
                    ++attempts;
                }
            }
        }
        else
        {
            RestoreTouchCursorVisibility();
        }

        return previous;
    }

    void InitTouchScreen()
    {
        auto* inputRoot = Game73::InputRoot.Resolve();
        g_inputModules = inputRoot
            ? static_cast<uint8_t**>(Scanner::ResolveRelative(inputRoot, 3, 7))
            : nullptr;
        g_switchInputMode = reinterpret_cast<SwitchInputMode>(Game73::SwitchInput.Resolve());

        auto* changeFov = Game73::ChangeFOV.Resolve();
        if (changeFov && g_inputModules && g_switchInputMode)
        {
            const MH_STATUS status = MH_CreateHook(changeFov, reinterpret_cast<LPVOID>(&HookChangeFov),
                reinterpret_cast<LPVOID*>(&g_originalChangeFov));
            if (status == MH_OK)
            {
                g_TouchInputReady.store(true);
                LogLine(1, "TouchScreen: ChangeFOV + input switch hook created");
            }
            else
            {
                LogLine(2, "TouchScreen: ChangeFOV hook failed (%s)", MH_StatusToString(status));
            }
        }
        else
        {
            LogLine(2, "TouchScreen: input entries unsupported (inputRoot=%d switchInput=%d changeFov=%d)",
                g_inputModules != nullptr, g_switchInputMode != nullptr, changeFov != nullptr);
        }

        const MH_STATUS cursorStatus = MH_CreateHookApi(L"user32.dll", "SetCursor",
            reinterpret_cast<LPVOID>(&HookSetCursor),
            reinterpret_cast<LPVOID*>(&g_originalSetCursor));
        if (cursorStatus == MH_OK)
        {
            g_TouchCursorReady.store(true);
            LogLine(1, "TouchScreen: SetCursor hook created");
        }
        else
        {
            LogLine(2, "TouchScreen: SetCursor hook failed (%s)", MH_StatusToString(cursorStatus));
        }
    }
}

namespace GenshinTweaks
{
    void InitHooks()
    {
        if (!Offsets::InitOffsets())
        {
            LogLine(2, "Unsupported executable or game build (expected YuanShen/GenshinImpact 7.3)");
            g_InitDone.store(true, std::memory_order_release);
            return;
        }

        g_GameSupported.store(true, std::memory_order_relaxed);
        g_GameRegion.store(Offsets::IsOS ? 1 : 0, std::memory_order_relaxed);

        const MH_STATUS initStatus = MH_Initialize();
        if (initStatus != MH_OK)
        {
            LogLine(3, "MH_Initialize failed (%s)", MH_StatusToString(initStatus));
            g_InitDone.store(true, std::memory_order_release);
            return;
        }

        InitAntiCensor();
        InitCharFade();
        InitUnderwaterMask();
        InitTouchScreen();
        InitHideUid();
        InitCameraMinDistance();
        InitForceFullscreen();

        const MH_STATUS enableStatus = MH_EnableHook(MH_ALL_HOOKS);
        if (enableStatus != MH_OK)
            LogLine(3, "MH_EnableHook failed (%s)", MH_StatusToString(enableStatus));

        LogLine(1, "Init finished: region=%s antiCensor(region=%d,story=%d) charFade=%d underwater=%d touch(input=%d,cursor=%d) uid=%d camMin=%d fullscreen=%d",
            Offsets::IsOS ? "OS" : "CN",
            static_cast<int>(g_AntiCensorRegionReady.load()),
            static_cast<int>(g_AntiCensorStoryReady.load()),
            static_cast<int>(g_CharFadeReady.load()),
            static_cast<int>(g_UnderwaterReady.load()),
            static_cast<int>(g_TouchInputReady.load()),
            static_cast<int>(g_TouchCursorReady.load()),
            static_cast<int>(g_HideUidReady.load()),
            static_cast<int>(g_CameraMinDistanceReady.load()),
            static_cast<int>(g_ForceFullscreenReady.load()));

        g_InitDone.store(true, std::memory_order_release);
    }
}