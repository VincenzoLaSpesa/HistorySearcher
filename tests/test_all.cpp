#include <iostream>
#include <sstream>
#include <cassert>
#include <filesystem>
#include <fstream>

#include "Helpers.hpp"
#include "Dataset.hpp"
#include "FuzzyMatcher.hpp"
#include "HistoryPattern.hpp"
#include "Cleaner.hpp"
#include "MatchOptions.hpp"
#include "Gui/MatchRunner.hpp"

using namespace HistorySearch;
using namespace HistorySearch::Gui;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (!(cond)) { \
            std::cerr << "Assertion failed: " << msg << " (" << #cond << ") at " << __FILE__ << ":" << __LINE__ << std::endl; \
            std::exit(1); \
        } \
    } while (0)

void TestHistoryPattern() {
    std::cout << "[RUN] TestHistoryPattern..." << std::endl;

    // Substring pattern
    HistoryPattern sub(PatternType::Substring, "secret");
    TEST_ASSERT(sub.Matches("set MY_secret_KEY=123"), "Substring match failed");
    TEST_ASSERT(sub.Matches("secret"), "Substring exact match failed");
    TEST_ASSERT(!sub.Matches("set MY_SECRET_KEY=123"), "Substring case-sensitivity failed");
    TEST_ASSERT(!sub.Matches("hello world"), "Substring non-match failed");

    // Full pattern
    HistoryPattern full(PatternType::Full, "git push origin main --force");
    TEST_ASSERT(full.Matches("git push origin main --force"), "Full match failed");
    TEST_ASSERT(!full.Matches(" git push origin main --force"), "Full match leading space failed");
    TEST_ASSERT(!full.Matches("git push origin main --force "), "Full match trailing space failed");
    TEST_ASSERT(!full.Matches("git push origin main"), "Full match prefix failed");

    // Regex pattern with case-insensitive flag (?i)
    std::regex re("token\\s*=\\s*", std::regex_constants::ECMAScript | std::regex_constants::icase);
    HistoryPattern regexPat(PatternType::Regex, "(?i)token\\s*=\\s*", re);
    TEST_ASSERT(regexPat.Matches("TOKEN = abc1234"), "Regex (?i) uppercase failed");
    TEST_ASSERT(regexPat.Matches("token=xyz"), "Regex lowercase failed");
    TEST_ASSERT(regexPat.Matches("my token   = 123"), "Regex spaced failed");
    TEST_ASSERT(!regexPat.Matches("tokenizer test"), "Regex non-match failed");

    // Regex anchor pattern
    std::regex anchorRe("^git push.*--force");
    HistoryPattern anchorPat(PatternType::Regex, "^git push.*--force", anchorRe);
    TEST_ASSERT(anchorPat.Matches("git push origin main --force"), "Anchor match failed");
    TEST_ASSERT(!anchorPat.Matches("echo git push origin main --force"), "Anchor non-match failed");

    std::cout << "[PASS] TestHistoryPattern" << std::endl;
}

void TestFuzzyMatcher() {
    std::cout << "[RUN] TestFuzzyMatcher..." << std::endl;

    Entry entry1{.command = "git status", .hits = 1, .last_seen = 1};
    Entry entry2{.command = "git status --short --branch", .hits = 1, .last_seen = 1};

    int score1 = 0, score2 = 0;
    TEST_ASSERT(FuzzyMatcher::TryMatch("git status", entry1, score1), "TryMatch exact failed");
    TEST_ASSERT(FuzzyMatcher::TryMatch("git status", entry2, score2), "TryMatch prefix failed");
    TEST_ASSERT(score1 > score2, "Exact match should score higher than longer prefix");

    // Subsequence match
    Entry gcoEntry{.command = "git checkout main", .hits = 2, .last_seen = 5};
    int gcoScore = 0;
    TEST_ASSERT(FuzzyMatcher::TryMatch("gco", gcoEntry, gcoScore), "TryMatch subsequence failed");
    TEST_ASSERT(gcoScore > 0, "Subsequence score should be positive");

    // Word boundary bonus
    Entry wordBoundaryEntry{.command = "git commit -m 'initial'", .hits = 1, .last_seen = 1};
    Entry insideWordEntry{.command = "log_channel_open", .hits = 1, .last_seen = 1};
    int wbScore = 0, iwScore = 0;
    TEST_ASSERT(FuzzyMatcher::TryMatch("gc", wordBoundaryEntry, wbScore), "wb match failed");
    TEST_ASSERT(FuzzyMatcher::TryMatch("gc", insideWordEntry, iwScore), "iw match failed");
    TEST_ASSERT(wbScore > iwScore, "Word boundary should score higher than inside word");

    // Non-match
    Entry nonMatchEntry{.command = "docker ps", .hits = 1, .last_seen = 1};
    int dummyScore = 0;
    TEST_ASSERT(!FuzzyMatcher::TryMatch("k8s", nonMatchEntry, dummyScore), "Non-match should return false");

    // Empty query matches all and scores by hits/recency
    Entry highHits{.command = "git pull", .hits = 10, .last_seen = 2};
    Entry lowHits{.command = "git push", .hits = 1, .last_seen = 2};
    int hhScore = 0, lhScore = 0;
    TEST_ASSERT(FuzzyMatcher::TryMatch("", highHits, hhScore), "Empty query match failed");
    TEST_ASSERT(FuzzyMatcher::TryMatch("", lowHits, lhScore), "Empty query match failed");
    TEST_ASSERT(hhScore > lhScore, "Higher hits should score higher on empty query");

    // MatchAndRank
    std::vector<Entry> pool = {
        {.command = "kubectl get pods", .hits = 1, .last_seen = 1},
        {.command = "git switch main", .hits = 2, .last_seen = 5},
        {.command = "git status", .hits = 10, .last_seen = 20}
    };
    auto ranked = FuzzyMatcher::MatchAndRank("gst", pool);
    TEST_ASSERT(!ranked.empty(), "Ranked results should not be empty");
    TEST_ASSERT(ranked.front().command == "git status", "git status should be top match for 'gst'");

    std::cout << "[PASS] TestFuzzyMatcher" << std::endl;
}

