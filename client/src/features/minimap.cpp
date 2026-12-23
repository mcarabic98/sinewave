#include "features/minimap.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "sdk/context.hpp"
#include "sdk/engine.hpp"
#include "sdk/entity.hpp"
#include "sdk/entity_list.hpp"
#include "sdk/usercmd.hpp"

#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "theme/colors.h"

#include "imgui.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace sinewave::features {
namespace {

constexpr float kPi = 3.14159265358979323846f;

struct Segment {
    float x1 = 0.f, y1 = 0.f, z1 = 0.f;
    float x2 = 0.f, y2 = 0.f, z2 = 0.f;
};

struct Dot {
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
    int kind = 2; // 0 = local/player, 1 = NPC, 2 = other entity
};

struct Candidate {
    int index = 0;
    int kind = 2;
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

bool is_minimap_prop_class(const std::string& lower_name) {
    return lower_name.rfind("prop_physics", 0) == 0 ||
           lower_name.rfind("prop_dynamic", 0) == 0 ||
           lower_name.rfind("prop_ragdoll", 0) == 0 ||
           lower_name.rfind("prop_vehicle", 0) == 0;
}

std::filesystem::path game_root() {
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }
    return std::filesystem::path(buffer).parent_path();
}

std::filesystem::path find_map_file(const std::string& raw_map_name) {
    if (raw_map_name.empty()) {
        return {};
    }
    std::string map_name = raw_map_name;
    const size_t slash = map_name.find_last_of("/\\");
    if (slash != std::string::npos) {
        map_name = map_name.substr(slash + 1);
    }
    if (map_name.size() > 4 && map_name.compare(map_name.size() - 4, 4, ".bsp") == 0) {
        map_name.resize(map_name.size() - 4);
    }
    const std::string file = map_name + ".bsp";
    const std::filesystem::path root = game_root();
    if (root.empty()) {
        return {};
    }
    auto check = [&](const std::filesystem::path& path) -> std::filesystem::path {
        std::error_code ec;
        if (std::filesystem::is_regular_file(path, ec)) {
            return path;
        }
        return {};
    };
    if (auto found = check(root / "garrysmod" / "maps" / file); !found.empty()) {
        return found;
    }
    if (auto found = check(root / "garrysmod" / "download" / "maps" / file); !found.empty()) {
        return found;
    }
    std::error_code ec;
    const std::filesystem::path addons = root / "garrysmod" / "addons";
    if (std::filesystem::is_directory(addons, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(addons, ec)) {
            if (!entry.is_directory(ec)) {
                continue;
            }
            if (auto found = check(entry.path() / "maps" / file); !found.empty()) {
                return found;
            }
        }
    }
    const std::filesystem::path workshop = root.parent_path().parent_path() / "workshop" / "content" / "4000";
    if (std::filesystem::is_directory(workshop, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(workshop, ec)) {
            if (!entry.is_directory(ec)) {
                continue;
            }
            if (auto found = check(entry.path() / "maps" / file); !found.empty()) {
                return found;
            }
        }
    }
    return {};
}

#pragma pack(push, 1)
struct BspLump {
    int offset;
    int length;
};
struct BspVertex {
    float x, y, z;
};
struct BspEdge {
    unsigned short a, b;
};
struct BspPlane {
    float nx, ny, nz, dist;
    int type;
};
struct BspFace {
    unsigned short planenum;
    unsigned char side;
    unsigned char on_node;
    int firstedge;
    short numedges;
    short texinfo;
    short dispinfo;
    short surface_fog_volume_id;
    unsigned char styles[4];
    int lightofs;
    float area;
    int lightmap_mins[2];
    int lightmap_size[2];
    int orig_face;
    unsigned short num_prims;
    unsigned short first_prim_id;
    unsigned int smoothing_groups;
};
#pragma pack(pop)
static_assert(sizeof(BspFace) == 56, "unexpected BSP face layout");
static_assert(sizeof(BspPlane) == 20, "unexpected BSP plane layout");

template <typename T>
std::vector<T> read_lump(std::ifstream& file, const BspLump& lump, size_t limit) {
    std::vector<T> out;
    if (lump.offset <= 0 || lump.length < static_cast<int>(sizeof(T))) {
        return out;
    }
    const size_t count = std::min<size_t>(static_cast<size_t>(lump.length) / sizeof(T), limit);
    out.resize(count);
    file.clear();
    file.seekg(lump.offset, std::ios::beg);
    file.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(count * sizeof(T)));
    if (!file) {
        out.clear();
    }
    return out;
}

