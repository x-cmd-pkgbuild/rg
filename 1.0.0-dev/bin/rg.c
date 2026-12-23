/* rg 的**薄 CLI**（我们自己写的壳）—— 一个包里**一份上游代码**
 *
 *   rg [-i] [-v] [-F] [-n|--no-line-number] [-m max] pattern [path]
 *
 * 直接用我们的导出层（C ABI）⇒ 不带上游自己的 CLI ⇒ 上游代码只一份。
 */
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *(*fn_new)(void);
typedef void (*fn_free)(void *);
typedef int32_t (*fn_set_flag)(void *, int32_t);
typedef int32_t (*fn_set_int)(void *, int32_t);
typedef int64_t (*fn_search)(void *, const char *, size_t, const char *, size_t,
                             uint8_t *, size_t);

int main(int argc, char **argv) {
    const char *pattern = NULL, *path = NULL;
    /* 上游 rg：**行号只在输出到终端时给**（管道里不给）⇒ 跟它一样 */
    int ci = 0, inv = 0, ln = isatty(1) ? 1 : 0, fs = 0, max = -1;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-i") || !strcmp(a, "--ignore-case")) ci = 1;
        else if (!strcmp(a, "-v") || !strcmp(a, "--invert-match")) inv = 1;
        else if (!strcmp(a, "-F") || !strcmp(a, "--fixed-strings")) fs = 1;
        else if (!strcmp(a, "-n") || !strcmp(a, "--line-number")) ln = 1;
        else if (!strcmp(a, "--no-line-number")) ln = 0;
        else if (!strcmp(a, "-m") && i + 1 < argc) max = atoi(argv[++i]);
        else if (!pattern) pattern = a;
        else if (!path) path = a;
        else { fprintf(stderr, "用法: rg [-i] [-v] [-F] [-n|--no-line-number] [-m max] pattern [path]\n"); return 2; }
    }
    if (!pattern) { fprintf(stderr, "缺 pattern\n"); return 2; }

    void *lib = dlopen("libx_rg.dylib", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libx_rg.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "找不到导出层（libx_rg）\n"); return 1; }
    fn_new p_new = (fn_new)dlsym(lib, "rg_new");
    fn_free p_free = (fn_free)dlsym(lib, "rg_free");
    fn_set_flag p_ci = (fn_set_flag)dlsym(lib, "rg_set_case_insensitive");
    fn_set_flag p_inv = (fn_set_flag)dlsym(lib, "rg_set_invert");
    fn_set_flag p_ln = (fn_set_flag)dlsym(lib, "rg_set_line_number");
    fn_set_flag p_fs = (fn_set_flag)dlsym(lib, "rg_set_fixed_strings");
    fn_set_int p_max = (fn_set_int)dlsym(lib, "rg_set_max_count");
    fn_search p_search = (fn_search)dlsym(lib, "rg_search");
    if (!p_new || !p_free || !p_search) { fprintf(stderr, "导出层缺符号\n"); return 1; }

    void *h = p_new();
    if (!h) return 1;
    if (p_ci) p_ci(h, ci);
    if (p_inv) p_inv(h, inv);
    if (p_ln) p_ln(h, ln);
    if (p_fs) p_fs(h, fs);
    if (p_max) p_max(h, max);

    const char *pth = path ? path : ".";
    int64_t need = p_search(h, pattern, strlen(pattern), pth, strlen(pth), NULL, 0);
    if (need < 0) { p_free(h); fprintf(stderr, "搜索失败（码 %d）\n", (int)need); return 1; }
    uint8_t *buf = (uint8_t *)malloc((size_t)need + 1);
    if (!buf) { p_free(h); return 1; }
    int64_t got = p_search(h, pattern, strlen(pattern), pth, strlen(pth), buf, (size_t)need);
    p_free(h);
    if (got < 0) { free(buf); fprintf(stderr, "搜索失败（码 %d）\n", (int)got); return 1; }
    fwrite(buf, 1, (size_t)got, stdout);
    free(buf);
    return 0;
}
