// MSVC printf formatting with the argument list in guest memory, and the printf
// family imports built on it (msvcrt _vsnprintf/sprintf, user32 wvsprintfA).
#include <stdarg.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bl_win32.h"
#ifndef BL_FORMAT_UNIT
#include "llasm_cpu.h"
#endif

struct out {
    char *buf;
    size_t cap, len;
    int failed;
};

static void put(struct out *o, const char *s, size_t n)
{
    if (o->failed) return;
    if (n > (size_t)INT_MAX - o->len) { o->failed = 1; return; }
    if (o->len < o->cap) {
        size_t room = o->cap - o->len;
        memcpy(o->buf + o->len, s, n < room ? n : room);
    }
    o->len += n;
}

static uint32_t arg32(uint32_t *ap)
{
    uint32_t v;
    memcpy(&v, bl_g2h(*ap), 4);
    *ap += 4;
    return v;
}

static uint64_t arg64(uint32_t *ap)
{
    uint64_t v;
    memcpy(&v, bl_g2h(*ap), 8);
    *ap += 8;
    return v;
}

// Formats one conversion with the host printf; output of any length.
static void emit(struct out *o, const char *spec, ...)
{
    char tmp[512];
    va_list ap, ap2;
    va_start(ap, spec);
    va_copy(ap2, ap);
    int n = vsnprintf(tmp, sizeof tmp, spec, ap);
    if (n < 0 || o->failed || (size_t)n > (size_t)INT_MAX - o->len) {
        o->failed = 1;
    } else if (n >= (int)sizeof tmp) {
        // Only allocate the part the caller can actually receive. A length
        // query or a tiny destination must not allocate a huge padded string.
        size_t room = o->cap > o->len ? o->cap - o->len : 0;
        size_t keep = (size_t)n < room ? (size_t)n : room;
        if (keep < sizeof tmp) {
            put(o, tmp, keep);
            o->len += (size_t)n - keep;
        } else {
            char *big = malloc(keep + 1);
            if (!big) o->failed = 1;
            else {
                if (vsnprintf(big, keep + 1, spec, ap2) != n) o->failed = 1;
                else { put(o, big, keep); o->len += (size_t)n - keep; }
                free(big);
            }
        }
    } else if (n > 0) {
        put(o, tmp, (size_t)n);
    }
    va_end(ap2);
    va_end(ap);
}

// Widths and precisions past this are cut to it: far beyond any real format, and it
// keeps INT_MIN and other huge `*` values from overflowing the host printf.
#define MAX_FIELD 0x100000

static int clamp_field(int64_t v)
{
    return v > MAX_FIELD ? MAX_FIELD : v < -MAX_FIELD ? -MAX_FIELD : (int)v;
}

// A literal width or precision: digits, saturating.
static int64_t digits(const char **pp)
{
    int64_t v = 0;
    for (; **pp >= '0' && **pp <= '9'; (*pp)++)
        if (v <= MAX_FIELD) v = v * 10 + (**pp - '0');
    return v;
}

