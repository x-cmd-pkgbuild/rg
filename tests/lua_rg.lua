-- rg 的 **Lua 测试**
local rg = require("rg")

local function eq(a, b, what)
    if a ~= b then
        io.stderr:write("FAIL " .. what .. ": " .. tostring(a) .. " ~= " .. tostring(b) .. "\n")
        os.exit(1)
    end
    print("ok   " .. what)
end

-- ① 搜到 hello
local hits = rg.search{ pattern = "hello", path = "tests/fixture" }
eq(#hits, 1, "命中 1 行")
eq(hits[1]:find("hello world") ~= nil, true, "内容对")

-- ② 大小写
eq(#rg.search{ pattern = "HELLO", path = "tests/fixture" }, 0, "大写不命中")
eq(#rg.search{ pattern = "HELLO", path = "tests/fixture", case_insensitive = true }, 1, "-i 命中")

-- ③ 取反
eq(#rg.search{ pattern = "hello", path = "tests/fixture", invert = true }, 2, "-v 反选")

-- ④ 固定字符串
eq(#rg.search{ pattern = "hello world", path = "tests/fixture", fixed_strings = true }, 1, "-F 命中")

-- ⑤ 最多几条
eq(#rg.search{ pattern = ".", path = "tests/fixture", max_count = 1 }, 1, "-m 限一条")

-- ⑥ 原始文本
local raw = rg.search_raw{ pattern = "hello", path = "tests/fixture" }
eq(type(raw), "string", "search_raw 是字符串")

print("all lua tests passed")
