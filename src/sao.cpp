#include "sao.h"

#include <windows.h>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <thread>

namespace sao {

static const wchar_t* WINDOW_CLASS_NAME = L"SaoXGameWindow";

static std::wstring toWide(const std::string& text) {
    if (text.empty()) {
        return L"";
    }

    int size = MultiByteToWideChar(
        CP_UTF8, 0, text.c_str(), -1, nullptr, 0
    );

    if (size <= 0) {
        return L"";
    }

    std::wstring result(size, L'\0');

    MultiByteToWideChar(
        CP_UTF8, 0, text.c_str(), -1, &result[0], size
    );

    result.resize(size - 1);
    return result;
}

static LRESULT CALLBACK windowProcedure(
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
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

Game::Game(const std::string& name, int width, int height)
    : title(name),
      windowWidth(width),
      windowHeight(height) {

    if (title.empty()) {
        throw std::invalid_argument("Game title cannot be empty.");
    }

    if (windowWidth <= 0 || windowHeight <= 0) {
        throw std::invalid_argument(
            "Game window dimensions must be positive."
        );
    }
}

void Game::createWindow() {
    HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(WNDCLASSEXW);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = windowProcedure;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = WINDOW_CLASS_NAME;

    RegisterClassExW(&windowClass);

    RECT rectangle{
        0,
        0,
        windowWidth,
        windowHeight
    };

    AdjustWindowRect(
        &rectangle,
        WS_OVERLAPPEDWINDOW,
        FALSE
    );

    HWND hwnd = CreateWindowExW(
        0,
        WINDOW_CLASS_NAME,
        toWide(title).c_str(),
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rectangle.right - rectangle.left,
        rectangle.bottom - rectangle.top,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!hwnd) {
        throw std::runtime_error(
            "Failed to create the Sao-1X game window."
        );
    }

    windowHandle = hwnd;

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
}

void Game::processEvents() {
    MSG message{};

    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            running = false;
            return;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

void Game::update() {
    // M1 establishes the game-loop update stage.
    // Object and gameplay events are introduced in later milestones.
}

void Game::run() {
    if (running) {
        return;
    }

    if (framerate <= 0 || framerate > 1000) {
        throw std::invalid_argument(
            "Framerate must be between 1 and 1000."
        );
    }

    createWindow();
    running = true;

    using Clock = std::chrono::steady_clock;

    const auto frameDuration =
        std::chrono::duration<double>(1.0 / framerate);

    auto nextFrame = Clock::now();

    while (running) {
        processEvents();

        if (!running) {
            break;
        }

        update();

        nextFrame += std::chrono::duration_cast<Clock::duration>(
            frameDuration
        );

        const auto now = Clock::now();

        if (nextFrame > now) {
            std::this_thread::sleep_until(nextFrame);
        }
        else {
            nextFrame = now;
        }
    }

    windowHandle = nullptr;
}

void Game::exit() {
    if (!running) {
        return;
    }

    running = false;

    if (windowHandle) {
        PostMessageW(
            static_cast<HWND>(windowHandle),
            WM_CLOSE,
            0,
            0
        );
    }
}

}
