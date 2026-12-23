#!/bin/sh
# 逐 target 跑测试
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
VDIR="$(dirname "$HERE")"
cd "$VDIR"

echo "== lua =="
( cd "$VDIR" && LUA_CPATH="$VDIR/out/lua/?.so;;" lua test/lua_rg.lua )

echo "== shell =="
sh test/shell_rg.sh

echo "== zsh =="
sh test/zsh_rg.sh

echo "== node =="
if command -v node >/dev/null 2>&1 && [ -f "$VDIR/out/node/rg.node" ]; then
    node test/node_rg.js "$VDIR/out/node/rg.node" "$VDIR/test/fixture"
else
    echo "skip（没有 node 或没编 node target）"
fi

echo "== python =="
if [ -f "$VDIR/out/python/rg.so" ]; then
    PYTHONPATH="$VDIR/out/python" python3 test/python_rg.py "$VDIR/test/fixture"
else
    echo "skip（没编 python target）"
fi

echo "== duckdb =="
DUCK="${DUCKDB:-duckdb}"
if command -v "$DUCK" >/dev/null 2>&1 && [ -f "$VDIR/out/duckdb/rg.duckdb_extension" ]; then
    "$DUCK" -unsigned -c "LOAD '$VDIR/out/duckdb/rg.duckdb_extension'; SELECT rg_search('', '');" >/dev/null && echo "ok   duckdb: 扩展载得进去"
else
    echo "skip（没有 duckdb CLI）"
fi

echo "== sqlite =="
python3 - "$VDIR" <<'PY'
import sqlite3, sys, os
root = sys.argv[1]
db = sqlite3.connect(':memory:')
db.enable_load_extension(True)
db.load_extension(os.path.join(root, 'out', 'sqlite', 'rg.so'))
got = db.execute(r"select rg_search('hello', 'test/fixture')").fetchone()[0]
assert 'hello world' in got, got
print("ok   rg_search")
n = db.execute(r"select rg_search_count('hello', 'test/fixture')").fetchone()[0]
assert n == 1, n
print("ok   rg_search_count")
print("all sqlite tests passed")
PY
