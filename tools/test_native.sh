#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p tmp
CXX=${CXX:-g++}
flags=(-std=c++17 -Wall -Wextra -Wpedantic -g -O1 -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -Ilib/MiniMat)
"$CXX" "${flags[@]}" lib/MiniMat/*.cpp tests/core.cpp -o tmp/core-test
tmp/core-test data/lab*.m tests/symbolic.m tests/plotting.m tests/manual_helpers.m
"$CXX" "${flags[@]}" lib/MiniMat/*.cpp tests/robustness.cpp -o tmp/robustness-test
tmp/robustness-test
"$CXX" "${flags[@]}" -Ilib/DeviceSupport tests/device.cpp -o tmp/device-test
tmp/device-test
