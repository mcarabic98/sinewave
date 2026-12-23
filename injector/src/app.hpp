#pragma once

#include <windows.h>

#include <string>
#include <vector>

struct IDirect3DDevice9;

namespace injector::app {

// Client-area geometry shared by the window procedure and the renderer.
// The panel fills the whole window, so there is no background margin around it.
inline constexpr int kClientWidth = 640;
inline constexpr int kClientHeight = 546;
inline constexpr float kPanelWidth = 640.f;
inline constexpr float kPanelHeight = 546.f;

void initialize(HWND window, IDirect3DDevice9* device);
void shutdown();
void on_device_lost();
void on_device_reset();

// Runs before a new ImGui frame: process polling, hashing and pending actions.
void update();
void render();

// Called from the window procedure.
bool is_header_drag_point(int client_x, int client_y);
void on_drop_files(const std::vector<std::wstring>& paths);

} // namespace injector::app
