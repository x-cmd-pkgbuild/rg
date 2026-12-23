#!/bin/sh
# rg 的 **shell 测试**
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
VDIR="$(dirname "$HERE")"

enable -f "$VDIR/out/shell/rg.so" rg_search

out=$(rg_search 'hello' "$HERE/fixture")
case "$out" in
    *hello*) echo "ok   命中 hello" ;;
    *) echo "FAIL 没命中: $out"; exit 1 ;;
esac

n=$(rg_search 'hello' "$HERE/fixture" | wc -l | tr -d ' ')
[ "$n" = "1" ] || { echo "FAIL 行数不对: $n"; exit 1; }
echo "ok   行数 = 1"

n=$(rg_search 'HELLO' "$HERE/fixture" | wc -l | tr -d ' ')
[ "$n" = "0" ] || { echo "FAIL 大写不该命中"; exit 1; }
n=$(rg_search -i 'HELLO' "$HERE/fixture" | wc -l | tr -d ' ')
[ "$n" = "1" ] || { echo "FAIL -i 该命中"; exit 1; }
echo "ok   -i"

echo "all shell tests passed"
