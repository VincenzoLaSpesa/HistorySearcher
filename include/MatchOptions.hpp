#pragma once

#include <string>
#include <optional>

namespace HistorySearch {

struct MatchOptions {
    std::string DatasetPath;
    std::optional<std::string> Query;
};

} // namespace HistorySearch
