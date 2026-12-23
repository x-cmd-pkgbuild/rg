//! rg 的**导出层** —— 把「搜内容」这个能力暴露成 C 函数。
//!
//! **形状 = 上游 API 的直通**：rg 的引擎是 `grep-searcher` / `grep-matcher` / `grep-regex`
//! 三个 crate，这里只是把它们的开关变成一串 `rg_set_*`，把搜索变成 `rg_search`。
//!
//! **约定**（mneme#9）：`(ptr,len)` 传字符串 · 两段式输出 · 多值 NUL 分隔 ·
//! 错误负码 · 不 exit · panic 不穿边界。

use grep_regex::{RegexMatcher, RegexMatcherBuilder};
use grep_searcher::{Searcher, SearcherBuilder, Sink, SinkMatch};
use std::ffi::c_void;
use std::panic::{catch_unwind, AssertUnwindSafe};

pub const ERR_ARG: i32 = -1;
pub const ERR_REGEX: i32 = -2;

struct Options {
    case_insensitive: bool,
    invert: bool,
    line_number: bool,
    fixed_strings: bool,
    max_count: Option<usize>,
}

impl Default for Options {
    fn default() -> Self {
        Options {
            case_insensitive: false,
            invert: false,
            line_number: true,
            fixed_strings: false,
            max_count: None,
        }
    }
}

unsafe fn bytes<'a>(p: *const u8, n: usize) -> &'a [u8] {
    if p.is_null() || n == 0 {
        &[]
    } else {
        std::slice::from_raw_parts(p, n)
    }
}

unsafe fn opt<'a>(h: *mut c_void) -> Option<&'a mut Options> {
    if h.is_null() {
        None
    } else {
        Some(&mut *(h as *mut Options))
    }
}

/// 两段式写出
unsafe fn emit(buf: &[u8], out: *mut u8, cap: usize) -> i64 {
    if out.is_null() {
        return buf.len() as i64;
    }
    let n = buf.len().min(cap);
    std::ptr::copy_nonoverlapping(buf.as_ptr(), out, n);
    n as i64
}

#[no_mangle]
pub extern "C" fn rg_new() -> *mut c_void {
    match catch_unwind(|| Box::into_raw(Box::new(Options::default())) as *mut c_void) {
        Ok(p) => p,
        Err(_) => std::ptr::null_mut(),
    }
}

#[no_mangle]
pub extern "C" fn rg_free(h: *mut c_void) {
    if h.is_null() {
        return;
    }
    let _ = catch_unwind(AssertUnwindSafe(|| unsafe {
        drop(Box::from_raw(h as *mut Options));
    }));
}

macro_rules! set_flag {
    ($name:ident, $field:ident) => {
        #[no_mangle]
        pub extern "C" fn $name(h: *mut c_void, v: i32) -> i32 {
            let r = catch_unwind(AssertUnwindSafe(|| unsafe {
                match opt(h) {
                    Some(o) => {
                        o.$field = v != 0;
                        0
                    }
                    None => ERR_ARG,
                }
            }));
            r.unwrap_or(ERR_ARG)
        }
    };
}

set_flag!(rg_set_case_insensitive, case_insensitive);
set_flag!(rg_set_invert, invert);
set_flag!(rg_set_line_number, line_number);
set_flag!(rg_set_fixed_strings, fixed_strings);

/// 最多匹配几条（`-1` ⇒ 不限）
#[no_mangle]
pub extern "C" fn rg_set_max_count(h: *mut c_void, v: i32) -> i32 {
    let r = catch_unwind(AssertUnwindSafe(|| unsafe {
        match opt(h) {
            Some(o) => {
                o.max_count = if v < 0 { None } else { Some(v as usize) };
                0
            }
            None => ERR_ARG,
        }
    }));
    r.unwrap_or(ERR_ARG)
}

