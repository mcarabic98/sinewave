cmake_minimum_required(VERSION 3.21)

project(sinewave_client VERSION 0.1.0 LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "sinewave client targets Garry's Mod x64 and must be built for 64-bit.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Statically link the CRT so the injected DLL has no extra runtime dependency.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(SINEWAVE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(SINEWAVE_TP "${SINEWAVE_ROOT}/third_party")

set(SINEWAVE_SOURCES
    src/dllmain.cpp

    src/core/config.cpp
    src/core/hooks.cpp
    src/core/log.cpp
    src/core/module.cpp
    src/core/pattern.cpp

    src/sdk/context.cpp
    src/sdk/cvar.cpp
    src/sdk/engine.cpp
    src/sdk/entity.cpp
    src/sdk/gmod_lua.cpp
    src/sdk/netvars.cpp
    src/sdk/trace.cpp

    src/features/aimbot.cpp
    src/features/bhop.cpp
    src/features/camera.cpp
    src/features/chams.cpp
    src/features/esp.cpp
    src/features/feature.cpp
    src/features/hud.cpp
    src/features/minimap.cpp
    src/features/registry.cpp
    src/features/security.cpp
    src/features/strafe.cpp
    src/features/triggerbot.cpp
    src/features/xray.cpp

    src/hooks/game_hooks.cpp

    src/render/overlay.cpp

    # Sinewave menu framework (adapted to Direct3D 9)
    src/sinewave/app/arraylist.cpp
    src/sinewave/app/binds.cpp
    src/sinewave/app/config_service.cpp
    src/sinewave/app/gui.cpp
    src/sinewave/core/asset_path.cpp
    src/sinewave/core/blur_renderer.cpp
    src/sinewave/core/preview_capture.cpp
    src/sinewave/core/texture.cpp
    src/sinewave/helpers/bind_menu.cpp
    src/sinewave/helpers/color_picker.cpp
    src/sinewave/helpers/draw.cpp
    src/sinewave/helpers/dropdown.cpp
    src/sinewave/helpers/fonts.cpp
    src/sinewave/helpers/icons.cpp
    src/sinewave/helpers/logo.cpp
    src/sinewave/helpers/notice.cpp
    src/sinewave/helpers/popup.cpp
    src/sinewave/helpers/row_menu.cpp
    src/sinewave/helpers/stb_impl.cpp
    src/sinewave/helpers/tab_rail.cpp
    src/sinewave/helpers/text_field.cpp
    src/sinewave/helpers/tooltip.cpp
    src/sinewave/helpers/unfold.cpp
    src/sinewave/helpers/widgets.cpp
    src/sinewave/pages/aimbot_page.cpp
    src/sinewave/pages/configs_page.cpp
    src/sinewave/pages/esp_page.cpp
    src/sinewave/pages/misc_page.cpp
    src/sinewave/pages/movement_page.cpp
    src/sinewave/pages/settings_page.cpp
    src/sinewave/pages/visuals_page.cpp
    src/sinewave/data/fonts/onest_medium.cpp
    src/sinewave/data/fonts/onest_regular.cpp
    src/sinewave/data/fonts/onest_semibold.cpp
    src/sinewave/data/esp/default_photo.cpp
)

set(IMGUI_SOURCES
    ${SINEWAVE_TP}/imgui/imgui.cpp
    ${SINEWAVE_TP}/imgui/imgui_draw.cpp
    ${SINEWAVE_TP}/imgui/imgui_tables.cpp
    ${SINEWAVE_TP}/imgui/imgui_widgets.cpp
    ${SINEWAVE_TP}/imgui/backends/imgui_impl_win32.cpp
    ${SINEWAVE_TP}/imgui/backends/imgui_impl_dx9.cpp
)

set(MINHOOK_SOURCES
    ${SINEWAVE_TP}/minhook/src/buffer.c
    ${SINEWAVE_TP}/minhook/src/hook.c
    ${SINEWAVE_TP}/minhook/src/trampoline.c
    ${SINEWAVE_TP}/minhook/src/hde/hde64.c
)

add_library(sinewave SHARED
    ${SINEWAVE_SOURCES}
    ${IMGUI_SOURCES}
    ${MINHOOK_SOURCES}
)

target_include_directories(sinewave PRIVATE
    ${SINEWAVE_ROOT}/src
    ${SINEWAVE_ROOT}/src/sinewave
    ${SINEWAVE_TP}/minhook/include
    ${SINEWAVE_TP}/imgui
    ${SINEWAVE_TP}/imgui/backends
    ${SINEWAVE_TP}/json/include
    ${SINEWAVE_TP}/stb
)

target_compile_definitions(sinewave PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    UNICODE
    _UNICODE
    IMGUI_DEFINE_MATH_OPERATORS
    SINEWAVE_VERSION="${PROJECT_VERSION}"
)

if(MSVC)
    # Project sources use strict warnings; third-party sources are quiet.
    set_source_files_properties(${SINEWAVE_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/W4;/permissive-;/utf-8;/Zc:__cplusplus;/EHsc;/MP")
    set_source_files_properties(${IMGUI_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/w;/utf-8;/EHsc;/MP")
    set_source_files_properties(${MINHOOK_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/w;/utf-8;/MP")
endif()

target_link_libraries(sinewave PRIVATE
    d3d9
    user32
    gdi32
    dwmapi
    shell32
)

set_target_properties(sinewave PROPERTIES
    OUTPUT_NAME "sinewave"
    PREFIX ""
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/bin"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/lib"
    ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/lib"
    PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
