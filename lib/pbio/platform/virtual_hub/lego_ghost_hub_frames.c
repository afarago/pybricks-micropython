// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Pybricks Authors / lego-ghost-hub

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "py/mpconfig.h"
#include "py/misc.h"
#include "py/qstr.h"
#include "py/obj.h"
#include "py/objfun.h"
#include "py/runtime.h"
#include "py/bc.h"
#include "py/bc0.h"
#include "py/profile.h"
#include "py/lexer.h"
#include "py/parse.h"
#include "py/compile.h"
#include "lego_ghost_hub_frames.h"
#include <pbsys/host.h>
#include <pbsys/status.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

EM_JS(int, js_should_capture_globals, (int line, int stack_depth), {
    if (typeof Module !== 'undefined' && Module.shouldCaptureGlobals) {
        return Module.shouldCaptureGlobals(line, stack_depth) ? 1 : 0;
    }
    return 0;
});

EM_ASYNC_JS(void, js_bridge_report_frame, (int line, const char *func_name, const int *call_stack, const char *const *call_stack_funcs, int stack_depth, const char *globals_json, const char *locals_json), {
    var funcName = UTF8ToString(func_name);
    var stackArr = [];
    var stackFuncsArr = [];
    if (call_stack && stack_depth > 0) {
        for (var i = 0; i < stack_depth; i++) {
            stackArr.push(HEAP32[(call_stack >> 2) + i]);
            var fnPtr = call_stack_funcs ? HEAPU32[(call_stack_funcs >> 2) + i] : 0;
            stackFuncsArr.push(fnPtr ? UTF8ToString(fnPtr) : '<module>');
        }
    }
    var globalsArr;
    if (globals_json) {
        try {
            globalsArr = JSON.parse(UTF8ToString(globals_json));
        } catch (e) {
            globalsArr = [];
        }
    }
    var localsArr;
    if (locals_json) {
        try {
            localsArr = JSON.parse(UTF8ToString(locals_json));
        } catch (e) {
            localsArr = [];
        }
    }
    var frameData = {
        line: line,
        function: funcName,
        callStack: stackArr,
        callStackFunctions: stackFuncsArr,
        stackDepth: stack_depth
    };
    if (globalsArr) {
        frameData.globals = globalsArr;
    }
    if (localsArr) {
        frameData.locals = localsArr;
    }

    if (typeof Module !== 'undefined' && Module.reportFrame) {
        Module.reportFrame(line, funcName, stackArr, stack_depth, stackFuncsArr, globalsArr, localsArr);
    } else if (typeof window !== 'undefined' && window.wasmHubFrameCallback) {
        window.wasmHubFrameCallback(frameData);
    }

    if (typeof Module !== 'undefined' && Module.beforeLineStep) {
        await Module.beforeLineStep(frameData);
    } else if (typeof window !== 'undefined' && window.wasmHubBeforeLineCallback) {
        await window.wasmHubBeforeLineCallback(frameData);
    }
});
#else
static int js_should_capture_globals(int line, int stack_depth) {
    (void)line;
    (void)stack_depth;
    return 0;
}

static void js_bridge_report_frame(int line, const char *func_name, const int *call_stack, const char *const *call_stack_funcs, int stack_depth, const char *globals_json, const char *locals_json) {
    (void)line;
    (void)func_name;
    (void)call_stack;
    (void)call_stack_funcs;
    (void)stack_depth;
    (void)globals_json;
    (void)locals_json;
}
#endif

#if defined(__EMSCRIPTEN__)
static const char *lgh_build_globals_json(void);
static const char *lgh_build_locals_json(void);
#endif

void report_frame(int line, const char *function, int *call_stack, const char **call_stack_funcs, int stack_depth) {
    const char *globals_json = NULL;
    const char *locals_json = NULL;
    #if defined(__EMSCRIPTEN__)
    if (js_should_capture_globals(line, stack_depth)) {
        globals_json = lgh_build_globals_json();
        locals_json = lgh_build_locals_json();
    }
    #endif
    js_bridge_report_frame(line, function, call_stack, call_stack_funcs, stack_depth, globals_json, locals_json);
}

