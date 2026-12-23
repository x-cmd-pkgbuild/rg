-- rg 的 **sqlite 测试**
.load ./out/sqlite/rg.so
SELECT rg_search('hello', 'tests/fixture');
SELECT rg_search_count('hello', 'tests/fixture');
