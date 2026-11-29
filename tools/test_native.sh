#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p tmp
CXX=${CXX:-g++}
flags=(-std=c++17 -Wall -Wextra -Wpedantic -g -O1 -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer -Ilib/MiniMat)
mkdir -p tmp/native
objects=()
for source in lib/MiniMat/*.cpp; do
  object="tmp/native/$(basename "${source%.cpp}").o"
  "$CXX" "${flags[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
"$CXX" "${flags[@]}" "${objects[@]}" tests/core.cpp -o tmp/core-test
tmp/core-test data/lab*.m tests/symbolic.m tests/plotting.m tests/manual_helpers.m
"$CXX" "${flags[@]}" "${objects[@]}" tests/robustness.cpp -o tmp/robustness-test
tmp/robustness-test
"$CXX" "${flags[@]}" -Ilib/DeviceSupport tests/device.cpp -o tmp/device-test
tmp/device-test
"$CXX" "${flags[@]}" -Ilib/UiSupport -Iinclude "${objects[@]}" tests/upgrades.cpp -o tmp/upgrades-test
tmp/upgrades-test

"$CXX" "${flags[@]}" "${objects[@]}" tests/recovery.cpp -o tmp/recovery-test
tmp/recovery-test

"$CXX" "${flags[@]}" "${objects[@]}" tests/interpreter.cpp -o tmp/interpreter-test
tmp/interpreter-test
