#!/bin/sh
# Exercise the real CLI with isolated fixtures; never overwrite course scenarios.
set -eu
app=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM

# Hold the initial input for the missing tick and cross midnight in UTC.
cat > "$work/input" <<'DATA'
# Initial conditions with an inline comment.
start 1791331199
0 19.5 45 0x1 # heat
2 21.5 45 0x1
DATA
cat > "$work/expected" <<'DATA'
2026-10-06 23:59:59 state=HEATING temp=19.5 rh=45.0 leds=0x1 status=0x00000015
2026-10-07 00:00:00 state=HEATING temp=19.5 rh=45.0 leds=0x1 status=0x00000015
2026-10-07 00:00:01 state=OFF temp=21.5 rh=45.0 leds=0x0 status=0x00000010
DATA
TZ=UTC+8 "$app" "$work/input" > "$work/actual"
diff -u "$work/expected" "$work/actual"

# Thirty constant readings produce exactly one average and no trace lines.
printf 'start 0\n0 21 45 0x1\n29 21 45 0x1\n' > "$work/input"
"$app" "$work/input" --report > "$work/actual"
printf '1970-01-01 00:00:29 average=21.0000\n' > "$work/expected"
diff -u "$work/expected" "$work/actual"

# Reject duplicate/decreasing ticks, missing initial inputs, and invalid numbers.
for row in '0 21 45 1' '-1 21 45 1' '1 nan 45 1' '1 21 45 100000000' '1 21 45 1 junk'; do
    printf 'start 0\n0 21 45 1\n%s\n' "$row" > "$work/input"
    if "$app" "$work/input" > "$work/actual" 2> "$work/error"; then
        echo "FAIL: accepted malformed row: $row" >&2
        exit 1
    fi
done
printf 'start 0\n1 21 45 1\n' > "$work/input"
if "$app" "$work/input" > "$work/actual" 2> "$work/error"; then
    echo 'FAIL: accepted missing tick zero' >&2
    exit 1
fi
if "$app" "$work/input" --unknown > "$work/actual" 2> "$work/error"; then
    echo 'FAIL: accepted unknown option' >&2
    exit 1
fi
printf 'PASS: CLI replay, held inputs, UTC rollover, status, report, and errors\n'
