#include "game.hpp"

#include "core/log.hpp"
#include "text.hpp"

#include <bcrypt.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace injector {
namespace {

bool compute_sha256(const std::wstring& path, std::string& out_hex) {
    out_hex.clear();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<unsigned char> hash_object;
    std::vector<unsigned char> digest;
    std::vector<unsigned char> buffer(64 * 1024);
    bool ok = false;
    DWORD hash_length = 0;

    do {
        if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) {
            break;
        }
        DWORD object_length = 0;
        DWORD returned = 0;
        if (!BCRYPT_SUCCESS(BCryptGetProperty(alg, BCRYPT_HASH_LENGTH,
                                              reinterpret_cast<PUCHAR>(&hash_length), sizeof(hash_length),
                                              &returned, 0))) {
            break;
        }
        if (!BCRYPT_SUCCESS(BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH,
                                              reinterpret_cast<PUCHAR>(&object_length), sizeof(object_length),
                                              &returned, 0))) {
            break;
        }
        hash_object.resize(object_length);
        if (!BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, hash_object.data(), object_length,
                                             nullptr, 0, 0))) {
            break;
        }

        bool read_ok = true;
        for (;;) {
            DWORD read = 0;
            if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) {
                read_ok = false;
                break;
            }
            if (read == 0) {
                break;
            }
            if (!BCRYPT_SUCCESS(BCryptHashData(hash, buffer.data(), read, 0))) {
                read_ok = false;
                break;
            }
        }
        if (!read_ok) {
            break;
        }

        digest.resize(hash_length);
        if (!BCRYPT_SUCCESS(BCryptFinishHash(hash, digest.data(), hash_length, 0))) {
            break;
        }

        static const char digits[] = "0123456789abcdef";
        out_hex.resize(static_cast<size_t>(hash_length) * 2);
        for (DWORD i = 0; i < hash_length; ++i) {
            out_hex[i * 2] = digits[digest[i] >> 4];
            out_hex[i * 2 + 1] = digits[digest[i] & 0x0F];
        }
        ok = true;
    } while (false);

    if (hash != nullptr) {
        BCryptDestroyHash(hash);
    }
    if (alg != nullptr) {
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    CloseHandle(file);
    return ok;
}

struct ProcessHit {
    DWORD pid = 0;
    bool window = false;
};

struct WindowSearch {
    DWORD pid = 0;
    bool visible = false;
};

BOOL CALLBACK enum_windows_proc(HWND hwnd, LPARAM lparam) {
    auto* search = reinterpret_cast<WindowSearch*>(lparam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == search->pid && IsWindowVisible(hwnd)) {
        search->visible = true;
        return FALSE;
    }
    return TRUE;
}

bool process_has_window(DWORD pid) {
    WindowSearch search;
    search.pid = pid;
    EnumWindows(&enum_windows_proc, reinterpret_cast<LPARAM>(&search));
    return search.visible;
}

std::vector<ProcessHit> find_processes(const wchar_t* exe_name) {
    std::vector<ProcessHit> hits;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return hits;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, exe_name) == 0) {
                ProcessHit hit;
                hit.pid = entry.th32ProcessID;
                hit.window = process_has_window(hit.pid);
                hits.push_back(hit);
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    std::stable_sort(hits.begin(), hits.end(), [](const ProcessHit& a, const ProcessHit& b) {
        return a.window && !b.window;
    });
    return hits;
}

std::wstring query_image_path(HANDLE process) {
    std::vector<wchar_t> buffer(32768);
    DWORD size = static_cast<DWORD>(buffer.size());
    if (!QueryFullProcessImageNameW(process, 0, buffer.data(), &size)) {
        return {};
    }
    return std::wstring(buffer.data(), size);
}