bool parse_bsp(const std::filesystem::path& path, std::vector<Segment>& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    char ident[4]{};
    int version = 0;
    file.read(ident, 4);
    file.read(reinterpret_cast<char*>(&version), 4);
    if (std::memcmp(ident, "VBSP", 4) != 0 || version != 20) {
        return false;
    }
    // Source BSP v20 lump directory entries are 16 bytes: fileofs, filelen,
    // version, fourCC.
    BspLump lumps[64]{};
    for (int i = 0; i < 64; ++i) {
        file.read(reinterpret_cast<char*>(&lumps[i].offset), 4);
        file.read(reinterpret_cast<char*>(&lumps[i].length), 4);
        file.seekg(8, std::ios::cur);
    }
    if (!file) {
        return false;
    }

    const std::vector<BspVertex> vertices = read_lump<BspVertex>(file, lumps[3], 400000);
    const std::vector<BspEdge> edges = read_lump<BspEdge>(file, lumps[12], 800000);
    const std::vector<int> surfedges = read_lump<int>(file, lumps[13], 1200000);
    const std::vector<BspFace> faces = read_lump<BspFace>(file, lumps[7], 200000);
    const std::vector<BspPlane> planes = read_lump<BspPlane>(file, lumps[1], 200000);
    if (vertices.empty() || edges.empty() || surfedges.empty() || faces.empty() || planes.empty()) {
        return false;
    }

    out.clear();
    out.reserve(16384);
    auto add_segment = [&](const BspVertex& a, const BspVertex& b) {
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float dz = b.z - a.z;
        const float len2 = dx * dx + dy * dy + dz * dz;
        if (len2 < 4.f || len2 > 2500.f * 2500.f) {
            return;
        }
        if (std::fabs(dz) > 300.f && dx * dx + dy * dy < 1.f) {
            return;
        }
        Segment s;
        s.x1 = a.x; s.y1 = a.y; s.z1 = a.z;
        s.x2 = b.x; s.y2 = b.y; s.z2 = b.z;
        out.push_back(s);
    };

    for (const BspFace& face : faces) {
        if (out.size() >= 40000) {
            break;
        }
        if (face.numedges < 3 || face.firstedge < 0) {
            continue;
        }
        if (face.planenum >= planes.size()) {
            continue;
        }
        const BspPlane& plane = planes[face.planenum];
        // Keep mostly vertical surfaces (walls) for clean top-down outlines.
        if (std::fabs(plane.nz) > 0.72f) {
            continue;
        }
        BspVertex first{};
        BspVertex previous{};
        bool have_first = false;
        bool have_previous = false;
        for (int i = 0; i < face.numedges; ++i) {
            const int se_index = face.firstedge + i;
            if (se_index < 0 || se_index >= static_cast<int>(surfedges.size())) {
                break;
            }
            const int se = surfedges[se_index];
            const int edge_index = se >= 0 ? se : -se;
            if (edge_index < 0 || edge_index >= static_cast<int>(edges.size())) {
                break;
            }
            const unsigned short vertex_index = se >= 0 ? edges[edge_index].a : edges[edge_index].b;
            if (vertex_index >= vertices.size()) {
                break;
            }
            const BspVertex& v = vertices[vertex_index];
            if (!have_first) {
                first = v;
                have_first = true;
            }
            if (have_previous) {
                add_segment(previous, v);
            }
            previous = v;
            have_previous = true;
        }
        if (have_first && have_previous) {
            add_segment(previous, first);
        }
    }
    return !out.empty();
}

struct MinimapImpl {
    std::mutex segment_mutex;
    std::vector<Segment> segments;
    std::string loaded_map;
    std::string loaded_map_file;

    std::mutex state_mutex;
    bool local_valid = false;
    sdk::Vector local_origin{};
    float local_yaw = 0.f;

    std::mutex dot_mutex;
    std::vector<Dot> dots;
    unsigned long long dots_at = 0;
    std::vector<Candidate> candidates;
    unsigned long long candidates_at = 0;

    void load_map(const std::string& map) {
        if (map.empty() || map == loaded_map) {
            return;
        }
        loaded_map = map;
        const std::filesystem::path path = find_map_file(map);
        if (path.empty()) {
            log::warn("minimap: map file for '{}' not found", map);
            std::lock_guard<std::mutex> lock(segment_mutex);
            segments.clear();
            loaded_map_file.clear();
            return;
        }
        std::vector<Segment> parsed;
        const bool ok = parse_bsp(path, parsed);
        {
            std::lock_guard<std::mutex> lock(segment_mutex);
            segments = std::move(parsed);
            loaded_map_file = path.string();
        }
        log::info("minimap: {} geometry segments from {}", segments.size(), path.string());
        (void)ok;
    }

