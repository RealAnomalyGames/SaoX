#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <variant>

namespace Sao {

class ProjectConfig {
public:
    using Value = std::variant<std::string, long long>;

    bool load(const std::filesystem::path& file);

    bool has(const std::string& key) const;

    std::string getString(
        const std::string& key,
        const std::string& fallback = ""
    ) const;

    long long getInteger(
        const std::string& key,
        long long fallback = 0
    ) const;

    const std::string& error() const;

private:
    std::unordered_map<std::string, Value> values;
    std::string lastError;
};

}
