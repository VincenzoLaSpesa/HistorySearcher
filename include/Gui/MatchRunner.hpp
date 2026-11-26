#pragma once

#include <string>
#include <vector>
#include <optional>
#include <iostream>
#include <algorithm>
#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include "../Dataset.hpp"
#include "../FuzzyMatcher.hpp"
#include "../MatchOptions.hpp"

namespace HistorySearch::Gui {

class MatchRunner {
public:
    static inline int Run(
        const MatchOptions& options,
        std::ostream* outWriter = nullptr,
        std::ostream* errWriter = nullptr
    ) {
        if (!outWriter) outWriter = &std::cout;
        if (!errWriter) errWriter = &std::cerr;

        if (options.DatasetPath.empty()) {
            *errWriter << "Error: Dataset CSV path is required.\n";
            return 1;
        }

        std::vector<Entry> entries;
        try {
            entries = Dataset::LoadEntries(options.DatasetPath);
        } catch (const std::exception& ex) {
            *errWriter << "Error loading dataset: " << ex.what() << "\n";
            return 1;
        }

        if (entries.empty()) {
            *errWriter << "Dataset is empty.\n";
            return 1;
        }

        // Non-interactive mode
        if (options.Query.has_value()) {
            auto ranked = FuzzyMatcher::MatchAndRank(*options.Query, entries);
            if (!ranked.empty()) {
                *outWriter << ranked.front().command << "\n";
                return 0;
            }
            *errWriter << "No match found for: '" << *options.Query << "'\n";
            return 1;
        }

        // Interactive mode using FTXUI
        return RunInteractive(entries, outWriter, errWriter);
    }

