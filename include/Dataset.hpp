#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <set>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <filesystem>
#include "Helpers.hpp"

namespace HistorySearch {

struct Entry {
    std::string command;
    int hits = 0;
    int last_seen = 0;

    bool operator<(const Entry& other) const {
        if (hits != other.hits) {
            return hits < other.hits;
        }
        if (last_seen != other.last_seen) {
            return last_seen < other.last_seen;
        }
        return command < other.command;
    }

    std::string ToCsv() const {
        return std::to_string(hits) + ";" + std::to_string(last_seen) + ";" + Helpers::EscapeCsv(command);
    }
};

class Dataset {
private:
    std::unordered_map<std::string, Entry> _dataset;
    int _count = 0;

public:
    virtual ~Dataset() = default;

    virtual int Add(const std::string& entry) {
        auto it = _dataset.find(entry);
        if (it != _dataset.end()) {
            it->second.hits++;
            it->second.last_seen = ++_count;
            return it->second.hits;
        } else {
            Entry e;
            e.command = entry;
            e.hits = 1;
            e.last_seen = ++_count;
            _dataset.emplace(entry, e);
            return 1;
        }
    }

    virtual void Serialize(std::ostream& writer) const {
        std::set<Entry> sortedDataset;
        for (const auto& [cmd, entry] : _dataset) {
            Entry e = entry;
            e.command = cmd;
            sortedDataset.insert(e);
        }

        for (const auto& entry : sortedDataset) {
            writer << entry.ToCsv() << "\n";
        }
    }

    virtual void Serialize(const std::string& outputFile) const {
        std::ofstream writer(outputFile, std::ios::out | std::ios::trunc);
        if (!writer.is_open()) {
            throw std::runtime_error("Failed to open file for writing: " + outputFile);
        }
        Serialize(writer);
    }

    static std::vector<Entry> LoadEntries(const std::string& csvPath) {
        if (!std::filesystem::exists(csvPath)) {
            throw std::runtime_error("Dataset CSV file not found: " + csvPath);
        }

        std::vector<Entry> entries;
        std::ifstream reader(csvPath);
        if (!reader.is_open()) {
            throw std::runtime_error("Failed to open dataset CSV: " + csvPath);
        }

        std::string line;
        while (std::getline(reader, line)) {
            std::string trimmed = Helpers::Trim(line);
            if (trimmed.empty()) {
                continue;
            }

            size_t firstSemi = line.find(';');
            if (firstSemi == std::string::npos) {
                continue;
            }

            size_t secondSemi = line.find(';', firstSemi + 1);
            if (secondSemi == std::string::npos) {
                continue;
            }

            std::string hitsStr = line.substr(0, firstSemi);
            std::string lastSeenStr = line.substr(firstSemi + 1, secondSemi - firstSemi - 1);
            std::string rawCommand = line.substr(secondSemi + 1);

            int hits = 0;
            int lastSeen = 0;
            try {
                hits = std::stoi(hitsStr);
                lastSeen = std::stoi(lastSeenStr);
            } catch (...) {
                continue;
            }

            std::string command = Helpers::UnescapeCsv(rawCommand);
            entries.push_back(Entry{
                .command = std::move(command),
                .hits = hits,
                .last_seen = lastSeen
            });
        }

        return entries;
    }
};

} // namespace HistorySearch
