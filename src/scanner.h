// SPDX-License-Identifier: AGPL-3.0-or-later
// Pattern scanner for the main game module (adapted from FufuLauncher.UnlockerIsland).
#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

namespace Scanner
{
    // Returns SizeOfImage and TimeDateStamp of the main module's PE header.
    bool GetImageFingerprint(uint32_t* imageSize, uint32_t* timestamp);

    // Returns base address and virtual size of the main module.
    bool GetMainModule(size_t* base, size_t* imageSize);

    // First readable match of a space separated byte signature ("48 8B 15 ??").
    void* ScanRange(void* start, size_t size, const char* signature);

    // Unique match inside the executable sections of the main module.
    // Missing or ambiguous matches return nullptr.
    void* ScanUniqueMainMod(const char* signature, void* within = nullptr, size_t size = 0);

    // Resolves a RIP-relative operand at instruction + offset.
    void* ResolveRelative(void* instruction, int offset = 1, int instrSize = 5);

    // True when [address, address + size) is committed and readable.
    bool IsReadable(const void* address, size_t size);
}