static volatile bool pause_requested = false;
static int last_trace_line = 0;
static const char *last_trace_func = "<module>";
static int last_trace_stack[64];
static const char *last_trace_stack_funcs[64];
static int last_trace_depth = 0;
#if MICROPY_PY_SYS_SETTRACE
static mp_code_state_t *last_trace_code_state = NULL;
#endif

#if defined(__EMSCRIPTEN__)
typedef struct {
    char *buf;
    size_t cap;
    size_t len;
    bool truncated;
} lgh_buf_t;

static void lgh_buf_append_strn(lgh_buf_t *b, const char *str, size_t n) {
    if (b->len + 1 >= b->cap) {
        b->truncated = true;
        return;
    }
    size_t avail = b->cap - 1 - b->len;
    if (n > avail) {
        n = avail;
        b->truncated = true;
    }
    memcpy(b->buf + b->len, str, n);
    b->len += n;
    b->buf[b->len] = '\0';
}

static void lgh_buf_append_char(lgh_buf_t *b, char c) {
    lgh_buf_append_strn(b, &c, 1);
}

static void lgh_buf_append_json_str(lgh_buf_t *b, const char *str, size_t n) {
    static const char hex[] = "0123456789abcdef";
    lgh_buf_append_char(b, '"');
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)str[i];
        if (c == '"') {
            lgh_buf_append_strn(b, "\\\"", 2);
        } else if (c == '\\') {
            lgh_buf_append_strn(b, "\\\\", 2);
        } else if (c == '\n') {
            lgh_buf_append_strn(b, "\\n", 2);
        } else if (c == '\r') {
            lgh_buf_append_strn(b, "\\r", 2);
        } else if (c == '\t') {
            lgh_buf_append_strn(b, "\\t", 2);
        } else if (c < 0x20) {
            char esc[6] = { '\\', 'u', '0', '0', hex[(c >> 4) & 0xf], hex[c & 0xf] };
            lgh_buf_append_strn(b, esc, 6);
        } else {
            lgh_buf_append_char(b, (char)c);
        }
    }
    lgh_buf_append_char(b, '"');
}

static void lgh_print_strn(void *data, const char *str, size_t len) {
    lgh_buf_append_strn((lgh_buf_t *)data, str, len);
}

static char globals_json_buf[16384];

static const char *lgh_build_globals_json(void) {
    lgh_buf_t out = { .buf = globals_json_buf, .cap = sizeof(globals_json_buf), .len = 0, .truncated = false };
    out.buf[0] = '\0';
    lgh_buf_append_char(&out, '[');

    mp_obj_dict_t *globals = mp_globals_get();
    if (globals) {
        mp_map_t *map = &globals->map;
        bool first = true;
        int count = 0;
        for (size_t i = 0; i < map->alloc && count < 64; i++) {
            if (!mp_map_slot_is_filled(map, i)) {
                continue;
            }
            mp_obj_t key = map->table[i].key;
            mp_obj_t val = map->table[i].value;
            if (!mp_obj_is_str(key)) {
                continue;
            }
            size_t key_len = 0;
            const char *key_str = mp_obj_str_get_data(key, &key_len);
            if (key_len >= 2 && key_str[0] == '_' && key_str[1] == '_') {
                continue;
            }
            if (mp_obj_is_type(val, &mp_type_module)) {
                continue;
            }

            const char *type_name = mp_obj_get_type_str(val);
            char val_buf[128];
            val_buf[0] = '\0';
            lgh_buf_t vb = { .buf = val_buf, .cap = sizeof(val_buf), .len = 0, .truncated = false };
            mp_print_t print = { .data = &vb, .print_strn = lgh_print_strn };
            nlr_buf_t nlr;
            if (nlr_push(&nlr) == 0) {
                mp_obj_print_helper(&print, val, PRINT_REPR);
                nlr_pop();
            } else {
                vb.len = 0;
                vb.buf[0] = '\0';
                lgh_buf_append_strn(&vb, "<error>", 7);
            }
            if (vb.truncated && vb.cap > 4) {
                vb.buf[vb.cap - 4] = '.';
                vb.buf[vb.cap - 3] = '.';
                vb.buf[vb.cap - 2] = '.';
                vb.buf[vb.cap - 1] = '\0';
                vb.len = vb.cap - 1;
            }

            // Leave room for closing ']'
            if (out.len + 256 >= out.cap) {
                break;
            }
            if (!first) {
                lgh_buf_append_char(&out, ',');
            }
            first = false;
            lgh_buf_append_strn(&out, "{\"name\":", 8);
            lgh_buf_append_json_str(&out, key_str, key_len);
            lgh_buf_append_strn(&out, ",\"type\":", 8);
            lgh_buf_append_json_str(&out, type_name, strlen(type_name));
            lgh_buf_append_strn(&out, ",\"value\":", 9);
            lgh_buf_append_json_str(&out, vb.buf, vb.len);
            lgh_buf_append_char(&out, '}');
            count++;
        }
    }

    lgh_buf_append_char(&out, ']');
    return globals_json_buf;
}

