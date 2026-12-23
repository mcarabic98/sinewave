#include "core/log.hpp"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <mutex>

namespace sinewave::log {
namespace {

std::mutex g_mutex;
std::wstring g_path;
std::atomic<bool> g_initialized{false};

const char* level_tag(Level level) {
    switch (level) {
    case Level::Debug: return "DEBUG";
    case Level::Info:  return "INFO ";
    case Level::Warn:  return "WARN ";
    case Level::Error: return "ERROR";
    }
    return "?????";
}

std::wstring make_default_path() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
    std::filesystem::path dir;
    if (length > 0 && length < MAX_PATH) {
        dir = std::filesystem::path(buffer) / L"sinewave";
    } else {
        dir = std::filesystem::temp_directory_path() / L"sinewave";
    }
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    return (dir / L"injector.log").wstring();
}

} // namespace

const std::wstring& log_path() {
    return g_path;
}

void initialize() {
    std::lock_guard lock(g_mutex);
    if (g_initialized.load(std::memory_order_relaxed)) {
        return;
    }
    g_path = make_default_path();
    g_initialized.store(true, std::memory_order_relaxed);
}

void shutdown() {
    std::lock_guard lock(g_mutex);
    g_initialized.store(false, std::memory_order_relaxed);
}

void write(Level level, std::string_view message) {
    SYSTEMTIME time{};
    GetLocalTime(&time);

    char prefix[64];
    std::snprintf(prefix, sizeof(prefix), "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] ",
                  time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
                  time.wMilliseconds, level_tag(level));

    std::string line;
    line.reserve(std::char_traits<char>::length(prefix) + message.size() + 2);
    line.append(prefix);
    line.append(message.data(), message.size());
    line.push_back('\n');

    OutputDebugStringA(line.c_str());

    std::lock_guard lock(g_mutex);
    if (!g_initialized.load(std::memory_order_relaxed) || g_path.empty()) {
        return;
    }
    FILE* file = nullptr;
    if (_wfopen_s(&file, g_path.c_str(), L"ab") == 0 && file != nullptr) {
        std::fwrite(line.data(), 1, line.size(), file);
        std::fclose(file);
    }
}

} // namespace sinewave::log
