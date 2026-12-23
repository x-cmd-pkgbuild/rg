# rg 的 **python 测试**
import sys
import rg

out = rg.search("hello", sys.argv[1])
assert "hello world" in out, out
print("ok   python: rg.search ⇒ %d 字节" % len(out))
assert rg.search_count("hello", sys.argv[1]) >= 1
print("ok   python: rg.search_count")
