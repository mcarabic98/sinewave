#include "sdk/netvars.hpp"

#include "core/log.hpp"
#include "core/module.hpp"

#include <cctype>
#include <cstring>
#include <set>
#include <string>
#include <utility>

namespace sinewave::sdk {
namespace {

template <typename T>
T read_at(const void* base, size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const char*>(base) + offset, sizeof(T));
    return value;
}

std::string read_cstr(const char* text, size_t max_length = 128) {
    if (text == nullptr) {
        return {};
    }
    std::string result;
    result.reserve(32);
    for (size_t i = 0; i < max_length && text[i] != '\0'; ++i) {
        result.push_back(text[i]);
    }
    return result;
}

// Layouts verified against the live build:
//   ClientClass: next @ 0x20, recv_table @ 0x18
//   RecvTable:   props @ 0x00, n_props @ 0x08, net_table_name @ 0x18
//   RecvProp:    size 0x60, name @ 0x00, type @ 0x08, data_table @ 0x40, offset @ 0x48
constexpr size_t kClientClassNext = 0x20;
constexpr size_t kClientClassRecvTable = 0x18;
constexpr size_t kRecvTableProps = 0x00;
constexpr size_t kRecvTablePropCount = 0x08;
constexpr size_t kRecvTableName = 0x18;
constexpr size_t kRecvPropStride = 0x60;
constexpr size_t kRecvPropName = 0x00;
constexpr size_t kRecvPropType = 0x08;
constexpr size_t kRecvPropDataTable = 0x40;
constexpr size_t kRecvPropOffset = 0x48;
constexpr int kRecvTypeDataTable = 6;

using VisitedSet = std::set<std::pair<const void*, int>>;

} // namespace

NetvarManager& NetvarManager::instance() {
    static NetvarManager manager;
    return manager;
}

bool NetvarManager::initialize(void* chl_client) {
    offsets_.clear();
    qualified_.clear();

    if (chl_client == nullptr) {
        log::warn("netvars: CHLClient is not resolved");
        return false;
    }

    const void* vtable = read_at<const void*>(chl_client, 0);
    if (vtable == nullptr) {
        log::warn("netvars: cannot read CHLClient vtable");
        return false;
    }

    // CHLClient vtable slot 8 = GetAllClasses() (verified live: returns the
    // ClientClass list headed by CTEWorldDecal).
    const void* get_all_classes_ptr = read_at<const void*>(vtable, 8 * sizeof(void*));
    if (get_all_classes_ptr == nullptr) {
        log::warn("netvars: GetAllClasses slot is unavailable");
        return false;
    }
    using GetAllClassesFn = void* (__fastcall*)(void*);
    const auto get_all_classes = reinterpret_cast<GetAllClassesFn>(get_all_classes_ptr);

    void* client_class = get_all_classes(chl_client);
    if (client_class == nullptr) {
        log::warn("netvars: ClientClass list is empty");
        return false;
    }

    int class_count = 0;
    for (void* cls = client_class; cls != nullptr && class_count < 2048; ++class_count) {
        const void* recv_table = read_at<const void*>(cls, kClientClassRecvTable);
        if (recv_table != nullptr) {
            const char* table_name_ptr = read_at<const char*>(recv_table, kRecvTableName);
            parse_table(const_cast<void*>(recv_table), read_cstr(table_name_ptr), 0, 0);
        }
        cls = read_at<void*>(cls, kClientClassNext);
    }

    log::info("netvars: {} classes, {} properties", class_count, offsets_.size());
    const struct {
        const char* table;
        const char* name;
    } interesting[] = {
        {"DT_BasePlayer", "m_fFlags"},
        {"DT_BasePlayer", "m_hVehicle"},
        {"DT_BaseEntity", "m_vecOrigin"},
        {"DT_BaseEntity", "m_iHealth"},
    };
    for (const auto& entry : interesting) {
        const int value = offset(entry.table, entry.name);
        if (value >= 0) {
            log::info("netvar {}.{} = 0x{:x}", entry.table, entry.name, value);
        } else {
            log::warn("netvar {}.{} = not found", entry.table, entry.name);
        }
    }
    return !offsets_.empty();
}

void NetvarManager::shutdown() {
    offsets_.clear();
    qualified_.clear();
}

void NetvarManager::parse_table(void* recv_table, std::string_view table_name, int base_offset, int depth) {
    if (recv_table == nullptr || depth > 12) {
        return;
    }

    // The same RecvTable is reachable from many ClientClasses (via baseclass
    // links). With the same base offset its properties resolve identically.
    static VisitedSet visited;
    if (depth == 0) {
        visited.clear();
    }
    if (!visited.emplace(recv_table, base_offset).second) {
        return;
    }

    const void* props = read_at<const void*>(recv_table, kRecvTableProps);
    const int prop_count = read_at<int>(recv_table, kRecvTablePropCount);
    if (props == nullptr || prop_count <= 0 || prop_count > 4096) {
        return;
    }

    for (int index = 0; index < prop_count; ++index) {
        const void* prop = static_cast<const char*>(props) + static_cast<size_t>(index) * kRecvPropStride;
        const char* name_ptr = read_at<const char*>(prop, kRecvPropName);
        const int type = read_at<int>(prop, kRecvPropType);
        const int prop_offset = read_at<int>(prop, kRecvPropOffset);
        const std::string name = read_cstr(name_ptr);
        if (name.empty()) {
            continue;
        }

        if (type == kRecvTypeDataTable) {
            void* data_table = read_at<void*>(prop, kRecvPropDataTable);
            if (data_table == nullptr) {
                continue;
            }
            std::string sub_name = table_name.empty() ? name : std::string(table_name);
            const char* sub_name_ptr = read_at<const char*>(data_table, kRecvTableName);
            std::string parsed = read_cstr(sub_name_ptr);
            if (!parsed.empty()) {
                sub_name = std::move(parsed);
            }
            parse_table(data_table, sub_name, base_offset + prop_offset, depth + 1);
            continue;
        }

        const int total_offset = base_offset + prop_offset;
        if (total_offset <= 0) {
            continue;
        }
        if (!offsets_.contains(name)) {
            offsets_.emplace(name, total_offset);
        }
        if (!table_name.empty()) {
            const std::string qualified = std::string(table_name) + "." + name;
            if (!qualified_.contains(qualified)) {
                qualified_.emplace(qualified, total_offset);
            }
        }
    }
}

int NetvarManager::offset(std::string_view property) const {
    const auto it = offsets_.find(std::string(property));
    return it != offsets_.end() ? it->second : -1;
}

int NetvarManager::offset(std::string_view table, std::string_view property) const {
    const auto it = qualified_.find(std::string(table) + "." + std::string(property));
    if (it != qualified_.end()) {
        return it->second;
    }
    return -1;
}

} // namespace sinewave::sdk
