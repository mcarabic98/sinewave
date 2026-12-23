#include "sdk/cvar.hpp"

#include "sdk/context.hpp"
#include "sdk/vcall.hpp"

#include <cstdlib>
#include <cstring>

namespace sinewave::sdk {
namespace {

void* cvar_interface() {
    return Context::instance().interfaces().cvar;
}

// Minimal source-engine ConVar layout for GMod64 (see RijiN interface_cvar.h).
// ICvar::FindVar is vtable slot 13. ConVar::SetValue(const char*) is slot 10.
struct ConVarLayout {
    void* rtti;
    void* next;
    bool registered;
    char pad0[7];
    const char* name;
    const char* help_string;
    int flags;
    char pad1[12];
    void* parent;
    char* default_value;
    char* str;
    unsigned int str_len;
    char pad2[8];
};

void* find_var(const char* name) {
    void* cvar = cvar_interface();
    if (cvar == nullptr || name == nullptr) {
        return nullptr;
    }
    using FindVarFn = void*(__fastcall*)(void*, const char*);
    return vcall<FindVarFn>(cvar, 13, name);
}

} // namespace

bool cvar_get_string(const char* name, std::string& out) {
    void* var = find_var(name);
    if (var == nullptr) {
        return false;
    }
    const auto* layout = static_cast<const ConVarLayout*>(var);
    if (layout->str == nullptr) {
        return false;
    }
    out = layout->str;
    return true;
}

float cvar_get_float(const char* name, float fallback) {
    std::string text;
    if (!cvar_get_string(name, text) || text.empty()) {
        return fallback;
    }
    char* end = nullptr;
    const float value = std::strtof(text.c_str(), &end);
    return end != text.c_str() ? value : fallback;
}

bool cvar_set_string(const char* name, const char* value) {
    void* var = find_var(name);
    if (var == nullptr || value == nullptr) {
        return false;
    }
    using SetValueFn = void(__fastcall*)(void*, const char*);
    vcall<SetValueFn>(var, 10, value);
    return true;
}

} // namespace sinewave::sdk
