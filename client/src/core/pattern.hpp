#pragma once

#include "core/patterns_catalog.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sinewave::core {

// IDA-style byte signature with '?' / '??' wildcards.
class Pattern {
public:
    static std::optional<Pattern> parse(std::string_view text);

    bool empty() const { return bytes_.empty(); }
    size_t size() const { return bytes_.size(); }
    bool matches(const uint8_t* data) const;
    void find_all(const uint8_t* data, size_t size, std::vector<size_t>& out) const;

private:
    std::vector<uint8_t> bytes_;
    std::vector<uint8_t> mask_;
    size_t anchor_index_ = 0;
    uint8_t anchor_byte_ = 0;
    bool has_anchor_ = false;
};

// Resolves a rip-relative disp32 inside the instruction at `instruction`.
uintptr_t resolve_rip(uintptr_t instruction, uint8_t disp_offset, uint8_t instr_len = 7);

struct ResolvedPattern {
    const patterns::Definition* definition = nullptr;
    bool resolved = false;
    int match_count = 0;

    uintptr_t match = 0;   // VA of the first byte of the matched signature
    uintptr_t target = 0;  // VA of the rip-relative target, when the pattern has one
    uintptr_t address = 0; // final resolved address according to Kind

    uint32_t match_rva = 0;
    uint32_t target_rva = 0;
    std::string error;
};

// Scans every definition in the catalog against the loaded modules and keeps
// the result for the SDK layer and the diagnostics menu.
class PatternStore {
public:
    bool resolve_all();

    const std::vector<ResolvedPattern>& results() const { return results_; }
    const ResolvedPattern* find(std::string_view name) const;
    uintptr_t address(std::string_view name) const;
    // Re-dereferences a Slot pattern whose target became valid after startup
    // (for example ClientMode_global while the game is still in the menu).
    bool refresh_slot(std::string_view name);

    template <typename T>
    T* as(std::string_view name) const {
        return reinterpret_cast<T*>(address(name));
    }

    size_t resolved_count() const;
    size_t total_count() const { return results_.size(); }

private:
    std::vector<ResolvedPattern> results_;
};

} // namespace sinewave::core
