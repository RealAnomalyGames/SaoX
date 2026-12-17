#include "sao/core.hpp"

namespace Sao {

Core::~Core() {
    shutdown();
}

bool Core::initialize() {
    if (initialized) {
        return true;
    }

    initialized = true;
    return true;
}

void Core::shutdown() {
    if (!initialized) {
        return;
    }

    initialized = false;
}

bool Core::isInitialized() const {
    return initialized;
}

}
