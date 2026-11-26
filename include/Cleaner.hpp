#pragma once

#include <string>
#include <vector>
#include <optional>
#include <iostream>
#include <fstream>
#include <cstdlib>
#include <filesystem>
#include "HistoryPattern.hpp"
#include "Dataset.hpp"
#include "Helpers.hpp"

namespace HistorySearch {

enum class OutputFormat {
    Text,
    Csv
};

class Cleaner {
public:
    static inline std::string GetDefaultHistoryPath() {
#if defined(_WIN32)
        const char* appData = std::getenv("APPDATA");
        if (appData && *appData) {
            std::filesystem::path p(appData);
            p /= "Microsoft";
            p /= "Windows";
            p /= "PowerShell";
            p /= "PSReadLine";
            p /= "ConsoleHost_history.txt";
            return p.string();
        }

        const char* userProfile = std::getenv("USERPROFILE");
        std::filesystem::path home(userProfile ? userProfile : ".");
        home /= "AppData";
        home /= "Roaming";
        home /= "Microsoft";
        home /= "Windows";
        home /= "PowerShell";
        home /= "PSReadLine";
        home /= "ConsoleHost_history.txt";
        return home.string();
#else
        const char* histFile = std::getenv("HISTFILE");
        if (histFile && *histFile) {
            return std::string(histFile);
        }

        const char* home = std::getenv("HOME");
        std::filesystem::path p(home ? home : ".");
        p /= ".bash_history";
        return p.string();
#endif
    }

    static inline std::optional<std::vector<HistoryPattern>> LoadPatterns(
        const std::string& configPath,
        std::ostream* errorWriter = nullptr
    ) {
        if (!errorWriter) errorWriter = &std::cerr;

        std::string resolvedPath = configPath;
        if (!std::filesystem::exists(resolvedPath)) {
            *errorWriter << "Error: Configuration file '" << configPath << "' not found.\n";
            return std::nullopt;
        }

        std::vector<HistoryPattern> patterns;
        std::ifstream file(resolvedPath);
        if (!file.is_open()) {
            *errorWriter << "Error reading configuration file: " << resolvedPath << "\n";
            return std::nullopt;
        }

        std::string line;
        int lineNum = 0;
        while (std::getline(file, line)) {
            lineNum++;
            std::string stripped = Helpers::Trim(line);
            if (stripped.empty() || stripped.front() == '#') {
                continue;
            }

            if (Helpers::StartsWith(stripped, "s ")) {
                std::string pVal = Helpers::Trim(stripped.substr(2));
                patterns.emplace_back(PatternType::Substring, std::move(pVal));
            } else if (Helpers::StartsWith(stripped, "f ")) {
                std::string pVal = Helpers::Trim(stripped.substr(2));
                patterns.emplace_back(PatternType::Full, std::move(pVal));
            } else if (Helpers::StartsWith(stripped, "r ")) {
                std::string rawVal = Helpers::Trim(stripped.substr(2));
                try {
                    bool icase = false;
                    std::string expr = rawVal;
                    if (Helpers::StartsWith(expr, "(?i)")) {
                        icase = true;
                        expr = expr.substr(4);
                    }
                    auto flags = std::regex_constants::ECMAScript;
                    if (icase) {
                        flags |= std::regex_constants::icase;
                    }
                    std::regex compiled(expr, flags);
                    patterns.emplace_back(PatternType::Regex, rawVal, std::move(compiled));
                } catch (const std::exception& ex) {
                    *errorWriter << "Error in " << configPath << ":" << lineNum
                                 << ": Invalid regex '" << rawVal << "': " << ex.what() << "\n";
                    return std::nullopt;
                }
            } else {
                *errorWriter << "Error in " << configPath << ":" << lineNum
                             << ": Line must start with 's ', 'f ', or 'r ' prefix. Got: '" << stripped << "'\n";
                return std::nullopt;
            }
        }

        return patterns;
    }

    static inline bool BackupFile(
        const std::string& filepath,
        std::ostream* logWriter = nullptr,
        std::ostream* errorWriter = nullptr
    ) {
        if (!logWriter) logWriter = &std::cout;
        if (!errorWriter) errorWriter = &std::cerr;

        std::string backupPath = filepath + ".bak";
        try {
            std::filesystem::copy_file(filepath, backupPath, std::filesystem::copy_options::overwrite_existing);
            *logWriter << "Backup successfully created at: " << backupPath << "\n";
            return true;
        } catch (const std::exception& ex) {
            *errorWriter << "Error: Failed to create backup of " << filepath << ": " << ex.what() << "\n";
            return false;
        }
    }