static char locals_json_buf[8192];

static void lgh_append_int(lgh_buf_t *b, int value) {
    char tmp[16];
    int n = snprintf(tmp, sizeof(tmp), "%d", value);
    if (n > 0) {
        lgh_buf_append_strn(b, tmp, (size_t)n);
    }
}

static const char *lgh_build_locals_json(void) {
    lgh_buf_t out = { .buf = locals_json_buf, .cap = sizeof(locals_json_buf), .len = 0, .truncated = false };
    out.buf[0] = '\0';
    lgh_buf_append_char(&out, '[');

    #if MICROPY_PY_SYS_SETTRACE
    const mp_code_state_t *cs = last_trace_code_state;
    if (cs && last_trace_func && strcmp(last_trace_func, "<module>") != 0 && cs->n_state > 0) {
        const mp_obj_t *fastn = &cs->state[cs->n_state - 1];
        size_t max_slots = cs->n_state < 32 ? cs->n_state : 32;
        bool first = true;
        for (size_t i = 0; i < max_slots; i++) {
            const mp_obj_t *slot_ptr = &fastn[-(ptrdiff_t)i];
            if (slot_ptr <= cs->sp) {
                break;
            }
            mp_obj_t val = *slot_ptr;
            if (val == MP_OBJ_NULL || val == MP_OBJ_SENTINEL || val == MP_OBJ_STOP_ITERATION) {
                continue;
            }
            // Leave room for closing ']'
            if (out.len + 256 >= out.cap) {
                break;
            }

            const char *type_name = mp_obj_get_type_str(val);
            char val_buf[128];
            val_buf[0] = '\0';
            lgh_buf_t vb = { .buf = val_buf, .cap = sizeof(val_buf), .len = 0, .truncated = false };
            mp_print_t print = { .data = &vb, .print_strn = lgh_print_strn };
            nlr_buf_t nlr;
            if (nlr_push(&nlr) == 0) {
                mp_obj_print_helper(&print, val, PRINT_REPR);
                nlr_pop();
            } else {
                vb.len = 0;
                vb.buf[0] = '\0';
                lgh_buf_append_strn(&vb, "<error>", 7);
            }
            if (vb.truncated && vb.cap > 4) {
                vb.buf[vb.cap - 4] = '.';
                vb.buf[vb.cap - 3] = '.';
                vb.buf[vb.cap - 2] = '.';
                vb.buf[vb.cap - 1] = '\0';
                vb.len = vb.cap - 1;
            }

            if (!first) {
                lgh_buf_append_char(&out, ',');
            }
            first = false;
            lgh_buf_append_strn(&out, "{\"slot\":", 8);
            lgh_append_int(&out, (int)i);
            lgh_buf_append_strn(&out, ",\"type\":", 8);
            lgh_buf_append_json_str(&out, type_name, strlen(type_name));
            lgh_buf_append_strn(&out, ",\"value\":", 9);
            lgh_buf_append_json_str(&out, vb.buf, vb.len);
            lgh_buf_append_char(&out, '}');
        }
    }
    #endif

    lgh_buf_append_char(&out, ']');
    return locals_json_buf;
}

static char var_edit_result_buf[512];

