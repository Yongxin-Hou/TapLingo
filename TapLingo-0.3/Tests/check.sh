#!/bin/bash
set -euo pipefail
cd -- "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
bash -n Install.command
for case_name in core target highlight; do
    cc -std=c11 -I Sources "Tests/$case_name.c" -lm -o "$tmp/$case_name"
    "$tmp/$case_name"
done
node Tests/player.cjs
if [[ $(uname -s) == Linux ]]; then
    python3 Tests/installer.py
else
    printf '%s\n' 'Skipped installer simulation (Linux only).'
fi
