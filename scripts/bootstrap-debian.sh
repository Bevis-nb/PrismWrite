#!/usr/bin/env bash
set -euo pipefail

# Qt's C++ headers, libraries, and CMake package files are OS development
# packages; the PySide6 runtime wheel is not a substitute for the Qt SDK.
if ! command -v apt-get >/dev/null 2>&1; then
  echo "This bootstrap script is for Debian/Ubuntu. Install Qt 6.4+ Widgets, Core, Network and CMake with your platform package manager." >&2
  exit 1
fi

sudo apt-get update
sudo apt-get install -y build-essential qt6-base-dev qt6-base-dev-tools python3-venv
python3 -m venv .venv
.venv/bin/python -m pip install --upgrade pip
.venv/bin/python -m pip install -r requirements-dev.txt

PATH="$PWD/.venv/bin:$PATH" cmake -S desktop -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
PATH="$PWD/.venv/bin:$PATH" cmake --build build --parallel
PATH="$PWD/.venv/bin:$PATH" ctest --test-dir build --output-on-failure
