#include <iostream>
#include <string>
#include <vector>
#include <optional>
#include <args.hxx>

#include "Helpers.hpp"
#include "Dataset.hpp"
#include "FuzzyMatcher.hpp"
#include "HistoryPattern.hpp"
#include "Cleaner.hpp"
#include "MatchOptions.hpp"
#include "Gui/MatchRunner.hpp"

using namespace HistorySearch;
using namespace HistorySearch::Gui;

int main(int argc, char** argv) {
    if (argc <= 1) {
        std::cerr << "Error: No command specified. Available commands: clean, match\n";
        std::cerr << "Run 'HistorySearch --help' for usage details.\n";
        return 1;
    }

    // Normalize arguments: translate -? or /? to --help
    std::vector<std::string> argList;
    for (int i = 0; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-?" || a == "/?") {
            a = "--help";
        }
        argList.push_back(a);
    }

    args::ArgumentParser parser("HistorySearch - Search and sanitize command history.", "Usage: HistorySearch [clean|match] [options]");
    args::HelpFlag help(parser, "help", "Display this help menu", {'h', "help"});

    args::Group commands(parser, "commands");

    bool cleanSelected = false;
    std::string cleanConfig = "patterns.txt";
    std::string cleanHistory = Cleaner::GetDefaultHistoryPath();
    std::string cleanFormat = "text";
    std::optional<std::string> cleanOutput;

    args::Command cleanCmd(commands, "clean", "Prune unwanted command history based on pattern rules.",
        [&](args::Subparser& s) {
            args::HelpFlag cleanHelp(s, "help", "Display this help menu", {'h', "help"});
            args::ValueFlag<std::string> config(s, "path", "Path to configuration file containing pattern rules (default: patterns.txt)", {'c', "config"});
            args::ValueFlag<std::string> historyPath(s, "path", "Path to shell history file (defaults to PowerShell on Windows, ~/.bash_history on Linux)", {'p', "history-path"});
            args::ValueFlag<std::string> format(s, "format", "Output format: text (default) or csv", {'f', "format"});
            args::ValueFlag<std::string> outputPath(s, "path", "Path for the output file. If omitted, clean history is printed to stdout.", {'o', "output-path"});

            s.Parse();

            cleanSelected = true;
            if (config) cleanConfig = args::get(config);
            if (historyPath) cleanHistory = args::get(historyPath);
            if (format) cleanFormat = args::get(format);
            if (outputPath) cleanOutput = args::get(outputPath);
        });

    bool matchSelected = false;
    std::string matchDataset;
    std::optional<std::string> matchQuery;

    args::Command matchCmd(commands, "match", "Search dataset commands using fuzzy matching.",
        [&](args::Subparser& s) {
            args::HelpFlag matchHelp(s, "help", "Display this help menu", {'h', "help"});
            args::Positional<std::string> dataset(s, "dataset", "Path to the dataset CSV file to search");
            args::ValueFlag<std::string> queryString(s, "string", "Non-interactive query string for testing/scripting.", {'s', "string"});

            s.Parse();

            matchSelected = true;
            if (dataset) matchDataset = args::get(dataset);
            if (queryString) matchQuery = args::get(queryString);
        });

    try {
        parser.ParseArgs(argList.begin() + 1, argList.end());
    } catch (const args::Help&) {
        std::cout << parser;
        return 0;
    } catch (const args::Error& e) {
        std::cerr << "ERROR(S):\n  " << e.what() << "\n";
        return 1;
    }

    if (cleanSelected) {
        OutputFormat fmt = OutputFormat::Text;
        std::string fmtLower = Helpers::ToLower(cleanFormat);
        if (fmtLower == "csv") {
            fmt = OutputFormat::Csv;
        } else if (fmtLower != "text") {
            std::cerr << "Error: Invalid format '" << cleanFormat << "'. Valid formats: text, csv\n";
            return 1;
        }

        auto patterns = Cleaner::LoadPatterns(cleanConfig);
        if (!patterns.has_value()) {
            return 1;
        }

        if (patterns->empty()) {
            std::cerr << "No patterns loaded. Check your configuration file.\n";
            return 1;
        }

        bool toStdout = !cleanOutput.has_value() || cleanOutput->empty();
        std::ostream& diagnosticWriter = toStdout ? std::cerr : std::cout;
        diagnosticWriter << "Loaded " << patterns->size() << " patterns from '" << cleanConfig << "'\n";
        diagnosticWriter << "Target history file: '" << cleanHistory << "'\n";

        bool success = Cleaner::CleanHistory(
            cleanHistory,
            *patterns,
            cleanOutput,
            fmt,
            nullptr,
            &std::cout,
            &std::cerr,
            &std::cout
        );

        return success ? 0 : 1;
    }

    if (matchSelected) {
        MatchOptions opts;
        if (matchDataset.empty()) {
            std::cerr << "Error: Dataset CSV path is required.\n";
            return 1;
        }
        {
            std::ifstream f(matchDataset);
            if (!f.good()) {
                std::cerr << "Error: Dataset CSV path is not readable.\n";
                return 1;
            }
        }

        opts.DatasetPath = matchDataset;
        opts.Query = matchQuery;

        const auto r= MatchRunner::Run(opts);
        if(r>0)
        {   // print a better error if we feed the engine with something that doesn't look like a csv file
            std::ifstream f(matchDataset);
            std::string line;
            uint8_t enough = 10;
            while (std::getline(f, line) && --enough > 1)
            {
                auto count = std::ranges::count(line, ';');
                if ((int)count < 2)
                {
                    std::cerr << "Error: The Dataset format is not recognized.\n";
                    return r;
                }
            }
        }
        return r;
    }

    std::cerr << "Error: No command specified. Use 'HistorySearch --help' for details.\n";
    return 1;
}
