# rg —— 把「搜内容」接成各宿主能直接调的能力

> rg 的引擎是 `grep-searcher` / `grep-regex` 这几个 crate（**不改上游一行**）。

## 能力

在文件或目录里按正则搜内容，输出与 grep 一样的文本（`path:line:text`）。

## filetree

```
rg/
├── README.md
├── build.sh
├── deps/                  ← sqlite 的头
└── 1.0.0-dev/
    ├── core/              ← **导出层**（Rust crate）
    │   ├── Cargo.toml
    │   └── src/lib.rs     ← 一份文件：rg_new / rg_set_* / rg_search
    ├── targets/           ← **每个 target 一份文件**
    │   ├── lua_rg.c
    │   ├── shell_rg.c
    │   └── sqlite_rg.c
    ├── test/              ← **每个 target 一份测试**
    └── docs/rg.md         ← 样例文档（AI 的参考）
```

## 跑通的例子（本机 macOS 实测）

### shell（bash）

```sh
enable -f rg.so rg_search
rg_search 'hello' .        # → ./a.txt:1:hello world
rg_search -i -v -F -m 10 'hello' .
```

### Lua

```lua
local rg = require("rg")
local hits = rg.search{ pattern = "hello", path = "." }   -- → { "./a.txt:1:hello world" }
rg.search{ pattern = "HELLO", path = ".", case_insensitive = true }
rg.search{ pattern = "hello", path = ".", invert = true }
rg.search{ pattern = "hello", path = ".", fixed_strings = true }
rg.search{ pattern = ".", path = ".", max_count = 10 }
```

### sqlite

```sql
.load ./rg.so
SELECT rg_search('hello', '.');         -- → ./a.txt:1:hello world
SELECT rg_search_count('hello', '.');   -- → 命中行数
```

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

## 编与测

```sh
sh build.sh
sh 1.0.0-dev/test/run.sh
```
