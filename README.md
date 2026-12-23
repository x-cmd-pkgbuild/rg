# rg —— 把「搜内容」这个能力接进各宿主

> rg 的引擎是 [`ignore`](https://docs.rs/ignore) crate。这里做的只有一件事：
> **把它的语义面暴露成 C 函数，再让各宿主按自己的习惯调它。**
> 不改 rg 的源码，不重写它的 flag 解析。

## filetree

```
rg/
├── README.md              ← 本文件（样例 + filetree）
├── build.sh               ← 编全套产物
├── deps/                  ← sqlite 的头（sqlite3ext.h / sqlite3.h）
├── docs/
│   └── rg.md              ← **能力样例文档**（AI 的参考：导出函数 + 各 target 的用法）
├── export/                ← **导出层**（我们的代码；上游 crate 照用，语义不改）
│   ├── Cargo.toml
│   └── src/lib.rs         ← 一份文件：rg_new / rg_set_* / rg_find
├── targets/               ← **每个 target 一份文件**
│   ├── lua_rg.c           ← Lua 模块（require("rg")）
│   ├── shell_rg.c         ← bash + zsh 内建（enable -f rg.so rg_find）
│   └── sqlite_rg.c        ← sqlite 扩展（.load rg.so）
├── tests/                 ← **每个 target 一份测试**
│   ├── fixture/           ← 测试用的目录树
│   ├── lua_rg.lua
│   ├── shell_rg.sh
│   ├── sqlite_rg.sql
│   └── run.sh             ← 逐 target 跑
└── out/                   ← 编出来的产物（不入库）
    ├── lib/libx_rg.dylib  ← 导出层（能力本体）
    ├── lua/rg.so
    ├── shell/rg.so
    └── sqlite/rg.so
```

## 样例

### Lua

```lua
local rg = require("rg")
local paths = rg.find{ pattern = "\\.rs$", path = "." }
-- → { "./src/lib.rs", "./tests/lua_rg.lua" }
```

### shell（bash）

```sh
enable -f rg.so rg_find
rg_find '\.rs$' .
# → ./src/lib.rs
```

### sqlite

```sql
.load ./rg.so
SELECT rg_find('\.rs$', '.');
-- → ["src/lib.rs","tests/lua_rg.lua"]
```

## 契约（导出层导出的函数）

```c
void*  rg_new(void);
void   rg_free(void* h);
int32_t rg_set_types(void* h, const char* types, size_t n);       /* "f","d","l","x","e" */
int32_t rg_set_extensions(void* h, const char* exts, size_t n);   /* "rs,toml" */
int32_t rg_set_ignore_case(void* h, int32_t v);
int32_t rg_set_hidden(void* h, int32_t v);
int32_t rg_set_follow_links(void* h, int32_t v);
int32_t rg_set_max_depth(void* h, int32_t v);
int64_t rg_find(void* h, const char* pattern, size_t plen,
                const char* path, size_t pathlen,
                uint8_t* out, size_t cap);   /* 两段式；多值 = NUL 分隔 */
```

- 字符串参数 `(ptr, len)`（UTF-8，不要求 NUL 结尾）；
- `out == NULL` ⇒ 只问长度；否则写入至多 `cap` 字节，返回实写长度；
- 错误一律**负码**；**绝不 exit**；**panic 不穿边界**（`catch_unwind` + `panic = "unwind"`）；
- 输出缓冲**由调用方分配**（跨边界的 allocator 不打架）。

完整说明见 [docs/rg.md](docs/rg.md)。

## 编与测

```sh
sh build.sh          # 编导出层 + 三个 target
sh tests/run.sh      # 逐 target 跑测试
```
