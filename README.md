# HistorySearch (Modern C++20)

A high-performance, cross-platform CLI tool built with modern C++20 to **interactively search your command history** from a compiled database using fzf-style fuzzy matching.

HistorySearch allows you to quickly locate and reuse past commands with real-time fuzzy matching that prioritizes frequently used and recently executed commands. It also includes built-in tools to **compile your shell history into an indexed database** and **prune sensitive or unwanted commands** using configurable pattern rules.

---

## Key Features

### 🔍 Interactive History Search (Primary Feature)
- **Interactive TUI**: Real-time fuzzy finder powered by [FTXUI](https://github.com/ArthurSonzogni/FTXUI) with an fzf-style layout (search prompt at the bottom, top matches closest to the prompt).
- **Intelligent Ranking**:
  - Subsequence fuzzy matching with smart casing (case-insensitive by default; case-sensitive if uppercase characters are typed).
  - Word boundary and prefix bonuses.
  - Contiguous exact substring and prefix bonuses.
  - Compactness bonus (penalizes scattered characters across long strings).
  - Frequency (`hits`) and recency (`last_seen`) weighting.
- **Direct Output to Stdout**: Selecting a command prints it directly to `stdout`, making it easy to pipe, copy, or execute directly in your shell.
- **Alternate Screen Buffer**: Uses terminal alternate screen buffer via FTXUI to cleanly restore your console state upon exit.
- **Scriptable / Non-Interactive Mode**: Query commands non-interactively via `-s` / `--string` for scripts and automated testing.

### 🧹 Database Compilation & History Cleaning (Supporting Feature)
- **Database Generation**: Compile raw PowerShell or shell history into an indexed CSV database (`hits;last_seen;command`) for searching.
- **Sensitive Data & Noise Filtering**: Prune passwords, API tokens, connection strings, or repetitive commands before database compilation using `patterns.txt`.
- **Pattern Matching Rules**:
  - `s <text>`: Substring match.
  - `f <text>`: Full/exact match.
  - `r <regex>`: Regular expression match (supports `(?i)` case-insensitive prefix).
- **Automated Backup**: Generates `.bak` safety copies before modifying existing files.

---

## Architecture & Design

- **Language Standard**: Modern C++20 (`std::string_view`, `std::filesystem`, concepts, regex).
- **Header-Only Core**:
  - `include/Helpers.hpp`: String utilities, CSV escaping/unescaping.
  - `include/Dataset.hpp`: High-performance in-memory frequency map, serialization, CSV loading.
  - `include/FuzzyMatcher.hpp`: Scoring and ranking engine.
  - `include/HistoryPattern.hpp`: Substring, exact, and ECMAScript regex pattern matching.
  - `include/Cleaner.hpp`: File backup, OS-specific history path resolution, history cleaning.
  - `include/MatchOptions.hpp`: Match query and dataset path options.
  - `include/Gui/MatchRunner.hpp`: Interactive FTXUI interface and non-interactive query runner (in `HistorySearch::Gui` namespace).
- **CLI Parsing**: [taywee/args](https://github.com/Taywee/args) for robust GNU/POSIX-compliant command line options and subcommands.
- **Build System**: [xmake](https://xmake.io/) for cross-platform builds across Windows and Linux.

---

## Building

### Requirements
- **C++20 Compiler**:
  - Windows: MSVC 2022+ or Clang/LLVM
  - Linux: GCC 11+ or Clang 13+
- **xmake**: Installed and available in PATH (`https://xmake.io`)

### Building with xmake

Dependencies (`ftxui`, `taywee_args`) are automatically fetched, configured, and built by xmake.

```bash
cd cpp

# 1. Standard build (default mode)
xmake

# 2. Optimized Release build
xmake f -m release -y
xmake

# 3. Debug build with symbols
xmake f -m debug -y
xmake

# 4. Clean build artifacts
xmake clean -a -y

# 5. Run HistorySearch directly via xmake
xmake run HistorySearch --help
xmake run HistorySearch match dataset.csv

# 6. Run automated unit test suite
xmake -y test_history_search
xmake run test_history_search
```

### Generating Visual Studio Solution (Windows)

Generate a Visual Studio 2022 solution with full IntelliSense, header browsing, and debugging:
```cmd
cd cpp
xmake project -k vsxmake -y
```
- Creates the solution directory (e.g., `vsxmake2022/`).
- Open `vsxmake2022/cpp.sln` in **Visual Studio 2022**.
- **`HistorySearch` is automatically configured as the default Startup Project** (with the unit test target kept as a secondary build target).
- Header files under `include/` and `include/Gui/` are organized into Visual Studio solution filters.
- Supports switching between `Debug` and `Release` configurations directly within Visual Studio.
- Full IntelliSense, code navigation, and F5 interactive debugging work out-of-the-box.

To target a specific Visual Studio version:
```cmd
xmake project -k vsxmake -v 2022 -y
```

#### Debugging in Visual Studio
1. Open `vsxmake2022/cpp.sln`. `HistorySearch` is already selected as the startup project.
2. Right-click `HistorySearch` -> **Properties** -> **Debugging**.
3. Set **Command Arguments** (e.g. `match ..\dataset.csv` or `clean -c ..\patterns.txt`).
4. Press **F5** to start debugging.

### Distribution Build (PowerShell)
To create an optimized release build packaged with `patterns.txt` (runs natively on **Windows** and on **Linux** via `pwsh`):
```powershell
# Standard distribution build to ./dist
.\build_dist.ps1

# Clean rebuild with automated unit tests
.\build_dist.ps1 -Clean -RunTests

# Optional: Compress binary with UPX (if upx is installed in PATH)
.\build_dist.ps1 -Upx

# Custom output directory
.\build_dist.ps1 -OutputDir "/custom/output/dir"
```

### Distribution Build (Linux Bash)
For Linux environments without PowerShell, a native Bash distribution script `build_dist.sh` is provided:
```bash
# Standard Linux distribution build to ./dist
./build_dist.sh

# Clean rebuild with automated unit tests
./build_dist.sh --clean --test

# Optional UPX compression (if upx is installed in PATH)
./build_dist.sh --upx

# Custom output directory
./build_dist.sh -o /opt/history-search
```

### Running Tests
To build and execute the automated unit test suite:
```bash
xmake -y test_history_search
xmake run test_history_search
```

---

## Usage

### 1. Interactive Fuzzy Search (`match`)

Search a compiled dataset interactively:
```bash
# Launch interactive TUI fuzzy search
HistorySearch match dataset.csv

# Non-interactive query (prints best match directly to stdout)
HistorySearch match dataset.csv -s "git status"
```

#### TUI Keyboard Shortcuts
| Key | Action |
|---|---|
| `Type` | Fuzzy search history in real-time |
| `Enter` | Select highlighted command and print to `stdout` |
| `Esc` | Cancel and exit |
| `Up` / `Down` | Navigate through matched commands |
| `Ctrl+P` / `Ctrl+N` | Navigate previous / next command |
| `PageUp` / `PageDown` | Scroll through commands by page |
| `F1` | Show / hide help dialog |

### 2. History Cleaning & Database Generation (`clean`)

```bash
# Compile PowerShell history into a CSV dataset
HistorySearch clean -c patterns.txt -f csv -o dataset.csv

# Clean history in-place with automatic .bak backup
HistorySearch clean -c patterns.txt -o my_history.txt

# Preview clean history directly to stdout
HistorySearch clean -c patterns.txt
```

#### Options for `clean`
| Flag | Description | Default |
|---|---|---|
| `-c, --config` | Path to configuration file containing patterns | `patterns.txt` |
| `-p, --history-path` | Path to shell history file | OS default (`ConsoleHost_history.txt` on Windows, `~/.bash_history` on Linux) |
| `-f, --format` | Output format: `text` or `csv` | `text` |
| `-o, --output-path` | Output path (prints to `stdout` if omitted) | `stdout` |

---

## Cross-Platform Compatibility

- **Windows**:
  - Automatically resolves PowerShell history from `%APPDATA%\Microsoft\Windows\PowerShell\PSReadLine\ConsoleHost_history.txt`.
- **Linux**:
  - Automatically resolves bash history from `~/.bash_history` (or `$HISTFILE`).
- Fully standard POSIX terminal support through FTXUI.
