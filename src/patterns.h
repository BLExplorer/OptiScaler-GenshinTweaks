// SPDX-License-Identifier: AGPL-3.0-or-later
// Game 7.3 signatures used by the toggles (from FufuLauncher.UnlockerIsland / Game73.h).
#pragma once

#include <cstdint>
#include <windows.h>

#include "scanner.h"

namespace Offsets
{
    extern bool IsOS;

    constexpr int KeyboardMouseMode = 2;

    struct RegionalOffset
    {
        uint32_t cn73, os73;
        uint32_t Get() const { return IsOS ? os73 : cn73; }
    };

    namespace CameraTweaks
    {
        inline constexpr RegionalOffset InputManagerSlot{0x7170, 0x5FB0};
    }

    namespace CameraDistance
    {
        inline constexpr uint32_t StateMode = 0x13C;
        inline constexpr uint32_t StateBlend = 0x34;
        inline constexpr uint32_t StateRadiusMode = 0x4C4;
        inline constexpr RegionalOffset GlobalConfig{0x18, 0x20};
        inline constexpr uint32_t MinimumDistance = 0x34; // float in PipelineCameraGlobalConfig
    }

    bool InitOffsets();
}

namespace GameStrings
{
    // 右下角 UID 水印对象路径（与 FufuLauncher.UnlockerIsland HideUI 一致）
    inline constexpr const char* UIDPathWatermark = "/BetaWatermarkCanvas(Clone)/Panel/TxtUID";
}

namespace Game73
{
    struct Image
    {
        uint32_t size;
        uint32_t timestamp;

        bool Matches() const
        {
            uint32_t imageSize = 0, imageTimestamp = 0;
            if (!Scanner::GetImageFingerprint(&imageSize, &imageTimestamp)) return false;
            return imageSize == size && imageTimestamp == timestamp;
        }
    };

    // YuanShen.exe SHA-256 b77b586ddc5d69ec7f1f70db3c44dcf18fe2a59842f7277427215a4c99f7645e
    inline constexpr Image CN{0x164BE000, 0x6B0FE040};
    // GenshinImpact.exe SHA-256 c4710d789c15879e99c9239d96ed2b8f78fe4d500bfac5e626e50dc63de8b7dc
    inline constexpr Image OS{0x164CB000, 0x6B0FEFC5};

    inline const Image& SelectedImage()
    {
        return Offsets::IsOS ? OS : CN;
    }

    struct Location
    {
        uint32_t rva;
        uint32_t length;
        const char* bytes;

        template<size_t N>
        constexpr Location(uint32_t address, const char (&pattern)[N]) :
            rva(address), length(N / 3), bytes(pattern)
        {
            static_assert(N % 3 == 0, "Use space-separated two-digit bytes");
        }
    };

    // Each pair is ordered CN, OS. Never scan for a substitute on mismatch.
    struct Site
    {
        Location cn;
        Location os;

        constexpr Site(Location cn, Location os) : cn(cn), os(os) {}

        const Location& Selected() const { return Offsets::IsOS ? os : cn; }

        uint8_t* Resolve() const
        {
            const auto& image = SelectedImage();
            const auto& loc = Selected();
            if (!image.Matches() || loc.rva >= image.size || loc.length > image.size - loc.rva) return nullptr;
            auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
            if (!base) return nullptr;
            auto address = base + loc.rva;
            return Scanner::ScanUniqueMainMod(loc.bytes, address, loc.length) == address ? address : nullptr;
        }
    };

