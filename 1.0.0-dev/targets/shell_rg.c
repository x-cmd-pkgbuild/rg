/* fd 的 **shell 入口**（每个 target 一份文件）—— bash + zsh
 *
 *   bash: enable -f rg.so rg_search
 *   zsh : zmodload rg.so
 *
 *   rg_find [-t f|d|l|x|e] [-e exts] [-i] [--hidden|--no-hidden] pattern [path]
 *
 * 输出：匹配行（grep 那样的一行行，写到 stdout）。
 * 导出层在**运行时** dlopen；本文件不链接它。
 */
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *(*fn_new)(void);
typedef void (*fn_free)(void *);
typedef int32_t (*fn_set_flag)(void *, int32_t);
typedef int32_t (*fn_set_int)(void *, int32_t);
typedef int64_t (*fn_search)(void *, const char *, size_t, const char *, size_t,
                             uint8_t *, size_t);

static void *g_lib;
static fn_new p_new;
static fn_free p_free;
static fn_set_flag p_set_case_insensitive, p_set_invert, p_set_line_number,
    p_set_fixed_strings;
static fn_set_int p_set_max_count;
static fn_search p_search;

static const char *lib_ext(void) {
#if defined(__APPLE__)
    return "dylib";
#elif defined(_WIN32)
    return "dll";
#else
    return "so";
#endif
}

static void *try_open(const char *dir) {
    char cand[4096];
    snprintf(cand, sizeof cand, "%s/libx_rg.%s", dir, lib_ext());
    return dlopen(cand, RTLD_NOW | RTLD_LOCAL);
}

static int layer_ready(void) {
    if (g_lib) return 0;
    const char *env = getenv("XPKG_LIB_DIR");
    if (env && *env) {
        char buf[4096];
        snprintf(buf, sizeof buf, "%s", env);
        for (char *p = buf; p && *p;) {
            char *sep = strchr(p, ':');
            if (sep) *sep = 0;
            if (*p) {
                void *h = try_open(p);
                if (h) { g_lib = h; break; }
            }
            p = sep ? sep + 1 : NULL;
        }
    }
    if (!g_lib) {
        Dl_info info;
        if (dladdr((void *)&layer_ready, &info) && info.dli_fname) {
            char dir[4096];
            snprintf(dir, sizeof dir, "%s", info.dli_fname);
            char *slash = strrchr(dir, '/');
            if (slash) {
                *slash = 0;
                g_lib = try_open(dir);
                if (!g_lib) {
                    char up[4096];
                    snprintf(up, sizeof up, "%s/../lib", dir);
                    g_lib = try_open(up);
                }
            }
        }
    }
    if (!g_lib) return -1;
    p_new = (fn_new)dlsym(g_lib, "rg_new");
    p_free = (fn_free)dlsym(g_lib, "rg_free");
    p_set_case_insensitive = (fn_set_flag)dlsym(g_lib, "rg_set_case_insensitive");
    p_set_invert = (fn_set_flag)dlsym(g_lib, "rg_set_invert");
    p_set_line_number = (fn_set_flag)dlsym(g_lib, "rg_set_line_number");
    p_set_fixed_strings = (fn_set_flag)dlsym(g_lib, "rg_set_fixed_strings");
    p_set_max_count = (fn_set_int)dlsym(g_lib, "rg_set_max_count");
    p_search = (fn_search)dlsym(g_lib, "rg_search");
    if (!p_new || !p_free || !p_search) return -1;
    return 0;
}

/* ——— 共用的那一趟：argv 进去，匹配行出去 ——— */
static int rg_run(char **argv, int argc) {
    if (layer_ready() != 0) {
        fprintf(stderr, "rg_search: 找不到导出层（libx_rg.%s）\n", lib_ext());
        return 1;
    }
    const char *pattern = NULL, *path = NULL;
    int ci = 0, inv = 0, ln = 1, fs = 0, max = -1;

    for (int i = 0; i < argc; i++) {
        const char *a = argv[i];
        if (!a) continue;
        if (!strcmp(a, "-i")) { ci = 1; }
        else if (!strcmp(a, "-v")) { inv = 1; }
        else if (!strcmp(a, "-F")) { fs = 1; }
        else if (!strcmp(a, "-n")) { ln = 1; }
        else if (!strcmp(a, "--no-line-number")) { ln = 0; }
        else if (!strcmp(a, "-m") && i + 1 < argc) { max = atoi(argv[++i]); }
        else if (!pattern) { pattern = a; }
        else if (!path) { path = a; }
        else {
            fprintf(stderr, "rg_search: 用法: rg_search [-i] [-v] [-F] [-n|--no-line-number] "
                            "[-m max] pattern [path]\n");
            return 2;
        }
    }
    if (!pattern) {
        fprintf(stderr, "rg_search: 缺 pattern\n");
        return 2;
    }

    void *h = p_new();
    if (!h) return 1;
    p_set_case_insensitive(h, ci);
    p_set_invert(h, inv);
    p_set_line_number(h, ln);
    p_set_fixed_strings(h, fs);
    p_set_max_count(h, max);

    const char *pth = path ? path : ".";
    int64_t need = p_search(h, pattern, strlen(pattern), pth, strlen(pth), NULL, 0);
    if (need < 0) {
        p_free(h);
        fprintf(stderr, "rg_search: 搜索失败（码 %d）\n", (int)need);
        return 1;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)need + 1);
    if (!buf) { p_free(h); return 1; }
    int64_t got = p_search(h, pattern, strlen(pattern), pth, strlen(pth), buf, (size_t)need);
    p_free(h);
    if (got < 0) {
        free(buf);
        fprintf(stderr, "rg_search: 搜索失败（码 %d）\n", (int)got);
        return 1;
    }
    fwrite(buf, 1, (size_t)got, stdout);
    /* **必须 flush** —— bash 的重定向在 builtin 返回后才恢复 fd 1 */
    fflush(stdout);
    free(buf);
    return 0;
}