static const char *lgh_format_error_json(const char *err_msg) {
    lgh_buf_t out = { .buf = var_edit_result_buf, .cap = sizeof(var_edit_result_buf), .len = 0, .truncated = false };
    out.buf[0] = '\0';
    lgh_buf_append_strn(&out, "{\"error\":", 9);
    lgh_buf_append_json_str(&out, err_msg, strlen(err_msg));
    lgh_buf_append_char(&out, '}');
    return var_edit_result_buf;
}

static const char *lgh_format_var_result_json(mp_obj_t val) {
    const char *type_name = mp_obj_get_type_str(val);
    char val_buf[192];
    val_buf[0] = '\0';
    lgh_buf_t vb = { .buf = val_buf, .cap = sizeof(val_buf), .len = 0, .truncated = false };
    mp_print_t print = { .data = &vb, .print_strn = lgh_print_strn };
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_obj_print_helper(&print, val, PRINT_REPR);
        nlr_pop();
    } else {
        vb.len = 0;
        vb.buf[0] = '\0';
        lgh_buf_append_strn(&vb, "<error>", 7);
    }
    if (vb.truncated && vb.cap > 4) {
        vb.buf[vb.cap - 4] = '.';
        vb.buf[vb.cap - 3] = '.';
        vb.buf[vb.cap - 2] = '.';
        vb.buf[vb.cap - 1] = '\0';
        vb.len = vb.cap - 1;
    }

    lgh_buf_t out = { .buf = var_edit_result_buf, .cap = sizeof(var_edit_result_buf), .len = 0, .truncated = false };
    out.buf[0] = '\0';
    lgh_buf_append_strn(&out, "{\"type\":", 8);
    lgh_buf_append_json_str(&out, type_name, strlen(type_name));
    lgh_buf_append_strn(&out, ",\"value\":", 9);
    lgh_buf_append_json_str(&out, vb.buf, vb.len);
    lgh_buf_append_char(&out, '}');
    return var_edit_result_buf;
}

static void lgh_populate_locals_dict(mp_obj_dict_t *dict, const char *local_names_csv) {
    #if MICROPY_PY_SYS_SETTRACE
    if (!dict || !local_names_csv || !local_names_csv[0]) {
        return;
    }
    mp_code_state_t *cs = last_trace_code_state;
    if (!cs || !last_trace_func || strcmp(last_trace_func, "<module>") == 0 || cs->n_state == 0) {
        return;
    }
    mp_obj_t *fastn = &cs->state[cs->n_state - 1];
    size_t max_slots = cs->n_state < 32 ? cs->n_state : 32;
    const char *p = local_names_csv;
    for (size_t slot = 0; slot < max_slots && *p != '\0'; slot++) {
        const char *comma = strchr(p, ',');
        size_t name_len = comma ? (size_t)(comma - p) : strlen(p);
        if (name_len > 0) {
            mp_obj_t *slot_ptr = &fastn[-(ptrdiff_t)slot];
            if (slot_ptr <= cs->sp) {
                break;
            }
            mp_obj_t val = *slot_ptr;
            if (val != MP_OBJ_NULL && val != MP_OBJ_SENTINEL && val != MP_OBJ_STOP_ITERATION) {
                mp_obj_dict_store(MP_OBJ_FROM_PTR(dict), mp_obj_new_str(p, name_len), val);
            }
        }
        if (!comma) {
            break;
        }
        p = comma + 1;
    }
    #else
    (void)dict;
    (void)local_names_csv;
    #endif
}