bool are_game_modules_loaded(DWORD pid) {
    if (pid == 0) {
        return false;
    }
    static const wchar_t* required[] = {
        L"client.dll", L"engine.dll", L"vguimatsurface.dll",
        L"vstdlib.dll", L"vgui2.dll", L"lua_shared.dll",
    };
    constexpr size_t kRequiredCount = sizeof(required) / sizeof(required[0]);
    bool present[kRequiredCount] = {};
    int found = 0;

    HANDLE snapshot = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 5; ++attempt) {
        snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snapshot != INVALID_HANDLE_VALUE) {
            break;
        }
        if (GetLastError() != ERROR_BAD_LENGTH) {
            break;
        }
        Sleep(1);
    }
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }

    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Module32FirstW(snapshot, &entry)) {
        do {
            for (size_t i = 0; i < kRequiredCount; ++i) {
                if (!present[i] && _wcsicmp(entry.szModule, required[i]) == 0) {
                    present[i] = true;
                    ++found;
                }
            }
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found == static_cast<int>(kRequiredCount);
}

std::wstring expand_environment(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const DWORD needed = ExpandEnvironmentStringsW(value.c_str(), nullptr, 0);
    if (needed == 0) {
        return value;
    }
    std::wstring expanded(needed, L'\0');
    const DWORD written = ExpandEnvironmentStringsW(value.c_str(), expanded.data(), needed);
    if (written == 0 || written > needed) {
        return value;
    }
    expanded.resize(written > 0 ? static_cast<size_t>(written - 1) : 0);
    return expanded;
}

std::wstring read_registry_string(HKEY root, const wchar_t* subkey, const wchar_t* value_name) {
    const REGSAM views[] = { KEY_WOW64_32KEY, KEY_WOW64_64KEY };
    for (REGSAM view : views) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(root, subkey, 0, KEY_READ | view, &key) != ERROR_SUCCESS) {
            continue;
        }
        DWORD type = 0;
        DWORD bytes = 0;
        LSTATUS status = RegQueryValueExW(key, value_name, nullptr, &type, nullptr, &bytes);
        if (status == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) &&
            bytes > sizeof(wchar_t)) {
            std::wstring data(bytes / sizeof(wchar_t), L'\0');
            status = RegQueryValueExW(key, value_name, nullptr, &type,
                                      reinterpret_cast<LPBYTE>(data.data()), &bytes);
            RegCloseKey(key);
            if (status == ERROR_SUCCESS) {
                data.resize(std::wcslen(data.c_str()));
                if (type == REG_EXPAND_SZ) {
                    data = expand_environment(data);
                }
                if (!data.empty()) {
                    return data;
                }
            }
        } else {
            RegCloseKey(key);
        }
    }
    return {};
}

std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

void append_unique_root(std::vector<std::filesystem::path>& roots, const std::wstring& value) {
    if (value.empty()) {
        return;
    }
    std::error_code error;
    std::filesystem::path path = std::filesystem::weakly_canonical(std::filesystem::path(value), error);
    if (error) {
        path = std::filesystem::path(value).lexically_normal();
    }
    for (const std::filesystem::path& root : roots) {
        if (_wcsicmp(root.c_str(), path.c_str()) == 0) {
            return;
        }
    }
    roots.push_back(std::move(path));
}

void collect_steam_roots(std::vector<std::filesystem::path>& roots) {
    const wchar_t* registry_values[][2] = {
        { L"Software\\Valve\\Steam", L"SteamPath" },
        { L"SOFTWARE\\Valve\\Steam", L"InstallPath" },
        { L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath" },
    };
    for (const auto& entry : registry_values) {
        const HKEY root = std::wstring(entry[1]) == L"SteamPath" ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
        const std::wstring value = read_registry_string(root, entry[0], entry[1]);
        if (!value.empty()) {
            append_unique_root(roots, value);
        }
    }
    append_unique_root(roots, L"C:\\Program Files (x86)\\Steam");
    append_unique_root(roots, L"C:\\Program Files\\Steam");

    const size_t initial = roots.size();
    for (size_t i = 0; i < initial; ++i) {
        const std::filesystem::path vdf = roots[i] / L"steamapps" / L"libraryfolders.vdf";
        std::string content = read_text_file(vdf);
        if (content.empty()) {
            continue;
        }
        std::string lower = content;
        for (char& c : lower) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        const std::string key = "\"path\"";
        size_t pos = 0;
        while ((pos = lower.find(key, pos)) != std::string::npos) {
            const size_t quote1 = content.find('"', pos + key.size());
            if (quote1 == std::string::npos) {
                break;
            }
            const size_t quote2 = content.find('"', quote1 + 1);
            if (quote2 == std::string::npos) {
                break;
            }
            const std::wstring raw = utf8_to_wide(content.substr(quote1 + 1, quote2 - quote1 - 1));
            std::wstring unescaped;
            unescaped.reserve(raw.size());
            for (size_t j = 0; j < raw.size(); ++j) {
                if (raw[j] == L'\\' && j + 1 < raw.size()) {
                    ++j;
                    unescaped.push_back(raw[j]);
                } else {
                    unescaped.push_back(raw[j]);
                }
            }
            append_unique_root(roots, unescaped);
            pos = quote2 + 1;
        }
    }
}

std::wstring find_steam_executable() {
    std::vector<std::filesystem::path> roots;
    collect_steam_roots(roots);
    std::error_code error;
    for (const std::filesystem::path& root : roots) {
        const std::filesystem::path candidate = root / L"steam.exe";
        if (std::filesystem::is_regular_file(candidate, error)) {
            return candidate.wstring();
        }
    }
    return {};
}

void query_architecture(HANDLE process, bool& known, bool& is_x64) {
    known = false;
    is_x64 = false;

    using IsWow64Process2Fn = BOOL(WINAPI*)(HANDLE, USHORT*, USHORT*);
    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    auto is_wow64_process2 = kernel32 != nullptr
                                 ? reinterpret_cast<IsWow64Process2Fn>(
                                       reinterpret_cast<void*>(GetProcAddress(kernel32, "IsWow64Process2")))
                                 : nullptr;
    if (is_wow64_process2 != nullptr) {
        USHORT process_machine = 0;
        USHORT native_machine = 0;
        if (is_wow64_process2(process, &process_machine, &native_machine)) {
            known = true;
            is_x64 = process_machine == IMAGE_FILE_MACHINE_UNKNOWN &&
                     native_machine == IMAGE_FILE_MACHINE_AMD64;
        }
        return;
    }

    BOOL wow64 = FALSE;
    if (!IsWow64Process(process, &wow64)) {
        return;
    }
    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);
    known = true;
    is_x64 = !wow64 && info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64;
}

} // namespace