static int format_impl(char *outbuf, size_t cap, const char *fmt, uint32_t ap, int terminate)
{
    struct out o = { outbuf, cap, 0, 0 };
    // The host spec is '%', the flags (each once), "*.*", an optional "ll" and the
    // conversion: width and precision go as int arguments, so it stays short.
    char spec[16];
    while (*fmt && !o.failed) {
        const char *pct = strchr(fmt, '%');
        if (!pct) {
            put(&o, fmt, strlen(fmt));
            break;
        }
        put(&o, fmt, (size_t)(pct - fmt));
        const char *p = pct + 1;
        size_t sl = 0;
        spec[sl++] = '%';
        for (; *p && strchr("-+ #0", *p); p++)
            if (!memchr(spec + 1, *p, sl - 1)) spec[sl++] = *p;
        int has_width = 0;
        int64_t width = 0, prec = -1;  // a negative precision is the same as none
        if (*p == '*') {
            width = (int32_t)arg32(&ap), has_width = 1;  // negative: left-justified
            p++;
        } else if (*p >= '0' && *p <= '9') {
            width = digits(&p), has_width = 1;
        }
        if (*p == '.') {
            p++;
            if (*p == '*') {
                prec = (int32_t)arg32(&ap);
                p++;
            } else {
                prec = digits(&p);
            }
        }
        int w = clamp_field(width), pr = clamp_field(prec);
        spec[sl++] = '*', spec[sl++] = '.', spec[sl++] = '*';
        int wide = 0, is64 = 0;
        for (;;) {
            if (*p == 'h') { wide = -1; p++; }
            else if (*p == 'l' && p[1] == 'l') { is64 = 1; p += 2; }
            else if (*p == 'l' || *p == 'w') { wide = 1; p++; }
            else if (*p == 'L') p++;
            else if (!strncmp(p, "I64", 3)) { is64 = 1; p += 3; }
            else if (!strncmp(p, "I32", 3)) p += 3;
            else if (*p == 'I') p++;
            else break;
        }
        char conv = *p ? *p++ : 0;
        fmt = p;
        switch (conv) {
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X':
            if (is64) {
                spec[sl++] = 'l', spec[sl++] = 'l', spec[sl++] = conv, spec[sl] = 0;
                uint64_t v = arg64(&ap);
                if (conv == 'd' || conv == 'i')
                    emit(&o, spec, w, pr, (long long)v);
                else
                    emit(&o, spec, w, pr, (unsigned long long)v);
            } else {
                spec[sl++] = conv, spec[sl] = 0;
                uint32_t v = arg32(&ap);
                if (wide < 0) v = (conv == 'd' || conv == 'i') ? (uint32_t)(int16_t)v : (uint16_t)v;
                if (conv == 'd' || conv == 'i')
                    emit(&o, spec, w, pr, (int32_t)v);
                else
                    emit(&o, spec, w, pr, v);
            }
            break;
        case 'p':
            emit(&o, "%08X", arg32(&ap));
            break;
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A': {
            uint64_t bits = arg64(&ap);
            double d;
            memcpy(&d, &bits, 8);
            spec[sl++] = conv, spec[sl] = 0;
            emit(&o, spec, w, pr, d);
            break;
        }
        case 'c': case 'C': {
            uint32_t c = arg32(&ap);
            char ch = (char)(c > 0xff ? '?' : c);  // narrow and wide alike
            spec[sl++] = 'c', spec[sl] = 0;
            emit(&o, spec, w, pr, ch);
            break;
        }
        case 's': case 'S': {
            uint32_t g = arg32(&ap);
            // MSVC: h makes it narrow and l/w wide; without one, %s is narrow and %S wide.
            int is_wide = wide ? wide > 0 : conv == 'S';
            const char *str = "(null)";
            char *conv_buf = NULL;
            if (g && is_wide) {
                const uint16_t *ws = bl_g2h(g);
                size_t len = 0;
                while (ws[len]) len++;
                conv_buf = malloc(len + 1);
                if (!conv_buf) { o.failed = 1; break; }
                for (size_t i = 0; i < len; i++) conv_buf[i] = ws[i] > 0xff ? '?' : (char)ws[i];
                conv_buf[len] = 0;
                str = conv_buf;
            } else if (g) {
                str = bl_g2h(g);
            }
            spec[sl++] = 's', spec[sl] = 0;
            if (sl == 5 && !has_width && prec < 0)
                put(&o, str, strlen(str));  // plain %s
            else
                emit(&o, spec, w, pr, str);
            free(conv_buf);
            break;
        }
        case 'n': {
            uint32_t g = arg32(&ap);
            if (g) {
                if (wide < 0) { int16_t n = (int16_t)o.len; memcpy(bl_g2h(g), &n, 2); }
                else if (is64) { int64_t n = (int64_t)o.len; memcpy(bl_g2h(g), &n, 8); }
                else { int32_t n = (int32_t)o.len; memcpy(bl_g2h(g), &n, 4); }
            }
            break;
        }
        case '%':
            put(&o, "%", 1);
            break;
        default:  // unknown: copy as is
            put(&o, pct, (size_t)(p - pct));
            break;
        }
    }
    if (terminate && cap) outbuf[o.len < cap ? o.len : cap - 1] = 0;
    return o.failed ? -1 : (int)o.len;
}

