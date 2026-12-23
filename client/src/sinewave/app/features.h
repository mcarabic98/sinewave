
// ================================================================================
// Package distributed via @imguisource_bot
// Channel ImGui Source: @ImGui_Source_FIXNEY
// Channel shit src 🧨: @il2cpp_src
// ================================================================================

#pragma once
#include "pages/aimbot_page.h"
#include "pages/esp_page.h"
#include "pages/misc_page.h"
#include "pages/movement_page.h"
#include "pages/visuals_page.h"

struct feature_values
{
    aimbot_page::state   aimbot;
    esp_page::state      esp;
    movement_page::state movement;
    visuals_page::state  visuals;
    misc_page::state     misc;
};