    // Non-leaf entries must also start at an x64 unwind boundary.
    // Leaf thunks and instruction sites inside a function use Site.
    inline void* ResolveFunctionEntry(uintptr_t rva, const char* signature, size_t length)
    {
        size_t moduleBase = 0, imageSize = 0;
        if (!Scanner::GetMainModule(&moduleBase, &imageSize)) return nullptr;
        auto* base = reinterpret_cast<uint8_t*>(moduleBase);
        if (rva >= imageSize || length > imageSize - rva) return nullptr;

        auto* address = base + rva;
        DWORD64 imageBase = 0;
        auto* function = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &imageBase, nullptr);
        if (!function || imageBase != reinterpret_cast<DWORD64>(base) ||
            function->BeginAddress != rva ||
            Scanner::ScanUniqueMainMod(signature, address, length) != address)
            return nullptr;
        return address;
    }

    struct Entry : Site
    {
        using Site::Site;

        uint8_t* Resolve() const
        {
            if (!SelectedImage().Matches()) return nullptr;
            const auto& loc = Selected();
            return static_cast<uint8_t*>(ResolveFunctionEntry(loc.rva, loc.bytes, loc.length));
        }
    };

    // ---- Signatures needed by this plugin (game 7.3) ----

    // 每帧更新入口，手机端 UI 模式的输入切换即挂在其上
    inline constexpr Entry ChangeFOV{
        {0x01514310, "40 53 48 83 EC 60 0F 29 74 24 50 48 8B D9 0F 28 F1 E8 2A C9 D4 FF 48 85"},
        {0x0150C150, "40 53 48 83 EC 60 0F 29 74 24 50 48 8B D9 0F 28 F1 E8 2A C9 D4 FF 48 85"}};

    // 角色视角/虚化更新，反角色虚化挂在其上
    inline constexpr Entry PlayerPerspective{
        {0x09BC2BF0, "56 57 55 48 83 EC 20 80 3D 1F 5D B0 FB 01 74 6C F3 0F 11 89 84 01 00 00"},
        {0x09BBB720, "56 57 55 48 83 EC 20 80 3D DA A3 B1 FB 01 74 6C F3 0F 11 89 74 01 00 00"}};

    // 输入系统全局对象，手机端 UI 模式需要从中取 InputManager
    inline constexpr Site InputRoot{
        {0x09613113, "48 8B 15 76 A7 0D FC 48 8B 92 70 71 00 00"},
        {0x096214F3, "48 8B 15 56 53 0C FC 48 8B 92 B0 5F 00 00"}};

    // 输入模式切换函数 SwitchInputMode(manager, pair, mode, ...)
    inline constexpr Entry SwitchInput{
        {0x0B3B2390, "55 41 57 41 56 41 54 56 57 53 48 81 EC B0 00 00 00 48 8D AC 24 80 00 00"},
        {0x0B39E410, "55 41 57 41 56 41 54 56 57 53 48 81 EC B0 00 00 00 48 8D AC 24 80 00 00"}};

    // 下水遮罩三个阶段与清除函数
    inline constexpr Entry UnderwaterPre{
        {0x08F423C0, "41 57 41 56 56 57 53 48 81 EC F0 04 00 00 44 0F 29 8C 24 E0 04 00 00 44"},
        {0x08F3A160, "41 57 41 56 56 57 53 48 81 EC F0 04 00 00 44 0F 29 8C 24 E0 04 00 00 44"}};
    inline constexpr Entry UnderwaterMain{
        {0x08F3E350, "41 57 41 56 56 57 53 48 81 EC D0 04 00 00 48 89 CE 80 3D 7F FA 76 FC 01"},
        {0x08F3BED0, "41 57 41 56 56 57 53 48 81 EC D0 04 00 00 48 89 CE 80 3D 12 8B 76 FC 01"}};
    inline constexpr Entry UnderwaterPost{
        {0x08F435F0, "41 56 56 57 55 53 48 81 EC E0 00 00 00 48 89 CE 80 3D EE A7 76 FC 01 0F"},
        {0x08F3C990, "41 56 56 57 55 53 48 81 EC E0 00 00 00 48 89 CE 80 3D 43 80 76 FC 01 0F"}};
    // Verify all three mask handles used by Pre. A nearby routine clears eight unrelated handles.
    inline constexpr Entry UnderwaterClear{
        {0x08F407A0, "56 57 48 83 EC 28 80 3D 4A D6 76 FC 01 0F 84 E5 00 00 00 48 8D B1 60 01 00 00 80 3D 1D D6 76 FC"
                     " 01 0F 84 FD 00 00 00 8B 16 85 D2 79 3B 48 8D B1 44 01 00 00 80 3D 03 D6 76 FC 01 0F 84 10 01 00"
                     " 00 8B 16 85 D2 79 51 48 8D B1 3C 01 00 00"},
        {0x08F38E70, "56 57 48 83 EC 28 80 3D 81 BB 76 FC 01 0F 84 E5 00 00 00 48 8D B1 58 01 00 00 80 3D 67 BB 76 FC"
                     " 01 0F 84 FD 00 00 00 8B 16 85 D2 79 3B 48 8D B1 10 01 00 00 80 3D 4D BB 76 FC 01 0F 84 10 01 00"
                     " 00 8B 16 85 D2 79 51 48 8D B1 20 01 00 00"}};

    // 区域资源选择（反和谐：CN 客户端资源区决策）与剧情服装资源查找
    inline constexpr Entry AssetReader{
        {0x06D164A0, "41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 78 48 89 4C 24 30 80 3D 37 22 93 FE 01 48 89 54 24"
                     " 28"},
        {0x06D102D0, "41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 78 48 89 4C 24 30 80 3D C7 13 93 FE 01 48 89 54 24"
                     " 28"}};
    inline constexpr Site HashRead{
        {0x06D16540, "FF 90 60 01 00 00 49 89 C6"},
        {0x06D10370, "FF 90 60 01 00 00 49 89 C6"}};
    inline constexpr Site RegionDecision{
        {0x06D165C6, "FF 90 48 01 00 00 41 89 C5 40 0F B6 CF 85 ED 0F 94 C0 39 0D 9E 98 9D FE 0F 84 E8 01 00 00 84 C0"
                     " 0F 84 C6 02 00 00 FF CE 44 89 ED 83 FE 01 77 88"},
        {0x06D103F6, "FF 90 48 01 00 00 41 89 C5 40 0F B6 CF 85 ED 0F 94 C0 39 0D 46 7B 9D FE 0F 84 E5 01 00 00 84 C0"
                     " 0F 84 C3 02 00 00 FF CE 44 89 ED 83 FE 01 77 88"}};
    inline constexpr Entry ResourceIdentifier{
        {0x06F8E6D0, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 88 00 00 00 48 89 D6 48 89 54 24 68 80 3D 99 A4 6B"
                     " FE 01 0F 84 F3 04 00 00 4C 8B 61 48 4D 85 E4 0F 84 22 05 00 00 49 83 7C 24 10 00 0F"},
        {0x06F8C630, "41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 88 00 00 00 48 89 D6 48 89 54 24 68 80 3D F9 54 6B"
                     " FE 01 0F 84 04 05 00 00 4C 8B 61 50 4D 85 E4 0F 84 33 05 00 00 49 83 7C 24 20 00 0F"}};
    inline constexpr Site PackResource{
        {0x06F8E85F, "41 C1 FC 02 44 89 E0 F7 D8 41 0F 48 C4 48 81 E6 00 FF FF FF 48 C1 E6 18 48 09 F0"},
        {0x06F8C7BF, "41 C1 FC 02 44 89 E0 F7 D8 41 0F 48 C4 48 81 E6 00 FF FF FF 48 C1 E6 18 48 09 F0"}};

    // ---- 隐藏右下角 UID（il2cpp 字符串 / GameObject / SetActive）----
    inline constexpr Site StringNew{
        {0x14C13930, "48 85 C9 0F 85 D7 FC 87 EB 31 C0 C3"},
        {0x14C230A0, "48 85 C9 0F 85 A7 85 86 EB 31 C0 C3"}};
    inline constexpr Entry FindGameObject{
        {0x004CA590, "40 53 48 83 EC 50 48 89 4C 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 76 E5"},
        {0x004C2260, "40 53 48 83 EC 50 48 89 4C 24 60 48 8D 54 24 20 48 8D 4C 24 60 E8 E6 E6"}};
    inline constexpr Entry SetActive{
        {0x004C95C0, "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 74 22 E8 36 36"},
        {0x004C12D0, "48 89 5C 24 08 57 48 83 EC 20 0F B6 FA 48 8B D9 48 85 C9 74 22 E8 26 36"}};

    // ---- 镜头下限距离（CameraDistance）----
    inline constexpr Entry DistanceCollect{
        {0x0C0A4790, "41 57 41 56 41 55 41 54 56 57 53 48 81 EC C0 00 00 00 0F 29 B4 24 B0 00"},
        {0x0C0A9020, "41 57 41 56 41 55 41 54 56 57 53 48 81 EC C0 00 00 00 0F 29 B4 24 B0 00"}};
    inline constexpr Site DistanceConfig{
        {0x0C0A4BF8, "48 8B 47 18 48 85 C0"},
        {0x0C0A948B, "48 8B 47 20 48 85 C0"}};
    inline constexpr Site DistanceWrite{
        {0x0C0A4C0D, "F2 0F 11 87 40 01 00 00"},
        {0x0C0A94A0, "F2 0F 11 87 C0 02 00 00"}};
    inline constexpr Entry InitializeRadius{
        {0x0C0B1480, "56 57 55 53 48 81 EC B8 00 00 00 66 44 0F 29 8C 24 A0 00 00 00 44 0F 29"},
        {0x0C0A0290, "56 57 55 53 48 81 EC B8 00 00 00 66 44 0F 29 8C 24 A0 00 00 00 44 0F 29"}};
    inline constexpr Site RadiusWrite{
        {0x0C0B1606, "F2 0F 11 86 78 04 00 00"},
        {0x0C0A0792, "F2 0F 11 BE 98 04 00 00"}};
    inline constexpr Entry IsRadiusMode{
        {0x0FBB7220, "56 48 83 EC 30 80 3D 20 A0 AE F5 01 74 46 8B 01 44 8B 41 04 85 C0 74 2C 41 81 C0 92 ED EE 50 44"
                     " 39 C0 75 6A 41 B8 D3 33 26 58 44 33 41 08 41 01 C0 41 81 C0 8C 00 36 CA 41 39 D0 0F 94 C0"},
        {0x0FBAAE50, "56 48 83 EC 30 80 3D 9C FE AD F5 01 74 46 8B 01 44 8B 41 04 85 C0 74 2C 41 81 C0 92 ED EE 50 44"
                     " 39 C0 75 6A 41 B8 D3 33 26 58 44 33 41 08 41 01 C0 41 81 C0 8C 00 36 CA 41 39 D0 0F 94 C0"}};
}