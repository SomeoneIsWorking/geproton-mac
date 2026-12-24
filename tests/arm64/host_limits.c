/*
 * What macOS gives a native arm64 process that wants to run Windows code: each line is one thing an
 * arm64 Wine or its x86 emulator needs. Every check runs in a process of its own, since some of them abort
 * or are killed when macOS refuses. Built by build-host.sh without and with the unrestricted
 * custom-x18 entitlement (x18.entitlements), signed ad hoc.
 */
#include <dlfcn.h>
#include <errno.h>
#include <libkern/OSCacheControl.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_traps.h>
#include <os/arch/arm64.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/* 16 threads on 8 cores spin long enough to be switched out, and count how often x18 is lost. */
static void *hold_x18(void *arg)
{
    uint64_t want = 0x5a5a000000000000ull | (uintptr_t)arg, lost = 0;
    for (int i = 0; i < 2000; i++) {
        uint64_t got;
        os_set_custom_x18_abi_enabled(true);
        __asm__ volatile("mov x18, %0" ::"r"(want) : "memory");
        for (volatile int spin = 0; spin < 20000; spin++) {}
        __asm__ volatile("mov %0, x18" : "=r"(got)::"memory");
        os_set_custom_x18_abi_enabled(false);
        lost += got != want;
    }
    return (void *)lost;
}

static int check_x18(void)
{
    pthread_t threads[16];
    uintptr_t lost = 0;
    for (long i = 0; i < 16; i++) pthread_create(&threads[i], NULL, hold_x18, (void *)i);
    for (int i = 0; i < 16; i++) {
        void *result;
        pthread_join(threads[i], &result);
        lost += (uintptr_t)result;
    }
    printf("%lu of 32000 lost", (unsigned long)lost);
    return lost != 0;
}

static int check_hardware_order(void)
{
    kern_return_t kr = thread_set_x86_64_compat(1);
    printf("thread_set_x86_64_compat: %s", mach_error_string(kr));
    return kr != KERN_SUCCESS;
}

static int check_4k_pages(void)
{
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    int rc = posix_spawnattr_set_4k_page_size_np(&attr);
    char *argv[] = {"/usr/bin/true", NULL};
    pid_t pid;
    if (!rc) rc = posix_spawn(&pid, argv[0], NULL, &attr, argv, environ);
    printf("spawn: %s", rc ? strerror(rc) : "ok");
    if (!rc) waitpid(pid, NULL, 0);
    return rc;
}

static int check_supported(void)
{
    bool (*supported)(uint32_t) = (bool (*)(uint32_t))dlsym(RTLD_DEFAULT, "os_cross_arch_is_supported");
    printf(supported ? "the call exists" : "no os_cross_arch_is_supported");
    return !supported;
}

static const uint32_t return_42[] = {0x52800540, 0xd65f03c0}; /* mov w0, #42; ret */

static int check_map_jit(void)
{
    void *p = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    if (p == MAP_FAILED) return printf("mmap: %s", strerror(errno)), 1;
    pthread_jit_write_protect_np(0);
    memcpy(p, return_42, sizeof(return_42));
    pthread_jit_write_protect_np(1);
    sys_icache_invalidate(p, sizeof(return_42));
    int got = ((int (*)(void))p)();
    printf("ran code, returned %d", got);
    return got != 42;
}

static int check_flip(void)
{
    void *p = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    memcpy(p, return_42, sizeof(return_42));
    if (mprotect(p, 0x4000, PROT_READ | PROT_EXEC)) return printf("mprotect: %s", strerror(errno)), 1;
    sys_icache_invalidate(p, sizeof(return_42));
    int got = ((int (*)(void))p)();
    printf("ran code, returned %d", got);
    return got != 42;
}

static int check_range(const uint64_t *addrs, int count)
{
    int refused = 0;
    for (int i = 0; i < count; i++) {
        mach_vm_address_t at = addrs[i];
        kern_return_t kr = vm_allocate(mach_task_self(), (vm_address_t *)&at, 0x10000, VM_FLAGS_FIXED);
        printf("%s%#llx %s", i ? ", " : "", (unsigned long long)addrs[i], kr ? "refused" : "mapped");
        refused += kr != KERN_SUCCESS;
    }
    return refused != 0;
}

static int check_low(void)
{
    static const uint64_t addrs[] = {0x10000, 0x400000, 0x7ffe0000, 0xff000000};
    return check_range(addrs, 4);
}