static bool lgh_eval_expr(const char *expr, const char *local_names_csv, mp_obj_t *out_val, char *err_buf, size_t err_cap) {
    if (!expr || !expr[0]) {
        snprintf(err_buf, err_cap, "Empty expression");
        return false;
    }

    #if MICROPY_PY_SYS_SETTRACE
    mp_obj_t saved_trace = MP_STATE_THREAD(prof_trace_callback);
    MP_STATE_THREAD(prof_trace_callback) = MP_OBJ_NULL;
    #endif

    mp_obj_dict_t *orig_globals = mp_globals_get();
    bool pushed_eval_globals = false;
    bool ok = false;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        if (orig_globals && local_names_csv && local_names_csv[0]) {
            mp_obj_t copy_obj = mp_obj_dict_copy(MP_OBJ_FROM_PTR(orig_globals));
            mp_obj_dict_t *eval_dict = MP_OBJ_TO_PTR(copy_obj);
            lgh_populate_locals_dict(eval_dict, local_names_csv);
            mp_globals_set(eval_dict);
            pushed_eval_globals = true;
        }
        qstr src = qstr_from_str("<debug>");
        mp_lexer_t *lex = mp_lexer_new_from_str_len(src, expr, strlen(expr), 0);
        mp_parse_tree_t parse_tree = mp_parse(lex, MP_PARSE_EVAL_INPUT);
        mp_obj_t module_fun = mp_compile(&parse_tree, src, false);
        *out_val = mp_call_function_0(module_fun);
        nlr_pop();
        ok = true;
    } else {
        err_buf[0] = '\0';
        lgh_buf_t eb = { .buf = err_buf, .cap = err_cap, .len = 0, .truncated = false };
        mp_print_t print = { .data = &eb, .print_strn = lgh_print_strn };
        mp_obj_print_exception(&print, MP_OBJ_FROM_PTR(nlr.ret_val));
        // Trim trailing newlines so error renders cleanly on a single line.
        while (eb.len > 0 && (eb.buf[eb.len - 1] == '\n' || eb.buf[eb.len - 1] == '\r')) {
            eb.buf[--eb.len] = '\0';
        }
        if (eb.len == 0) {
            snprintf(err_buf, err_cap, "Failed to evaluate expression");
        }
    }

    if (pushed_eval_globals) {
        mp_globals_set(orig_globals);
    }

    #if MICROPY_PY_SYS_SETTRACE
    MP_STATE_THREAD(prof_trace_callback) = saved_trace;
    #endif

    return ok;
}

EMSCRIPTEN_KEEPALIVE
const char *lego_ghost_hub_eval_expr(const char *expr, const char *local_names_csv) {
    mp_obj_t val = MP_OBJ_NULL;
    char err_buf[256];
    if (!lgh_eval_expr(expr, local_names_csv, &val, err_buf, sizeof(err_buf))) {
        return lgh_format_error_json(err_buf);
    }
    return lgh_format_var_result_json(val);
}

EMSCRIPTEN_KEEPALIVE
const char *lego_ghost_hub_set_global(const char *name, const char *expr, const char *local_names_csv) {
    if (!name || !name[0]) {
        return lgh_format_error_json("Missing global variable name");
    }
    mp_obj_dict_t *globals = mp_globals_get();
    if (!globals) {
        return lgh_format_error_json("No active globals dictionary");
    }
    mp_obj_t val = MP_OBJ_NULL;
    char err_buf[256];
    if (!lgh_eval_expr(expr, local_names_csv, &val, err_buf, sizeof(err_buf))) {
        return lgh_format_error_json(err_buf);
    }
    mp_obj_dict_store(MP_OBJ_FROM_PTR(globals), mp_obj_new_str(name, strlen(name)), val);
    return lgh_format_var_result_json(val);
}

EMSCRIPTEN_KEEPALIVE
const char *lego_ghost_hub_set_local(int slot, const char *expr, const char *local_names_csv) {
    #if MICROPY_PY_SYS_SETTRACE
    mp_code_state_t *cs = last_trace_code_state;
    if (!cs || !last_trace_func || strcmp(last_trace_func, "<module>") == 0 || cs->n_state == 0) {
        return lgh_format_error_json("No active function frame");
    }
    if (slot < 0 || (size_t)slot >= cs->n_state || (size_t)slot >= 32) {
        return lgh_format_error_json("Invalid local slot index");
    }
    mp_obj_t *fastn = &cs->state[cs->n_state - 1];
    mp_obj_t *slot_ptr = &fastn[-(ptrdiff_t)slot];
    if (slot_ptr <= cs->sp) {
        return lgh_format_error_json("Local slot is not active");
    }
    mp_obj_t val = MP_OBJ_NULL;
    char err_buf[256];
    if (!lgh_eval_expr(expr, local_names_csv, &val, err_buf, sizeof(err_buf))) {
        return lgh_format_error_json(err_buf);
    }
    *slot_ptr = val;
    return lgh_format_var_result_json(val);
    #else
    (void)slot;
    (void)expr;
    (void)local_names_csv;
    return lgh_format_error_json("Local editing requires MICROPY_PY_SYS_SETTRACE");
    #endif
}

