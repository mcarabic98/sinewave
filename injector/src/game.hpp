#pragma once

#include <windows.h>

#include <map>
#include <string>
#include <vector>

namespace injector {

// The client's pattern catalog is generated for this exact Garry's Mod build.
inline constexpr const wchar_t* kSupportedBuild = L"2026-12-14";
inline constexpr const char* kSupportedBuildAscii = "2026-12-14";

struct SupportedFile {
    const wchar_t* label;
    const wchar_t* relative_path;
    const char* expected_sha256;
};

// Every file the client depends on, fingerprinted for the supported build.
inline constexpr SupportedFile kSupportedFiles[] = {
    { L"client.dll", L"garrysmod/bin/win64/client.dll",
      "405619a25797b2b79c88d707b90b71e92f8974889b7ab5b2aa1129db250dff66" },
    { L"engine.dll", L"bin/win64/engine.dll",
      "f65f5e99a05677b83fa80ded5e6426614ab158f66b5f6a04875467e93df52a1d" },
    { L"gmod_win64.exe", L"gmod_win64.exe",
      "0c83a03905fea5fde3cc92d80b0020efc247a2a3900b54eeeab9ba12f49ce6db" },
};

enum class GamePhase {
    NotFound,
    WrongExecutable,
    AccessDenied,
    Running,
};

struct FileCheck {
    std::wstring label;
    std::wstring path;
    std::string expected;
    std::string actual;
    bool found = false;
    bool matches = false;
};

struct GameStatus {
    GamePhase phase = GamePhase::NotFound;
    DWORD pid = 0;
    int process_count = 0;
    std::wstring exe_name;
    std::wstring exe_path;
    bool architecture_known = false;
    bool architecture_ok = false;
    bool version_known = false;
    bool version_ok = false;
    bool game_modules_loaded = false;
    std::vector<FileCheck> files;
    std::wstring error;
    bool module_loaded = false;
};

struct DllStatus {
    std::wstring requested_path;
    std::wstring path;        // absolute path used for injection
    std::wstring module_name; // file name only
    std::string error;
    bool exists = false;
    bool valid = false;
    unsigned long long size = 0;
};

struct InjectionOutcome {
    bool success = false;
    std::wstring message;
    unsigned long error_code = 0;
};

struct LaunchResult {
    bool success = false;
    std::wstring message;
};

// Polls the game process and checks the running build. File hashes are cached
// by size and modification time, so periodic ticks stay cheap.
class GameMonitor {
public:
    void set_tracked_module(std::wstring module_name);
    const std::wstring& tracked_module() const { return tracked_module_; }

    void refresh(bool recompute_hashes = false);
    void tick(bool force = false);

    const GameStatus& status() const { return status_; }

private:
    struct HashCache {
        bool valid = false;
        unsigned long long size = 0;
        FILETIME write_time{};
        std::string hash;
    };

    std::map<std::wstring, HashCache> hash_cache_;
    GameStatus status_;
    std::wstring tracked_module_;
    ULONGLONG last_tick_ = 0;
};

// Returns the first existing default location for sinewave.dll next to the
// injector or in the client build tree.
std::wstring default_dll_path();

// Finds Garry's Mod through the Steam installation/library folders.
std::wstring find_gmod_executable();

// Launches Garry's Mod x64 through Steam (falling back to a direct launch).
LaunchResult launch_game();

// Validates that the selected file is a 64-bit PE DLL.
DllStatus validate_dll(const std::wstring& path);

// True when a module with this file name is already loaded in the process.
bool is_module_loaded(DWORD pid, const std::wstring& module_name);

// Loads the DLL in the target process with a remote LoadLibraryW call.
InjectionOutcome inject_dll(DWORD pid, const std::wstring& dll_path, const std::wstring& module_name);

std::wstring format_win32_error(DWORD code);

} // namespace injector
