#!/bin/bash

ROOT_DIR="$(dirname "$(dirname "$(readlink -f "$0")")")"
CLANG_FORMAT="clang-format-14"
LOG_FILE="$ROOT_DIR/llvm_style.log"

# Check that clang-format exists in PATH
if ! command -v "$CLANG_FORMAT" >/dev/null 2>&1; then
    echo "Couldn't find clang-format: $CLANG_FORMAT"
    exit 1
fi

MODE="${1:-check}"

if [[ "$MODE" == "format" ]]; then
    CLANG_FORMAT_OPTION="-i"
elif [[ "$MODE" == "check" ]]; then
    CLANG_FORMAT_OPTION="-n"
else
    echo "Usage: $0 {format|check}"
    exit 1
fi

# Remove old log
rm -f "$LOG_FILE"

format() {
    find "$ROOT_DIR/$1" \
        -type f \
        \( -iname "*.h" -o -iname "*.cpp" \) \
        -print0 \
        | xargs -0 "$CLANG_FORMAT" -style=file $CLANG_FORMAT_OPTION >> "$LOG_FILE" 2>&1
}

# Run clang-format style checks
format macro_parser_plugin
format preprocessor_changer_plugin
format plugin_helpers

EXPECTED_COUNT=0

# clang-format normally produces 3 lines per formatting warning
LINE_COUNT=$(wc -l < "$LOG_FILE")
DETECTED_COUNT=$((LINE_COUNT / 3))

if [[ "$DETECTED_COUNT" -ne "$EXPECTED_COUNT" ]]; then
    echo "Style has been changed!"
    echo "Actual warnings: $DETECTED_COUNT"
    echo "Expected warnings: $EXPECTED_COUNT"
    exit 1
else
    echo "Style check went as expected!"
    echo "Detected/Expected warnings: $DETECTED_COUNT"
    exit 0
fi