#define LGH_MAX_BP_CONDS 64

typedef struct {
    int line;
    char cond[256];
    char local_names[256];
    char log_msg[256];
    int hit_mode;   // 0 = none, 1 = ==, 2 = >=, 3 = %
    int hit_target;
    int hit_count;
} lgh_bp_cond_t;

static lgh_bp_cond_t bp_conditions[LGH_MAX_BP_CONDS];
static int bp_condition_count = 0;
static volatile bool bp_step_mode = false;

static lgh_bp_cond_t *lgh_find_bp_condition(int line) {
    for (int i = 0; i < bp_condition_count; i++) {
        if (bp_conditions[i].line == line) {
            return &bp_conditions[i];
        }
    }
    return NULL;
}

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_set_step_mode(int enabled) {
    bp_step_mode = (enabled != 0);
}

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_clear_breakpoint_conditions(void) {
    bp_condition_count = 0;
}

static void lgh_emit_logpoint(const char *tmpl, const char *local_names_csv) {
    char out_buf[512];
    out_buf[0] = '\0';
    lgh_buf_t out = { .buf = out_buf, .cap = sizeof(out_buf), .len = 0, .truncated = false };

    const char *p = tmpl;
    while (*p != '\0') {
        if (*p == '{') {
            if (*(p + 1) == '{') {
                lgh_buf_append_char(&out, '{');
                p += 2;
                continue;
            }
            const char *close = strchr(p + 1, '}');
            if (!close) {
                lgh_buf_append_strn(&out, p, strlen(p));
                break;
            }
            char expr[256];
            size_t expr_len = (size_t)(close - (p + 1));
            if (expr_len >= sizeof(expr)) {
                expr_len = sizeof(expr) - 1;
            }
            memcpy(expr, p + 1, expr_len);
            expr[expr_len] = '\0';

            mp_obj_t val = MP_OBJ_NULL;
            char err_buf[128];
            if (lgh_eval_expr(expr, local_names_csv, &val, err_buf, sizeof(err_buf))) {
                char val_buf[192];
                val_buf[0] = '\0';
                lgh_buf_t vb = { .buf = val_buf, .cap = sizeof(val_buf), .len = 0, .truncated = false };
                mp_print_t print = { .data = &vb, .print_strn = lgh_print_strn };
                nlr_buf_t nlr;
                if (nlr_push(&nlr) == 0) {
                    mp_obj_print_helper(&print, val, PRINT_STR);
                    nlr_pop();
                } else {
                    vb.len = 0;
                    vb.buf[0] = '\0';
                    lgh_buf_append_strn(&vb, "<error>", 7);
                }
                lgh_buf_append_strn(&out, vb.buf, vb.len);
            } else {
                lgh_buf_append_strn(&out, "<", 1);
                lgh_buf_append_strn(&out, err_buf, strlen(err_buf));
                lgh_buf_append_strn(&out, ">", 1);
            }
            p = close + 1;
        } else if (*p == '}' && *(p + 1) == '}') {
            lgh_buf_append_char(&out, '}');
            p += 2;
        } else {
            lgh_buf_append_char(&out, *p);
            p++;
        }
    }

    mp_printf(&mp_plat_print, "%s\n", out.buf);
}

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_set_breakpoint_condition(
    int line,
    const char *cond,
    const char *local_names_csv,
    int hit_mode,
    int hit_target,
    const char *log_msg
) {
    int existing = -1;
    for (int i = 0; i < bp_condition_count; i++) {
        if (bp_conditions[i].line == line) {
            existing = i;
            break;
        }
    }
    bool has_cond = (cond && cond[0] != '\0');
    bool has_hit = (hit_mode > 0 && hit_target > 0);
    bool has_log = (log_msg && log_msg[0] != '\0');
    if (!has_cond && !has_hit && !has_log) {
        if (existing >= 0) {
            bp_conditions[existing] = bp_conditions[bp_condition_count - 1];
            bp_condition_count--;
        }
        return;
    }
    lgh_bp_cond_t *target = NULL;
    if (existing >= 0) {
        target = &bp_conditions[existing];
    } else if (bp_condition_count < LGH_MAX_BP_CONDS) {
        target = &bp_conditions[bp_condition_count++];
        target->line = line;
        target->hit_count = 0;
    } else {
        return;
    }
    if (has_cond) {
        size_t cond_len = strlen(cond);
        if (cond_len >= sizeof(target->cond)) {
            cond_len = sizeof(target->cond) - 1;
        }
        memcpy(target->cond, cond, cond_len);
        target->cond[cond_len] = '\0';
    } else {
        target->cond[0] = '\0';
    }

    if (has_log) {
        size_t log_len = strlen(log_msg);
        if (log_len >= sizeof(target->log_msg)) {
            log_len = sizeof(target->log_msg) - 1;
        }
        memcpy(target->log_msg, log_msg, log_len);
        target->log_msg[log_len] = '\0';
    } else {
        target->log_msg[0] = '\0';
    }

    target->hit_mode = has_hit ? hit_mode : 0;
    target->hit_target = has_hit ? hit_target : 0;
    if (existing < 0) {
        target->hit_count = 0;
    }

    if (local_names_csv && local_names_csv[0]) {
        size_t names_len = strlen(local_names_csv);
        if (names_len >= sizeof(target->local_names)) {
            names_len = sizeof(target->local_names) - 1;
        }
        memcpy(target->local_names, local_names_csv, names_len);
        target->local_names[names_len] = '\0';
    } else {
        target->local_names[0] = '\0';
    }
}

