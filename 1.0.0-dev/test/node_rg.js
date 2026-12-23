// rg 的 **node 测试**
const m = { exports: {} };
process.dlopen(m, process.argv[2]);
const rg = m.exports;
const hits = rg.search({ pattern: "hello", path: process.argv[3] });
if (!Array.isArray(hits) || hits.length < 1) { console.error("FAIL 没命中"); process.exit(1); }
console.log("ok   node: rg.search ⇒ " + hits.length + " 行");