std::wstring format_win32_error(DWORD code) {
    wchar_t* buffer = nullptr;
    const DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);

    std::wstring message;
    if (length > 0 && buffer != nullptr) {
        message.assign(buffer, length);
        LocalFree(buffer);
    } else {
        message = L"Unknown error";
    }
    while (!message.empty() &&
           (message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ' ||
            message.back() == L'.')) {
        message.pop_back();
    }
    return message + L" (error " + std::to_wstring(code) + L")";
}

bool is_module_loaded(DWORD pid, const std::wstring& module_name) {
    if (pid == 0 || module_name.empty()) {
        return false;
    }

    HANDLE snapshot = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 5; ++attempt) {
        snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snapshot != INVALID_HANDLE_VALUE) {
            break;
        }
        if (GetLastError() != ERROR_BAD_LENGTH) {
            break;
        }
        Sleep(1);
    }
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }

    bool found = false;
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Module32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szModule, module_name.c_str()) == 0) {
                found = true;
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
}

void GameMonitor::set_tracked_module(std::wstring module_name) {
    if (tracked_module_ == module_name) {
        return;
    }
    tracked_module_ = std::move(module_name);
    refresh(false);
}

void GameMonitor::tick(bool force) {
    const ULONGLONG now = GetTickCount64();
    if (!force && now - last_tick_ < 400) {
        return;
    }
    refresh(force);
}