EMSCRIPTEN_KEEPALIVE
void lego_ghost_hub_request_pause(int enabled) {
    pause_requested = (enabled != 0);
}
#endif

void lego_ghost_hub_check_pause(void) {
    if (!pause_requested) {
        return;
    }
    pause_requested = false;
    if (last_trace_line > 0) {
        report_frame(last_trace_line, last_trace_func, last_trace_stack, last_trace_stack_funcs, last_trace_depth);
    }
}

#if MICROPY_PY_SYS_SETTRACE
static const char *lgh_frame_func_name(const mp_obj_frame_t *frame) {
    if (frame && frame->code && frame->code->rc) {
        const mp_raw_code_t *rc = frame->code->rc;
        qstr name_qstr = MP_CODE_QSTR_MAP(frame->code->context, rc->prelude.qstr_block_name_idx);
        return qstr_str(name_qstr);
    }
    return "<module>";
}

static mp_obj_t lego_ghost_hub_trace_callback(mp_obj_t frame_obj, mp_obj_t event_obj, mp_obj_t arg_obj);
static MP_DEFINE_CONST_FUN_OBJ_3(lego_ghost_hub_trace_callback_obj, lego_ghost_hub_trace_callback);

static mp_obj_t lego_ghost_hub_trace_callback(mp_obj_t frame_obj, mp_obj_t event_obj, mp_obj_t arg_obj) {
    (void)arg_obj;
    mp_obj_frame_t *frame = MP_OBJ_TO_PTR(frame_obj);
    if (!frame) {
        return frame_obj;
    }

    qstr event = mp_obj_str_get_qstr(event_obj);
    // No "return" events: they repeat the last line, so a debugger would stop on it twice.
    if (event == MP_QSTR_line || event == MP_QSTR_call) {
        int line = (int)frame->lineno;
        const char *func_name = lgh_frame_func_name(frame);

        // Skip MicroPython's optimised range() loop-entry jump (tagged with the last line
        // of the loop body before the first iteration runs). Its bytecode starts at
        // entry_label with DUP_TOP / DUP_TOP_TWO followed by a forward/backward compare.
        if (event == MP_QSTR_line && frame->code_state && frame->code_state->ip) {
            byte op = *frame->code_state->ip;
            if ((op == MP_BC_DUP_TOP || op == MP_BC_DUP_TOP_TWO) && line > last_trace_line) {
                return MP_OBJ_FROM_PTR(&lego_ghost_hub_trace_callback_obj);
            }
        }

        int temp_stack[64];
        const char *temp_funcs[64];
        int stack_depth = 0;
        mp_obj_frame_t *f = frame;
        while (f && stack_depth < 64) {
            temp_stack[stack_depth] = (int)f->lineno;
            temp_funcs[stack_depth] = lgh_frame_func_name(f);
            stack_depth++;
            f = f->back ? f->back : (f->code_state && f->code_state->prev_state ? f->code_state->prev_state->frame : NULL);
        }

        int call_stack[64];
        const char *call_stack_funcs[64];
        for (int i = 0; i < stack_depth; i++) {
            call_stack[i] = temp_stack[stack_depth - 1 - i];
            call_stack_funcs[i] = temp_funcs[stack_depth - 1 - i];
        }

        last_trace_line = line;
        last_trace_func = func_name;
        last_trace_depth = stack_depth;
        last_trace_code_state = (mp_code_state_t *)frame->code_state;
        memcpy(last_trace_stack, call_stack, (size_t)stack_depth * sizeof(int));
        memcpy(last_trace_stack_funcs, call_stack_funcs, (size_t)stack_depth * sizeof(const char *));

        #if defined(__EMSCRIPTEN__)
        if (event == MP_QSTR_line && !bp_step_mode) {
            lgh_bp_cond_t *bp = lgh_find_bp_condition(line);
            if (bp) {
                if (bp->cond[0]) {
                    mp_obj_t cond_val = MP_OBJ_NULL;
                    char err_buf[256];
                    bool ok = lgh_eval_expr(bp->cond, bp->local_names, &cond_val, err_buf, sizeof(err_buf));
                    if (ok && !mp_obj_is_true(cond_val)) {
                        return MP_OBJ_FROM_PTR(&lego_ghost_hub_trace_callback_obj);
                    }
                    if (!ok) {
                        fprintf(stderr, "Breakpoint condition error (line %d): %s\n", line, err_buf);
                    }
                }
                if (bp->hit_mode > 0 && bp->hit_target > 0) {
                    bp->hit_count++;
                    bool matched = false;
                    if (bp->hit_mode == 1) {
                        matched = (bp->hit_count == bp->hit_target);
                    } else if (bp->hit_mode == 2) {
                        matched = (bp->hit_count >= bp->hit_target);
                    } else if (bp->hit_mode == 3) {
                        matched = ((bp->hit_count % bp->hit_target) == 0);
                    }
                    if (!matched) {
                        return MP_OBJ_FROM_PTR(&lego_ghost_hub_trace_callback_obj);
                    }
                }
                if (bp->log_msg[0]) {
                    lgh_emit_logpoint(bp->log_msg, bp->local_names);
                    return MP_OBJ_FROM_PTR(&lego_ghost_hub_trace_callback_obj);
                }
            }
        }
        #endif

        // The debugger may pause here: send what was printed so far first.
        while (!pbsys_host_tx_is_idle() && !pbsys_status_test(PBIO_PYBRICKS_STATUS_SHUTDOWN_REQUEST)) {
            MICROPY_VM_HOOK_LOOP;
        }

        report_frame(line, func_name, call_stack, call_stack_funcs, stack_depth);
    }

    return MP_OBJ_FROM_PTR(&lego_ghost_hub_trace_callback_obj);
}
#endif

void lego_ghost_hub_frames_reset(void) {
    pause_requested = false;
    last_trace_line = 0;
    #if defined(__EMSCRIPTEN__)
    for (int i = 0; i < bp_condition_count; i++) {
        bp_conditions[i].hit_count = 0;
    }
    #endif
    last_trace_depth = 0;
    #if MICROPY_PY_SYS_SETTRACE
    last_trace_code_state = NULL;
    mp_prof_settrace(MP_OBJ_NULL);
    #endif
}

void lego_ghost_hub_frames_init(void) {
    #if MICROPY_PY_SYS_SETTRACE
    mp_prof_settrace(MP_OBJ_FROM_PTR(&lego_ghost_hub_trace_callback_obj));
    #endif
}