int bl_format(char *outbuf, size_t cap, const char *fmt, uint32_t ap)
{
    return format_impl(outbuf, cap, fmt, ap, 1);
}

// Legacy MSVCRT _vsnprintf: on overflow return -1, write exactly count
// bytes, do not append a terminator. An exact fit returns count without NUL.
uint32_t bl_msvcrt_vsnprintf_c(uint32_t buf, uint32_t count, uint32_t fmt, uint32_t args)
{
    if (!fmt || (count && !buf)) return UINT32_MAX;
    char *dst = bl_g2h(buf);
    int n = format_impl(dst, count, bl_g2h(fmt), args, 0);
    if (n < 0 || (uint32_t)n > count) return UINT32_MAX;
    if ((uint32_t)n < count) dst[n] = 0;
    return (uint32_t)n;
}

// sprintf/vsprintf are unbounded in the original ABI; the caller owns the
// destination capacity. Format once so %n and source reads are not repeated.
uint32_t bl_msvcrt_vsprintf_c(uint32_t buf, uint32_t fmt, uint32_t args)
{
    if (!buf || !fmt) return UINT32_MAX;
    return (uint32_t)format_impl(bl_g2h(buf), SIZE_MAX, bl_g2h(fmt), args, 1);
}

#ifndef BL_FORMAT_UNIT
// Varargs follow the named arguments on the guest stack: the thunk calls with esp
// at the return address.
static uint32_t varargs(int named)
{
    _cpu *cpu = bl_thread_cpu;
    return esp + 4 + 4 * named;
}

uint32_t bl_msvcrt_sprintf_c(uint32_t buf, uint32_t fmt)
{
    return bl_msvcrt_vsprintf_c(buf, fmt, varargs(2));
}

// Called by the Python-specific LLASM cdecl entry points, not by host varargs.
static void python_format_note(void)
{
    static atomic_flag reported = ATOMIC_FLAG_INIT;
    if (!atomic_flag_test_and_set_explicit(&reported, memory_order_relaxed))
        fprintf(stderr, "[python] native MSVCRT string formatting active\n");
}

void bl_python_sprintf_c(_cpu *cpu)
{
    python_format_note();
    uint32_t a[2]; memcpy(a, bl_g2h(esp + 4), sizeof a);
    eax = bl_msvcrt_vsprintf_c(a[0], a[1], esp + 12);
}

void bl_python_vsprintf_c(_cpu *cpu)
{
    python_format_note();
    uint32_t a[3]; memcpy(a, bl_g2h(esp + 4), sizeof a);
    eax = bl_msvcrt_vsprintf_c(a[0], a[1], a[2]);
}

void bl_python_snprintf_c(_cpu *cpu)
{
    python_format_note();
    uint32_t a[3]; memcpy(a, bl_g2h(esp + 4), sizeof a);
    eax = bl_msvcrt_vsnprintf_c(a[0], a[1], a[2], esp + 16);
}

void bl_python_vsnprintf_c(_cpu *cpu)
{
    python_format_note();
    uint32_t a[4]; memcpy(a, bl_g2h(esp + 4), sizeof a);
    eax = bl_msvcrt_vsnprintf_c(a[0], a[1], a[2], a[3]);
}
#endif

// wvsprintfA: output limited to 1024 bytes including the terminator.
uint32_t bl_u32_wvsprintfA_c(uint32_t buf, uint32_t fmt, uint32_t args)
{
    int n = bl_format(bl_g2h(buf), 1024, bl_g2h(fmt), args);
    return (uint32_t)(n > 1023 ? 1023 : n);
}
