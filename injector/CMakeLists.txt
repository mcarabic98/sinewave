cmake_minimum_required(VERSION 3.21)

project(sinewave_injector VERSION 0.1.0 LANGUAGES C CXX RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "sinewave injector targets Garry's Mod x64 and must be built for 64-bit.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Statically link the CRT so the injector is a single portable executable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(INJECTOR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(CLIENT_ROOT "${INJECTOR_ROOT}/../client")
set(MENU_ROOT "${CLIENT_ROOT}/src/sinewave")
set(THIRD_PARTY "${CLIENT_ROOT}/third_party")

set(INJECTOR_SOURCES
    src/main.cpp
    src/app.cpp
    src/game.cpp
    src/log.cpp
)

# Reuse the Sinewave menu framework (theme, fonts, logo, drawing and widgets).
set(MENU_SOURCES
    ${MENU_ROOT}/core/asset_path.cpp
    ${MENU_ROOT}/core/blur_renderer.cpp
    ${MENU_ROOT}/core/texture.cpp
    ${MENU_ROOT}/helpers/bind_menu.cpp
    ${MENU_ROOT}/helpers/color_picker.cpp
    ${MENU_ROOT}/helpers/draw.cpp
    ${MENU_ROOT}/helpers/dropdown.cpp
    ${MENU_ROOT}/helpers/fonts.cpp
    ${MENU_ROOT}/helpers/icons.cpp
    ${MENU_ROOT}/helpers/logo.cpp
    ${MENU_ROOT}/helpers/notice.cpp
    ${MENU_ROOT}/helpers/popup.cpp
    ${MENU_ROOT}/helpers/row_menu.cpp
    ${MENU_ROOT}/helpers/stb_impl.cpp
    ${MENU_ROOT}/helpers/text_field.cpp
    ${MENU_ROOT}/helpers/tooltip.cpp
    ${MENU_ROOT}/helpers/unfold.cpp
    ${MENU_ROOT}/helpers/widgets.cpp
    ${MENU_ROOT}/data/fonts/onest_medium.cpp
    ${MENU_ROOT}/data/fonts/onest_regular.cpp
    ${MENU_ROOT}/data/fonts/onest_semibold.cpp
)

set(IMGUI_SOURCES
    ${THIRD_PARTY}/imgui/imgui.cpp
    ${THIRD_PARTY}/imgui/imgui_draw.cpp
    ${THIRD_PARTY}/imgui/imgui_tables.cpp
    ${THIRD_PARTY}/imgui/imgui_widgets.cpp
    ${THIRD_PARTY}/imgui/backends/imgui_impl_win32.cpp
    ${THIRD_PARTY}/imgui/backends/imgui_impl_dx9.cpp
)

add_executable(sinewave_injector WIN32
    ${INJECTOR_SOURCES}
    src/app.rc
    ${MENU_SOURCES}
    ${IMGUI_SOURCES}
)

target_include_directories(sinewave_injector PRIVATE
    ${INJECTOR_ROOT}/src
    ${CLIENT_ROOT}/src
    ${MENU_ROOT}
    ${THIRD_PARTY}/imgui
    ${THIRD_PARTY}/imgui/backends
    ${THIRD_PARTY}/stb
)

target_compile_definitions(sinewave_injector PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    UNICODE
    _UNICODE
    IMGUI_DEFINE_MATH_OPERATORS
    SINEWAVE_VERSION="${PROJECT_VERSION}"
)

if(MSVC)
    set_source_files_properties(${INJECTOR_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/W4;/permissive-;/utf-8;/Zc:__cplusplus;/EHsc;/MP")
    set_source_files_properties(${MENU_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/W4;/permissive-;/utf-8;/Zc:__cplusplus;/EHsc;/MP")
    set_source_files_properties(${IMGUI_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/w;/utf-8;/EHsc;/MP")
endif()

target_link_libraries(sinewave_injector PRIVATE
    d3d9
    user32
    gdi32
    shell32
    comdlg32
    bcrypt
    advapi32
)

set_target_properties(sinewave_injector PROPERTIES
    OUTPUT_NAME "sinewave_injector"
    PREFIX ""
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/bin"
    PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
