
#include "sao/Window.hpp"

#include <windows.h>

namespace Sao {

LRESULT CALLBACK Window::windowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (message) {
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(
                hwnd,
                message,
                wParam,
                lParam
            );
    }
}

bool Window::create(
    const std::string& title,
    int width,
    int height,
    bool fullscreen
) {
    HINSTANCE instance = GetModuleHandleW(nullptr);

    const wchar_t* className = L"SaoXWindowClass";

    WNDCLASSW windowClass{};

    windowClass.lpfnWndProc = windowProcedure;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = className;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);

    RegisterClassW(&windowClass);

    int style = WS_OVERLAPPEDWINDOW;

    if (fullscreen) {
        style = WS_POPUP;
    }

    RECT rect{0, 0, width, height};

    if (!fullscreen) {
        AdjustWindowRect(&rect, style, FALSE);
    }

    int actualWidth = rect.right - rect.left;
    int actualHeight = rect.bottom - rect.top;

    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;

    if (fullscreen) {
        x = 0;
        y = 0;

        actualWidth = GetSystemMetrics(SM_CXSCREEN);
        actualHeight = GetSystemMetrics(SM_CYSCREEN);
    }

    std::wstring wideTitle(title.begin(), title.end());

    windowHandle = CreateWindowExW(
        0,
        className,
        wideTitle.c_str(),
        style,
        x,
        y,
        actualWidth,
        actualHeight,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!windowHandle) {
        return false;
    }

    fullscreenMode = fullscreen;

    ShowWindow(windowHandle, SW_SHOW);
    UpdateWindow(windowHandle);

    open = true;

    return true;
}

void Window::processMessages() {
    MSG message{};

    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            open = false;
            return;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

bool Window::isOpen() const {
    return open;
}

void Window::close() {
    if (windowHandle) {
        DestroyWindow(windowHandle);
        windowHandle = nullptr;
    }

    open = false;
}

HWND Window::handle() const {
    return windowHandle;
}

}