    static inline bool CleanHistory(
        const std::string& historyPath,
        const std::vector<HistoryPattern>& patterns,
        const std::optional<std::string>& outputPath = std::nullopt,
        OutputFormat format = OutputFormat::Text,
        Dataset* dataset = nullptr,
        std::ostream* logWriter = nullptr,
        std::ostream* errorWriter = nullptr,
        std::ostream* outputWriter = nullptr
    ) {
        if (!logWriter) logWriter = &std::cout;
        if (!errorWriter) errorWriter = &std::cerr;
        if (!outputWriter) outputWriter = &std::cout;

        bool toStdout = !outputPath.has_value() || outputPath->empty();
        std::ostream& diagnosticWriter = toStdout ? *errorWriter : *logWriter;

        std::unique_ptr<Dataset> localDataset;
        if (format == OutputFormat::Csv && dataset == nullptr) {
            localDataset = std::make_unique<Dataset>();
            dataset = localDataset.get();
        }

        if (!std::filesystem::exists(historyPath)) {
            *errorWriter << "Error: Shell history file not found at: " << historyPath << "\n";
            *errorWriter << "Please check the path or provide it manually using --history-path.\n";
            return false;
        }

        std::vector<std::string> lines;
        std::ifstream file(historyPath, std::ios::binary);
        if (!file.is_open()) {
            *errorWriter << "Error: Failed to read history file: " << historyPath << "\n";
            return false;
        }

        std::string currentLine;
        char ch;
        while (file.get(ch)) {
            currentLine.push_back(ch);
            if (ch == '\n') {
                lines.push_back(std::move(currentLine));
                currentLine.clear();
            }
        }
        if (!currentLine.empty()) {
            lines.push_back(std::move(currentLine));
        }

        std::vector<std::string> cleanedCommands;
        int removedCount = 0;

        for (const auto& line : lines) {
            std::string lineToMatch = Helpers::TrimEnd(line, "\r\n");
            bool matched = false;

            for (const auto& pattern : patterns) {
                if (pattern.Matches(lineToMatch)) {
                    matched = true;
                    break;
                }
            }

            if (matched) {
                removedCount++;
            } else {
                std::string cleanCommand = Helpers::Trim(line);
                cleanedCommands.push_back(cleanCommand);

                if (format == OutputFormat::Csv) {
                    dataset->Add(cleanCommand);
                }
            }
        }

        if (format == OutputFormat::Csv) {
            if (toStdout) {
                dataset->Serialize(*outputWriter);
            } else {
                dataset->Serialize(*outputPath);
            }
        }

        if (removedCount == 0) {
            diagnosticWriter << "No matching lines found. History is clean.\n";
            if (toStdout && format == OutputFormat::Text) {
                for (const auto& line : lines) {
                    *outputWriter << line;
                }
            }
            return true;
        }

        diagnosticWriter << "Found " << removedCount << " lines matching cleaning patterns (out of "
                         << lines.size() << " total lines).\n";

        if (format == OutputFormat::Csv) {
            diagnosticWriter << "Successfully cleaned history. " << removedCount << " lines removed.\n";
            return true;
        }

        std::string formattedOutput;
        for (const auto& c : cleanedCommands) {
            formattedOutput += c;
            formattedOutput += "\n";
        }

        if (toStdout) {
            *outputWriter << formattedOutput;
            return true;
        }

        // Backup before modifying existing target file
        if (std::filesystem::exists(*outputPath)) {
            if (!BackupFile(*outputPath, &diagnosticWriter, errorWriter)) {
                *errorWriter << "Aborting operation to prevent data loss.\n";
                return false;
            }
        }

        std::ofstream out(*outputPath, std::ios::out | std::ios::trunc | std::ios::binary);
        if (!out.is_open()) {
            *errorWriter << "Error: Failed to write clean history to " << *outputPath << "\n";
            return false;
        }
        out << formattedOutput;
        diagnosticWriter << "Successfully cleaned history. " << removedCount << " lines removed.\n";
        return true;
    }
};

} // namespace HistorySearch
