// SPDX-License-Identifier: AGPL-3.0-or-later

#include "patterns.h"

namespace Offsets
{
    bool IsOS = false;

    bool InitOffsets()
    {
        const auto game = GetModuleHandleW(nullptr);
        if (!game) return false;

        const bool isOS = game == GetModuleHandleW(L"GenshinImpact.exe");
        if (!isOS && game != GetModuleHandleW(L"YuanShen.exe")) return false;

        // Both resolvers check the selected PE fingerprint before reading code.
        IsOS = isOS;
        if (!Game73::ChangeFOV.Resolve() || !Game73::PlayerPerspective.Resolve()) return false;
        return true;
    }
}