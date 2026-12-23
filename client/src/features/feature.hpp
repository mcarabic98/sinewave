#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sinewave::features {

// Base class for every feature that can be registered in the client.
// Derive from it, implement the callbacks you need and register via
// FeatureManager::instance().add<MyFeature>(...).
class Feature {
public:
    Feature(std::string name, std::string category, std::string description = {});
    virtual ~Feature() = default;

    const std::string& name() const { return name_; }
    const std::string& category() const { return category_; }
    const std::string& description() const { return description_; }

    bool enabled() const { return enabled_; }
    void set_enabled(bool state);

    int key() const { return key_; }
    void set_key(int vk) { key_ = vk; }

    // Called when the feature is toggled and on every render frame while enabled.
    virtual void on_enable() {}
    virtual void on_disable() {}
    virtual void on_frame() {}

    // Optional extra widgets rendered under the feature checkbox.
    virtual void draw_settings() {}

private:
    std::string name_;
    std::string category_;
    std::string description_;
    bool enabled_ = false;
    int key_ = 0;
};

class FeatureManager {
public:
    static FeatureManager& instance();

    template <typename T, typename... Args>
    T* add(Args&&... args) {
        auto feature = std::make_unique<T>(std::forward<Args>(args)...);
        T* raw = feature.get();
        features_.push_back(std::move(feature));
        return raw;
    }

    // Handles hotkeys and calls on_frame() for enabled features.
    void tick();

    void draw_category(std::string_view category);

    void load();
    void save() const;

    const std::vector<std::unique_ptr<Feature>>& features() const { return features_; }
    Feature* find(std::string_view name) const;

private:
    std::vector<std::unique_ptr<Feature>> features_;
    std::vector<int> key_was_down_;
};

} // namespace sinewave::features
