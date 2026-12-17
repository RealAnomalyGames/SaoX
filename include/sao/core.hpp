#pragma once

#include <string>

namespace Sao {

class Core {
public:
    Core() = default;
    ~Core();

    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;

    bool initialize();
    void shutdown();

    bool isInitialized() const;

private:
    bool initialized = false;
};

}
