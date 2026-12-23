#include "core/config.hpp"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <vector>

#include "core/log.hpp"

namespace sinewave::core {
namespace {

std::wstring default_config_path() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
    std::filesystem::path dir;
    if (length > 0 && length < MAX_PATH) {
        dir = std::filesystem::path(buffer) / L"sinewave";
    } else {
        dir = std::filesystem::temp_directory_path() / L"sinewave";
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return (dir / L"config.json").wstring();
}

std::vector<std::string_view> split_key(std::string_view key) {
    std::vector<std::string_view> parts;
    size_t start = 0;
    while (start <= key.size()) {
        const size_t dot = key.find('.', start);
        if (dot == std::string_view::npos) {
            if (start < key.size()) {
                parts.push_back(key.substr(start));
            }
            break;
        }
        if (dot > start) {
            parts.push_back(key.substr(start, dot - start));
        }
        start = dot + 1;
    }
    return parts;
}

} // namespace

Config& Config::instance() {
    static Config config;
    return config;
}

Config::Config() : path_(default_config_path()) {}

const nlohmann::json* Config::find_node(const nlohmann::json& root, std::string_view key) {
    const nlohmann::json* node = &root;
    for (const std::string_view part : split_key(key)) {
        if (!node->is_object()) {
            return nullptr;
        }
        const auto it = node->find(std::string(part));
        if (it == node->end()) {
            return nullptr;
        }
        node = &(*it);
    }
    return node;
}

nlohmann::json& Config::ensure_node(nlohmann::json& root, std::string_view key) {
    nlohmann::json* node = &root;
    for (const std::string_view part : split_key(key)) {
        if (!node->is_object()) {
            *node = nlohmann::json::object();
        }
        node = &((*node)[std::string(part)]);
    }
    return *node;
}

bool Config::load() {
    std::lock_guard lock(mutex_);
    data_ = nlohmann::json::object();

    std::ifstream file(std::filesystem::path(path_), std::ios::binary);
    if (!file.is_open()) {
        log::info("config: no existing file at {}", std::filesystem::path(path_).string());
        return true;
    }

    try {
        file >> data_;
        if (!data_.is_object()) {
            data_ = nlohmann::json::object();
            log::warn("config: root is not an object, resetting");
        }
        log::info("config: loaded {}", std::filesystem::path(path_).string());
        return true;
    } catch (const std::exception& ex) {
        data_ = nlohmann::json::object();
        log::error("config: parse failed ({}), using defaults", ex.what());
        return false;
    }
}

bool Config::save() const {
    std::lock_guard lock(mutex_);
    const std::filesystem::path final_path(path_);
    std::filesystem::path temp_path = final_path;
    temp_path += L".tmp";

    {
        std::ofstream file(temp_path, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            log::error("config: cannot open {} for writing", temp_path.string());
            return false;
        }
        try {
            file << data_.dump(2) << '\n';
        } catch (const std::exception& ex) {
            log::error("config: serialize failed: {}", ex.what());
            return false;
        }
    }

    if (!MoveFileExW(temp_path.c_str(), final_path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        log::error("config: MoveFileEx failed (error {})", GetLastError());
        return false;
    }
    log::info("config: saved {}", final_path.string());
    return true;
}

void Config::set(std::string_view key, nlohmann::json value) {
    std::lock_guard lock(mutex_);
    ensure_node(data_, key) = std::move(value);
}

void Config::erase(std::string_view key) {
    std::lock_guard lock(mutex_);
    const std::vector<std::string_view> parts = split_key(key);
    if (parts.empty()) {
        return;
    }
    nlohmann::json* node = &data_;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        if (!node->is_object()) {
            return;
        }
        const auto it = node->find(std::string(parts[i]));
        if (it == node->end()) {
            return;
        }
        node = &(*it);
    }
    if (node->is_object()) {
        node->erase(std::string(parts.back()));
    }
}

bool Config::contains(std::string_view key) const {
    std::lock_guard lock(mutex_);
    return find_node(data_, key) != nullptr;
}

} // namespace sinewave::core
