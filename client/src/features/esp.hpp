#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace sinewave::features {

// Screen-space ESP for players and NPCs: 2D/3D boxes, separate health/armor
// bars, text labels, dormant entity rendering and photo fill.
class Esp {
public:
    struct EntityClassInfo {
        std::string name;
        bool enabled = false;
    };

    static Esp& instance();

    // Collects entity data on the game main thread (CreateMove).
    void update(void* local_player);
    // Creates/moves/hides the client-side DModelPanel used by the menu preview.
    void update_preview_panel();
    void render();
    bool preview_ready() const;
    void reload_photos();
    void open_photo_folder();
    size_t photo_count();
    std::vector<EntityClassInfo> entity_classes();
    void set_entity_class_enabled(const std::string& name, bool enabled);
    void on_device_reset();
    void shutdown();

private:
    Esp();
    ~Esp();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace sinewave::features