/* ============ bash ============ */
#ifndef NO_BASH
typedef struct word_desc {
    char *word;
    int flags;
} WORD_DESC;
typedef struct word_list {
    struct word_list *next;
    WORD_DESC *word;
} WORD_LIST;
typedef int sh_builtin_func_t(WORD_LIST *);

struct builtin_b {
    char *name;
    sh_builtin_func_t *function;
    int flags;
    char *const *long_doc;
    const char *short_doc;
    char *handle;
};

static int rg_fn(WORD_LIST *words) {
    char *argv[64];
    int argc = 0;
    for (WORD_LIST *w = words; w && w->word && argc < 63; w = w->next) {
        argv[argc++] = w->word->word;
    }
    argv[argc] = NULL;
    return rg_run(argv, argc);
}

/* `enable -f <so> <name>` 找的就是 <name>_struct */
__attribute__((visibility("default"))) struct builtin_b rg_search_struct = {
    (char *)"rg_search",
    &rg_fn,
    0x01,
    0,
    (char *)"rg_search —— 在进程内搜内容",
    0,
};
__attribute__((visibility("default"))) int rg_search_builtin_load(char *name) {
    (void)name;
    return 1;
}
#endif /* NO_BASH */

/* ============ zsh ============ */
#ifndef NO_ZSH
typedef struct module *Module;
typedef struct options *Options;
typedef struct hashnode {
    void *next;
    char *nam;
    int flags;
} HashNode;
typedef int (*HandlerFunc)(char *, char **, Options, int);

struct zbuiltin {
    HashNode node;
    HandlerFunc handlerfunc;
    int minargs, maxargs, funcid;
    char *optstr, *defopts;
};
typedef struct zbuiltin ZBuiltin;

struct zfeatures {
    ZBuiltin *bn_list;
    int bn_size;
    void *cd_list;
    int cd_size;
    void *mf_list;
    int mf_size;
    void *pd_list;
    int pd_size;
    int n_abstract;
};

/* 弱符号：宿主不提供时是 NULL，不影响 dlopen 成功 */
extern char **featuresarray(Module m, struct zfeatures *f) __attribute__((weak));
extern int handlefeatures(Module m, struct zfeatures *f, int **enables) __attribute__((weak));

static int rg_zbin(char *nam, char **args, Options ops, int func) {
    (void)nam;
    (void)ops;
    (void)func;
    char *argv[64];
    int argc = 0;
    if (args) {
        for (; args[argc] && argc < 63; argc++) argv[argc] = args[argc];
    }
    argv[argc] = NULL;
    return rg_run(argv, argc);
}

static ZBuiltin rg_bt = {
    {NULL, (char *)"rg_search", 0},
    rg_zbin,
    0,
    -1,
    0,
    (char *)"",
    NULL,
};
static struct zfeatures rg_feat = {&rg_bt, 1, NULL, 0, NULL, 0, NULL, 0, 0};

int setup_(Module m) { (void)m; return 0; }
int features_(Module m, char ***features) {
    if (!featuresarray) return 1;
    *features = featuresarray(m, &rg_feat);
    return 0;
}
int enables_(Module m, int **enables) {
    if (!handlefeatures) return 1;
    return handlefeatures(m, &rg_feat, enables);
}
int boot_(Module m) { (void)m; return 0; }
int cleanup_(Module m) {
    if (!handlefeatures) return 0;
    return handlefeatures(m, &rg_feat, NULL);
}
int finish_(Module m) { (void)m; return 0; }
#endif /* NO_ZSH */
