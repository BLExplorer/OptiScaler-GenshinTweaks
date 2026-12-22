// SPDX-License-Identifier: AGPL-3.0-or-later
// Pattern scanner for the main game module (adapted from FufuLauncher.UnlockerIsland).

#include "scanner.h"

#include <algorithm>
#include <cstring>

namespace Scanner
{
    namespace
    {
        constexpr size_t kMaxPatternBytes = 128;

        struct Pattern
        {
            int16_t bytes[kMaxPatternBytes];
            size_t length;
        };

        int HexDigit(char c)
        {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        bool ParsePattern(const char* signature, Pattern& out)
        {
            out.length = 0;
            if (!signature) return false;

            const char* p = signature;
            while (*p)
            {
                while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
                if (!*p) break;
                if (out.length >= kMaxPatternBytes) return false;

                if (*p == '?')
                {
                    out.bytes[out.length++] = -1;
                    ++p;
                    if (*p == '?') ++p;
                }
                else
                {
                    const int hi = HexDigit(p[0]);
                    const int lo = HexDigit(p[1]);
                    if (hi < 0 || lo < 0) return false;
                    out.bytes[out.length++] = static_cast<int16_t>((hi << 4) | lo);
                    p += 2;
                }

                if (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') return false;
            }

            return out.length > 0;
        }

        // Shared matching loop. Unique searches accumulate across executable PE
        // sections; the first hit is remembered until a second one is found.
        bool ScanRegions(uintptr_t start, uintptr_t end, const Pattern& pattern,
                         bool unique, bool executableOnly, void*& found)
        {
            for (auto current = start; current < end;)
            {
                MEMORY_BASIC_INFORMATION memory{};
                if (!VirtualQuery(reinterpret_cast<LPCVOID>(current), &memory, sizeof(memory))) return false;
                const auto next = (std::min)(end,
                    reinterpret_cast<uintptr_t>(memory.BaseAddress) + memory.RegionSize);
                if (next <= current) return false;

                const DWORD readable = executableOnly
                    ? (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)
                    : (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_READWRITE | PAGE_READONLY);

                if (memory.State == MEM_COMMIT && !(memory.Protect & PAGE_GUARD) && (memory.Protect & readable))
                {
                    auto cursor = reinterpret_cast<const uint8_t*>(current);
                    const auto finish = reinterpret_cast<const uint8_t*>(next);
                    while (finish - cursor >= static_cast<ptrdiff_t>(pattern.length))
                    {
                        const auto hit = pattern.bytes[0] < 0
                            ? cursor
                            : static_cast<const uint8_t*>(
                                std::memchr(cursor, pattern.bytes[0],
                                            static_cast<size_t>(finish - cursor - pattern.length + 1)));
                        if (!hit) break;

                        bool match = true;
                        for (size_t j = 0; j < pattern.length; ++j)
                        {
                            if (pattern.bytes[j] != -1 && pattern.bytes[j] != hit[j])
                            {
                                match = false;
                                break;
                            }
                        }

                        if (match)
                        {
                            if (unique && found) return false;
                            found = const_cast<uint8_t*>(hit);
                            if (!unique) return true;
                        }

                        cursor = hit + 1;
                    }
                }

                current = next;
            }

            return true;
        }

        bool Headers(IMAGE_DOS_HEADER** outDos, IMAGE_NT_HEADERS64** outNt, uint8_t** outBase)
        {
            auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
            if (!base) return false;

            auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 ||
                static_cast<size_t>(dos->e_lfanew) > 0x100000)
                return false;

            auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64)
                return false;

            *outDos = dos;
            *outNt = nt;
            *outBase = base;
            return true;
        }
    }

    bool GetImageFingerprint(uint32_t* imageSize, uint32_t* timestamp)
    {
        IMAGE_DOS_HEADER* dos = nullptr;
        IMAGE_NT_HEADERS64* nt = nullptr;
        uint8_t* base = nullptr;
        if (!Headers(&dos, &nt, &base)) return false;

        if (imageSize) *imageSize = nt->OptionalHeader.SizeOfImage;
        if (timestamp) *timestamp = nt->FileHeader.TimeDateStamp;
        return true;
    }

