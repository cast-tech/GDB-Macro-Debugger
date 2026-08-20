#!/bin/bash

run_command() {
  local command="$1"
  local description="$2"

  echo "$description..."
  if ! eval "$command"; then
    echo "Error during $description."
    exit 1
  fi
}

original_dir=$(pwd)

if ! python3 --version &>/dev/null; then
  echo "Error: Python 3 is not installed."
  exit 1
fi

export PROJECT_DIR="$(cd "$(dirname "$(dirname "$0")")" && pwd)"

TOTAL_CPU=$(nproc --all)
CPU=$((TOTAL_CPU / 4))


BUILD_TYPE="${1:-Release}"

if [[ "$BUILD_TYPE" != "Release" && "$BUILD_TYPE" != "Sanitize" ]]; then
  echo "Usage: $0 [Release|Sanitize]"
  exit 1
fi

run_command \
  "cd \"$PROJECT_DIR/macro_parser_plugin\" && mkdir -p build && cd build" \
  "Creating build directory"

run_command "cmake -DCMAKE_BUILD_TYPE=$BUILD_TYPE .." "Running CMake"
run_command "make -j $CPU" "Building binary of macro parser"

run_command \
  "cd \"$PROJECT_DIR/preprocessor_changer_plugin\" && mkdir -p build && cd build" \
  "Creating build directory"

run_command "cmake -DCMAKE_BUILD_TYPE=$BUILD_TYPE .." "Running CMake"
run_command "make -j $CPU" "Building binary of preprocessor changer"

run_command "cd \"$PROJECT_DIR\"" "Back to project directory"