    void refresh_candidates(sdk::ClientEntityList& list, unsigned long long now) {
        if (now - candidates_at < 250) {
            return;
        }
        candidates_at = now;
        candidates.clear();
        const int highest = list.highest_entity_index();
        const int limit = std::min(highest, sdk::kMaxEntityIndex);
        for (int i = 1; i <= limit; ++i) {
            const char* raw = list.network_class_name(i);
            if (raw == nullptr) {
                continue;
            }
            const std::string cls = lowercase(raw);
            int kind = -1;
            if (is_player_class(cls)) {
                kind = 0;
            } else if (cls.find("npc") != std::string::npos || cls.find("nextbot") != std::string::npos) {
                kind = 1;
            } else if (is_minimap_prop_class(cls)) {
                kind = 2;
            }
            if (kind < 0) {
                continue;
            }
            candidates.push_back({ i, kind });
        }
    }

    void update_dots(sdk::ClientEntityList& list, void* local_player, unsigned long long now) {
        if (now - dots_at < 50) {
            return;
        }
        dots_at = now;
        std::vector<Dot> fresh;
        fresh.reserve(128);
        for (const Candidate& c : candidates) {
            if (fresh.size() >= 300) {
                break;
            }
            void* ptr = list.get_client_entity(c.index);
            if (ptr == nullptr || ptr == local_player) {
                continue;
            }
            const sdk::Entity entity(ptr);
            if (c.kind == 0 && (entity.health() <= 0 || entity.life_state() != 0)) {
                continue;
            }
            if (c.kind == 2) {
                const int owner = entity.owner_handle();
                if (owner != 0 && owner != -1) {
                    continue;
                }
            }
            const sdk::Vector origin = entity.render_origin();
            if (!std::isfinite(origin.x) || !std::isfinite(origin.y) || !std::isfinite(origin.z) ||
                origin.length_sqr() < 0.01f) {
                continue;
            }
            fresh.push_back({ origin.x, origin.y, origin.z, c.kind });
        }
        std::lock_guard<std::mutex> lock(dot_mutex);
        dots = std::move(fresh);
    }

    void on_create_move(void* local_player, sdk::CUserCmd* cmd) {
        const visuals_page::state& v = gui::features().visuals;
        if (!v.minimap || local_player == nullptr) {
            return;
        }
        const sdk::Entity local(local_player);
        const sdk::Vector origin = local.render_origin();
        const bool ok = std::isfinite(origin.x) && std::isfinite(origin.y);
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            local_valid = ok;
            local_origin = origin;
            local_yaw = cmd != nullptr ? cmd->viewangles.yaw : 0.f;
        }
        if (!ok) {
            return;
        }
        load_map(sdk::engine_level_name());