    static inline int RunInteractive(
        const std::vector<Entry>& entries,
        std::ostream* outWriter = nullptr,
        std::ostream* errWriter = nullptr
    ) {
        using namespace ftxui;
        if (!outWriter) outWriter = &std::cout;
        if (!errWriter) errWriter = &std::cerr;

        std::string query;
        std::string last_query = "\xff"; // force initial update
        std::vector<Entry> current_matches;
        std::queue<std::string> query_stack;
        int selected_index = 0;
        int top_item = 0;
        bool show_help = false;
        std::optional<std::string> selected_command;

        auto update_matches = [&](const std::string& q, int visible_height) {
            auto ranked = FuzzyMatcher::MatchAndRank(q, entries);
            // Reverse order so that the highest match (ranked[0]) appears lowest on screen
            std::reverse(ranked.begin(), ranked.end());
            current_matches = std::move(ranked);

            if (current_matches.empty()) {
                selected_index = 0;
                top_item = 0;
            } else {
                selected_index = static_cast<int>(current_matches.size()) - 1;
                top_item = std::max(0, static_cast<int>(current_matches.size()) - visible_height);
            }
        };

        auto screen = ScreenInteractive::Fullscreen();

        InputOption input_option;
        input_option.multiline = false;
        auto search_input = Input(&query, "Type to fuzzy search...", input_option);

        auto component = CatchEvent(search_input, [&](Event event) {
            if (show_help) {
                if (event == Event::Escape || event == Event::Return || event == Event::F1) {
                    show_help = false;
                    return true;
                }
                return true;
            }

            if (event == Event::F1) {
                show_help = true;
                return true;
            }

            if (event == Event::Escape) {
                screen.ExitLoopClosure()();
                return true;
            }

            if (event == Event::Return) {
                if (!current_matches.empty() && selected_index >= 0 && selected_index < static_cast<int>(current_matches.size())) {
                    selected_command = current_matches[selected_index].command;
                }
                screen.ExitLoopClosure()();
                return true;
            }

            if (event == Event::ArrowUp || event.input() == "\x10") { // Up or Ctrl+P
                if (selected_index > 0) {
                    selected_index--;
                }
                return true;
            }

            if (event == Event::ArrowDown || event.input() == "\x0e") { // Down or Ctrl+N
                if (selected_index + 1 < static_cast<int>(current_matches.size())) {
                    selected_index++;
                }
                return true;
            }

            if (event == Event::PageUp) {
                selected_index = std::max(0, selected_index - 10);
                return true;
            }

            if (event == Event::PageDown) {
                selected_index = std::min(static_cast<int>(current_matches.size()) - 1, selected_index + 10);
                return true;
            }

            if (event == Event::ArrowRightCtrl) {
                if (!current_matches.empty() && selected_index >= 0 && selected_index < static_cast<int>(current_matches.size())) {
                    query = current_matches[selected_index].command;
                }
                if(last_query.size()>0 && last_query.compare(query) !=0)
                    query_stack.push(last_query);
                return true;
            }

            if (event == Event::ArrowLeftCtrl) { 
                if(!query_stack.empty())
                {
                    query = query_stack.front();
                    query_stack.pop();
                }
                return true;
            }


            return false;
        });

        auto renderer = Renderer(component, [&] {
            int term_height = screen.dimy();
            int visible_height = std::max(1, term_height - 6);

            if (query != last_query) {
                last_query = query;
                update_matches(query, visible_height);
            }

            // Keep selected index in scroll view
            if (selected_index < top_item) {
                top_item = selected_index;
            }
            if (selected_index >= top_item + visible_height) {
                top_item = selected_index - visible_height + 1;
            }
            if (!current_matches.empty()) {
                top_item = std::clamp(top_item, 0, std::max(0, static_cast<int>(current_matches.size()) - visible_height));
            } else {
                top_item = 0;
            }

            // Build list elements
            Elements list_elements;
            int end_item = std::min(static_cast<int>(current_matches.size()), top_item + visible_height);
            for (int i = top_item; i < end_item; ++i) {
                const auto& cmd = current_matches[i].command;
                if (i == selected_index) {
                    list_elements.push_back(
                        text(cmd) | bold | color(Color::CyanLight) | bgcolor(Color::GrayDark)
                    );
                } else {
                    list_elements.push_back(
                        text(cmd) | color(Color::GrayLight)
                    );
                }
            }

            // Fill empty rows if needed to maintain stable layout
            while (static_cast<int>(list_elements.size()) < visible_height) {
                list_elements.push_back(text(" "));
            }

            std::string count_str = std::to_string(current_matches.size()) + "/" +
                                    std::to_string(entries.size()) + " entries  (F1: Help)";

            const std::string prompt = query_stack.size() > 0 ? std::to_string(query_stack.size())+"> " : "> ";
            
            
            auto main_view = vbox({
                vbox(std::move(list_elements)) | flex,
                text(count_str) | color(Color::GrayDark),
                separator(),
                hbox({
                    text(prompt) | bold | color(Color::CyanLight),
                    search_input->Render() | color(Color::White) | flex
                })
            }) | border | color(Color::GrayLight);

            if (show_help) {
                auto help_box = vbox({
                    text("HistorySearch Help") | bold | center,
                    separator(),
                    text("Keyboard Shortcuts:") | bold,
                    text("  F1           Show / hide this help dialog"),
                    text("  Enter        Select highlighted command and print to stdout"),
                    text("  Esc          Cancel and exit"),
                    text("  Up / Down    Navigate through matched commands"),
                    text("  Ctrl+P / N   Navigate previous / next command"),
                    text("  PageUp / Dn  Scroll through commands by page"),
                    text("  Ctrl+Right   Select (put the current search string to the stack, search the currently selected item)"),
                    text("  Ctrl+Left    Deselect (return to the previous search string)"),
                    separator(),
                    text("Press Enter, Esc, or F1 to close") | center | color(Color::GrayLight)
                }) | border | bgcolor(Color::Black) | color(Color::White) | center;

                return dbox({
                    main_view,
                    help_box
                });
            }

            return main_view;
        });

        screen.Loop(renderer);

        if (selected_command.has_value()) {
            *outWriter << *selected_command << "\n";
            return 0;
        }

        return 1;
    }
};

} // namespace HistorySearch::Gui
