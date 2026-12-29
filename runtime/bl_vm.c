// Guest memory window, guest heap and CPU state. See bl_vm.h.
#include "bl_vm.h"
#include "bl_heap_classes.h"
#include "bl_guest_address.h"
#include <stdatomic.h>

#include <mach-o/dyld.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach/vm_prot.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <setjmp.h>
#include <sys/mman.h>
#include <TargetConditionals.h>

#define PTROFS_64BIT 1
#include "llasm_cpu.h"

#define GiB (UINT64_C(1) << 30)
#define WINDOW_SIZE (4 * GiB)
#define HEAP_SIZE (1 * GiB)
// Guest addresses below this stay unmapped so small integers never look like pointers.
#define LOW_GUARD (16u << 20)

uint64_t bl_ptrofs;
uint32_t X86_InterruptFlag;  // used by llasm_pushx.c (pushfd/popfd)

// Set by each translated module's constructor; calling it fixes up the
// absolute addresses stored in that module's data segments.
extern void (*ptr_initialize_pointers)(uint64_t);

// The guest heap is every large free range of the window, used one after another.
#define MAX_ARENAS 32
static struct { uint8_t *base, *end; } arenas[MAX_ARENAS];
static int narenas, cur_arena;
static uint8_t *heap_bump;
// Guest callbacks are statically translated into this Mach-O's instruction
// section. Data pointers must not be interpreted as ARM instructions/vtables.
static uint64_t text_lo, text_hi;
static struct { uint64_t lo, hi; } data_ranges[32];
static unsigned ndata_ranges;