void TestDatasetAndHelpers() {
    std::cout << "[RUN] TestDatasetAndHelpers..." << std::endl;

    // Helpers CSV escaping / unescaping
    TEST_ASSERT(Helpers::EscapeCsv("simple") == "simple", "EscapeCsv simple failed");
    TEST_ASSERT(Helpers::EscapeCsv("with,comma") == "\"with,comma\"", "EscapeCsv comma failed");
    TEST_ASSERT(Helpers::EscapeCsv("with\"quote") == "\"with\"\"quote\"", "EscapeCsv quote failed");
    TEST_ASSERT(Helpers::UnescapeCsv("\"with\"\"quote\"") == "with\"quote", "UnescapeCsv quote failed");
    TEST_ASSERT(Helpers::UnescapeCsv("plain") == "plain", "UnescapeCsv plain failed");

    // Dataset Add & Serialize
    Dataset ds;
    TEST_ASSERT(ds.Add("git status") == 1, "First add should return hits=1");
    TEST_ASSERT(ds.Add("git status") == 2, "Second add should return hits=2");
    TEST_ASSERT(ds.Add("docker ps") == 1, "Different entry hits=1");

    std::ostringstream ss;
    ds.Serialize(ss);
    std::string serialized = ss.str();
    TEST_ASSERT(serialized.find("2;2;git status") != std::string::npos, "Serialized dataset should contain git status with 2 hits");
    TEST_ASSERT(serialized.find("1;3;docker ps") != std::string::npos, "Serialized dataset should contain docker ps with 1 hit");

    // Write to temp file and LoadEntries
    auto tempCsv = std::filesystem::temp_directory_path() / "test_dataset.csv";
    ds.Serialize(tempCsv.string());

    auto loaded = Dataset::LoadEntries(tempCsv.string());
    TEST_ASSERT(loaded.size() == 2, "Loaded entries count should be 2");
    std::filesystem::remove(tempCsv);

    std::cout << "[PASS] TestDatasetAndHelpers" << std::endl;
}

