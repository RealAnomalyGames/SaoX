#include "sao/Window.hpp"

#include <windows.h>

namespace Sao {

LRESULT CALLBACK Window::windowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    Window* window = reinterpret_cast<Window*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA)
    );

    switch (message) {
        case WM_NCCREATE: {
            auto* createStruct =
                reinterpret_cast<CREATESTRUCTW*>(lParam);

            SetWindowLongPtrW(
                hwnd,
                GWLP_USERDATA,
                reinterpret_cast<LONG_PTR>(
                    createStruct->lpCreateParams
                )
            );

            return TRUE;
        }

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(hwnd, &paint);

            RECT client{};
            GetClientRect(hwnd, &client);

            FillRect(
                dc,
                &client,
                reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1)
            );

            if (window && !window->gameMessage.empty()) {
                RECT messageRect = client;
                messageRect.bottom = 32;

                HBRUSH white = CreateSolidBrush(
                    RGB(255, 255, 255)
                );

                FillRect(dc, &messageRect, white);
                DeleteObject(white);

                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, RGB(0, 0, 0));

                messageRect.left = 10;
                messageRect.top = 5;
                messageRect.right -= 10;

                DrawTextA(
                    dc,
                    window->gameMessage.c_str(),
                    -1,
                    &messageRect,
                    DT_LEFT | DT_TOP | DT_SINGLELINE |
                    DT_END_ELLIPSIS
                );
            }

            EndPaint(hwnd, &paint);
            return 0;
        }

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

    if (!RegisterClassW(&windowClass) &&
        GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    int style = fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW;

    RECT rect{0, 0, width, height};

    if (!fullscreen) {
        AdjustWindowRect(&rect, style, FALSE);
    }

    int actualWidth = rect.right - rect.left;
    int actualHeight = rect.bottom - rect.top;

    int x = fullscreen ? 0 : CW_USEDEFAULT;
    int y = fullscreen ? 0 : CW_USEDEFAULT;

    if (fullscreen) {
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
        this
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
            windowHandle = nullptr;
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
    if (windowHandle && IsWindow(windowHandle)) {
        DestroyWindow(windowHandle);
    }

    windowHandle = nullptr;
    open = false;
}

HWND Window::handle() const {
    return windowHandle;
}

void Window::setMessage(const std::string& message) {
    gameMessage = message;

    if (windowHandle) {
        InvalidateRect(windowHandle, nullptr, TRUE);
    }
}

void Window::clearMessage() {
    gameMessage.clear();

    if (windowHandle) {
        InvalidateRect(windowHandle, nullptr, TRUE);
    }
}

}
