#!/bin/sh
# rg 的 **zsh 测试**（zsh 只认**裸名** ⇒ 路径走 module_path）
VDIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
zsh -c "module_path=($VDIR/out/shell); zmodload rg && rg_search 'hello' $VDIR/test/fixture" > /tmp/rg_zsh.out
[ -s /tmp/rg_zsh.out ] || { echo "FAIL zsh 没输出"; exit 1; }
echo "ok   zsh: zmodload rg ⇒ rg_search 有输出"