        sdk::ClientEntityList list(sdk::Context::instance().interfaces().entity_list);
        if (!list.valid()) {
            return;
        }
        const unsigned long long now = GetTickCount64();
        refresh_candidates(list, now);
        update_dots(list, local_player, now);
    }

    static ImVec2 map_point(const sdk::Vector& local_origin, float local_yaw, bool rotate,
                            float scale, const ImVec2& center, float wx, float wy) {
        const float rx = wx - local_origin.x;
        const float ry = wy - local_origin.y;
        if (!rotate) {
            return ImVec2(center.x + rx * scale, center.y - ry * scale);
        }
        const float yaw = local_yaw * kPi / 180.f;
        const float cy = std::cos(yaw);
        const float sy = std::sin(yaw);
        const float forward = rx * cy + ry * sy;
        const float right = rx * sy - ry * cy;
        return ImVec2(center.x + right * scale, center.y - forward * scale);
    }

    void render() {
        const visuals_page::state& v = gui::features().visuals;
        if (!v.minimap) {
            return;
        }
        sdk::Vector origin{};
        float yaw = 0.f;
        bool valid = false;
        {
            std::lock_guard<std::mutex> lock(state_mutex);
            valid = local_valid;
            origin = local_origin;
            yaw = local_yaw;
        }
        if (!valid) {
            return;
        }
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        if (dl == nullptr) {
            return;
        }
        const float size = std::clamp(v.minimap_size, 120.f, 280.f);
        const float range = std::clamp(v.minimap_range, 800.f, 5000.f);
        const ImVec2 min(14.f, 54.f);
        const ImVec2 max(min.x + size, min.y + size);
        const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        const float scale = (size * 0.5f - 4.f) / range;

        dl->AddRectFilled(min, max, IM_COL32(12, 14, 18, 190), 8.f);
        dl->PushClipRect(min, max, true);

        if (v.minimap_geometry) {
            std::lock_guard<std::mutex> lock(segment_mutex);
            const float margin2 = range * range * 2.25f;
            for (const Segment& s : segments) {
                const float cx = (s.x1 + s.x2) * 0.5f - origin.x;
                const float cy = (s.y1 + s.y2) * 0.5f - origin.y;
                if (cx * cx + cy * cy > margin2) {
                    continue;
                }
                const ImVec2 a = map_point(origin, yaw, v.minimap_rotate, scale, center, s.x1, s.y1);
                const ImVec2 b = map_point(origin, yaw, v.minimap_rotate, scale, center, s.x2, s.y2);
                dl->AddLine(a, b, IM_COL32(255, 255, 255, 36), 1.f);
            }
        }

        if (v.minimap_entities) {
            std::vector<Dot> copy;
            {
                std::lock_guard<std::mutex> lock(dot_mutex);
                copy = dots;
            }
            for (const Dot& d : copy) {
                const float dx = d.x - origin.x;
                const float dy = d.y - origin.y;
                if (dx * dx + dy * dy > range * range) {
                    continue;
                }
                const ImVec2 p = map_point(origin, yaw, v.minimap_rotate, scale, center, d.x, d.y);
                ImU32 color = IM_COL32(200, 205, 215, 200);
                float radius = 2.2f;
                if (d.kind == 0) {
                    color = IM_COL32(255, 90, 90, 240);
                    radius = 3.2f;
                } else if (d.kind == 1) {
                    color = IM_COL32(255, 170, 70, 230);
                    radius = 2.8f;
                }
                dl->AddCircleFilled(p, radius + 1.2f, IM_COL32(0, 0, 0, 150), 10);
                dl->AddCircleFilled(p, radius, color, 10);
            }
        }

        // Player arrow.
        {
            const float r = yaw * kPi / 180.f;
            const float fx = std::cos(r);
            const float fy = std::sin(r);
            const float rx = std::sin(r);
            const float ry = -std::cos(r);
            auto to_screen = [&](float vx, float vy) {
                if (!v.minimap_rotate) {
                    return ImVec2(center.x + vx * 7.f, center.y - vy * 7.f);
                }
                const float f = vx * fx + vy * fy;
                const float right = vx * rx + vy * ry;
                return ImVec2(center.x + right * 7.f, center.y - f * 7.f);
            };
            const ImVec2 tip = to_screen(fx, fy);
            const ImVec2 left = to_screen(-fx * 0.6f + rx * 0.6f, -fy * 0.6f + ry * 0.6f);
            const ImVec2 right = to_screen(-fx * 0.6f - rx * 0.6f, -fy * 0.6f - ry * 0.6f);
            dl->AddTriangleFilled(tip, left, right, colors::accent());
        }

        dl->PopClipRect();
        dl->AddRect(min, max, colors::with_alpha(colors::accent(), 0.45f), 8.f, 0, 1.2f);

        if (ImFont* font = fonts::caption())
        {
            char label[64];
            std::snprintf(label, sizeof(label), "%.0f m", range * 0.0254f);
            const ImVec2 ts = draw::measure(font, label);
            dl->AddText(font, font->LegacySize, ImVec2(max.x - ts.x - 6.f, max.y - ts.y - 4.f),
                        colors::rgb(0xFFFFFF, 0.45f), label);
        }
    }

    void shutdown() {
        std::lock_guard<std::mutex> lock(segment_mutex);
        segments.clear();
        loaded_map.clear();
        loaded_map_file.clear();
    }
};

MinimapImpl& minimap_impl() {
    static MinimapImpl impl;
    return impl;
}

} // namespace

Minimap& Minimap::instance() {
    static Minimap minimap;
    return minimap;
}

void Minimap::on_create_move(void* local_player, sdk::CUserCmd* cmd) {
    minimap_impl().on_create_move(local_player, cmd);
}

void Minimap::render() {
    minimap_impl().render();
}

void Minimap::shutdown() {
    minimap_impl().shutdown();
}

} // namespace sinewave::features
