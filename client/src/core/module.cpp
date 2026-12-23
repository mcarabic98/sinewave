#include "core/module.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstring>

namespace sinewave {
namespace {

struct UnicodeString {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR Buffer;
};

struct LdrDataTableEntry {
    LIST_ENTRY InLoadOrderLinks;
    LIST_ENTRY InMemoryOrderLinks;
    LIST_ENTRY InInitializationOrderLinks;
    PVOID DllBase;
    PVOID EntryPoint;
    ULONG SizeOfImage;
    UnicodeString FullDllName;
    UnicodeString BaseDllName;
};

struct PebLdrData {
    ULONG Length;
    BOOLEAN Initialized;
    PVOID SsHandle;
    LIST_ENTRY InLoadOrderModuleList;
    LIST_ENTRY InMemoryOrderModuleList;
    LIST_ENTRY InInitializationOrderModuleList;
};

struct PebMinimal {
    BYTE Reserved0[0x18];
    PebLdrData* Ldr;
};

std::string to_utf8(std::wstring_view text) {
    if (text.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        out.data(), needed, nullptr, nullptr);
    return out;
}

std::string to_lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

} // namespace

std::vector<ModuleInfo> list_modules() {
    std::vector<ModuleInfo> result;

    const auto* peb = reinterpret_cast<const PebMinimal*>(__readgsqword(0x60));
    if (peb == nullptr || peb->Ldr == nullptr) {
        return result;
    }

    const LIST_ENTRY* head = &peb->Ldr->InMemoryOrderModuleList;
    for (const LIST_ENTRY* link = head->Flink; link != nullptr && link != head; link = link->Flink) {
        const auto* entry = reinterpret_cast<const LdrDataTableEntry*>(
            reinterpret_cast<const std::byte*>(link) - offsetof(LdrDataTableEntry, InMemoryOrderLinks));
        if (entry->DllBase == nullptr || entry->BaseDllName.Buffer == nullptr) {
            continue;
        }

        ModuleInfo info;
        info.name = to_utf8(std::wstring_view(entry->BaseDllName.Buffer,
                                              entry->BaseDllName.Length / sizeof(wchar_t)));
        if (entry->FullDllName.Buffer != nullptr) {
            info.path = std::wstring(entry->FullDllName.Buffer,
                                     entry->FullDllName.Length / sizeof(wchar_t));
        }
        info.base = reinterpret_cast<uintptr_t>(entry->DllBase);
        info.size = entry->SizeOfImage;

        if (info.size == 0) {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(info.base +
                reinterpret_cast<const IMAGE_DOS_HEADER*>(info.base)->e_lfanew);
            info.size = nt->OptionalHeader.SizeOfImage;
        }
        result.push_back(std::move(info));
    }
    return result;
}

std::optional<ModuleInfo> find_module(std::string_view name) {
    const std::string wanted = to_lower(std::string(name));
    for (const ModuleInfo& module : list_modules()) {
        if (to_lower(module.name) == wanted) {
            return module;
        }
    }
    return std::nullopt;
}

bool is_readable_memory(uintptr_t address, size_t size) {
    if (address == 0 || size == 0) {
        return false;
    }
    uintptr_t cursor = address;
    const uintptr_t end = address + size;
    if (end < address) {
        return false;
    }

    while (cursor < end) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<const void*>(cursor), &mbi, sizeof(mbi)) == 0) {
            return false;
        }
        if (mbi.State != MEM_COMMIT) {
            return false;
        }
        constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                    PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                    PAGE_EXECUTE_WRITECOPY;
        if ((mbi.Protect & kReadable) == 0 || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
            return false;
        }
        const uintptr_t region_end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (region_end <= cursor) {
            return false;
        }
        cursor = region_end;
    }
    return true;
}

} // namespace sinewave
