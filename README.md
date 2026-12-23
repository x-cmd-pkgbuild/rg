# rg —— 把「搜内容」接成各宿主能直接调的能力

> rg 的引擎是 `grep-searcher` / `grep-regex` 这几个 crate（**不改上游一行**）。

## 能力

在文件或目录里按正则搜内容，输出与 grep 一样的文本（`path:line:text`）。
一次调用 ≈ **1–100 ms** 那一档 ⇒ 值得在进程内做（省掉起进程）。

## filetree

```
rg/
├── README.md
├── build.sh
├── deps/                  ← sqlite / duckdb 的头
└── 1.0.0-dev/
    ├── core/              ← **导出层**（Rust crate）
    │   ├── Cargo.toml
    │   └── src/lib.rs     ← 一份文件：rg_new / rg_set_* / rg_search
    ├── targets/           ← **每个 target 一份文件**
    │   ├── lua_rg.c · shell_rg.c · sqlite_rg.c
    │   ├── duckdb_rg.c    ← rg.duckdb_extension
    │   ├── node_rg.c      ← require("rg")（node）
    │   └── python_rg.c    ← import rg
    ├── test/              ← **每个 target 一份测试**
    ├── bench/             ← **进程内 vs CLI** 的时间对照
    └── docs/rg.md         ← 样例文档（AI 的参考）
```

## 跑通的例子（本机 macOS 实测）

### bash

```sh
enable -f rg.so rg_search
rg_search 'hello' .        # → ./a.txt:1:hello world
rg_search -i -v -F -m 10 'hello' .
rg_search --no-line-number 'hello' .
```

### zsh（同一份 shell 入口）

```zsh
module_path=(/path/to/lib/shell)
zmodload rg
rg_search 'hello' .
```

### Lua

```lua
local rg = require("rg")
local hits = rg.search{ pattern = "hello", path = "." }     -- → { "./a.txt:1:hello world" }
rg.search{ pattern = "HELLO", path = ".", case_insensitive = true }
rg.search{ pattern = "hello", path = ".", invert = true }
rg.search{ pattern = "hello", path = ".", fixed_strings = true }
rg.search{ pattern = ".", path = ".", max_count = 10 }
rg.search{ pattern = "hello", path = ".", line_number = false }
local raw = rg.search_raw{ pattern = "hello", path = "." }   -- 原始文本
```

### node

```js
const rg = require("rg");
const hits = rg.search({ pattern: "hello", path: "." });    // → ["./a.txt:1:hello world"]
```

### python

```python
import rg
rg.search("hello", ".")          # → './a.txt:1:hello world\n'
rg.search_count("hello", ".")    # → 1
```

### sqlite

```sql
.load ./rg.so
SELECT rg_search('hello', '.');         -- → ./a.txt:1:hello world
SELECT rg_search_count('hello', '.');   -- → 命中行数
```

### duckdb

```sql
LOAD '/path/rg.duckdb_extension';    -- 要 -unsigned
SELECT rg_search('hello', '.');
```

实测：`rg_search('hello', 'rg/1.0.0-dev/test/fixture')` ⇒ `rg/1.0.0-dev/test/fixture/a.txt:1:hello world`。

## 契约（导出层导出的函数）

```c
void*  rg_new(void);
void   rg_free(void* h);
int32_t rg_set_case_insensitive(void* h, int32_t v);
int32_t rg_set_invert(void* h, int32_t v);
int32_t rg_set_line_number(void* h, int32_t v);
int32_t rg_set_fixed_strings(void* h, int32_t v);
int32_t rg_set_max_count(void* h, int32_t v);
int64_t rg_search(void* h, const char* pattern, size_t plen,
                  const char* path, size_t pathlen,
                  uint8_t* out, size_t cap);   /* 两段式；输出 = grep 那样的文本 */
```

目录会自己递归走（上游的 `search_path` 只吃文件）。

## 性能：进程内 vs CLI（本机 macOS 实测）

搜本仓的 fixture（20 次）：

| | 每次 |
|---|---|
| **进程内**（Lua → 导出层） | **0.53 ms** |
| **CLI**（上游自己的 `rg` 二进制） | **11.4 ms** |

⇒ 进程内 **21×**；CLI 那 11 ms 里绝大部分是**起进程 + 动态链接 + 退出**。

```sh
sh 1.0.0-dev/bench/bench.sh /path/to/rg 20 "$PWD/1.0.0-dev/test/fixture"
```

## 编与测

```sh
sh build.sh
sh 1.0.0-dev/test/run.sh
```
