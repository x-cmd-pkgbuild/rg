/* rg 的 **python 入口**（每个 target 一份文件）
 *
 *   import rg
 *   rg.search("hello", ".")         -- str（匹配文本）
 *   rg.search_count("hello", ".")   -- int
 *
 * 导出层（`libx_rg.<ext>`）在**运行时** dlopen —— 本文件不链接它。
 */
#define PY_SSIZE_T_CLEAN
#include <Python.h>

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

/* find(pattern, path=".") → list[str] */
static PyObject *py_find(PyObject *self, PyObject *args) {
    (void)self;
    const char *pattern = NULL, *path = ".";
    if (!PyArg_ParseTuple(args, "s|s", &pattern, &path)) return NULL;
    if (layer_ready() != 0) {
        PyErr_SetString(PyExc_RuntimeError, "rg: 找不到导出层");
        return NULL;
    }
    void *h = p_new();
    if (!h) return PyErr_NoMemory();
    p_set_case_insensitive(h, 0);
    p_set_invert(h, 0);
    p_set_line_number(h, 1);
    p_set_fixed_strings(h, 0);
    p_set_max_count(h, -1);
    int64_t need = p_search(h, pattern, strlen(pattern), path, strlen(path), NULL, 0);
    if (need < 0) { p_free(h); PyErr_SetString(PyExc_RuntimeError, "rg: 搜索失败"); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)need + 1);
    if (!buf) { p_free(h); return PyErr_NoMemory(); }
    int64_t got = p_search(h, pattern, strlen(pattern), path, strlen(path), buf, (size_t)need);
    p_free(h);
    if (got < 0) { free(buf); PyErr_SetString(PyExc_RuntimeError, "rg: 搜索失败"); return NULL; }
    PyObject *out = PyUnicode_FromStringAndSize((const char *)buf, (Py_ssize_t)got);
    free(buf);
    return out;
}

/* find_count(pattern, path=".") → int */
static PyObject *py_find_count(PyObject *self, PyObject *args) {
    (void)self;
    const char *pattern = NULL, *path = ".";
    if (!PyArg_ParseTuple(args, "s|s", &pattern, &path)) return NULL;
    if (layer_ready() != 0) {
        PyErr_SetString(PyExc_RuntimeError, "rg: 找不到导出层");
        return NULL;
    }
    void *h = p_new();
    if (!h) return PyErr_NoMemory();
    p_set_case_insensitive(h, 0);
    p_set_invert(h, 0);
    p_set_line_number(h, 1);
    p_set_fixed_strings(h, 0);
    p_set_max_count(h, -1);
    int64_t need = p_search(h, pattern, strlen(pattern), path, strlen(path), NULL, 0);
    if (need < 0) { p_free(h); PyErr_SetString(PyExc_RuntimeError, "rg: 搜索失败"); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)need + 1);
    int64_t got = p_search(h, pattern, strlen(pattern), path, strlen(path), buf, (size_t)need);
    p_free(h);
    if (got < 0) { free(buf); PyErr_SetString(PyExc_RuntimeError, "rg: 搜索失败"); return NULL; }
    int count = 0;
    for (size_t i = 0; i < (size_t)got; i++) if (buf[i] == '\n') count++;
    free(buf);
    return PyLong_FromLong(count);
}

static PyMethodDef methods[] = {
    {"search", py_find, METH_VARARGS, "搜内容 → str"},
    {"search_count", py_find_count, METH_VARARGS, "搜内容 → 命中行数"},
    {NULL, NULL, 0, NULL},
};

static struct PyModuleDef module = {
    PyModuleDef_HEAD_INIT, "rg", "rg —— 搜内容", -1, methods,
};

PyMODINIT_FUNC PyInit_rg(void) { return PyModule_Create(&module); }
