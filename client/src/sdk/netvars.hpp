#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

namespace sinewave::sdk {

// Reads the client's RecvTable/RecvProp hierarchy (CHLClient::GetAllClasses)
// and resolves netvar names to offsets relative to the entity base.
class NetvarManager {
public:
    static NetvarManager& instance();

    bool initialize(void* chl_client);
    void shutdown();

    // Offset by property name (e.g. "m_fFlags"); -1 when unknown.
    int offset(std::string_view property) const;

    // Offset qualified with its DT_* table name (e.g. "DT_BaseEntity", "m_fFlags").
    int offset(std::string_view table, std::string_view property) const;

    size_t count() const { return offsets_.size(); }

private:
    NetvarManager() = default;

    void parse_table(void* recv_table, std::string_view table_name, int base_offset, int depth);

    std::unordered_map<std::string, int> offsets_;
    std::unordered_map<std::string, int> qualified_;
};

} // namespace sinewave::sdk
