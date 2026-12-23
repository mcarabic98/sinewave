#pragma once

#include <nlohmann/json.hpp>

#include <mutex>
#include <string>
#include <string_view>

namespace sinewave::core {

// JSON-backed settings store. Keys use dotted paths, e.g. "features.Bunnyhop.enabled".
class Config {
public:
    static Config& instance();

    bool load();
    bool save() const;
    const std::wstring& path() const { return path_; }

    template <typename T>
    T get(std::string_view key, T fallback) const {
        std::lock_guard lock(mutex_);
        const nlohmann::json* node = find_node(data_, key);
        if (node == nullptr) {
            return fallback;
        }
        try {
            return node->get<T>();
        } catch (...) {
            return fallback;
        }
    }

    void set(std::string_view key, nlohmann::json value);
    void erase(std::string_view key);
    bool contains(std::string_view key) const;

    nlohmann::json& data() { return data_; }
    const nlohmann::json& data() const { return data_; }

private:
    Config();

    static const nlohmann::json* find_node(const nlohmann::json& root, std::string_view key);
    static nlohmann::json& ensure_node(nlohmann::json& root, std::string_view key);

    mutable std::mutex mutex_;
    nlohmann::json data_ = nlohmann::json::object();
    std::wstring path_;
};

} // namespace sinewave::core
