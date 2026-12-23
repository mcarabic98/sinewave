#include "features/feature.hpp"

#include <windows.h>

#include <imgui.h>

#include "core/config.hpp"
#include "core/log.hpp"

namespace sinewave::features {

Feature::Feature(std::string name, std::string category, std::string description)
    : name_(std::move(name)), category_(std::move(category)), description_(std::move(description)) {}

void Feature::set_enabled(bool state) {
    if (enabled_ == state) {
        return;
    }
    enabled_ = state;
    log::info("feature '{}' {}", name_, enabled_ ? "enabled" : "disabled");
    if (enabled_) {
        on_enable();
    } else {
        on_disable();
    }
}

FeatureManager& FeatureManager::instance() {
    static FeatureManager manager;
    return manager;
}

Feature* FeatureManager::find(std::string_view name) const {
    for (const auto& feature : features_) {
        if (feature->name() == name) {
            return feature.get();
        }
    }
    return nullptr;
}

void FeatureManager::tick() {
    if (key_was_down_.size() != features_.size()) {
        key_was_down_.resize(features_.size(), 0);
    }
    for (size_t i = 0; i < features_.size(); ++i) {
        Feature& feature = *features_[i];
        const int key = feature.key();
        if (key > 0 && key < 256) {
            const bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
            if (down && key_was_down_[i] == 0) {
                feature.set_enabled(!feature.enabled());
            }
            key_was_down_[i] = down ? 1 : 0;
        }
        if (feature.enabled()) {
            feature.on_frame();
        }
    }
}

void FeatureManager::draw_category(std::string_view category) {
    bool any = false;
    for (const auto& feature : features_) {
        if (feature->category() != category) {
            continue;
        }
        any = true;
        ImGui::PushID(feature->name().c_str());
        bool state = feature->enabled();
        if (ImGui::Checkbox(feature->name().c_str(), &state)) {
            feature->set_enabled(state);
        }
        if (!feature->description().empty() && ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", feature->description().c_str());
        }
        feature->draw_settings();
        ImGui::PopID();
    }
    if (!any) {
        ImGui::TextDisabled("No features registered in this category yet.");
    }
}

void FeatureManager::load() {
    auto& config = core::Config::instance();
    for (const auto& feature : features_) {
        const std::string base = "features." + feature->name();
        feature->set_key(config.get<int>(base + ".key", feature->key()));
        feature->set_enabled(config.get<bool>(base + ".enabled", feature->enabled()));
    }
    log::info("feature state loaded ({} features)", features_.size());
}

void FeatureManager::save() const {
    auto& config = core::Config::instance();
    for (const auto& feature : features_) {
        const std::string base = "features." + feature->name();
        config.set(base + ".enabled", feature->enabled());
        config.set(base + ".key", feature->key());
    }
    config.save();
}

} // namespace sinewave::features
