# rg —— 能力样例文档

> 这份文档是 **AI 的参考**：想知道 rg 这个能力能干什么、怎么调，看这里。
> 契约 = **导出层导出的函数签名本身**（见下），不需要另找「参数表」。

## 能力：搜内容

rg 的引擎是 [`grep-searcher` / `grep-regex`](https://docs.rs/grep-searcher) 这几个 crate；
这里**不发明新形状、不写 CLI parser** —— 只是把它们的开关变成一串 `rg_set_*`，
把搜索变成 `rg_search`。

## 导出层（`libx_rg.<ext>`）

| 符号 | 签名 | 说明 |
|---|---|---|
| `rg_new` | `void* rg_new(void)` | 新建搜索器（句柄） |
| `rg_free` | `void rg_free(void* h)` | 释放 |
| `rg_set_case_insensitive` | `int32_t rg_set_case_insensitive(void* h, int32_t v)` | 忽略大小写 |
| `rg_set_invert` | `int32_t rg_set_invert(void* h, int32_t v)` | 反选（`-v`） |
| `rg_set_line_number` | `int32_t rg_set_line_number(void* h, int32_t v)` | 行号（默认 1） |
| `rg_set_fixed_strings` | `int32_t rg_set_fixed_strings(void* h, int32_t v)` | 固定字符串（`-F`） |
| `rg_set_max_count` | `int32_t rg_set_max_count(void* h, int32_t v)` | 最多几条（`-1` = 不限） |
| `rg_search` | `int64_t rg_search(void* h, const char* pattern, size_t plen, const char* path, size_t pathlen, uint8_t* out, size_t cap)` | 搜索（目录会自己走） |

**约定**（全部能力通用，见 mneme#9）：

- 字符串参数是 `(ptr, len)`（UTF-8，**不要求 NUL 结尾**）；
- `rg_search` **两段式**：`out == NULL` ⇒ 只问需要多少字节（返回 > 0）；否则写入至多 `cap` 字节并返回实写长度；
- 多值输出 = **NUL 分隔**的字节流（路径列表，每条一个 NUL）；
- 错误一律**负码**（`-1` 参数错、`-2` 正则不合法）；**绝不 exit**；**panic 不穿边界**；
- 内存：输出缓冲**由调用方分配**。

`pattern` 是**正则**；`path` 是文件或**目录**（目录会自己递归走）。
输出与 grep 一样：`path:line:text`，一行一条。

## 各 target 的样子

### Lua（`require("rg")`）

```lua
local rg = require("rg")

rg.search{ pattern = "foo", path = "." }                   --> { "a.txt:1:foo", ... }
rg.search{ pattern = "FOO", path = ".", case_insensitive = true }
rg.search{ pattern = "foo", path = ".", invert = true }
rg.search{ pattern = "foo", path = ".", fixed_strings = true }
rg.search{ pattern = "foo", path = ".", max_count = 10 }
rg.search_raw{ pattern = "foo", path = "." }               --> 原始文本
```

### shell（bash）

```sh
enable -f rg.so rg_search
rg_search 'foo' .
rg_search -i -v -F -m 10 'foo' .
rg_search --no-line-number 'foo' .
```

### sqlite（`.load rg.so`）

```sql
.load ./rg.so
SELECT rg_search('foo', '.');         --> 匹配文本（grep 那样的行）
SELECT rg_search_count('foo', '.');   --> 命中行数
```

函数名**带能力前缀**（sqlite 的函数名在连接的全局命名空间里）。

## 怎么找导出层

`XPKG_LIB_DIR`（冒号分隔的目录列表）→ 自己旁边 → 自己上一层 `lib/`。
