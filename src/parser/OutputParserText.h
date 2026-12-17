#pragma once

#include <string_view>

namespace OutputParserText {
inline std::string_view Trim(std::string_view text, std::string_view chars = " \t\r") {
    const auto first = text.find_first_not_of(chars);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(chars) - first + 1);
}

inline bool IsDivider(std::string_view text) {
    text = Trim(text);
    return text.size() >= 3 && text.find_first_not_of('-') == std::string_view::npos;
}
}
