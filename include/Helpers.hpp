#pragma once

#include <string>
#include <string_view>
#include <algorithm>
#include <cctype>

namespace HistorySearch {

class Helpers {
public:
    static inline std::string Trim(std::string_view s) {
        size_t start = 0;
        while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
            ++start;
        }
        size_t end = s.size();
        while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
            --end;
        }
        return std::string(s.substr(start, end - start));
    }

    static inline std::string TrimEnd(std::string_view s, std::string_view chars = "\r\n") {
        size_t end = s.size();
        while (end > 0 && chars.find(s[end - 1]) != std::string_view::npos) {
            --end;
        }
        return std::string(s.substr(0, end));
    }

    static inline bool StartsWith(std::string_view s, std::string_view prefix) {
        return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
    }

    static inline bool EndsWith(std::string_view s, std::string_view suffix) {
        return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
    }

    static inline std::string ToLower(std::string_view s) {
        std::string result(s);
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return result;
    }

    static inline std::string ReplaceAll(std::string str, std::string_view from, std::string_view to) {
        if (from.empty()) return str;
        size_t start_pos = 0;
        while ((start_pos = str.find(from, start_pos)) != std::string::npos) {
            str.replace(start_pos, from.length(), to);
            start_pos += to.length();
        }
        return str;
    }

    static inline std::string EscapeCsv(const std::string& field) {
        if (field.empty()) return "";
        if (field.find(',') != std::string::npos ||
            field.find('"') != std::string::npos ||
            field.find('\n') != std::string::npos ||
            field.find('\r') != std::string::npos) {
            return "\"" + ReplaceAll(field, "\"", "\"\"") + "\"";
        }
        return field;
    }

    static inline std::string UnescapeCsv(const std::string& field) {
        if (field.empty()) return "";
        if (field.size() >= 2 && field.front() == '"' && field.back() == '"') {
            std::string inner = field.substr(1, field.size() - 2);
            return ReplaceAll(inner, "\"\"", "\"");
        }
        return field;
    }
};

} // namespace HistorySearch
