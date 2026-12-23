#!/bin/sh
# 逐 target 跑测试
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
cd "$ROOT"

echo "== lua =="
( cd "$ROOT" && LUA_CPATH="$ROOT/out/lua/?.so;;" lua tests/lua_rg.lua )

echo "== shell =="
sh tests/shell_rg.sh

echo "== sqlite =="
python3 - "$ROOT" <<'PY'
import sqlite3, sys, os
root = sys.argv[1]
db = sqlite3.connect(':memory:')
db.enable_load_extension(True)
db.load_extension(os.path.join(root, 'out', 'sqlite', 'rg.so'))
got = db.execute(r"select rg_search('hello', 'tests/fixture')").fetchone()[0]
assert 'hello world' in got, got
print("ok   rg_search")
n = db.execute(r"select rg_search_count('hello', 'tests/fixture')").fetchone()[0]
assert n == 1, n
print("ok   rg_search_count")
print("all sqlite tests passed")
PY