void GameMonitor::refresh(bool recompute_hashes) {
    last_tick_ = GetTickCount64();

    GameStatus next;
    const std::vector<ProcessHit> x64 = find_processes(L"gmod_win64.exe");
    if (x64.empty()) {
        const std::vector<ProcessHit> x86 = find_processes(L"gmod.exe");
        if (!x86.empty()) {
            next.phase = GamePhase::WrongExecutable;
            next.pid = x86.front().pid;
            next.process_count = static_cast<int>(x86.size());
            next.exe_name = L"gmod.exe";
            next.error = L"The 32-bit gmod.exe is running. Start the Garry's Mod x64 branch "
                         L"(gmod_win64.exe) instead.";
        }
        status_ = std::move(next);
        return;
    }

    next.phase = GamePhase::Running;
    next.pid = x64.front().pid;
    next.process_count = static_cast<int>(x64.size());
    next.exe_name = L"gmod_win64.exe";

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, next.pid);
    if (process == nullptr) {
        const DWORD error = GetLastError();
        next.phase = error == ERROR_ACCESS_DENIED ? GamePhase::AccessDenied : GamePhase::NotFound;
        next.error = format_win32_error(error);
        status_ = std::move(next);
        return;
    }

    next.exe_path = query_image_path(process);
    if (next.exe_path.empty()) {
        const DWORD error = GetLastError();
        next.phase = error == ERROR_ACCESS_DENIED ? GamePhase::AccessDenied : GamePhase::NotFound;
        next.error = format_win32_error(error);
        CloseHandle(process);
        status_ = std::move(next);
        return;
    }

    bool architecture_known = false;
    bool architecture_x64 = false;
    query_architecture(process, architecture_known, architecture_x64);
    next.architecture_known = architecture_known;
    next.architecture_ok = architecture_known && architecture_x64;
    if (!architecture_known) {
        next.error = L"Could not determine the process architecture.";
    } else if (!architecture_x64) {
        next.error = L"64-bit gmod_win64.exe is required.";
    }
    CloseHandle(process);

    const std::filesystem::path root = std::filesystem::path(next.exe_path).parent_path();
    next.version_known = true;
    next.version_ok = true;
    for (const SupportedFile& spec : kSupportedFiles) {
        FileCheck check;
        check.label = spec.label;
        check.path = (root / std::filesystem::path(spec.relative_path)).lexically_normal().wstring();
        check.expected = spec.expected_sha256;

        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (GetFileAttributesExW(check.path.c_str(), GetFileExInfoStandard, &data) &&
            (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            check.found = true;
            const unsigned long long size =
                (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;

            HashCache& cache = hash_cache_[check.path];
            const bool stale = recompute_hashes || !cache.valid || cache.size != size ||
                               CompareFileTime(&cache.write_time, &data.ftLastWriteTime) != 0;
            if (stale) {
                std::string hash;
                if (compute_sha256(check.path, hash)) {
                    cache.valid = true;
                    cache.size = size;
                    cache.write_time = data.ftLastWriteTime;
                    cache.hash = std::move(hash);
                } else {
                    cache = {};
                }
            }
            if (cache.valid) {
                check.actual = cache.hash;
                check.matches = check.actual == check.expected;
            }
        }
        if (!check.found || !check.matches) {
            next.version_ok = false;
        }
        next.files.push_back(std::move(check));
    }

    next.game_modules_loaded = are_game_modules_loaded(next.pid);
    if (!tracked_module_.empty()) {
        next.module_loaded = is_module_loaded(next.pid, tracked_module_);
    }
    status_ = std::move(next);
}

std::wstring default_dll_path() {
    wchar_t buffer[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
    std::filesystem::path dir = length > 0 ? std::filesystem::path(buffer).parent_path()
                                           : std::filesystem::current_path();

    const std::filesystem::path candidates[] = {
        dir / L"sinewave.dll",
        dir.parent_path() / L"sinewave.dll",
        dir / L"../../../client/build/bin/sinewave.dll",
        dir / L"../../client/build/bin/sinewave.dll",
        dir / L"../../../client/build/bin/Release/sinewave.dll",
    };

    std::error_code error;
    for (const std::filesystem::path& candidate : candidates) {
        const std::filesystem::path normal = candidate.lexically_normal();
        if (std::filesystem::is_regular_file(normal, error)) {
            return normal.wstring();
        }
    }
    return (dir / L"sinewave.dll").wstring();
}

std::wstring find_gmod_executable() {
    std::vector<std::filesystem::path> roots;
    collect_steam_roots(roots);
    std::error_code error;
    for (const std::filesystem::path& root : roots) {
        const std::filesystem::path candidates[] = {
            root / L"steamapps" / L"common" / L"GarrysMod" / L"gmod_win64.exe",
            root / L"common" / L"GarrysMod" / L"gmod_win64.exe",
            root / L"GarrysMod" / L"gmod_win64.exe",
        };
        for (const std::filesystem::path& candidate : candidates) {
            if (std::filesystem::is_regular_file(candidate, error)) {
                return candidate.wstring();
            }
        }
    }
    return {};
}

LaunchResult launch_game() {
    LaunchResult result;

    if (!find_processes(L"gmod_win64.exe").empty()) {
        result.success = true;
        result.message = L"Garry's Mod is already running.";
        return result;
    }

    const std::wstring steam_exe = find_steam_executable();
    if (!steam_exe.empty()) {
        std::wstring command = L"\"" + steam_exe + L"\" -applaunch 4000 -novid";
        std::vector<wchar_t> buffer(command.begin(), command.end());
        buffer.push_back(L'\0');
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (CreateProcessW(steam_exe.c_str(), buffer.data(), nullptr, nullptr, FALSE, 0, nullptr,
                           nullptr, &startup, &process)) {
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            result.success = true;
            result.message = L"Asked Steam to launch Garry's Mod.";
            return result;
        }
    }

    const HINSTANCE shell = ShellExecuteW(nullptr, L"open", L"steam://rungameid/4000", nullptr,
                                          nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(shell) > 32) {
        result.success = true;
        result.message = L"Asked Steam to launch Garry's Mod.";
        return result;
    }

    const std::wstring exe = find_gmod_executable();
    if (!exe.empty()) {
        const std::filesystem::path exe_path(exe);
        const std::filesystem::path work_dir = exe_path.parent_path();
        std::wstring command = L"\"" + exe + L"\" -game garrysmod -novid";
        std::vector<wchar_t> buffer(command.begin(), command.end());
        buffer.push_back(L'\0');
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (CreateProcessW(exe.c_str(), buffer.data(), nullptr, nullptr, FALSE, 0, nullptr,
                           work_dir.c_str(), &startup, &process)) {
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            result.success = true;
            result.message = L"Launched Garry's Mod directly.";
            return result;
        }
        result.message = L"Could not launch Garry's Mod: " + format_win32_error(GetLastError());
        return result;
    }

    result.message = L"Could not find Steam or Garry's Mod. Start the game manually.";
    return result;
}

DllStatus validate_dll(const std::wstring& path) {
    DllStatus result;
    result.requested_path = path;
    if (path.empty()) {
        result.error = "No DLL selected.";
        return result;
    }

    std::error_code fs_error;
    std::filesystem::path resolved(path);
    if (resolved.is_relative()) {
        const std::filesystem::path absolute = std::filesystem::absolute(resolved, fs_error);
        if (!fs_error) {
            resolved = absolute;
        }
    }
    resolved = resolved.lexically_normal();
    result.path = resolved.wstring();
    result.module_name = resolved.filename().wstring();
    if (result.module_name.empty()) {
        result.error = "Invalid file path.";
        return result;
    }

    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(result.path.c_str(), GetFileExInfoStandard, &data)) {
        result.error = "File not found.";
        return result;
    }
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        result.error = "Path is a directory.";
        return result;
    }
    result.exists = true;
    result.size = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;

    HANDLE file = CreateFileW(result.path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        result.error = "Cannot open the file.";
        return result;
    }

    auto read_at = [&](unsigned long long offset, void* destination, DWORD bytes) {
        LARGE_INTEGER position{};
        position.QuadPart = static_cast<LONGLONG>(offset);
        if (!SetFilePointerEx(file, position, nullptr, FILE_BEGIN)) {
            return false;
        }
        DWORD read = 0;
        return ReadFile(file, destination, bytes, &read, nullptr) && read == bytes;
    };
    auto fail = [&](const char* message) {
        result.error = message;
        CloseHandle(file);
        return result;
    };

    IMAGE_DOS_HEADER dos{};
    if (result.size < sizeof(dos) || !read_at(0, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        return fail("Not a valid PE file.");
    }
    if (dos.e_lfanew < static_cast<LONG>(sizeof(dos)) ||
        static_cast<unsigned long long>(dos.e_lfanew) + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) > result.size) {
        return fail("Not a valid PE file.");
    }

    DWORD signature = 0;
    if (!read_at(static_cast<unsigned long long>(dos.e_lfanew), &signature, sizeof(signature)) ||
        signature != IMAGE_NT_SIGNATURE) {
        return fail("Not a valid PE file.");
    }

    IMAGE_FILE_HEADER file_header{};
    const unsigned long long file_header_offset =
        static_cast<unsigned long long>(dos.e_lfanew) + sizeof(DWORD);
    if (!read_at(file_header_offset, &file_header, sizeof(file_header))) {
        return fail("Truncated PE header.");
    }

    WORD optional_magic = 0;
    if (!read_at(file_header_offset + sizeof(IMAGE_FILE_HEADER), &optional_magic, sizeof(optional_magic))) {
        return fail("Truncated PE header.");
    }
    CloseHandle(file);

    if (file_header.Machine != IMAGE_FILE_MACHINE_AMD64) {
        if (file_header.Machine == IMAGE_FILE_MACHINE_I386) {
            result.error = "The DLL is 32-bit. Only 64-bit DLLs can be injected.";
        } else {
            result.error = "Unsupported DLL architecture.";
        }
        return result;
    }
    if ((file_header.Characteristics & IMAGE_FILE_DLL) == 0) {
        result.error = "File is not a DLL.";
        return result;
    }
    if (optional_magic != 0x20B) { // IMAGE_NT_OPTIONAL_HDR64_MAGIC
        result.error = "Invalid PE header.";
        return result;
    }

    result.valid = true;
    return result;
}

