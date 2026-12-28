
#pragma once

#include <windows.h>
#include <string>

namespace Sao {

class Window {
public:
    bool create(
        const std::string& title,
        int width,
        int height,
        bool fullscreen
    );

    void processMessages();

    bool isOpen() const;

    void close();

    HWND handle() const;

private:
    HWND windowHandle = nullptr;

    bool open = false;

    bool fullscreenMode = false;

    static LRESULT CALLBACK windowProcedure(
        HWND hwnd,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    );
};

}