    bool GetMainModule(size_t* base, size_t* imageSize)
    {
        IMAGE_DOS_HEADER* dos = nullptr;
        IMAGE_NT_HEADERS64* nt = nullptr;
        uint8_t* moduleBase = nullptr;
        if (!Headers(&dos, &nt, &moduleBase)) return false;

        if (base) *base = reinterpret_cast<size_t>(moduleBase);
        if (imageSize) *imageSize = nt->OptionalHeader.SizeOfImage;
        return true;
    }

    void* ScanRange(void* start, size_t size, const char* signature)
    {
        if (!start || !size) return nullptr;
        Pattern pattern{};
        if (!ParsePattern(signature, pattern)) return nullptr;

        const auto begin = reinterpret_cast<uintptr_t>(start);
        const auto end = size > UINTPTR_MAX - begin ? UINTPTR_MAX : begin + size;
        void* found = nullptr;
        return ScanRegions(begin, end, pattern, false, false, found) ? found : nullptr;
    }

    void* ScanUniqueMainMod(const char* signature, void* within, size_t size)
    {
        IMAGE_DOS_HEADER* dos = nullptr;
        IMAGE_NT_HEADERS64* nt = nullptr;
        uint8_t* moduleBase = nullptr;
        if (!Headers(&dos, &nt, &moduleBase)) return nullptr;

        Pattern pattern{};
        if (!ParsePattern(signature, pattern) || (within && !size)) return nullptr;

        const auto base = reinterpret_cast<uintptr_t>(moduleBase);
        const auto imageEnd = base + nt->OptionalHeader.SizeOfImage;
        const auto start = within ? reinterpret_cast<uintptr_t>(within) : base;
        if (start < base || start >= imageEnd) return nullptr;
        const auto end = within ? start + (std::min)(size, static_cast<size_t>(imageEnd - start)) : imageEnd;

        const auto sections = IMAGE_FIRST_SECTION(nt);
        void* found = nullptr;
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        {
            if (!(sections[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
            const auto begin = (std::max)(start, base + sections[i].VirtualAddress);
            const auto finish = (std::min)(end, base + sections[i].VirtualAddress + sections[i].Misc.VirtualSize);
            if (begin < finish && !ScanRegions(begin, finish, pattern, true, true, found)) return nullptr;
        }

        return found;
    }

    bool IsReadable(const void* address, size_t size)
    {
        if (!address || size == 0) return false;
        const auto begin = reinterpret_cast<uintptr_t>(address);
        if (size > UINTPTR_MAX - begin) return false;
        const auto end = begin + size;

        auto current = begin;
        while (current < end)
        {
            MEMORY_BASIC_INFORMATION memory{};
            if (!VirtualQuery(reinterpret_cast<LPCVOID>(current), &memory, sizeof(memory))) return false;
            if (memory.State != MEM_COMMIT || (memory.Protect & PAGE_GUARD) ||
                (memory.Protect & PAGE_NOACCESS) == PAGE_NOACCESS)
                return false;
            const auto next = reinterpret_cast<uintptr_t>(memory.BaseAddress) + memory.RegionSize;
            if (next <= current) return false;
            current = next;
        }
        return true;
    }

    void* ResolveRelative(void* instruction, int offset, int instrSize)
    {
        if (!instruction) return nullptr;
        const auto address = reinterpret_cast<uintptr_t>(instruction);
        if (!IsReadable(reinterpret_cast<const void*>(address + offset), sizeof(int32_t))) return nullptr;

        int32_t relative = 0;
        std::memcpy(&relative, reinterpret_cast<const void*>(address + offset), sizeof(relative));
        return reinterpret_cast<void*>(static_cast<uintptr_t>(
            static_cast<intptr_t>(address) + instrSize + relative));
    }
}