static int check_above_4g(void)
{
    static const uint64_t addrs[] = {0x140000000, 0x180000000, 0x1000000000, 0x7000000000, 0x7f0000000000};
    return check_range(addrs, 5);
}

/* A 4 GB window for one 32-bit program, aligned to 4 GB so guest address and base never carry. */
static int check_window(void)
{
    char *p = mmap(NULL, 2ull << 32, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) return printf("mmap: %s", strerror(errno)), 1;
    char *base = (char *)(((uintptr_t)p + 0xffffffffull) & ~0xffffffffull);
    int rc = mprotect(base + 0x400000, 0x10000, PROT_READ | PROT_WRITE);
    if (!rc) base[0x400000] = 1;
    printf("window at %p, guest 0x400000 %s", (void *)base, rc ? "refused" : "written");
    return rc;
}

#define LOOP(name, body)                                                                                               \
    static double name(void)                                                                                           \
    {                                                                                                                  \
        static uint64_t data[512];                                                                                     \
        mach_timebase_info_data_t tb;                                                                                  \
        mach_timebase_info(&tb);                                                                                       \
        double best = 1e9;                                                                                             \
        for (int run = 0; run < 5; run++) {                                                                            \
            uint64_t n = 20000000, p = (uint64_t)data, t = mach_absolute_time();                                       \
            __asm__ volatile("1: " body " subs %0, %0, #1\n b.ne 1b" : "+r"(n), "+r"(p)::"x9", "x10", "x11", "x12",     \
                             "x13", "cc", "memory");                                                                   \
            double ns = (double)(mach_absolute_time() - t) * tb.numer / tb.denom / 20000000;                           \
            if (ns < best) best = ns;                                                                                  \
        }                                                                                                              \
        return best;                                                                                                   \
    }

/* Three loads and a store with some arithmetic: apart in memory, and with the store read back next time. */
#define MIX(load, store, back)                                                                                         \
    load " x9,[%1]\n " load " x10,[%1,#8]\n add x9,x9,x10\n " load " x11,[%1,#" back "]\n eor x9,x9,x11\n " store      \
         " x9,[%1,#128]\n"
LOOP(apart_plain, MIX("ldur", "stur", "64"))
LOOP(apart_loads, MIX("ldapur", "stur", "64"))
LOOP(apart_stores, MIX("ldur", "stlur", "64"))
LOOP(apart_both, MIX("ldapur", "stlur", "64"))
LOOP(back_plain, MIX("ldur", "stur", "128"))
LOOP(back_loads, MIX("ldapur", "stur", "128"))
LOOP(back_stores, MIX("ldur", "stlur", "128"))
LOOP(back_both, MIX("ldapur", "stlur", "128"))

static int check_order_cost(void)
{
    printf("ns, plain / ordered loads / ordered stores / both: %.2f %.2f %.2f %.2f, reading the store back: "
           "%.2f %.2f %.2f %.2f",
           apart_plain(), apart_loads(), apart_stores(), apart_both(), back_plain(), back_loads(), back_stores(),
           back_both());
    return 0;
}

static const struct
{
    const char *name;
    int (*check)(void);
} checks[] = {
    {"x18 kept in custom mode", check_x18},
    {"x86 memory order in hardware", check_hardware_order},
    {"4 KB pages", check_4k_pages},
    {"kernel offers x86 features", check_supported},
    {"generated code, MAP_JIT", check_map_jit},
    {"generated code, writable then executable", check_flip},
    {"memory below 4 GB", check_low},
    {"fixed addresses above 4 GB", check_above_4g},
    {"a 4 GB window for a 32-bit program", check_window},
    {"cost of x86 memory order", check_order_cost},
};

int main(int argc, char **argv)
{
    if (argc > 1)
    {
        int i = atoi(argv[1]), rc;
        printf("%-44s ", checks[i].name);
        rc = checks[i].check();
        printf("\n");
        return rc != 0;
    }
    printf("page size %d\n", getpagesize());
    for (int i = 0; i < (int)(sizeof(checks) / sizeof(checks[0])); i++) {
        char index[8];
        char *child[] = {argv[0], index, NULL};
        pid_t pid;
        int status;
        snprintf(index, sizeof(index), "%d", i);
        fflush(stdout);
        if (posix_spawn(&pid, argv[0], NULL, NULL, child, environ)) return 2;
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status)) printf("%-44s killed: %s\n", checks[i].name, strsignal(WTERMSIG(status)));
    }
    return 0;
}
