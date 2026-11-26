#pragma once

#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include "Dataset.hpp"
#include "Helpers.hpp"

namespace HistorySearch {

class FuzzyMatcher {
private:
    static inline bool IsWordBoundary(char c) {
        return std::isspace(static_cast<unsigned char>(c)) ||
               c == '/' || c == '\\' || c == '-' || c == '_' ||
               c == '.' || c == ':' || c == ';' || c == '|' || c == '&';
    }

public:
    static inline bool TryMatch(const std::string& query, const Entry& entry, int& score) {
        score = 0;
        const std::string& target = entry.command;

        if (query.empty()) {
            score = entry.hits * 100 + entry.last_seen;
            return true;
        }

        bool isCaseSensitive = std::any_of(query.begin(), query.end(), [](unsigned char c) {
            return std::isupper(c);
        });

        size_t targetIdx = 0;
        size_t queryIdx = 0;
        int firstMatchIdx = -1;
        int lastMatchIdx = -1;
        int consecutiveBonus = 0;
        int matchScore = 0;

        while (queryIdx < query.size() && targetIdx < target.size()) {
            char qc = query[queryIdx];
            char tc = target[targetIdx];

            bool charMatches = isCaseSensitive
                ? qc == tc
                : std::tolower(static_cast<unsigned char>(qc)) == std::tolower(static_cast<unsigned char>(tc));

            if (charMatches) {
                if (firstMatchIdx == -1) firstMatchIdx = static_cast<int>(targetIdx);
                lastMatchIdx = static_cast<int>(targetIdx);

                matchScore += 10;
                matchScore += consecutiveBonus * 5;
                consecutiveBonus++;

                if (targetIdx == 0 || IsWordBoundary(target[targetIdx - 1])) {
                    matchScore += 25;
                }

                queryIdx++;
            } else {
                consecutiveBonus = 0;
            }

            targetIdx++;
        }

        if (queryIdx < query.size()) {
            return false;
        }

        // Exact contiguous match bonus
        size_t exactIdx = std::string::npos;
        if (isCaseSensitive) {
            exactIdx = target.find(query);
        } else {
            std::string lowerTarget = Helpers::ToLower(target);
            std::string lowerQuery = Helpers::ToLower(query);
            exactIdx = lowerTarget.find(lowerQuery);
        }

        if (exactIdx != std::string::npos) {
            matchScore += 200;
            if (exactIdx == 0) {
                matchScore += 100;
            }
        }

        // Compactness bonus
        int spanLength = lastMatchIdx - firstMatchIdx + 1;
        int compactnessBonus = std::max(0, 100 - (spanLength - static_cast<int>(query.size())) * 5);
        matchScore += compactnessBonus;

        // Length penalty
        matchScore -= std::min(50, static_cast<int>(target.size()) / 2);

        // Metadata frequency and recency weighting
        matchScore += std::min(100, entry.hits * 5) + std::min(50, entry.last_seen);

        score = matchScore;
        return true;
    }

    struct ScoredEntry {
        Entry entry;
        int score = 0;
    };

    static inline std::vector<Entry> MatchAndRank(const std::string& query, const std::vector<Entry>& entries) {
        std::vector<ScoredEntry> results;
        results.reserve(entries.size());

        for (const auto& entry : entries) {
            int score = 0;
            if (TryMatch(query, entry, score)) {
                results.push_back({entry, score});
            }
        }

        std::stable_sort(results.begin(), results.end(), [](const ScoredEntry& a, const ScoredEntry& b) {
            if (a.score != b.score) {
                return a.score > b.score;
            }
            if (a.entry.hits != b.entry.hits) {
                return a.entry.hits > b.entry.hits;
            }
            if (a.entry.last_seen != b.entry.last_seen) {
                return a.entry.last_seen > b.entry.last_seen;
            }
            return a.entry.command.size() < b.entry.command.size();
        });

        std::vector<Entry> ranked;
        ranked.reserve(results.size());
        for (auto& r : results) {
            ranked.push_back(std::move(r.entry));
        }

        return ranked;
    }
};

} // namespace HistorySearch
