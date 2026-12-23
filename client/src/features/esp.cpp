#include "features/esp.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "core/preview_capture.h"
#include "core/texture.h"
#include "sdk/context.hpp"
#include "sdk/entity.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/gmod_lua.hpp"
#include "sdk/usercmd.hpp"

#include "data/esp/default_photo.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "imgui.h"
#include "imgui_internal.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace sinewave::features {
namespace {

constexpr unsigned long long kCandidateRefreshMs = 120;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kMetersPerUnit = 0.0254f; // Source units are inches.
constexpr float kDefaultMaxHealth = 100.0f;

// Status tags stacked next to the ESP box (same set as RijiN's player ESP).
enum StatusFlag : unsigned int {
    kStatusStaff = 1u << 0,
    kStatusGod = 1u << 1,
    kStatusDemiGod = 1u << 2,
    kStatusNoclip = 1u << 3,
    kStatusVehicle = 1u << 4,
    kStatusOnFire = 1u << 5,
    kStatusFrozen = 1u << 6,
};

struct Candidate {
    int index = 0;
    bool player = false;
    bool entity = false;
    std::string network_class;
};

struct Snapshot {
    bool valid = false;
    bool player = false;
    bool dormant = false;
    sdk::Vector origin{};
    sdk::Vector mins{};
    sdk::Vector maxs{};
    sdk::Vector rotation{};
    int health = 0;
    int max_health = 100;
    int armor = 0;
    int team = 0;
    unsigned int status = 0;
    std::string name;
    std::string weapon;
    std::string network_class;
    unsigned long long last_seen = 0;
};

struct DrawTarget {
    int index = 0;
    bool player = false;
    bool entity = false;
    bool dormant = false;
    sdk::Vector origin{};
    sdk::Vector mins{};
    sdk::Vector maxs{};
    sdk::Vector rotation{};
    int health = 0;
    int max_health = 100;
    int armor = 0;
    unsigned int status = 0;
    float distance_m = 0.f;
    std::string name;
    std::string weapon;
};

std::string lowercase(std::string value) {
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

bool is_player_class(const std::string& lower_name) {
    static constexpr const char* kSuffix = "player";
    constexpr size_t kSuffixLength = 6;
    if (lower_name.size() < kSuffixLength) {
        return false;
    }
    return lower_name.compare(lower_name.size() - kSuffixLength, kSuffixLength, kSuffix) == 0;
}

bool meaningful_team(int team) {
    return team != 0 && team != 1001 && team != 1002;
}

bool is_entity_class_candidate(const std::string& lower_name) {
    if (lower_name.empty()) {
        return false;
    }
    if (lower_name.find("player") != std::string::npos) {
        return false;
    }
    if (lower_name.find("resource") != std::string::npos ||
        lower_name == "cworld" || lower_name == "worldspawn" ||
        lower_name.find("baseentity") != std::string::npos) {
        return false;
    }
    return true;
}

bool is_staff_group(const std::string& group) {
    const std::string g = lowercase(group);
    return g == "admin" || g == "superadmin" || g == "moderator" || g == "owner" ||
           g == "coowner" || g == "developer" || g == "headadmin" || g == "trialadmin" ||
           g == "manager";
}

std::string clean_label(std::string value) {
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u == '\n' || u == '\r' || u == '\t') {
            out.push_back(' ');
        } else if (u >= 0x20) {
            out.push_back(c);
        }
    }
    while (!out.empty() && out.front() == ' ') {
        out.erase(out.begin());
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    if (out.size() > 64) {
        out.resize(64);
    }
    return out;
}

std::string clean_weapon(std::string value) {
    value = clean_label(std::move(value));
    if (value.rfind("weapon_", 0) == 0) {
        value.erase(0, 7);
    }
    bool upper = true;
    for (char& c : value) {
        if (c == '_') {
            c = ' ';
            upper = true;
            continue;
        }
        if (upper) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            upper = false;
        }
    }
    return value;
}

bool valid_bounds(const sdk::Vector& mins, const sdk::Vector& maxs) {
    if (!std::isfinite(mins.x) || !std::isfinite(mins.y) || !std::isfinite(mins.z) ||
        !std::isfinite(maxs.x) || !std::isfinite(maxs.y) || !std::isfinite(maxs.z)) {
        return false;
    }
    if (maxs.x <= mins.x || maxs.y <= mins.y || maxs.z <= mins.z) {
        return false;
    }
    return maxs.x - mins.x <= 512.0f && maxs.y - mins.y <= 512.0f && maxs.z - mins.z <= 512.0f;
}

std::filesystem::path photo_directory() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
    std::filesystem::path dir;
    if (length > 0 && length < MAX_PATH) {
        dir = std::filesystem::path(buffer) / L"sinewave";
    } else {
        dir = std::filesystem::temp_directory_path() / L"sinewave";
    }
    dir /= L"esp_photos";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

bool supported_image(const std::filesystem::path& path) {
    std::string ext = lowercase(path.extension().string());
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg";
}

bool world_to_screen(const float* m, const sdk::Vector& p, float width, float height,
                     ImVec2& out, float* out_w = nullptr) {
    if (m == nullptr) {
        return false;
    }
    const float clip_x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    const float clip_y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    const float clip_w = m[12] * p.x + m[13] * p.y + m[14] * p.z + m[15];
    if (out_w != nullptr) {
        *out_w = clip_w;
    }
    if (clip_w <= 0.001f) {
        return false;
    }
    const float ndc_x = clip_x / clip_w;
    const float ndc_y = clip_y / clip_w;
    out.x = (ndc_x * 0.5f + 0.5f) * width;
    out.y = (0.5f - ndc_y * 0.5f) * height;
    return true;
}

