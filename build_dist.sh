#!/usr/bin/env bash
set -euo pipefail

# ----------------------------------------------------
# HistorySearch Linux Distribution Build Script
# ----------------------------------------------------

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUTPUT_DIR="${SCRIPT_DIR}/dist"
CLEAN=0
RUN_TESTS=0
USE_UPX=0

show_help() {
    cat << EOF
Usage: $(basename "$0") [OPTIONS]

Build an optimized Linux release distribution of HistorySearch.

OPTIONS:
    -o, --output <dir>    Target directory for the distribution (default: ./dist)
    -c, --clean           Perform a clean rebuild before packaging
    -t, --test            Run unit test suite before building
    -u, --upx             Compress the final binary using UPX
    -h, --help            Show this help message and exit

EXAMPLES:
    ./build_dist.sh
    ./build_dist.sh --clean --test --upx
    ./build_dist.sh -o /opt/history-search
EOF
}

# Parse command line options
while [[ $# -gt 0 ]]; do
    case "$1" in
        -o|--output)
            OUTPUT_DIR="$2"
            shift 2
            ;;
        -c|--clean)
            CLEAN=1
            shift
            ;;
        -t|--test)
            RUN_TESTS=1
            shift
            ;;
        -u|--upx)
            USE_UPX=1
            shift
            ;;
        -h|--help)
            show_help
            exit 0
            ;;
        *)
            echo "Error: Unknown option '$1'" >&2
            show_help >&2
            exit 1
            ;;
    esac
done

cd "${SCRIPT_DIR}"

# Check for xmake
if ! command -v xmake &> /dev/null; then
    echo "Error: xmake is not installed or not in PATH. Visit https://xmake.io" >&2
    exit 1
fi

echo "=========================================="
echo " Building HistorySearch Linux Distribution"
echo "=========================================="
echo "Project directory : ${SCRIPT_DIR}"
echo "Target output dir : ${OUTPUT_DIR}"

# Optional: Run test suite
if [[ ${RUN_TESTS} -eq 1 ]]; then
    echo ""
    echo ">>> Running unit tests..."
    xmake -y test_history_search
    xmake run test_history_search
    echo "Unit tests passed successfully!"
fi

# Optional: Clean
if [[ ${CLEAN} -eq 1 ]]; then
    echo ""
    echo ">>> Cleaning previous build artifacts..."
    xmake clean -a -y
fi

# Configure release mode with optimizations
echo ""
echo ">>> Configuring xmake in release mode..."
xmake f -m release -y

# Build optimized binary
echo ""
echo ">>> Compiling HistorySearch (optimized release)..."
xmake build -y HistorySearch

# Locate output binary
TARGET_BIN=$(xmake show -t HistorySearch 2>/dev/null | grep -i "targetfile:" | awk '{print $2}' || true)
if [[ -z "${TARGET_BIN}" || ! -f "${TARGET_BIN}" ]]; then
    TARGET_BIN=$(find "${SCRIPT_DIR}/build/linux" -type f -name "HistorySearch" 2>/dev/null | grep -i "release" | head -n 1 || true)
fi
if [[ -z "${TARGET_BIN}" || ! -f "${TARGET_BIN}" ]]; then
    TARGET_BIN=$(find "${SCRIPT_DIR}/build" -type f -name "HistorySearch" 2>/dev/null | head -n 1 || true)
fi

if [[ -z "${TARGET_BIN}" || ! -f "${TARGET_BIN}" ]]; then
    echo "Error: Could not locate compiled HistorySearch binary!" >&2
    exit 1
fi

# Create output directory
mkdir -p "${OUTPUT_DIR}"

# Copy binary
DEST_BIN="${OUTPUT_DIR}/HistorySearch"
cp -f "${TARGET_BIN}" "${DEST_BIN}"
chmod +x "${DEST_BIN}"
echo "  [+] Copied binary: ${DEST_BIN}"

# Optional UPX compression
if [[ ${USE_UPX} -eq 1 ]]; then
    if command -v upx &> /dev/null; then
        echo ""
        echo ">>> Compressing binary with UPX..."
        upx --best --lzma "${DEST_BIN}"
    else
        echo "Warning: UPX compression was requested (-u/--upx), but 'upx' was not found in PATH." >&2
    fi
fi

# Copy patterns.txt
if [[ -f "${SCRIPT_DIR}/patterns.txt" ]]; then
    cp -f "${SCRIPT_DIR}/patterns.txt" "${OUTPUT_DIR}/patterns.txt"
    echo "  [+] Copied config: ${OUTPUT_DIR}/patterns.txt"
else
    echo "Warning: patterns.txt not found in ${SCRIPT_DIR}" >&2
fi

# Copy README.md
if [[ -f "${SCRIPT_DIR}/README.md" ]]; then
    cp -f "${SCRIPT_DIR}/README.md" "${OUTPUT_DIR}/README.md"
    echo "  [+] Copied docs  : ${OUTPUT_DIR}/README.md"
fi

BIN_SIZE=$(du -h "${DEST_BIN}" | cut -f1)

echo ""
echo "=========================================="
echo " Distribution Build Complete!"
echo "=========================================="
echo "Location : ${OUTPUT_DIR}"
echo "Binary   : HistorySearch (${BIN_SIZE})"
echo "Patterns : patterns.txt"
echo ""
