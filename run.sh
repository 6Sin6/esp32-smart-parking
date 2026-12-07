#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-g++}" -std=c++11 -Wall -Wextra -Wconversion -Wsign-conversion -Werror -pedantic \
  -fsanitize=undefined -fno-sanitize-recover=all -Itests/fake -x c++ \
  firmware/SmartParking/SmartParking.ino tests/test_smart_parking.cpp -o "$tmp/test_smart_parking"
"$tmp/test_smart_parking"
