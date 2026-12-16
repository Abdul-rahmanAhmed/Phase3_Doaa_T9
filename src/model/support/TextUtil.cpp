#include "TextUtil.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace TextUtil {

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string toLower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string toUpper(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

std::string normalizePlate(const std::string& plate) {
    std::string result;
    bool lastWasSpace = false;
    for (char c : toUpper(trim(plate))) {
        const bool isSpace = std::isspace(static_cast<unsigned char>(c)) != 0;
        if (isSpace) {
            if (!lastWasSpace) result.push_back(' ');
        } else {
            result.push_back(c);
        }
        lastWasSpace = isSpace;
    }
    return result;
}

std::string join(const std::vector<std::string>& parts, const std::string& separator) {
    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) result += separator;
        result += parts[i];
    }
    return result;
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::string current;
    std::istringstream stream(text);
    while (std::getline(stream, current, separator)) {
        current = trim(current);
        if (!current.empty()) parts.push_back(current);
    }
    return parts;
}

std::string formatMoney(double amount) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << amount << " EGP";
    return out.str();
}

bool looksLikeEmail(const std::string& email) {
    const auto at = email.find('@');
    if (at == std::string::npos || at == 0) return false;
    const auto dot = email.find('.', at);
    return dot != std::string::npos && dot > at + 1 && dot + 1 < email.size() &&
           email.find(' ') == std::string::npos;
}

} // namespace TextUtil