InjectionOutcome inject_dll(DWORD pid, const std::wstring& dll_path, const std::wstring& module_name) {
    InjectionOutcome outcome;
    if (pid == 0) {
        outcome.message = L"Invalid process id.";
        return outcome;
    }
    if (dll_path.empty() || module_name.empty()) {
        outcome.message = L"No DLL selected.";
        return outcome;
    }

    const DWORD access = PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION |
                         PROCESS_VM_WRITE | PROCESS_VM_READ | SYNCHRONIZE;
    HANDLE process = OpenProcess(access, FALSE, pid);
    if (process == nullptr) {
        outcome.error_code = GetLastError();
        if (outcome.error_code == ERROR_INVALID_PARAMETER || outcome.error_code == ERROR_NOT_FOUND) {
            outcome.message = L"The game process is no longer running.";
        } else {
            outcome.message = L"OpenProcess failed: " + format_win32_error(outcome.error_code);
            if (outcome.error_code == ERROR_ACCESS_DENIED) {
                outcome.message += L" Try running the injector as administrator.";
            }
        }
        return outcome;
    }

    if (is_module_loaded(pid, module_name)) {
        outcome.error_code = ERROR_ALREADY_EXISTS;
        outcome.message = module_name + L" is already loaded in the game.";
        CloseHandle(process);
        return outcome;
    }

    const SIZE_T path_bytes = (dll_path.size() + 1) * sizeof(wchar_t);
    void* remote_path = VirtualAllocEx(process, nullptr, path_bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (remote_path == nullptr) {
        outcome.error_code = GetLastError();
        outcome.message = L"VirtualAllocEx failed: " + format_win32_error(outcome.error_code);
        CloseHandle(process);
        return outcome;
    }

    auto finish = [&](bool release_remote) {
        if (release_remote) {
            VirtualFreeEx(process, remote_path, 0, MEM_RELEASE);
        }
        CloseHandle(process);
        return outcome;
    };

    SIZE_T written = 0;
    if (!WriteProcessMemory(process, remote_path, dll_path.c_str(), path_bytes, &written) ||
        written != path_bytes) {
        outcome.error_code = GetLastError();
        outcome.message = L"WriteProcessMemory failed: " + format_win32_error(outcome.error_code);
        return finish(true);
    }

    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    auto load_library = kernel32 != nullptr
                            ? reinterpret_cast<LPTHREAD_START_ROUTINE>(
                                  reinterpret_cast<void*>(GetProcAddress(kernel32, "LoadLibraryW")))
                            : nullptr;
    if (load_library == nullptr) {
        outcome.error_code = GetLastError();
        outcome.message = L"Could not resolve LoadLibraryW.";
        return finish(true);
    }

    HANDLE thread = CreateRemoteThread(process, nullptr, 0, load_library, remote_path, 0, nullptr);
    if (thread == nullptr) {
        outcome.error_code = GetLastError();
        outcome.message = L"CreateRemoteThread failed: " + format_win32_error(outcome.error_code);
        if (outcome.error_code == ERROR_ACCESS_DENIED) {
            outcome.message += L" Try running the injector as administrator.";
        }
        return finish(true);
    }

    const DWORD wait = WaitForSingleObject(thread, 10000);
    if (wait != WAIT_OBJECT_0) {
        if (wait == WAIT_TIMEOUT) {
            outcome.error_code = WAIT_TIMEOUT;
            outcome.message = L"Timed out waiting for LoadLibraryW. The DLL may still finish loading.";
        } else {
            outcome.error_code = GetLastError();
            outcome.message = L"Waiting for LoadLibraryW failed: " + format_win32_error(outcome.error_code);
        }
        // The remote thread may still read the path buffer, so leave it allocated.
        CloseHandle(thread);
        CloseHandle(process);
        return outcome;
    }

    DWORD exit_code = 0;
    GetExitCodeThread(thread, &exit_code);
    CloseHandle(thread);

    const bool loaded = is_module_loaded(pid, module_name);
    const bool ok = loaded || exit_code != 0;
    VirtualFreeEx(process, remote_path, 0, MEM_RELEASE);
    CloseHandle(process);

    if (ok) {
        outcome.success = true;
        outcome.message = L"Injected " + module_name + L" into PID " + std::to_wstring(pid) + L".";
    } else {
        outcome.error_code = ERROR_DLL_INIT_FAILED;
        outcome.message = L"LoadLibraryW failed in the target process.";
    }
    return outcome;
}

} // namespace injector
