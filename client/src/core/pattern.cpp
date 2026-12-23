#include "core/pattern.hpp"

#include <windows.h>

#include "core/log.hpp"
#include "core/module.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <unordered_map>

namespace sinewave::core {
namespace {

int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string lower_ascii(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

// Copies the readable committed pages of a module into a flat image buffer.
// Unreadable holes stay zero so signatures can still be matched contiguously.
std::vector<uint8_t> read_module_image(const ModuleInfo& module) {
    std::vector<uint8_t> image(module.size, 0);
    if (module.size == 0) {
        return image;
    }

    uintptr_t cursor = module.base;
    const uintptr_t end = module.base + module.size;
    while (cursor < end) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<const void*>(cursor), &mbi, sizeof(mbi)) == 0) {
            break;
        }
        const uintptr_t region_begin = std::max<uintptr_t>(cursor, reinterpret_cast<uintptr_t>(mbi.BaseAddress));
        const uintptr_t region_end = std::min<uintptr_t>(
            end, reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize);
        if (region_end <= region_begin) {
            break;
        }

        constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                    PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                                    PAGE_EXECUTE_WRITECOPY;
        if (mbi.State == MEM_COMMIT && (mbi.Protect & kReadable) != 0 &&
            (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0) {
            const size_t offset = static_cast<size_t>(region_begin - module.base);
            const size_t length = static_cast<size_t>(region_end - region_begin);
            std::memcpy(image.data() + offset, reinterpret_cast<const void*>(region_begin), length);
        }
        cursor = region_end;
    }
    return image;
}

uintptr_t read_pointer(uintptr_t address) {
    if (!is_readable_memory(address, sizeof(uintptr_t))) {
        return 0;
    }
    uintptr_t value = 0;
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return value;
}

} // namespace

std::optional<Pattern> Pattern::parse(std::string_view text) {
    Pattern pattern;

    size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) {
            ++pos;
        }
        if (pos >= text.size()) {
            break;
        }
        size_t end = pos;
        while (end < text.size() && !std::isspace(static_cast<unsigned char>(text[end]))) {
            ++end;
        }
        const std::string_view token = text.substr(pos, end - pos);
        pos = end;

        if (token == "?" || token == "??") {
            pattern.bytes_.push_back(0);
            pattern.mask_.push_back(0);
            continue;
        }
        if (token.size() != 2) {
            return std::nullopt;
        }
        const int high = hex_value(token[0]);
        const int low = hex_value(token[1]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        pattern.bytes_.push_back(static_cast<uint8_t>((high << 4) | low));
        pattern.mask_.push_back(1);
    }

    if (pattern.bytes_.empty()) {
        return std::nullopt;
    }

    for (size_t i = 0; i < pattern.mask_.size(); ++i) {
        if (pattern.mask_[i] != 0) {
            pattern.anchor_index_ = i;
            pattern.anchor_byte_ = pattern.bytes_[i];
            pattern.has_anchor_ = true;
            break;
        }
    }
    return pattern;
}

bool Pattern::matches(const uint8_t* data) const {
    if (data == nullptr || bytes_.empty()) {
        return false;
    }
    for (size_t i = 0; i < bytes_.size(); ++i) {
        if (mask_[i] != 0 && data[i] != bytes_[i]) {
            return false;
        }
    }
    return true;
}

void Pattern::find_all(const uint8_t* data, size_t size, std::vector<size_t>& out) const {
    out.clear();
    if (data == nullptr || !has_anchor_ || size < bytes_.size()) {
        return;
    }

    const size_t last_start = size - bytes_.size();
    size_t search_pos = 0;
    while (search_pos <= last_start) {
        const void* found = std::memchr(data + search_pos + anchor_index_, anchor_byte_,
                                        last_start - search_pos + 1);
        if (found == nullptr) {
            break;
        }
        const size_t anchor_pos = static_cast<const uint8_t*>(found) - data;
        if (anchor_pos < anchor_index_) {
            search_pos = anchor_pos + 1;
            continue;
        }
        const size_t candidate = anchor_pos - anchor_index_;
        if (candidate <= last_start && matches(data + candidate)) {
            out.push_back(candidate);
        }
        search_pos = candidate + 1;
    }
}

uintptr_t resolve_rip(uintptr_t instruction, uint8_t disp_offset, uint8_t instr_len) {
    int32_t displacement = 0;
    std::memcpy(&displacement, reinterpret_cast<const void*>(instruction + disp_offset),
                sizeof(displacement));
    return instruction + instr_len + static_cast<intptr_t>(displacement);
}