void draw_text_styled(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 color, const char* text, bool outline) {
    const ImVec2 floored(ImFloor(pos.x), ImFloor(pos.y));
    if (outline) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                dl->AddText(font, font->LegacySize, floored + ImVec2(static_cast<float>(dx), static_cast<float>(dy)),
                            IM_COL32(0, 0, 0, 235), text);
            }
        }
    } else {
        dl->AddText(font, font->LegacySize, floored + ImVec2(1.f, 1.f), IM_COL32(0, 0, 0, 210), text);
    }
    dl->AddText(font, font->LegacySize, floored, color, text);
}

} // namespace

struct Esp::Impl {
    std::vector<Candidate> candidates;
    unsigned long long candidates_at = 0;
    int last_players = -1;
    int last_npcs = -1;
    int last_dormant = -1;

    std::unordered_map<int, Snapshot> snapshots;
    std::vector<DrawTarget> targets;
    std::mutex targets_mutex;

    // Live per-frame sample data used by update_live() on the render thread so
    // ESP boxes track the interpolated model even between command ticks.
    void* last_local = nullptr;
    sdk::Vector last_eye{};
    int last_local_team = 0;

    void update_live() {
        const esp_page::state& settings = gui::features().esp;
        if (!settings.enabled || last_local == nullptr) {
            return;
        }
        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            return;
        }
        std::lock_guard<std::mutex> lock(targets_mutex);
        for (DrawTarget& target : targets) {
            if (target.dormant) {
                continue;
            }
            void* ptr = list.get_client_entity(target.index);
            if (ptr == nullptr) {
                continue;
            }
            const sdk::Entity entity(ptr);
            if (!target.entity) {
                const int health = entity.health();
                if (health <= 0 && target.health > 0) {
                    continue;
                }
                target.health = health;
                target.max_health = entity.max_health() > 0 ? entity.max_health() : target.max_health;
            }
            target.origin = entity.render_origin();
            target.rotation = entity.rotation();
            if (!target.entity) {
                sdk::Vector mins = entity.collision_mins();
                sdk::Vector maxs = entity.collision_maxs();
                if (valid_bounds(mins, maxs)) {
                    target.mins = mins;
                    target.maxs = maxs;
                }
            }
            const sdk::Vector center = target.origin +
                                       sdk::Vector(0.f, 0.f, (target.mins.z + target.maxs.z) * 0.5f);
            target.distance_m = (center - last_eye).length() * kMetersPerUnit;
        }
    }

    std::mutex entity_class_mutex;
    std::vector<Esp::EntityClassInfo> entity_class_list;

    bool entity_class_enabled(const std::string& name) {
        std::lock_guard<std::mutex> lock(entity_class_mutex);
        for (const Esp::EntityClassInfo& entry : entity_class_list) {
            if (entry.name == name) {
                return entry.enabled;
            }
        }
        return false;
    }

    void register_entity_class(const std::string& name) {
        std::lock_guard<std::mutex> lock(entity_class_mutex);
        for (const Esp::EntityClassInfo& entry : entity_class_list) {
            if (entry.name == name) {
                return;
            }
        }
        if (entity_class_list.size() < 128) {
            entity_class_list.push_back({ name, false });
        }
    }

    std::vector<texture> photos;
    bool photos_loaded = false;

    std::atomic<bool> preview_ready{false};
    bool preview_panel_visible = false;
    int preview_x = 0;
    int preview_y = 0;
    int preview_w = 0;
    int preview_h = 0;
    bool preview_error_logged = false;

    void update_preview_panel() {
        const preview_capture::PanelTarget target = preview_capture::panel_target();
        if (!target.visible || target.w <= 0 || target.h <= 0) {
            if (!preview_panel_visible) {
                return;
            }
            const bool ok = sdk::GmodLua::instance().exec(
                "local r=_G.__sinewave_esp_preview_root "
                "if IsValid(r) then r:SetVisible(false) end "
                "_G.__sinewave_esp_preview_shown=false");
            if (ok) {
                preview_panel_visible = false;
                // Keep preview_ready true: the last captured texture stays
                // valid and is drawn in the card while the panel is hidden.
            }
            return;
        }
        if (preview_panel_visible && target.x == preview_x && target.y == preview_y &&
            target.w == preview_w && target.h == preview_h) {
            return;
        }

        char code[4096];
        std::snprintf(code, sizeof(code),
            "local root=_G.__sinewave_esp_preview_root "
            "if not IsValid(root) then "
            "local parent=nil "
            "if vgui and vgui.GetWorldPanel then local ok,p=pcall(vgui.GetWorldPanel) if ok and IsValid(p) then local okv,v=pcall(p.IsVisible,p) if (not okv) or v then parent=p end end end "
            "root=vgui.Create('DPanel', parent) "
            "if not IsValid(root) then return end "
            "root:SetMouseInputEnabled(false) "
            "root:SetKeyboardInputEnabled(false) "
            "if root.SetPaintBackgroundEnabled then pcall(root.SetPaintBackgroundEnabled, root, false) end "
            "if root.SetPaintBorderEnabled then pcall(root.SetPaintBorderEnabled, root, false) end "
            "root:SetBackgroundColor(Color(15,17,22,255)) "
            "if surface then root.Paint=function(self,w,h) surface.SetDrawColor(15,17,22,255) surface.DrawRect(0,0,w,h) end end "
            "_G.__sinewave_esp_preview_shown=false "
            "local model=vgui.Create('DModelPanel', root) "
            "if IsValid(model) then "
            "model:SetMouseInputEnabled(false) "
            "model:SetKeyboardInputEnabled(false) "
            "if model.SetPaintBackgroundEnabled then pcall(model.SetPaintBackgroundEnabled, model, false) end "
            "if model.SetPaintBorderEnabled then pcall(model.SetPaintBorderEnabled, model, false) end "
            "model:SetModel('models/player/group01/male_07.mdl') "
            "model:SetFOV(58) "
            "model:SetCamPos(Vector(72,24,54)) "
            "model:SetLookAt(Vector(0,0,40)) "
            "model:SetAnimated(false) "
            "if model.SetAmbientLight then pcall(model.SetAmbientLight, model, Color(200,200,200)) end "
            "if model.SetDirectionalLight and BOX_FRONT and BOX_TOP then "
            "pcall(model.SetDirectionalLight, model, BOX_FRONT, Color(255,255,255)) "
            "pcall(model.SetDirectionalLight, model, BOX_TOP, Color(255,255,255)) "
            "end "
            "model.LayoutEntity=function(self,ent) if IsValid(ent) then ent:SetAngles(Angle(0,0,0)) end end "
            "model:SetPos(0,0) "
            "_G.__sinewave_esp_preview_model=model "
            "end "
            "_G.__sinewave_esp_preview_root=root "
            "end "
            "if not IsValid(root) then return end "
            "local model=_G.__sinewave_esp_preview_model "
            "root:SetPos(%d,%d) "
            "root:SetSize(%d,%d) "
            "if IsValid(model) then model:SetPos(0,0) model:SetSize(%d,%d) end "
            "root:SetVisible(true) "
            "if not _G.__sinewave_esp_preview_shown then "
            "if root.MakePopup then pcall(root.MakePopup, root) end "
            "root:SetMouseInputEnabled(false) "
            "root:SetKeyboardInputEnabled(false) "
            "if root.SetPopupInput then pcall(root.SetPopupInput, root, false) end "
            "_G.__sinewave_esp_preview_shown=true "
            "end "
            "if root.MoveToFront then pcall(root.MoveToFront, root) end "
            "root:SetVisible(true)",
            target.x, target.y, target.w, target.h, target.w, target.h);

        const bool ok = sdk::GmodLua::instance().exec(code);
        if (ok) {
            preview_panel_visible = true;
            preview_ready.store(true, std::memory_order_release);
            preview_x = target.x;
            preview_y = target.y;
            preview_w = target.w;
            preview_h = target.h;
        } else if (!preview_error_logged) {
            preview_error_logged = true;
            log::warn("esp: failed to create/update preview DModelPanel");
        }
    }

    void release_photos() {
        for (texture& tex : photos) {
            textures::release(tex);
        }
        photos.clear();
    }

    void load_photos() {
        release_photos();
        const std::filesystem::path dir = photo_directory();
        std::vector<std::filesystem::path> files;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) {
                continue;
            }
            if (supported_image(entry.path())) {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const auto& file : files) {
            if (photos.size() >= 64) {
                break;
            }
            std::ifstream stream(file, std::ios::binary);
            if (!stream.is_open()) {
                continue;
            }
            std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(stream)),
                                             std::istreambuf_iterator<char>());
            if (bytes.empty()) {
                continue;
            }
            texture tex = textures::load_from_memory(bytes.data(), bytes.size());
            if (tex) {
                photos.push_back(tex);
            }
        }
        if (photos.empty()) {
            size_t size = 0;
            const unsigned char* data = data::esp::default_photo_data(size);
            texture fallback = textures::load_from_memory(data, size);
            if (fallback) {
                photos.push_back(fallback);
            }
        }
        photos_loaded = true;
        log::info("esp: loaded {} photo texture(s) from {}", photos.size(), dir.string());
    }

    void ensure_photos_loaded() {
        if (!photos_loaded) {
            load_photos();
        }
    }

    void refresh_candidates(sdk::ClientEntityList& list) {
        candidates.clear();
        const int highest = list.highest_entity_index();
        const int limit = std::min(highest, sdk::kMaxEntityIndex);
        int players = 0;
        int npcs = 0;
        for (int index = 1; index <= limit; ++index) {
            const char* raw_name = list.network_class_name(index);
            if (raw_name == nullptr) {
                continue;
            }
            const std::string network_class = raw_name;
            const std::string cls = lowercase(network_class);
            if (is_player_class(cls)) {
                candidates.push_back({index, true, false, network_class});
                ++players;
                continue;
            }
            if (cls.find("npc") != std::string::npos || cls.find("nextbot") != std::string::npos) {
                candidates.push_back({index, false, false, network_class});
                ++npcs;
                continue;
            }
            if (is_entity_class_candidate(cls)) {
                candidates.push_back({index, false, true, network_class});
                register_entity_class(network_class);
            }
        }
        if (players != last_players || npcs != last_npcs) {
            last_players = players;
            last_npcs = npcs;
            log::debug("esp: candidates players={} npcs={} (highest={})", players, npcs, highest);
        }
    }

    void update(void* local_player) {
        std::vector<DrawTarget> fresh;
        build_targets(local_player, fresh);
        {
            std::lock_guard<std::mutex> lock(targets_mutex);
            targets.swap(fresh);
        }
    }

    void build_targets(void* local_player, std::vector<DrawTarget>& fresh) {
        const esp_page::state& settings = gui::features().esp;
        if (!settings.enabled || local_player == nullptr) {
            last_local = nullptr;
            return;
        }
        last_local = local_player;
        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            return;
        }
        const sdk::Entity local(local_player);
        if (local.health() <= 0 || local.life_state() != 0) {
            return;
        }
        const sdk::Vector eye = local.origin() + local.view_offset();
        const int local_team = local.team();
        last_eye = eye;
        last_local_team = local_team;

        const unsigned long long now = GetTickCount64();
        if (now - candidates_at >= kCandidateRefreshMs) {
            candidates_at = now;
            refresh_candidates(list);
        }

        int dormant_count = 0;
        for (const Candidate& candidate : candidates) {
            if (candidate.entity) {
                if (!settings.entity_esp || !entity_class_enabled(candidate.network_class)) {
                    continue;
                }
                void* ptr = list.get_client_entity(candidate.index);
                if (ptr == nullptr || ptr == local_player) {
                    continue;
                }
                const sdk::Entity entity(ptr);
                const int owner = entity.owner_handle();
                if (owner != 0 && owner != -1) {
                    continue;
                }
                sdk::Vector origin = entity.render_origin();
                if (origin.length_sqr() < 0.0001f) {
                    origin = entity.origin();
                }
                if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
                    origin.length_sqr() < 0.0001f) {
                    continue;
                }
                sdk::Vector mins = entity.collision_mins();
                sdk::Vector maxs = entity.collision_maxs();
                if (!valid_bounds(mins, maxs)) {
                    mins = sdk::Vector(-8.f, -8.f, 0.f);
                    maxs = sdk::Vector(8.f, 8.f, 16.f);
                }
                const sdk::Vector center = origin + sdk::Vector(0.f, 0.f, (mins.z + maxs.z) * 0.5f);
                const float distance_m = (center - eye).length() * kMetersPerUnit;
                if (settings.max_distance >= 5.f && distance_m > settings.max_distance) {
                    continue;
                }
                Snapshot& snap = snapshots[candidate.index];
                snap.valid = true;
                snap.player = false;
                snap.dormant = false;
                snap.origin = origin;
                snap.mins = mins;
                snap.maxs = maxs;
                snap.rotation = entity.rotation();
                snap.health = 1;
                snap.max_health = 100;
                snap.armor = 0;
                snap.team = 0;
                snap.status = 0;
                snap.network_class = candidate.network_class;
                snap.name = clean_label(candidate.network_class);
                snap.weapon.clear();
                snap.last_seen = now;

                DrawTarget target;
                target.index = candidate.index;
                target.player = false;
                target.entity = true;
                target.origin = origin;
                target.mins = mins;
                target.maxs = maxs;
                target.rotation = snap.rotation;
                target.health = 1;
                target.max_health = 100;
                target.distance_m = distance_m;
                target.name = snap.name;
                fresh.push_back(std::move(target));
                continue;
            }
            if (candidate.player && !settings.show[0]) {
                continue;
            }
            if (!candidate.player && !settings.show[1]) {
                continue;
            }
            void* ptr = list.get_client_entity(candidate.index);
            if (ptr == nullptr || ptr == local_player) {
                continue;
            }

            const sdk::Entity entity(ptr);
            const sdk::GmodLua::EspInfo info = sdk::GmodLua::instance().esp_info(candidate.index);
            const bool dormant = info.dormant;

            Snapshot& snap = snapshots[candidate.index];
            if (!snap.valid || !dormant) {
                snap.valid = true;
                snap.player = candidate.player;
                snap.origin = entity.render_origin();
                snap.mins = entity.collision_mins();
                snap.maxs = entity.collision_maxs();
                snap.rotation = entity.rotation();
                snap.health = entity.health();
                snap.max_health = entity.max_health();
                snap.armor = info.valid ? info.armor : entity.armor();
                snap.team = entity.team();
                snap.network_class = candidate.network_class;

                snap.status = 0;
                // Lua GetFlags() matches the live GMod64 flag layout; the
                // netvar offset differs between players and NPCs.
                const unsigned int entity_flags = info.valid
                                                    ? info.flags
                                                    : static_cast<unsigned int>(entity.flags());
                if ((entity_flags & sdk::kFlagGodMode) != 0 || (info.valid && info.god_mode)) {
                    snap.status |= kStatusGod;
                }
                if (snap.health > 1000) {
                    snap.status |= kStatusDemiGod;
                }
                if (info.valid && is_staff_group(info.group)) {
                    snap.status |= kStatusStaff;
                }
                const bool vehicle = candidate.player && entity.in_vehicle();
                if (vehicle) {
                    snap.status |= kStatusVehicle;
                }
                if (entity.move_type() == sdk::kMoveTypeNoclip && !vehicle) {
                    snap.status |= kStatusNoclip;
                }
                if ((entity_flags & static_cast<unsigned int>(sdk::kFlagOnFire)) != 0 || entity.on_fire()) {
                    snap.status |= kStatusOnFire;
                }
                if ((entity_flags & (sdk::kFlagFrozen | sdk::kFlagAtControls)) != 0) {
                    snap.status |= kStatusFrozen;
                }
            }
            snap.dormant = dormant;
            snap.last_seen = now;
            if (!info.name.empty()) {
                snap.name = clean_label(info.name);
            } else if (snap.name.empty()) {
                snap.name = clean_label(candidate.network_class);
            }
            if (!info.weapon.empty()) {
                snap.weapon = clean_weapon(info.weapon);
            }

            if (dormant) {
                ++dormant_count;
            }
            if (dormant && !settings.dormant) {
                continue;
            }
            if (snap.health <= 0) {
                continue;
            }
            if (candidate.player && !dormant && entity.life_state() != 0) {
                continue;
            }
            if (settings.team_check && meaningful_team(local_team) && snap.team == local_team) {
                continue;
            }

            sdk::Vector mins = snap.mins;
            sdk::Vector maxs = snap.maxs;
            if (!valid_bounds(mins, maxs)) {
                mins = sdk::Vector(-16.f, -16.f, 0.f);
                maxs = sdk::Vector(16.f, 16.f, 72.f);
            }
            const sdk::Vector center = snap.origin +
                                       sdk::Vector(0.f, 0.f, (mins.z + maxs.z) * 0.5f);
            const float distance_m = (center - eye).length() * kMetersPerUnit;
            if (settings.max_distance >= 5.f && distance_m > settings.max_distance) {
                continue;
            }

            DrawTarget target;
            target.index = candidate.index;
            target.player = candidate.player;
            target.dormant = dormant;
            target.origin = snap.origin;
            target.mins = mins;
            target.maxs = maxs;
            target.rotation = snap.rotation;
            target.health = snap.health;
            target.max_health = snap.max_health;
            target.armor = snap.armor;
            target.status = snap.status;
            target.distance_m = distance_m;
            target.name = snap.name;
            target.weapon = snap.weapon;
            fresh.push_back(std::move(target));
        }
        if (dormant_count != last_dormant) {
            last_dormant = dormant_count;
            log::debug("esp: dormant targets={}", dormant_count);
        }
    }

    const texture* photo_for(int entity_index) const {
        if (photos.empty()) {
            return nullptr;
        }
        const size_t slot = static_cast<size_t>(entity_index < 0 ? -entity_index : entity_index) % photos.size();
        return &photos[slot];
    }

    void draw_photo_fill(ImDrawList* dl, const rect& box, const texture& photo) const {
        if (!photo || box.width() < 1.f || box.height() < 1.f) {
            return;
        }
        const float box_aspect = box.width() / box.height();
        const float img_aspect = static_cast<float>(photo.width) / static_cast<float>(photo.height);
        ImVec2 uv0(0.f, 0.f);
        ImVec2 uv1(1.f, 1.f);
        if (img_aspect > box_aspect) {
            const float visible = box_aspect / img_aspect;
            uv0.x = (1.f - visible) * 0.5f;
            uv1.x = uv0.x + visible;
        } else {
            const float visible = img_aspect / box_aspect;
            uv0.y = (1.f - visible) * 0.5f;
            uv1.y = uv0.y + visible;
        }
        dl->PushClipRect(box.min, box.max, true);
        dl->AddImage(photo.id, box.min, box.max, uv0, uv1, IM_COL32(255, 255, 255, 220));
        dl->PopClipRect();
    }

    void draw_bars(ImDrawList* dl, const rect& box, const DrawTarget& target,
                   const esp_page::state& settings) const {
        if (box.height() < 4.f) {
            return;
        }
        constexpr float bar_w = 3.f;
        const float max_health = target.max_health > 0 ? static_cast<float>(target.max_health) : kDefaultMaxHealth;
        const float health_frac = std::clamp(static_cast<float>(target.health) / max_health, 0.f, 1.f);
        const float armor_frac = std::clamp(static_cast<float>(target.armor) / 100.f, 0.f, 1.f);
        const int ticks = settings.bar_ticks_index == 1 ? 5 : settings.bar_ticks_index == 2 ? 10 : 0;

        auto draw_bar = [&](const esp_page::anchor& pos, float frac, ImU32 color) {
            const ImVec2 at = esp_page::anchor_to_screen(pos, box);
            const ImVec2 min(at.x, at.y);
            const ImVec2 max(at.x + bar_w, at.y + box.height());
            dl->AddRectFilled(min, max, IM_COL32(0, 0, 0, 150));
            const float fill_h = (box.height() - 2.f) * frac;
            if (fill_h > 0.f) {
                dl->AddRectFilled(ImVec2(min.x + 1.f, max.y - 1.f - fill_h),
                                  ImVec2(max.x - 1.f, max.y - 1.f), color);
            }
            if (ticks > 1) {
                for (int i = 1; i < ticks; ++i) {
                    const float ty = min.y + (max.y - min.y) * static_cast<float>(i) / static_cast<float>(ticks);
                    dl->AddLine(ImVec2(min.x, ty), ImVec2(max.x, ty), IM_COL32(0, 0, 0, 220), 1.f);
                }
            }
            dl->AddRect(min, max, IM_COL32(255, 255, 255, 55));
        };

        if (settings.health_bar) {
            const ImU32 hp_color = settings.health_bar_dynamic
                                       ? esp_page::health_fraction_color(health_frac)
                                       : settings.health_bar_color;
            draw_bar(settings.pos_health_bar, health_frac, hp_color);
        }
        if (settings.armor_bar) {
            draw_bar(settings.pos_armor_bar, armor_frac, settings.armor_bar_color);
        }
    }

    void draw_box_2d(ImDrawList* dl, const rect& box, const esp_page::state& settings,
                     const texture* photo) const {
        if (settings.filled) {
            dl->AddRectFilled(box.min, box.max, settings.filled_color);
        }
        if (settings.photo_fill && photo != nullptr) {
            draw_photo_fill(dl, box, *photo);
        }
        if (!settings.box) {
            return;
        }
        auto line = [&](ImVec2 a, ImVec2 b) {
            if (settings.outline) {
                dl->AddLine(a, b, settings.outline_color, 3.2f);
            }
            dl->AddLine(a, b, settings.box_color, 1.6f);
        };
        if (settings.box_type == 1) {
            // 2D corner-only box.
            const float length = std::clamp(std::min(box.width(), box.height()) * 0.22f, 5.f, 18.f);
            auto corner = [&](ImVec2 p, float sx, float sy) {
                line(p, ImVec2(p.x + sx * length, p.y));
                line(p, ImVec2(p.x, p.y + sy * length));
            };
            corner(box.min, 1.f, 1.f);
            corner(ImVec2(box.max.x, box.min.y), -1.f, 1.f);
            corner(ImVec2(box.min.x, box.max.y), 1.f, -1.f);
            corner(box.max, -1.f, -1.f);
        } else {
            if (settings.outline) {
                dl->AddRect(box.min, box.max, settings.outline_color, 0.f, 0, 3.5f);
            }
            dl->AddRect(box.min, box.max, settings.box_color, 0.f, 0, 1.5f);
        }
    }

    void draw_box_3d(ImDrawList* dl, const ImVec2 (&pts)[8], const bool (&visible)[8],
                     const esp_page::state& settings) const {
        if (!settings.box) {
            return;
        }
        static constexpr int kEdges[12][2] = {
            {0, 1}, {1, 3}, {3, 2}, {2, 0},
            {4, 5}, {5, 7}, {7, 6}, {6, 4},
            {0, 4}, {1, 5}, {2, 6}, {3, 7},
        };
        for (const auto& edge : kEdges) {
            const int a = edge[0];
            const int b = edge[1];
            if (!visible[a] || !visible[b]) {
                continue;
            }
            if (settings.outline) {
                dl->AddLine(pts[a], pts[b], settings.outline_color, 3.2f);
            }
            dl->AddLine(pts[a], pts[b], settings.box_color, 1.5f);
        }
    }

    void draw_labels(ImDrawList* dl, const rect& box, const DrawTarget& target,
                     const esp_page::state& settings) const {
        ImFont* font = fonts::caption();
        if (font == nullptr) {
            return;
        }
        auto centered = [&](const esp_page::anchor& pos, const std::string& text, ImU32 color) {
            if (text.empty()) {
                return;
            }
            const ImVec2 size = draw::measure(font, text.c_str());
            const ImVec2 center = esp_page::anchor_to_screen(pos, box);
            draw_text_styled(dl, font, ImFloor(center - size * 0.5f), color, text.c_str(),
                             settings.text_outline);
        };

        if (settings.name && !target.name.empty()) {
            centered(settings.pos_name, target.name, settings.name_color);
        }
        if (settings.weapon && !target.weapon.empty()) {
            centered(settings.pos_weapon, target.weapon, settings.weapon_color);
        }
        if (settings.distance) {
            char text[32];
            if (target.distance_m < 10.f) {
                std::snprintf(text, sizeof(text), "%.1f m", target.distance_m);
            } else {
                std::snprintf(text, sizeof(text), "%.0f m", target.distance_m);
            }
            centered(settings.pos_distance, text, settings.distance_color);
        }
        if (settings.health_text) {
            char text[32];
            std::snprintf(text, sizeof(text), "HP %d", target.health);
            centered(settings.pos_health_text, text, settings.health_text_color);
        }
        if (settings.armor_text) {
            char text[32];
            std::snprintf(text, sizeof(text), "AP %d", target.armor);
            centered(settings.pos_armor_text, text, settings.armor_text_color);
        }
    }

    void draw_flags(ImDrawList* dl, const rect& box, const DrawTarget& target,
                    const esp_page::state& settings) const {
        if (!settings.flags || target.status == 0) {
            return;
        }
        ImFont* font = fonts::caption();
        if (font == nullptr) {
            return;
        }
        struct flag_entry {
            unsigned int bit;
            bool enabled;
            ImU32 color;
            const char* text;
        };
        const flag_entry entries[] = {
            { kStatusStaff, settings.flag_staff, IM_COL32(255, 98, 32, 255), "STAFF" },
            { kStatusDemiGod, settings.flag_demigod, IM_COL32(150, 255, 180, 255), "DEMI-GOD" },
            { kStatusGod, settings.flag_god, IM_COL32(255, 255, 155, 255), "GOD MODE" },
            { kStatusNoclip, settings.flag_noclip, IM_COL32(255, 92, 92, 255), "NOCLIP" },
            { kStatusVehicle, settings.flag_vehicle, IM_COL32(255, 92, 92, 255), "IN VEHICLE" },
            { kStatusOnFire, settings.flag_onfire, IM_COL32(242, 140, 51, 255), "ON FIRE" },
            { kStatusFrozen, settings.flag_frozen, IM_COL32(0, 105, 255, 255), "FROZEN" },
        };
        const ImVec2 at = esp_page::anchor_to_screen(settings.pos_flags, box);
        const float line_h = draw::measure(font, "Ag").y + 1.f;
        float y = at.y;
        for (const flag_entry& entry : entries) {
            if (!entry.enabled || (target.status & entry.bit) == 0) {
                continue;
            }
            draw_text_styled(dl, font, ImVec2(at.x, y), entry.color, entry.text, settings.text_outline);
            y += line_h;
        }
    }

    void draw_entity_target(ImDrawList* dl, const DrawTarget& target, const float* matrix,
                            float screen_w, float screen_h, const esp_page::state& settings) {
        const float yaw = std::isfinite(target.rotation.y) ? target.rotation.y * kPi / 180.f : 0.f;
        const float cy = std::cos(yaw);
        const float sy = std::sin(yaw);
        const sdk::Vector corners_local[8] = {
            {target.mins.x, target.mins.y, target.mins.z},
            {target.maxs.x, target.mins.y, target.mins.z},
            {target.mins.x, target.maxs.y, target.mins.z},
            {target.maxs.x, target.maxs.y, target.mins.z},
            {target.mins.x, target.mins.y, target.maxs.z},
            {target.maxs.x, target.mins.y, target.maxs.z},
            {target.mins.x, target.maxs.y, target.maxs.z},
            {target.maxs.x, target.maxs.y, target.maxs.z},
        };

        ImVec2 pts[8]{};
        bool visible[8]{};
        float min_x = FLT_MAX, min_y = FLT_MAX, max_x = -FLT_MAX, max_y = -FLT_MAX;
        int visible_count = 0;
        for (int i = 0; i < 8; ++i) {
            const sdk::Vector& local = corners_local[i];
            const sdk::Vector world = target.origin + sdk::Vector(
                local.x * cy - local.y * sy,
                local.x * sy + local.y * cy,
                local.z);
            if (world_to_screen(matrix, world, screen_w, screen_h, pts[i])) {
                visible[i] = true;
                ++visible_count;
                min_x = std::min(min_x, pts[i].x);
                min_y = std::min(min_y, pts[i].y);
                max_x = std::max(max_x, pts[i].x);
                max_y = std::max(max_y, pts[i].y);
            }
        }
        if (visible_count == 0) {
            return;
        }
        rect box(ImVec2(min_x, min_y), ImVec2(max_x, max_y));
        if (box.width() < 1.f || box.height() < 1.f) {
            return;
        }
        if (box.max.x < 0.f || box.min.x > screen_w || box.max.y < 0.f || box.min.y > screen_h) {
            return;
        }
        if (settings.thin_box && settings.box_type != 2) {
            const ImVec2 center = box.center();
            const float w = std::max(box.width() * 0.75f, 9.f);
            const float h = std::max(box.height() * 0.95f, 18.f);
            box = rect(ImVec2(center.x - w * 0.5f, center.y - h * 0.5f),
                       ImVec2(center.x + w * 0.5f, center.y + h * 0.5f));
        }

        esp_page::state style = settings;
        style.box = true;
        style.box_color = settings.entity_color;
        style.filled = false;
        style.photo_fill = false;
        if (settings.box_type == 2) {
            draw_box_3d(dl, pts, visible, style);
        } else {
            draw_box_2d(dl, box, style, nullptr);
        }

        ImFont* font = fonts::caption();
        if (font == nullptr) {
            return;
        }
        auto centered = [&](const esp_page::anchor& pos, const std::string& text, ImU32 color) {
            if (text.empty()) {
                return;
            }
            const ImVec2 size = draw::measure(font, text.c_str());
            const ImVec2 center = esp_page::anchor_to_screen(pos, box);
            draw_text_styled(dl, font, ImFloor(center - size * 0.5f), color, text.c_str(),
                             settings.text_outline);
        };
        centered(settings.pos_name, target.name, settings.entity_color);
        char dist[32];
        if (target.distance_m < 10.f) {
            std::snprintf(dist, sizeof(dist), "%.1f m", target.distance_m);
        } else {
            std::snprintf(dist, sizeof(dist), "%.0f m", target.distance_m);
        }
        centered(settings.pos_distance, dist, settings.entity_color);
    }

    void draw_target(ImDrawList* dl, const DrawTarget& target, const float* matrix,
                     float screen_w, float screen_h, const esp_page::state& settings) {
        const float yaw = std::isfinite(target.rotation.y) ? target.rotation.y * kPi / 180.f : 0.f;
        const float cy = std::cos(yaw);
        const float sy = std::sin(yaw);
        const sdk::Vector corners_local[8] = {
            {target.mins.x, target.mins.y, target.mins.z},
            {target.maxs.x, target.mins.y, target.mins.z},
            {target.mins.x, target.maxs.y, target.mins.z},
            {target.maxs.x, target.maxs.y, target.mins.z},
            {target.mins.x, target.mins.y, target.maxs.z},
            {target.maxs.x, target.mins.y, target.maxs.z},
            {target.mins.x, target.maxs.y, target.maxs.z},
            {target.maxs.x, target.maxs.y, target.maxs.z},
        };

        ImVec2 pts[8]{};
        bool visible[8]{};
        float min_x = FLT_MAX, min_y = FLT_MAX, max_x = -FLT_MAX, max_y = -FLT_MAX;
        int visible_count = 0;
        for (int i = 0; i < 8; ++i) {
            const sdk::Vector& local = corners_local[i];
            const sdk::Vector world = target.origin + sdk::Vector(
                local.x * cy - local.y * sy,
                local.x * sy + local.y * cy,
                local.z);
            if (world_to_screen(matrix, world, screen_w, screen_h, pts[i])) {
                visible[i] = true;
                ++visible_count;
                min_x = std::min(min_x, pts[i].x);
                min_y = std::min(min_y, pts[i].y);
                max_x = std::max(max_x, pts[i].x);
                max_y = std::max(max_y, pts[i].y);
            }
        }
        if (visible_count == 0) {
            return;
        }

        rect box(ImVec2(min_x, min_y), ImVec2(max_x, max_y));
        if (box.width() < 1.f || box.height() < 1.f) {
            return;
        }
        if (box.max.x < 0.f || box.min.x > screen_w || box.max.y < 0.f || box.min.y > screen_h) {
            return;
        }
        // RijiN-style box thinning: collision hulls are a bit wider than the
        // model, so tighten 2D boxes and keep them usable at long range.
        if (settings.thin_box && settings.box_type != 2) {
            const ImVec2 center = box.center();
            const float w = std::max(box.width() * 0.75f, 9.f);
            const float h = std::max(box.height() * 0.95f, 18.f);
            box = rect(ImVec2(center.x - w * 0.5f, center.y - h * 0.5f),
                       ImVec2(center.x + w * 0.5f, center.y + h * 0.5f));
        }

        const texture* photo = settings.photo_fill ? photo_for(target.index) : nullptr;

        if (settings.box_type == 2) {
            if (settings.filled) {
                dl->AddRectFilled(box.min, box.max, settings.filled_color);
            }
            if (settings.photo_fill && photo != nullptr) {
                draw_photo_fill(dl, box, *photo);
            }
            draw_box_3d(dl, pts, visible, settings);
        } else {
            draw_box_2d(dl, box, settings, photo);
        }
        draw_bars(dl, box, target, settings);
        draw_labels(dl, box, target, settings);
        draw_flags(dl, box, target, settings);
    }

    void render() {
        const esp_page::state& settings = gui::features().esp;
        if (!settings.enabled) {
            return;
        }
        update_live();

        std::vector<DrawTarget> snapshot;
        {
            std::lock_guard<std::mutex> lock(targets_mutex);
            snapshot = targets;
        }
        if (snapshot.empty()) {
            return;
        }

        ensure_photos_loaded();

        const float* matrix = sdk::Context::instance().world_to_screen_matrix();
        if (matrix == nullptr) {
            return;
        }
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        if (display.x <= 1.f || display.y <= 1.f) {
            return;
        }
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        if (dl == nullptr) {
            return;
        }

        for (const DrawTarget& target : snapshot) {
            if (target.entity) {
                draw_entity_target(dl, target, matrix, display.x, display.y, settings);
            } else {
                draw_target(dl, target, matrix, display.x, display.y, settings);
            }
        }
    }
};

