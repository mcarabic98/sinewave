#include "app.hpp"

#include "core/log.hpp"

#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"

#include <d3d9.h>
#include <shellapi.h>
#include <windows.h>
#include <windowsx.h>

#include <string>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

namespace {

constexpr int kIconResource = 101;

IDirect3DDevice9* g_device = nullptr;
D3DPRESENT_PARAMETERS g_present{};
bool g_imgui_initialized = false;

void handle_drop(HDROP drop) {
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    std::vector<std::wstring> paths;
    for (UINT i = 0; i < count && i < 16; ++i) {
        const UINT length = DragQueryFileW(drop, i, nullptr, 0);
        if (length == 0) {
            continue;
        }
        std::wstring path(static_cast<size_t>(length) + 1, L'\0');
        const UINT copied = DragQueryFileW(drop, i, path.data(), length + 1);
        if (copied > 0) {
            path.resize(copied);
            paths.push_back(std::move(path));
        }
    }
    DragFinish(drop);
    if (!paths.empty()) {
        injector::app::on_drop_files(paths);
    }
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
    case WM_NCHITTEST: {
        POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        ScreenToClient(hwnd, &point);
        if (injector::app::is_header_drag_point(point.x, point.y)) {
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_DROPFILES:
        handle_drop(reinterpret_cast<HDROP>(wparam));
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
        return TRUE;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

bool create_window(HINSTANCE instance, HWND& window) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &wnd_proc;
    wc.hInstance = instance;
    wc.hIcon = static_cast<HICON>(
        LoadImageW(instance, MAKEINTRESOURCEW(kIconResource), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));
    wc.hIconSm = static_cast<HICON>(
        LoadImageW(instance, MAKEINTRESOURCEW(kIconResource), IMAGE_ICON, 16, 16, 0));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SinewaveInjectorWindow";

    if (RegisterClassExW(&wc) == 0) {
        return false;
    }

    const DWORD style = WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU;
    const DWORD extended_style = WS_EX_APPWINDOW;
    RECT rect{0, 0, injector::app::kClientWidth, injector::app::kClientHeight};
    AdjustWindowRectEx(&rect, style, FALSE, extended_style);

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int x = work.left + ((work.right - work.left) - width) / 2;
    const int y = work.top + ((work.bottom - work.top) - height) / 2;

    window = CreateWindowExW(extended_style, wc.lpszClassName, L"Sinewave Injector", style, x, y,
                             width, height, nullptr, nullptr, instance, nullptr);
    if (window != nullptr) {
        RECT client{};
        if (GetClientRect(window, &client)) {
            // Match the panel's 12px corner radius so no background margin shows.
            constexpr int kEllipseDiameter = 24;
            HRGN region = CreateRoundRectRgn(0, 0, client.right + 1, client.bottom + 1,
                                             kEllipseDiameter, kEllipseDiameter);
            if (region != nullptr && SetWindowRgn(window, region, TRUE) == 0) {
                DeleteObject(region);
            }
        }
    }
    return window != nullptr;
}

bool create_device(HWND window) {
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (d3d == nullptr) {
        return false;
    }

    RECT client{};
    GetClientRect(window, &client);
    g_present = {};
    g_present.Windowed = TRUE;
    g_present.SwapEffect = D3DSWAPEFFECT_DISCARD;
    g_present.BackBufferFormat = D3DFMT_UNKNOWN;
    g_present.BackBufferWidth = static_cast<UINT>(client.right - client.left);
    g_present.BackBufferHeight = static_cast<UINT>(client.bottom - client.top);
    g_present.BackBufferCount = 1;
    g_present.hDeviceWindow = window;
    g_present.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    g_present.MultiSampleType = D3DMULTISAMPLE_NONE;

    HRESULT result = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                       D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE,
                                       &g_present, &g_device);
    if (FAILED(result)) {
        result = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                   D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE,
                                   &g_present, &g_device);
    }
    d3d->Release();
    return SUCCEEDED(result) && g_device != nullptr;
}

void update_present_size(HWND window) {
    RECT client{};
    GetClientRect(window, &client);
    g_present.BackBufferWidth = static_cast<UINT>(client.right - client.left);
    g_present.BackBufferHeight = static_cast<UINT>(client.bottom - client.top);
}

void shutdown_graphics() {
    injector::app::shutdown();
    if (g_imgui_initialized) {
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_imgui_initialized = false;
    }
    if (g_device != nullptr) {
        g_device->Release();
        g_device = nullptr;
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    sinewave::log::initialize();
    sinewave::log::info("sinewave injector starting");

    HWND window = nullptr;
    if (!create_window(instance, window)) {
        sinewave::log::error("failed to create the injector window");
        sinewave::log::shutdown();
        MessageBoxW(nullptr, L"Failed to create the injector window.", L"Sinewave Injector",
                    MB_ICONERROR | MB_OK);
        return 1;
    }
    if (!create_device(window)) {
        sinewave::log::error("failed to create a Direct3D 9 device");
        DestroyWindow(window);
        sinewave::log::shutdown();
        MessageBoxW(nullptr, L"Failed to create a Direct3D 9 device.", L"Sinewave Injector",
                    MB_ICONERROR | MB_OK);
        return 1;
    }

    DragAcceptFiles(window, TRUE);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX9_Init(g_device);
    g_imgui_initialized = true;

    injector::app::initialize(window, g_device);

    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SetForegroundWindow(window);

    bool running = true;
    bool device_lost = false;

    while (running) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (!running) {
            break;
        }

        if (IsIconic(window)) {
            Sleep(16);
            continue;
        }

        if (device_lost) {
            Sleep(16);
            const HRESULT cooperative = g_device->TestCooperativeLevel();
            if (cooperative == D3DERR_DEVICENOTRESET) {
                injector::app::on_device_lost();
                ImGui_ImplDX9_InvalidateDeviceObjects();
                update_present_size(window);
                if (SUCCEEDED(g_device->Reset(&g_present))) {
                    ImGui_ImplDX9_CreateDeviceObjects();
                    injector::app::on_device_reset();
                    device_lost = false;
                }
            }
            continue;
        }

        injector::app::update();

        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        injector::app::render();
        ImGui::EndFrame();

        if (SUCCEEDED(g_device->BeginScene())) {
            g_device->SetRenderState(D3DRS_ZENABLE, FALSE);
            g_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            g_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            g_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            g_device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(9, 10, 13), 1.f, 0);
            ImGui::Render();
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            g_device->EndScene();
        }

        const HRESULT present = g_device->Present(nullptr, nullptr, nullptr, nullptr);
        if (present == D3DERR_DEVICELOST || present == D3DERR_DEVICENOTRESET) {
            device_lost = true;
        }
    }

    if (window != nullptr && IsWindow(window)) {
        DragAcceptFiles(window, FALSE);
    }
    shutdown_graphics();
    if (window != nullptr && IsWindow(window)) {
        DestroyWindow(window);
    }
    sinewave::log::info("sinewave injector stopped");
    sinewave::log::shutdown();
    return 0;
}