/// 在 `path`（文件或目录）里搜 `pattern`（正则）。
///
/// 输出：与 grep 一样的文本（`path:line:text`，每行一条，行尾有 `\n`）。
/// 两段式：`out == NULL` ⇒ 只问需要多少字节。
#[no_mangle]
pub extern "C" fn rg_search(
    h: *mut c_void,
    pattern: *const u8,
    plen: usize,
    path: *const u8,
    pathlen: usize,
    out: *mut u8,
    cap: usize,
) -> i64 {
    let r = catch_unwind(AssertUnwindSafe(|| unsafe {
        let o = match opt(h) {
            Some(o) => o,
            None => return ERR_ARG as i64,
        };
        let pat = String::from_utf8_lossy(bytes(pattern, plen)).to_string();
        let target = String::from_utf8_lossy(bytes(path, pathlen)).to_string();
        let target = if target.trim().is_empty() { ".".to_string() } else { target };

        let pat = if o.fixed_strings { regex_escape(&pat) } else { pat };
        let mut rb = RegexMatcherBuilder::new();
        rb.case_insensitive(o.case_insensitive);
        rb.line_terminator(Some(b'\n'));
        let matcher: RegexMatcher = match rb.build(&pat) {
            Ok(m) => m,
            Err(_) => return ERR_REGEX as i64,
        };

        let mut sb = SearcherBuilder::new();
        sb.line_number(o.line_number);
        sb.invert_match(o.invert);
        let mut searcher: Searcher = sb.build();

        let mut buf: Vec<u8> = Vec::new();
        let p = std::path::Path::new(&target);
        if p.is_dir() {
            /* 目录 ⇒ 自己走（上游的 search_path 只吃文件） */
            let mut wb = ignore::WalkBuilder::new(p);
            wb.hidden(false).git_ignore(true).git_global(true).git_exclude(true).parents(true);
            for entry in wb.build().flatten() {
                if !entry.file_type().map(|t| t.is_file()).unwrap_or(false) {
                    continue;
                }
                let path = entry.path().to_string_lossy().to_string();
                let mut sink = TextSink {
                    path: &path,
                    buf: &mut buf,
                    line_number: o.line_number,
                    max_count: o.max_count,
                    count: 0,
                };
                if let Some(limit) = o.max_count {
                    if sink.count >= limit {
                        break;
                    }
                }
                let _ = searcher.search_path(&matcher, entry.path(), &mut sink);
                if let Some(limit) = o.max_count {
                    if sink.count >= limit {
                        break;
                    }
                }
            }
        } else {
            let mut sink = TextSink {
                path: &target,
                buf: &mut buf,
                line_number: o.line_number,
                max_count: o.max_count,
                count: 0,
            };
            let _ = searcher.search_path(&matcher, &target, &mut sink);
        }
        emit(&buf, out, cap)
    }));
    r.unwrap_or(ERR_ARG as i64)
}

/// 我们的 Sink：把匹配写成 grep 那样的一行行文本
struct TextSink<'a> {
    path: &'a str,
    buf: &'a mut Vec<u8>,
    line_number: bool,
    max_count: Option<usize>,
    count: usize,
}

impl Sink for TextSink<'_> {
    type Error = std::io::Error;

    fn matched(
        &mut self,
        _searcher: &Searcher,
        m: &SinkMatch<'_>,
    ) -> Result<bool, std::io::Error> {
        if let Some(limit) = self.max_count {
            if self.count >= limit {
                return Ok(false); /* 停 */
            }
        }
        self.count += 1;
        self.buf.extend_from_slice(self.path.as_bytes());
        self.buf.push(b':');
        if self.line_number {
            if let Some(n) = m.line_number() {
                self.buf.extend_from_slice(n.to_string().as_bytes());
                self.buf.push(b':');
            }
        }
        let bytes = m.bytes();
        self.buf.extend_from_slice(bytes);
        if !bytes.ends_with(b"\n") {
            self.buf.push(b'\n');
        }
        Ok(true)
    }
}

/// 把正则里的元字符转义（`-F` 固定字符串）
fn regex_escape(s: &str) -> String {
    let mut out = String::with_capacity(s.len() + 8);
    for c in s.chars() {
        if "\\.+*?()|[]{}^$#&-~".contains(c) {
            out.push('\\');
        }
        out.push(c);
    }
    out
}