Esp::Esp() : impl_(std::make_unique<Impl>()) {}
Esp::~Esp() = default;

Esp& Esp::instance() {
    static Esp esp;
    return esp;
}

void Esp::update(void* local_player) {
    if (impl_ != nullptr) {
        impl_->update(local_player);
    }
}

void Esp::update_preview_panel() {
    if (impl_ != nullptr) {
        impl_->update_preview_panel();
    }
}

void Esp::render() {
    if (impl_ != nullptr) {
        impl_->render();
    }
}

bool Esp::preview_ready() const {
    return impl_ != nullptr && impl_->preview_ready.load(std::memory_order_acquire);
}

void Esp::reload_photos() {
    if (impl_ != nullptr) {
        // Defer the actual reload to the next ESP frame so textures referenced
        // by the current ImGui frame are not released mid-render.
        impl_->photos_loaded = false;
    }
}

void Esp::open_photo_folder() {
    const std::filesystem::path dir = photo_directory();
    ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

size_t Esp::photo_count() {
    if (impl_ == nullptr) {
        return 0;
    }
    impl_->ensure_photos_loaded();
    return impl_->photos.size();
}

std::vector<Esp::EntityClassInfo> Esp::entity_classes() {
    if (impl_ == nullptr) {
        return {};
    }
    std::lock_guard<std::mutex> lock(impl_->entity_class_mutex);
    return impl_->entity_class_list;
}

void Esp::set_entity_class_enabled(const std::string& name, bool enabled) {
    if (impl_ == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(impl_->entity_class_mutex);
    for (EntityClassInfo& entry : impl_->entity_class_list) {
        if (entry.name == name) {
            entry.enabled = enabled;
            return;
        }
    }
}

void Esp::on_device_reset() {
    if (impl_ != nullptr) {
        // Device reset already released the D3D textures globally.
        impl_->photos.clear();
        impl_->photos_loaded = false;
    }
}

void Esp::shutdown() {
    if (impl_ != nullptr) {
        impl_->release_photos();
        impl_->photos_loaded = false;
    }
}

} // namespace sinewave::features
