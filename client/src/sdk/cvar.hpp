#pragma once

#include <string>

namespace sinewave::sdk {

// Reads an ICvar ConVar string value. Returns false when the cvar is missing.
bool cvar_get_string(const char* name, std::string& out);
float cvar_get_float(const char* name, float fallback);
bool cvar_set_string(const char* name, const char* value);

} // namespace sinewave::sdk