void TestCleaner() {
    std::cout << "[RUN] TestCleaner..." << std::endl;

    std::string defPath = Cleaner::GetDefaultHistoryPath();
    std::cout << "Default path: " << defPath << std::endl;
#if defined(_WIN32)
    TEST_ASSERT(Helpers::EndsWith(defPath, "ConsoleHost_history.txt"), "Default path must end with ConsoleHost_history.txt on Windows");
#else
    const char* histEnv = std::getenv("HISTFILE");
    bool validLinuxPath = Helpers::EndsWith(defPath, ".bash_history") || (histEnv && defPath == histEnv);
    TEST_ASSERT(validLinuxPath, "Default path must end with .bash_history or match HISTFILE on Linux");
#endif

    // LoadPatterns
    auto tempConfig = std::filesystem::temp_directory_path() / "test_patterns.txt";
    std::cout << "Temp config: " << tempConfig.string() << std::endl;
    {
        std::ofstream out(tempConfig);
        out << "# Comment\n"
            << "s secret_key\n"
            << "f git push --force\n"
            << "r (?i)token\\s*=\\s*\n";
    }

    std::ostringstream errLoad;
    auto patternsOpt = Cleaner::LoadPatterns(tempConfig.string(), &errLoad);
    if (!patternsOpt.has_value()) {
        std::cerr << "LoadPatterns error: " << errLoad.str() << std::endl;
    }
    TEST_ASSERT(patternsOpt.has_value(), "LoadPatterns should succeed");
    auto& patterns = *patternsOpt;
    std::cout << "Loaded " << patterns.size() << " patterns" << std::endl;
    TEST_ASSERT(patterns.size() == 3, "Patterns count should be 3");

    // Test cleaning
    auto tempHistory = std::filesystem::temp_directory_path() / "test_history.txt";
    {
        std::ofstream out(tempHistory);
        out << "ls -la\n"
            << "export secret_key=42\n"
            << "git status\n"
            << "git push --force\n"
            << "token = secret123\n";
    }

    auto tempCleanOut = std::filesystem::temp_directory_path() / "test_clean_out.txt";
    std::cout << "Calling CleanHistory..." << std::endl;
    std::ostringstream logStr, errStr;
    bool success = Cleaner::CleanHistory(
        tempHistory.string(),
        patterns,
        tempCleanOut.string(),
        OutputFormat::Text,
        nullptr,
        &logStr,
        &errStr
    );
    std::cout << "CleanHistory result: " << success << std::endl;
    std::cout << "Log: " << logStr.str() << std::endl;
    std::cout << "Err: " << errStr.str() << std::endl;

    TEST_ASSERT(success, "CleanHistory should succeed");
    TEST_ASSERT(std::filesystem::exists(tempCleanOut), "Clean output file should exist");

    std::ifstream cleanFile(tempCleanOut);
    std::string content((std::istreambuf_iterator<char>(cleanFile)), std::istreambuf_iterator<char>());
    cleanFile.close();

    TEST_ASSERT(content.find("secret_key") == std::string::npos, "Cleaned history should not contain secret_key");
    TEST_ASSERT(content.find("git push --force") == std::string::npos, "Cleaned history should not contain git push --force");
    TEST_ASSERT(content.find("token = secret123") == std::string::npos, "Cleaned history should not contain token");
    TEST_ASSERT(content.find("ls -la") != std::string::npos, "Cleaned history should retain ls -la");
    TEST_ASSERT(content.find("git status") != std::string::npos, "Cleaned history should retain git status");

    std::filesystem::remove(tempConfig);
    std::filesystem::remove(tempHistory);
    std::filesystem::remove(tempCleanOut);
    auto tempBak = tempCleanOut.string() + ".bak";
    if (std::filesystem::exists(tempBak)) {
        std::filesystem::remove(tempBak);
    }

    std::cout << "[PASS] TestCleaner" << std::endl;
}

void TestMatchRunnerNonInteractive() {
    std::cout << "[RUN] TestMatchRunnerNonInteractive..." << std::endl;

    auto tempCsv = std::filesystem::temp_directory_path() / "match_dataset.csv";
    {
        std::ofstream out(tempCsv);
        out << "1;1;docker ps\n"
            << "5;10;git status\n"
            << "2;3;git commit -m \"update\"\n";
    }

    MatchOptions opts{
        .DatasetPath = tempCsv.string(),
        .Query = "git status"
    };

    std::ostringstream outStr, errStr;
    int exitCode = MatchRunner::Run(opts, &outStr, &errStr);
    TEST_ASSERT(exitCode == 0, "MatchRunner should return 0 for match");
    TEST_ASSERT(Helpers::Trim(outStr.str()) == "git status", "MatchRunner should print 'git status'");

    // No match
    MatchOptions noMatchOpts{
        .DatasetPath = tempCsv.string(),
        .Query = "nonexistent_query_xyz"
    };
    std::ostringstream outStr2, errStr2;
    int noMatchExit = MatchRunner::Run(noMatchOpts, &outStr2, &errStr2);
    TEST_ASSERT(noMatchExit == 1, "MatchRunner should return 1 for no match");

    std::filesystem::remove(tempCsv);
    std::cout << "[PASS] TestMatchRunnerNonInteractive" << std::endl;
}

int main() {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "Running HistorySearch Modern C++ Tests" << std::endl;
        std::cout << "========================================" << std::endl;

        TestHistoryPattern();
        TestFuzzyMatcher();
        TestDatasetAndHelpers();
        TestCleaner();
        TestMatchRunnerNonInteractive();

        std::cout << "\n>>> ALL TESTS PASSED! <<<" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "EXCEPTION in main: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "UNKNOWN EXCEPTION in main!" << std::endl;
        return 1;
    }
}
