#!/bin/sh
# Compare checked-in oracles against the real CLI; no expected files are generated.
set -eu
app=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM

# Fail on any nonzero exit, unexpected diagnostic, or byte difference.
for name in normal_operation every_state thresholds system_off unexpected_input report midnight; do
    if [ "$name" = report ]; then
        "$app" "scenarios/$name.txt" --report > "$work/actual" 2> "$work/error"
    else
        TZ=UTC+8 "$app" "scenarios/$name.txt" > "$work/actual" 2> "$work/error"
    fi
    test ! -s "$work/error"
    diff -u "scenarios/$name.expected.txt" "$work/actual"
    printf 'PASS: scenario %s\n' "$name"
done
