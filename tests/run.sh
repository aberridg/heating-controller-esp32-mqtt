#!/bin/sh
# Runs the unit tests on this computer. Needs a C++17 compiler; uses the one in .tools if there is one.
cd "$(dirname "$0")/.." || exit 1
if [ -x .tools/venv/bin/python ]; then cxx=".tools/venv/bin/python -m ziglang c++"; else cxx="${CXX:-g++}"; fi
mkdir -p build; rc=0
for t in tests/test_*.cpp; do
  out=build/$(basename "$t" .cpp)
  $cxx -std=c++17 -g -Wno-everything -o "$out" "$t" && echo "== $t" && "$out" || rc=1
done
exit $rc
