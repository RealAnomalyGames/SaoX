#pragma once

#include "sao/project/project.hpp"

#include <string>
#include <vector>

namespace Sao {

class ProjectValidator {
public:
    bool validate(
        const std::filesystem::path& root,
        std::vector<std::string>& errors
    ) const;
};

}