_Noreturn void bl_fatal(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("bloodlines runtime: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    abort();
}

// A signed host/launcher can introduce an image at dyld index zero which
// is not the image containing the linked runtime and translated modules.
// Anchor the guest window to this runtime's actual Mach-O, not that index.
static void main_image_range(uint64_t *lo, uint64_t *hi)
{
    Dl_info info = {0};
    if (!dladdr((const void *)bl_vm_init, &info) || !info.dli_fbase)
        bl_fatal("cannot locate the runtime Mach-O image");
    const struct mach_header_64 *mh = info.dli_fbase;
    if (mh->magic != MH_MAGIC_64) bl_fatal("runtime image has no 64-bit Mach-O header");
    const struct load_command *lc = (const void *)(mh + 1);
    uint64_t text_vmaddr = 0;
    int found = 0;
    for (uint32_t i = 0; i < mh->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
        if (lc->cmd != LC_SEGMENT_64) continue;
        const struct segment_command_64 *seg = (const void *)lc;
        if (seg->fileoff == 0 && seg->filesize && !strcmp(seg->segname, SEG_TEXT)) {
            text_vmaddr = seg->vmaddr;
            found = 1;
            break;
        }
    }
    if (!found) bl_fatal("runtime Mach-O image has no __TEXT segment");
    uint64_t slide = (uintptr_t)mh - text_vmaddr;
    *lo = UINT64_MAX;
    *hi = 0;
    lc = (const void *)(mh + 1);
    for (uint32_t i = 0; i < mh->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
        if (lc->cmd != LC_SEGMENT_64) continue;
        const struct segment_command_64 *seg = (const void *)lc;
        if (!seg->vmsize || !strcmp(seg->segname, SEG_PAGEZERO)) continue;
        uint64_t start = seg->vmaddr + slide, end = start + seg->vmsize;
        if ((seg->initprot & VM_PROT_READ) && ndata_ranges < 32) {
            data_ranges[ndata_ranges].lo = start;
            data_ranges[ndata_ranges++].hi = end;
        }
        const struct section_64 *sections = (const void *)(seg + 1);
        for (uint32_t j = 0; j < seg->nsects; ++j) {
            if (!strncmp(sections[j].sectname, "__text", 16)) {
                text_lo = sections[j].addr + slide;
                text_hi = text_lo + sections[j].size;
            }
        }
        if (start < *lo) *lo = start;
        if (end > *hi) *hi = end;
    }
    if (*lo == UINT64_MAX || *hi <= *lo) bl_fatal("runtime Mach-O image has no mapped segments");
}

void bl_crash_install(void);

void bl_vm_init(void)
{
    bl_crash_install();
    uint64_t lo, hi;
    main_image_range(&lo, &hi);
    if (!text_lo || text_hi <= text_lo) bl_fatal("runtime image has no instruction section");
    bl_ptrofs = (lo - LOW_GUARD) & ~(uint64_t)0xFFFF;
    if (getenv("BL_HEAP_TRACE"))
        fprintf(stderr, "[heap] image 0x%llx-0x%llx, guest base 0x%llx\n",
                (unsigned long long)lo, (unsigned long long)hi, (unsigned long long)bl_ptrofs);
    if (hi - bl_ptrofs > 2 * GiB)
        bl_fatal("executable image too large for the guest window (%llu MiB)",
                 (unsigned long long)((hi - lo) >> 20));

    // The heap takes every free range of 64 MiB or more in the window, largest
    // pieces first at each address. The dyld shared cache and early dylib and malloc
    // mappings split the window, so one region would be at most a few hundred MiB.
    // mmap treats the address as a hint, so check the result rather than MAP_FIXED
    // over unknown mappings.
    uint64_t total = 0;
#if TARGET_OS_IOS
    const uint64_t min_range = 8u << 20;
#else
    const uint64_t min_range = 64u << 20;
#endif
    uint64_t hint = (bl_ptrofs + LOW_GUARD + min_range - 1) & ~(min_range - 1);
    for (; hint < bl_ptrofs + WINDOW_SIZE && narenas < MAX_ARENAS; hint += min_range) {
        for (uint64_t size = 2 * GiB; size >= min_range; size /= 2) {
            if (hint + size > bl_ptrofs + WINDOW_SIZE) continue;
            void *p = mmap((void *)hint, size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
            if (p == MAP_FAILED) continue;
            if ((uint64_t)p != hint) {
                munmap(p, size);
                continue;
            }
            arenas[narenas].base = p;
            arenas[narenas++].end = (uint8_t *)p + size;
            total += size;
            hint += size - min_range;
            break;
        }
    }
    if (!narenas) bl_fatal("could not map the guest heap inside the 4 GiB window at 0x%llx",
                           (unsigned long long)bl_ptrofs);
    heap_bump = arenas[0].base;
    if (getenv("BL_HEAP_TRACE")) {
        fprintf(stderr, "[heap] %d ranges, %llu MiB\n", narenas, (unsigned long long)(total >> 20));
        for (int i = 0; i < narenas; i++)
            fprintf(stderr, "[heap] range %d guest 0x%08x: %llu MiB\n", i, bl_h2g(arenas[i].base),
                    (unsigned long long)((arenas[i].end - arenas[i].base) >> 20));
    }

    if (getenv("BL_HEAP_TRACE")) fprintf(stderr, "[heap] fixing guest pointers\n");
    if (ptr_initialize_pointers) ptr_initialize_pointers(bl_ptrofs);
    if (getenv("BL_HEAP_TRACE")) fprintf(stderr, "[heap] pointer fixups complete\n");
}

// Guest heap: size classes at quarter steps between powers of two (at most 25%
// waste), with free lists. Blocks never return to the host.
#define HEAP_LIVE 0x48454150u
#define HEAP_FREE 0x46524545u
static uint32_t free_lists[NCLASSES];
static _Atomic uint64_t live_class_bytes;

static pthread_mutex_t heap_lock = PTHREAD_MUTEX_INITIALIZER;
static void bl_guest_free_unlocked(uint32_t addr);

// Hands len spare bytes at p (16-byte aligned) to the free lists, as the largest
// blocks that fit.
static void carve(uint8_t *p, uint64_t len)
{
    for (unsigned c = NCLASSES; c-- > 4 * MIN_SHIFT + 1;) {
        if (class_len(c) % 16) continue;
        while (len >= class_len(c)) {
            *(uint32_t *)p = c;
            *(uint32_t *)(p + 4) = free_lists[c];
            *(uint32_t *)(p + 12) = HEAP_FREE;
            free_lists[c] = bl_h2g(p);
            p += class_len(c), len -= class_len(c);
        }
    }
}

// Once the heap is used up, a freed block of a bigger class is split: its front
// serves this request and the rest goes back to the free lists. Long sessions
// otherwise run out while plenty of freed memory sits in the wrong classes.
static uint8_t *split_bigger(unsigned s, uint64_t max_len)
{
    for (unsigned c = s + 1; c < NCLASSES && class_len(c) <= max_len; c++) {
        if (!free_lists[c]) continue;
        uint8_t *block = bl_g2h(free_lists[c]);
        free_lists[c] = *(uint32_t *)(block + 4);
        carve(block + class_len(s), class_len(c) - class_len(s));
        return block;
    }
    return 0;
}

static uint32_t bl_guest_malloc_unlocked(uint32_t size)
{
    unsigned s = size_class(size);
    if (size >= (64u << 20) && getenv("BL_HEAP_TRACE")) {
        uint64_t used = heap_bump - arenas[cur_arena].base;
        for (int i = 0; i < cur_arena; i++) used += arenas[i].end - arenas[i].base;
        fprintf(stderr, "[heap] asked for %u MiB, %llu MiB used\n", size >> 20, (unsigned long long)(used >> 20));
    }
    if (s >= NCLASSES) return 0;
    uint8_t *block;
    if (free_lists[s]) {
        block = bl_g2h(free_lists[s]);
        free_lists[s] = *(uint32_t *)(block + 4);
    } else {
        uint64_t len = class_len(s);
        // Reuse nearby larger blocks before growing the committed high-water
        // mark. Limit splitting to large requests and at most 2x the size.
        if (len >= (64u << 10) && (block = split_bigger(s, len * 2))) goto found;
        while ((uint64_t)(arenas[cur_arena].end - heap_bump) < len) {
            if (cur_arena + 1 >= narenas) {
                block = split_bigger(s, UINT64_MAX);
                if (block) goto found;
                fprintf(stderr, "[heap] full asking %u: arena %d of %d, bump %p, end %p, base %p\n", size, cur_arena, narenas,
                        (void *)heap_bump, (void *)arenas[cur_arena].end, (void *)arenas[cur_arena].base);
                return 0;
            }
            carve(heap_bump, arenas[cur_arena].end - heap_bump);  // the end of this range stays usable
            heap_bump = arenas[++cur_arena].base;
        }
        block = heap_bump;
        heap_bump += len;
    }
found:;
    static uint32_t class_count[NCLASSES];
    if (++class_count[s] % (class_len(s) >= 4096 ? 1000 : 20000) == 0 && getenv("BL_HEAP_TRACE"))
        fprintf(stderr, "[heap] %u blocks of %u bytes (last asked %u)\n", class_count[s], (unsigned)class_len(s), size);
    *(uint32_t *)block = s;
    *(uint32_t *)(block + 4) = 0;
    *(uint32_t *)(block + 8) = size;
    *(uint32_t *)(block + 12) = HEAP_LIVE;
    atomic_fetch_add_explicit(&live_class_bytes, class_len(s), memory_order_relaxed);
    return bl_h2g(block + HDR);
}

uint32_t bl_guest_calloc(uint32_t count, uint32_t size)
{
    uint64_t total = (uint64_t)count * size;
    if (total > UINT32_MAX) return 0;
    uint32_t g = bl_guest_malloc((uint32_t)total);
    if (g) memset(bl_g2h(g), 0, (size_t)total);
    return g;
}

// Heap metadata is read only after validating the whole header and block span.
static int heap_has_unlocked(uint32_t addr, uint32_t len)
{
    if (!addr || (uint64_t)addr + len > UINT32_MAX + 1ull) return 0;
    uintptr_t p = (uintptr_t)bl_g2h(addr);
    for (int i = 0; i <= cur_arena && i < narenas; i++) {
        uintptr_t start=(uintptr_t)arenas[i].base;
        uintptr_t end=(uintptr_t)(i == cur_arena ? heap_bump : arenas[i].end);
        if (p >= start && p <= end && len <= end-p) return 1;
    }
    return 0;
}
static uint8_t *live_block(uint32_t addr)
{
    if (addr < HDR || (addr & 15) || !heap_has_unlocked(addr-HDR,HDR)) return NULL;
    uint8_t *block=bl_g2h(addr-HDR);
    uint32_t c=*(uint32_t *)block;
    if (*(uint32_t *)(block+12)!=HEAP_LIVE || c<4*MIN_SHIFT || c>=NCLASSES) return NULL;
    uint64_t len=class_len(c);
    if (len>UINT32_MAX || (len&15) || !heap_has_unlocked(addr-HDR,(uint32_t)len) ||
        *(uint32_t *)(block+8)>len-HDR) return NULL;
    return block;
}
uint32_t bl_guest_size(uint32_t addr)
{
    pthread_mutex_lock(&heap_lock);
    uint8_t *block=live_block(addr);
    uint32_t size=block ? *(uint32_t *)(block+8) : 0;
    pthread_mutex_unlock(&heap_lock);
    return size;
}

int bl_guest_fits(uint32_t addr, uint32_t size)
{
    pthread_mutex_lock(&heap_lock);
    uint8_t *block=live_block(addr);
    int fits=block && size+(uint64_t)HDR<=class_len(*(uint32_t *)block);
    pthread_mutex_unlock(&heap_lock);
    return fits;
}

int bl_guest_heap_has(uint32_t addr, uint32_t len)
{
    pthread_mutex_lock(&heap_lock);
    int has=heap_has_unlocked(addr,len);
    pthread_mutex_unlock(&heap_lock);
    return has;
}

int bl_guest_callable(uint32_t fn)
{
    return bl_arm64_target_ok(bl_ptrofs, fn, text_lo, text_hi);
}

int bl_guest_readable(uint32_t addr, uint32_t len)
{
    if (!addr || !len || (uint64_t)addr + len > UINT32_MAX + 1ull) return 0;
    uint64_t start = bl_ptrofs + addr, end = start + len;
    if (start < text_hi && end > text_lo) return 0;
    for (unsigned i = 0; i < ndata_ranges; ++i)
        if (start >= data_ranges[i].lo && end <= data_ranges[i].hi) return 1;
    return bl_guest_heap_has(addr, len);
}

uint32_t bl_guest_read32(uint32_t addr)
{
    uint32_t v = 0;
    if (bl_guest_readable(addr, 4)) memcpy(&v, bl_g2h(addr), 4);
    return v;
}

uint32_t bl_guest_vfunc(uint32_t object, uint32_t offset)
{
    if (!object || (object & 3)) return 0;
    uint32_t table = bl_guest_read32(object);
    if (!table || (table & 3) || offset > UINT32_MAX - table) return 0;
    uint32_t fn = bl_guest_read32(table + offset);
    return bl_guest_callable(fn) ? fn : 0;
}

static uint32_t bl_guest_realloc_unlocked(uint32_t addr, uint32_t size)
{
    if (!addr) return bl_guest_malloc_unlocked(size);
    uint8_t *block = live_block(addr);
    if (!block) return 0;
    if (size + (uint64_t)HDR <= class_len(*(uint32_t *)block)) {
        *(uint32_t *)(block + 8) = size;
        return addr;
    }
    uint32_t n = bl_guest_malloc_unlocked(size);
    if (!n) return 0;
    uint32_t old = *(uint32_t *)(block + 8);
    memcpy(bl_g2h(n), bl_g2h(addr), old < size ? old : size);
    bl_guest_free_unlocked(addr);
    return n;
}

static void bl_guest_free_unlocked(uint32_t addr)
{
    if (!addr) return;
    uint8_t *block=live_block(addr);
    if (!block) bl_fatal("free of invalid or already freed guest pointer 0x%08x", addr);
    uint32_t s=*(uint32_t *)block;
    *(uint32_t *)(block+12)=HEAP_FREE;
    atomic_fetch_sub_explicit(&live_class_bytes, class_len(s), memory_order_relaxed);
    *(uint32_t *)(block + 4) = free_lists[s];
    free_lists[s] = bl_h2g(block);
}

uint32_t bl_guest_malloc(uint32_t size)
{
    pthread_mutex_lock(&heap_lock);
    uint32_t g = bl_guest_malloc_unlocked(size);
    pthread_mutex_unlock(&heap_lock);
    return g;
}

uint32_t bl_guest_realloc(uint32_t addr, uint32_t size)
{
    pthread_mutex_lock(&heap_lock);
    uint32_t g = bl_guest_realloc_unlocked(addr, size);
    pthread_mutex_unlock(&heap_lock);
    return g;
}

void bl_guest_free(uint32_t addr)
{
    pthread_mutex_lock(&heap_lock);
    bl_guest_free_unlocked(addr);
    pthread_mutex_unlock(&heap_lock);
}

_Thread_local void *bl_thread_cpu;

#define STACK_GUARD 0x10000u  // a multiple of the host page size

// The CPU state, and the guest heap block its stack and guard were carved from.
struct cpu_alloc {
    _cpu cpu;
    uint32_t stack_block;
};

void *bl_cpu_new(uint32_t stack_size)
{
    // The x87 helpers return pointers into the CPU state as 32-bit guest values
    // (x87_fstp_double gives &ST0), so it has to live inside the guest window.
    uint32_t gcpu = bl_guest_malloc(sizeof(struct cpu_alloc));
    _cpu *cpu = gcpu ? memset(bl_g2h(gcpu), 0, sizeof(struct cpu_alloc)) : NULL;
    // An inaccessible guard below the stack turns an overflow into a fault instead of
    // silent writes into whatever lies below (for the first block, the executable's data).
    uint32_t block = bl_guest_malloc(stack_size + 2 * STACK_GUARD);
    if (!cpu || !block) bl_fatal("out of memory creating a guest CPU");
    uint32_t guard = (block + STACK_GUARD - 1) & ~(STACK_GUARD - 1);
    if (mprotect(bl_g2h(guard), STACK_GUARD, PROT_NONE)) bl_fatal("could not protect a guest stack guard");
    uint32_t stack = guard + STACK_GUARD;
    ((struct cpu_alloc *)cpu)->stack_block = block;
    cpu->stack_bottom = bl_g2h(stack);
    cpu->stack_top = (uint8_t *)cpu->stack_bottom + stack_size;
    cpu->_pointer_offset = bl_ptrofs;
    cpu->_st_cw = 0x037f;  // x87 default: round to nearest, 64-bit precision, all masked
    esp = (stack + stack_size - 16) & ~15u;
    eflags = 0x0202;
    if (!bl_thread_cpu) bl_thread_cpu = cpu;
    return cpu;
}

void bl_cpu_free(void *vcpu)
{
    _cpu *cpu = vcpu;
    uint32_t guard = bl_h2g(cpu->stack_bottom) - STACK_GUARD;
    if (mprotect(bl_g2h(guard), STACK_GUARD, PROT_READ | PROT_WRITE)) bl_fatal("could not unprotect a guest stack guard");
    bl_guest_free(((struct cpu_alloc *)cpu)->stack_block);
    if (bl_thread_cpu == cpu) bl_thread_cpu = NULL;
    bl_guest_free(bl_h2g(cpu));
}

uint32_t bl_call_cdecl(void *vcpu, void (*entry)(void *), int nargs, const uint32_t *args)
{
    _cpu *cpu = vcpu;
    for (int i = nargs - 1; i >= 0; i--) {
        esp -= 4;
        *(uint32_t *)bl_g2h(esp) = args[i];
    }
    uint32_t saved = esp;
    entry(cpu);  // c_<name> pushes its own return address and pops it on ret
    if (esp != saved) bl_fatal("cdecl call left esp off by %d", (int)(esp - saved));
    esp += 4 * nargs;
    return eax;
}

extern void c_bl_guest_invoke(void *cpu);

// Host -> guest calls active on this thread, innermost last (see bl_call_guest).
#define MAX_INVOCATIONS 256
struct invocation {
    uint32_t expect;  // guest esp once the call has returned
    uint32_t fn, object;
    uintptr_t caller;
    jmp_buf jb;
};
static _Thread_local struct invocation invocations[MAX_INVOCATIONS];
static _Thread_local int ninvocations;

uint32_t bl_call_guest(void *vcpu, uint32_t fn, enum bl_callconv conv, uint32_t this_ptr, int nargs,
                       const uint32_t *args)
{
    _cpu *cpu = vcpu;
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    if (!bl_guest_callable(fn)) {
        Dl_info info = {0};
        dladdr((void *)caller, &info);
        bl_fatal("invalid guest callback fn=%08x this=%08x caller=%s+0x%llx image+0x%llx",
                 fn, this_ptr, info.dli_sname ? info.dli_sname : "?",
                 (unsigned long long)(caller - (uintptr_t)info.dli_saddr),
                 (unsigned long long)(caller - (uintptr_t)info.dli_fbase));
    }
    for (int i = nargs - 1; i >= 0; i--) {
        esp -= 4;
        *(uint32_t *)bl_g2h(esp) = args[i];
    }
    uint32_t expect = conv == BL_CDECL ? esp : esp + 4 * nargs;
    if (conv == BL_THISCALL) ecx = this_ptr;
    eax = fn;
    if (ninvocations == MAX_INVOCATIONS) bl_fatal("guest calls nested too deeply");
    struct invocation *self = &invocations[ninvocations++];
    self->expect = expect;
    self->fn = fn; self->object = this_ptr; self->caller = caller;
    if (!_setjmp(self->jb)) {
        c_bl_guest_invoke(cpu);
        if (esp != expect) {
            // Translated code is tail calls only, so a guest `ret` to an outer
            // invocation's return address returns through the innermost host frame.
            // That happens when a C++ catch continues past a nested call such as an SEH
            // handler run by RaiseException; the outer invocation takes over.
            for (int i = ninvocations - 2; i >= 0; i--)
                if (invocations[i].expect == esp) {
                    ninvocations = i + 1;
                    _longjmp(invocations[i].jb, 1);
                }
            bl_fatal("guest call 0x%08x left esp off by %d", fn, (int)(esp - expect));
        }
    }
    ninvocations = (int)(self - invocations);
    if (conv == BL_CDECL) esp += 4 * nargs;
    return eax;
}

uint32_t bl_guest_strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    uint32_t g = bl_guest_malloc((uint32_t)n);
    if (!g) bl_fatal("out of guest memory");
    memcpy(bl_g2h(g), s, n);
    return g;
}

// Crash reports: the guest heap and the faulting thread's guest stack and esp.
void bl_vm_describe(void)
{
    _cpu *cpu = bl_thread_cpu;
    uint64_t used = heap_bump ? heap_bump - arenas[cur_arena].base : 0, total = 0;
    for (int i = 0; i < narenas; i++) {
        if (i < cur_arena) used += arenas[i].end - arenas[i].base;
        total += arenas[i].end - arenas[i].base;
    }
    fprintf(stderr, "  guest heap %d ranges, %llu/%llu MiB high-water, %llu MiB live blocks\n",
            narenas, (unsigned long long)(used >> 20), (unsigned long long)(total >> 20),
            (unsigned long long)(atomic_load_explicit(&live_class_bytes, memory_order_relaxed) >> 20));
    for (int i = ninvocations - 1; i >= 0 && i >= ninvocations - 12; --i) {
        const struct invocation *call = &invocations[i];
        Dl_info info = {0}, target = {0};
        dladdr((void *)call->caller, &info);
        dladdr(bl_g2h(call->fn), &target);
        fprintf(stderr, "  [guest-call %d] fn=%08x %s this=%08x caller=%s image+0x%llx\n",
                i, call->fn, target.dli_sname ? target.dli_sname : "?", call->object,
                info.dli_sname ? info.dli_sname : "?",
                (unsigned long long)(call->caller - (uintptr_t)info.dli_fbase));
    }
    if (cpu)
        fprintf(stderr, "  thread stack 0x%08x-0x%08x esp 0x%08x\n", bl_h2g(cpu->stack_bottom),
                bl_h2g(cpu->stack_top), esp);
}

// If guest address g is in this thread's stack guard, the stack's lowest address; else 0.
uint32_t bl_vm_stack_guard(uint32_t g)
{
    _cpu *cpu = bl_thread_cpu;
    uint32_t bottom = cpu ? bl_h2g(cpu->stack_bottom) : 0;
    return cpu && g < bottom && g >= bottom - STACK_GUARD ? bottom : 0;
}

// This thread's guest esp, if it lies inside its stack (crash reports); else 0.
uint32_t bl_vm_esp(void)
{
    _cpu *cpu = bl_thread_cpu;
    return cpu && esp >= bl_h2g(cpu->stack_bottom) && esp < bl_h2g(cpu->stack_top) ? esp : 0;
}

// Bounds for diagnostic stack scans (never read beyond the guest stack).
uint32_t bl_vm_stack_words(uint32_t sp)
{
    _cpu *cpu = bl_thread_cpu;
    if (!cpu || (sp & 3)) return 0;
    uint32_t bottom = bl_h2g(cpu->stack_bottom), top = bl_h2g(cpu->stack_top);
    return sp >= bottom && sp < top ? (top - sp) / 4 : 0;
}
