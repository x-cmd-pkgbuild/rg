-- rg 的 **duckdb 测试**
LOAD './out/duckdb/rg.duckdb_extension';
SELECT rg_search('hello', '1.0.0-dev/test/fixture');