bool PatternStore::resolve_all() {
    results_.clear();
    results_.reserve(patterns::kCatalogSize);

    std::unordered_map<std::string, std::vector<uint8_t>> images;
    size_t resolved_total = 0;

    for (const patterns::Definition& def : patterns::kCatalog) {
        ResolvedPattern entry;
        entry.definition = &def;
        results_.push_back(std::move(entry));
        ResolvedPattern& result = results_.back();

        const auto parsed = Pattern::parse(def.signature);
        if (!parsed.has_value()) {
            result.error = "invalid signature text";
            log::error("pattern '{}': {}", def.name, result.error);
            continue;
        }

        const auto module = find_module(def.module);
        if (!module.has_value()) {
            result.error = "module not loaded: " + std::string(def.module);
            log::error("pattern '{}': {}", def.name, result.error);
            continue;
        }

        const std::string key = lower_ascii(def.module);
        auto image_it = images.find(key);
        if (image_it == images.end()) {
            image_it = images.emplace(key, read_module_image(*module)).first;
        }
        const std::vector<uint8_t>& image = image_it->second;

        std::vector<size_t> matches;
        parsed->find_all(image.data(), image.size(), matches);
        result.match_count = static_cast<int>(matches.size());

        if (matches.size() != 1) {
            result.error = matches.empty() ? "no match" : "ambiguous match (" +
                std::to_string(matches.size()) + " hits)";
            log::error("pattern '{}' in {}: {}", def.name, def.module, result.error);
            continue;
        }

        const size_t offset = matches.front();
        result.match = module->base + offset;
        result.match_rva = static_cast<uint32_t>(offset);

        if (def.has_target) {
            result.target = resolve_rip(result.match, def.rip_disp_offset, def.rip_instr_len);
            result.target_rva = static_cast<uint32_t>(result.target - module->base);
            if (def.expected_target_rva != 0 && result.target_rva != def.expected_target_rva) {
                log::warn("pattern '{}': target RVA 0x{:x} differs from catalog build reference 0x{:x}",
                          def.name, result.target_rva, def.expected_target_rva);
            }
        }
        if (def.expected_match_rva != 0 && result.match_rva != def.expected_match_rva) {
            log::warn("pattern '{}': match RVA 0x{:x} differs from catalog build reference 0x{:x}",
                      def.name, result.match_rva, def.expected_match_rva);
        }

        switch (def.kind) {
        case patterns::Kind::Entry:
            result.address = result.match;
            break;
        case patterns::Kind::Object:
        case patterns::Kind::Variable:
        case patterns::Kind::VTable:
            result.address = result.target;
            break;
        case patterns::Kind::Slot:
            result.address = read_pointer(result.target);
            if (result.address == 0) {
                log::warn("pattern '{}': slot at 0x{:x} is currently null", def.name, result.target);
            }
            break;
        }

        result.resolved = true;
        ++resolved_total;

        log::info("pattern {:32} {:14} match=0x{:x} target=0x{:x} -> 0x{:x}",
                  def.name, def.module, result.match_rva, result.target_rva, result.address);
    }

    log::info("patterns resolved: {}/{}", resolved_total, results_.size());
    return resolved_total == results_.size();
}

const ResolvedPattern* PatternStore::find(std::string_view name) const {
    for (const ResolvedPattern& result : results_) {
        if (result.definition != nullptr && result.definition->name == name) {
            return &result;
        }
    }
    return nullptr;
}

uintptr_t PatternStore::address(std::string_view name) const {
    const ResolvedPattern* result = find(name);
    return (result != nullptr && result->resolved) ? result->address : 0;
}

bool PatternStore::refresh_slot(std::string_view name) {
    for (ResolvedPattern& result : results_) {
        if (result.definition == nullptr || result.definition->name != name) {
            continue;
        }
        if (!result.resolved || result.definition->kind != patterns::Kind::Slot || result.target == 0) {
            return false;
        }
        const uintptr_t value = read_pointer(result.target);
        if (value == 0) {
            return false;
        }
        result.address = value;
        return true;
    }
    return false;
}

size_t PatternStore::resolved_count() const {
    return static_cast<size_t>(std::count_if(results_.begin(), results_.end(),
                                             [](const ResolvedPattern& r) { return r.resolved; }));
}

} // namespace sinewave::core
