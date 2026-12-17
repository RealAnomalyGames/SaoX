#include "sao/project/project_config.hpp"

#include <fstream>
#include <sstream>
#include <cctype>
#include <iomanip>

namespace Sao {

static std::string trim(const std::string& value) {
    size_t start = value.find_first_not_of(" \t\r\n");

    if (start == std::string::npos) {
        return "";
    }

    size_t end = value.find_last_not_of(" \t\r\n");

    return value.substr(start, end - start + 1);
}

bool ProjectConfig::load(
    const std::filesystem::path& file
) {
    values.clear();
    lastError.clear();

    std::ifstream input(file);

    if (!input.is_open()) {
        lastError = "Unable to open proj.sxdata.";
        return false;
    }

    std::string line;
    int lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;

        line = trim(line);

        if (line.empty() || line[0] == '#') {
            continue;
        }

        size_t separator = line.find('=');

        if (separator == std::string::npos) {
            lastError = "Invalid SXData syntax at line "
                + std::to_string(lineNumber);
            return false;
        }

        std::string key = trim(line.substr(0, separator));
        std::string rawValue = trim(line.substr(separator + 1));

        if (key.empty() || rawValue.empty()) {
            lastError = "Empty key or value at line "
                + std::to_string(lineNumber);
            return false;
        }

        if (values.count(key)) {
            lastError = "Duplicate SXData property: " + key;
            return false;
        }

        if (rawValue.front() == '"') {
            std::istringstream stream(rawValue);
            std::string stringValue;
            char extra;

            if (!(stream >> std::quoted(stringValue)) ||
                (stream >> extra)) {
                lastError = "Invalid string at line "
                    + std::to_string(lineNumber);
                return false;
            }

            values[key] = stringValue;
        }
        else {
            try {
                size_t consumed = 0;
                long long number = std::stoll(rawValue, &consumed);

                if (consumed != rawValue.size()) {
                    throw std::invalid_argument("Invalid number");
                }

                values[key] = number;
            }
            catch (...) {
                lastError = "Invalid numeric value at line "
                    + std::to_string(lineNumber);
                return false;
            }
        }
    }

    return true;
}

bool ProjectConfig::has(const std::string& key) const {
    return values.find(key) != values.end();
}

std::string ProjectConfig::getString(
    const std::string& key,
    const std::string& fallback
) const {
    auto it = values.find(key);

    if (it == values.end()) {
        return fallback;
    }

    if (auto value = std::get_if<std::string>(&it->second)) {
        return *value;
    }

    return fallback;
}

long long ProjectConfig::getInteger(
    const std::string& key,
    long long fallback
) const {
    auto it = values.find(key);

    if (it == values.end()) {
        return fallback;
    }

    if (auto value = std::get_if<long long>(&it->second)) {
        return *value;
    }

    return fallback;
}

const std::string& ProjectConfig::error() const {
    return lastError;
}

}
