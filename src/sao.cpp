#include <sao.h>

#include <windows.h>

#include <chrono>
#include <thread>
#include <stdexcept>

namespace sao {

static const wchar_t* WINDOW_CLASS_NAME = L"Sao1XGameWindow";

static std::wstring toWide(const std::string& text) {
    if (text.empty()) {
        return L"";
    }

    int size = MultiByteToWideChar(
        CP_UTF8, 0,
        text.c_str(), -1,
        nullptr, 0
    );

    if (size <= 0) {
        return L"";
    }

    std::wstring result(size, L'\0');

    MultiByteToWideChar(
        CP_UTF8, 0,
        text.c_str(), -1,
        result.data(), size
    );

    result.pop_back();
    return result;
}

static LRESULT CALLBACK SaoWindowProc(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    Game* game = reinterpret_cast<Game*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA)
    );

    if (message == WM_NCCREATE) {
        auto* createInfo =
            reinterpret_cast<CREATESTRUCTW*>(lParam);

        game = static_cast<Game*>(createInfo->lpCreateParams);

        SetWindowLongPtrW(
            hwnd,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(game)
        );
    }

    switch (message) {
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        default:
            return DefWindowProcW(
                hwnd,
                message,
                wParam,
                lParam
            );
    }
}

Game::Game(
    const std::string& title,
    int width,
    int height
)
    : title_(title),
      width_(width),
      height_(height) {

    if (width <= 0 || height <= 0) {
        throw std::invalid_argument(
            "Sao-1X: Game dimensions must be positive."
        );
    }

    if (framerate <= 0) {
        framerate = 60;
    }
}

Game::~Game() {
    if (window_) {
        HWND hwnd = static_cast<HWND>(window_);

        if (IsWindow(hwnd)) {
            DestroyWindow(hwnd);
        }

        window_ = nullptr;
    }
}

bool Game::createWindow() {
    HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = SaoWindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(
        GetStockObject(BLACK_BRUSH)
    );
    wc.lpszClassName = WINDOW_CLASS_NAME;

    RegisterClassExW(&wc);

    RECT rect{
        0,
        0,
        width_,
        height_
    };

    AdjustWindowRect(
        &rect,
        WS_OVERLAPPEDWINDOW,
        FALSE
    );

    std::wstring wideTitle = toWide(title_);

    HWND hwnd = CreateWindowExW(
        0,
        WINDOW_CLASS_NAME,
        wideTitle.c_str(),
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr,
        nullptr,
        instance,
        this
    );

    if (!hwnd) {
        return false;
    }

    window_ = hwnd;

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    return true;
}

void Game::processEvents() {
    MSG message{};

    while (PeekMessageW(
        &message,
        nullptr,
        0,
        0,
        PM_REMOVE
    )) {
        if (message.message == WM_QUIT) {
            running_ = false;
            return;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

void Game::update() {
    // Sao-1X object and game events will be processed here.
}

void Game::render() {
    // Sao-1X rendering will be implemented in M2.
}

void Game::run() {
    if (running_) {
        return;
    }

    if (!createWindow()) {
        throw std::runtime_error(
            "Sao-1X: Failed to create the game window."
        );
    }

    if (framerate <= 0) {
        framerate = 60;
    }

    running_ = true;

    using Clock = std::chrono::steady_clock;

    const auto frameDuration =
        std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double>(
                1.0 / static_cast<double>(framerate)
            )
        );

    auto nextFrame = Clock::now();

    while (running_) {
        processEvents();

        if (!running_) {
            break;
        }

        update();
        render();

        nextFrame += frameDuration;

        auto now = Clock::now();

        if (nextFrame > now) {
            std::this_thread::sleep_until(nextFrame);
        } else {
            nextFrame = now;
        }
    }

    running_ = false;
}

void Game::exit() {
    running_ = false;

    if (window_) {
        PostMessageW(
            static_cast<HWND>(window_),
            WM_CLOSE,
            0,
            0
        );
    }
}

}
