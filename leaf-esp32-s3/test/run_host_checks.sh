#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
check_binary=$(mktemp /tmp/leaf-host-checks.XXXXXX)
trap 'rm -f "$check_binary"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror test/host_checks.cpp -o "$check_binary"
"$check_binary"
