#!/bin/bash
# Build and run every local test: data/{one..five}[.memcheck], corner_data/{1..3}
# and tests/stress.cpp (random cross-check against std::map + leak counting).
set -u
cd "$(dirname "$0")/.."
mkdir -p build
printf '#pragma once\n#include "map.hpp"\n' > build/src.hpp   # corner tests include "src.hpp"
python3 tests/gen_debug_header.py > /dev/null

status=0
report() { if [ "$2" == "ok" ]; then echo "PASS  $1"; else echo "FAIL  $1"; status=1; fi; }

for t in one two three four five; do
  for suffix in "" ".memcheck"; do
    dir="data/${t}${suffix}"
    bin="build/bin_${t}${suffix//./_}"
    g++-13 -O2 -std=c++14 -I src -I data -o "$bin" "$dir/code.cpp" 2>/dev/null || { report "$dir (compile)" bad; continue; }
    work="build/work_${t}${suffix//./_}"
    rm -rf "$work"; mkdir -p "$work"
    ( cd "$work" && "../../$bin" > stdout.txt 2>&1 )
    out="$work/stdout.txt"
    [ -s "$work/1.out" ] && out="$work/1.out"
    [ -s "$work/testans_advance.out" ] && out="$work/testans_advance.out"
    if diff <(tr -d '\r' < "$out") <(tr -d '\r' < "$dir/answer.txt") > /dev/null; then
      report "$dir" ok
    else
      report "$dir" bad
    fi
  done
done

for c in 1 2 3; do
  g++-13 -O2 -std=c++20 -I build -I src -o "build/corner_$c" "corner_data/$c.cpp" 2>/dev/null || { report "corner_data/$c (compile)" bad; continue; }
  if [ "$(cd build && "./corner_$c")" == "$(tr -d '\r' < "corner_data/$c.ans")" ]; then
    report "corner_data/$c" ok
  else
    report "corner_data/$c" bad
  fi
done

g++-13 -O2 -std=c++14 -I build -I src -o build/stress tests/stress.cpp && build/stress && report "tests/stress.cpp" ok || report "tests/stress.cpp" bad
exit $status
