#pragma once

#include <string>
#include <regex>
#include <optional>

namespace HistorySearch {

enum class PatternType {
    Substring,
    Full,
    Regex
};

class HistoryPattern {
public:
    PatternType Type;
    std::string RawValue;
    std::optional<std::regex> CompiledRegex;

    HistoryPattern(PatternType type, std::string rawValue, std::optional<std::regex> compiledRegex = std::nullopt)
        : Type(type), RawValue(std::move(rawValue)), CompiledRegex(std::move(compiledRegex)) {}

    bool Matches(const std::string& lineToMatch) const {
        switch (Type) {
            case PatternType::Substring:
                return lineToMatch.find(RawValue) != std::string::npos;
            case PatternType::Full:
                return lineToMatch == RawValue;
            case PatternType::Regex:
                if (CompiledRegex.has_value()) {
                    return std::regex_search(lineToMatch, *CompiledRegex);
                }
                return false;
            default:
                return false;
        }
    }

    std::string ToString() const {
        std::string typeStr;
        switch (Type) {
            case PatternType::Substring: typeStr = "Substring"; break;
            case PatternType::Full: typeStr = "Full"; break;
            case PatternType::Regex: typeStr = "Regex"; break;
        }
        return typeStr + ": " + RawValue;
    }
};

} // namespace HistorySearch
