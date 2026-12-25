/* Code that rewrites itself, faults on purpose and steps itself, as packers, copy protection and script engines do.
 * Each check states what Windows on an x86 processor does. Prints one line per check, exits with the number wrong.
 * Build: x86_64-w64-mingw32-gcc -O2 -o odd_code64.exe odd_code.c   (i686-w64-mingw32-gcc for 32 bits)
 * Usage: odd_code.exe [-known NAME,NAME...] [check-name]   (known gaps are printed but not counted) */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN64
#define IP Rip
#define AX Rax
#else
#define IP Eip
#define AX Eax
#endif

typedef int (*code_fn)(void);
typedef unsigned char byte;

static byte *page;             /* 64 KB, readable, writable and executable */
static byte *resume;           /* where the handler continues, or NULL to continue in place */
static volatile LONG faults;
static DWORD fault_code;
static byte *fault_at;         /* ExceptionAddress */
static byte *fault_ip;         /* the instruction pointer in the context */
static ULONG_PTR fault_kind, fault_data, fault_dr6;
static int steps_wanted;       /* keep the trap flag set for this many steps */
static byte *steps[16];
static int wrong;
static const char *only, *known = "";

static LONG CALLBACK handler(EXCEPTION_POINTERS *e)
{
    EXCEPTION_RECORD *r = e->ExceptionRecord;
    CONTEXT *c = e->ContextRecord;
    int n = InterlockedIncrement(&faults) - 1;

    if (r->ExceptionCode == 0x40010006 || r->ExceptionCode == 0x406d1388) return EXCEPTION_CONTINUE_SEARCH;
    if (n < 16) steps[n] = (byte *)c->IP;
    if (!n)
    {
        fault_code = r->ExceptionCode;
        fault_at = r->ExceptionAddress;
        fault_ip = (byte *)c->IP;
        fault_kind = r->NumberParameters > 0 ? r->ExceptionInformation[0] : 0;
        fault_data = r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0;
        fault_dr6 = c->Dr6;
    }
    if (n > 64) ExitProcess(99);
    if (r->ExceptionCode == EXCEPTION_SINGLE_STEP && n + 1 < steps_wanted) c->EFlags |= 0x100;
    else c->EFlags &= ~0x100;
    c->Dr7 = 0;
    if (resume) c->IP = (ULONG_PTR)resume;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static int start(const char *name)
{
    if (page) VirtualFree(page, 0, MEM_RELEASE);
    page = VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    faults = 0;
    fault_code = 0;
    fault_at = fault_ip = resume = NULL;
    fault_kind = fault_data = fault_dr6 = 0;
    steps_wanted = 0;
    memset(steps, 0, sizeof(steps));
    memset(page, 0xcc, 0x10000);
    return !only || !strcmp(only, name);
}

static void check(int good, const char *name, const char *format, ...)
{
    va_list args;
    const char *at = strstr(known, name);
    size_t length = strlen(name);
    int gap = 0;

    for (; at && !gap; at = strstr(at + 1, name))
        gap = (at == known || at[-1] == ',') && (!at[length] || at[length] == ',');
    printf("%s  %-22s ", good ? "ok   " : gap ? "known" : "WRONG", name);
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
    fflush(stdout);
    if (!good && !gap) wrong++;
}

/* mov eax, value; ret */
static byte *put_return(byte *at, int value)
{
    *at++ = 0xb8;
    memcpy(at, &value, 4);
    at += 4;
    *at++ = 0xc3;
    return at;
}

/* Run the bytes, expect one exception with this code and address, continue at a return of 77. */
static void expect_fault(const char *name, const byte *code, int size, DWORD want, int at, int ip)
{
    int got;
    if (!start(name)) return;
    memcpy(page, code, size);
    put_return(page + 0x100, 77);
    resume = page + 0x100;
    got = ((code_fn)page)();
    check(got == 77 && faults == 1 && fault_code == want && fault_at == page + at && fault_ip == page + ip, name,
          "code %08lx at +%d, ip +%d, %ld faults, returned %d (Windows: %08lx, +%d, +%d)", fault_code,
          (int)(fault_at - page), (int)(fault_ip - page), faults, got, want, at, ip);
}

static void rewritten(const char *name, int count)
{
    int i, bad = 0;
    if (!start(name)) return;
    for (i = 0; i < count; i++)
    {
        put_return(page, i);
        if (((code_fn)page)() != i) bad++;
    }
    check(!bad, name, "%d of %d calls ran old code", bad, count);
}

/* A loop with a counter some bytes behind its code, in the same page or the next ones. */
static void data_beside(const char *name, int distance)
{
    static const byte code[] = {
#ifdef _WIN64
        0x83, 0x01, 0x01, 0xff, 0xca, 0x75, 0xf9, 0xc3  /* L: add dword [rcx],1; dec edx; jnz L; ret */
#else
        0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x08, /* mov ecx,[esp+4]; mov edx,[esp+8] */
        0x83, 0x01, 0x01, 0x4a, 0x75, 0xfa, 0xc3        /* L: add dword [ecx],1; dec edx; jnz L; ret */
#endif
    };
    LARGE_INTEGER frequency, from, to;
    int *counter, count = 1000000;
    double us;
    if (!start(name)) return;
    memcpy(page, code, sizeof(code));
    counter = (int *)(page + distance);
    *counter = 0;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&from);
    ((void (__cdecl *)(int *, int))page)(counter, count);
    QueryPerformanceCounter(&to);
    us = (to.QuadPart - from.QuadPart) * 1e6 / frequency.QuadPart / count;
    put_return(page, 9);
    check(*counter == count && us < 1 && ((code_fn)page)() == 9, name, "%d stores counted of %d, %.3f us each", *counter, count, us);
}

/* The code stores into the instruction right behind the store. */
static void rewrites_next(void)
{
    int i, bad = 0;
    if (!start("rewrites_next")) return;
    for (i = 0; i < 200; i++)
    {
        byte *p = page;
#ifdef _WIN64
        *p++ = 0xc6; *p++ = 0x05; memset(p, 0, 4); *p = 1; p += 4; *p++ = (byte)i; /* mov byte [rip+1], i */
#else
        *p++ = 0xc6; *p++ = 0x05; *(byte **)p = page + 8; p += 4; *p++ = (byte)i;  /* mov byte [page+8], i */
#endif
        put_return(p, 0xee);
        if (((code_fn)page)() != i) bad++;
    }
    check(!bad, "rewrites_next", "%d of 200 ran the bytes from before the store", bad);
}

/* A function of the program's own image, changed the way a packer does it. */
__attribute__((noinline, section(".text"))) static int in_image(void)
{
    int v;
    __asm__ volatile("movl $0x11223344, %0" : "=a"(v));
    return v;
}

static void image_patched(void)
{
    byte *p = (byte *)in_image;
    DWORD old;
    int i, first, second;
    if (!start("image_patched")) return;
    first = in_image();
    for (i = 0; i < 32 && memcmp(p + i, "\x44\x33\x22\x11", 4); i++) ;
    VirtualProtect(p, 64, PAGE_READWRITE, &old);
    memcpy(p + i, "\x88\x77\x66\x55", 4);
    VirtualProtect(p, 64, old, &old);
    second = ((int (*volatile)(void))in_image)();
    check(first == 0x11223344 && second == 0x55667788, "image_patched", "%x then %x", first, second);
}

static void own_process_write(void)
{
    int i, bad = 0;
    byte code[8];
    SIZE_T done;
    if (!start("own_process_write")) return;
    for (i = 0; i < 200; i++)
    {
        put_return(code, i);
        WriteProcessMemory(GetCurrentProcess(), page, code, 6, &done);
        if (((code_fn)page)() != i) bad++;
    }
    check(!bad, "own_process_write", "%d of 200 calls ran old code", bad);
}

/* Another process writes into code this one has run, pausing it meanwhile or not. The other process is this program with -child. */
#define CHILD_MAP "odd_code_child"

static int child(void)
{
    HANDLE map = OpenFileMappingA(FILE_MAP_WRITE, FALSE, CHILD_MAP);
    void **slot = MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    DWORD from = GetTickCount();
    page = VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    put_return(page, 5);
    if (((code_fn)page)() != 5) return 1;
    InterlockedExchangePointer(slot, page);
    while (GetTickCount() - from < 10000)
        if (((code_fn)page)() == 6) return 0;
    return 2;
}

static void from_outside(const char *name, int pause)
{
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    char self[MAX_PATH], command[MAX_PATH + 16];
    void *volatile *slot;
    byte code[8];
    HANDLE map;
    DWORD result = 99;
    int i, wrote;
    if (!start(name)) return;
    map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x1000, CHILD_MAP);
    slot = MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    GetModuleFileNameA(NULL, self, sizeof(self));
    sprintf(command, "\"%s\" -child", self);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        check(0, name, "no process, error %lu", GetLastError());
        return;
    }
    for (i = 0; i < 1000 && !*slot; i++) Sleep(10);
    Sleep(50);
    put_return(code, 6);
    if (pause) SuspendThread(pi.hThread);
    wrote = WriteProcessMemory(pi.hProcess, *slot, code, 6, NULL);
    if (pause) ResumeThread(pi.hThread);
    WaitForSingleObject(pi.hProcess, 20000);
    GetExitCodeProcess(pi.hProcess, &result);
    check(wrote && !result, name, "written %d, exit code %lu (Windows: 1, 0)", wrote, result);
    UnmapViewOfFile((void *)slot);
    CloseHandle(map);
}

/* Memory freed and taken again at the same address with other code in it. */
static void address_reused(void)
{
    int i, bad = 0, same = 0;
    byte *last = NULL;
    if (!start("address_reused")) return;
    for (i = 0; i < 200; i++)
    {
        byte *p = VirtualAlloc(last, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (!p) p = VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p == last) same++;
        put_return(p, i);
        if (((code_fn)p)() != i) bad++;
        VirtualFree(p, 0, MEM_RELEASE);
        last = p;
    }
    check(!bad && same > 100, "address_reused", "%d of 200 calls ran old code, same address %d times", bad, same);
}

/* The same memory seen at two addresses: written through one, run through the other. */
static void two_views(int flush)
{
    const char *name = flush ? "two_views_flushed" : "two_views";
    HANDLE map;
    byte *w, *x;
    int i, bad = 0;
    if (!start(name)) return;
    map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_EXECUTE_READWRITE, 0, 0x10000, NULL);
    w = MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    x = MapViewOfFile(map, FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 0);
    if (!w || !x)
    {
        check(0, name, "no views, error %lu", GetLastError());
        return;
    }
    for (i = 0; i < 200; i++)
    {
        put_return(w, i);
        if (flush) FlushInstructionCache(GetCurrentProcess(), x, 16);
        if (((code_fn)x)() != i) bad++;
    }
    check(!bad, name, "%d of 200 calls ran old code", bad);
    UnmapViewOfFile(w);
    UnmapViewOfFile(x);
    CloseHandle(map);
}

/* Another thread rewrites a loop's exit while it runs. */
static DWORD WINAPI stop_loop(void *arg)
{
    Sleep(50);
    *(volatile byte *)arg = 0x00; /* jmp to itself becomes jmp to the next instruction */
    return 0;
}

static void other_thread(void)
{
    HANDLE t, runner;
    DWORD waited, value = 0;
    if (!start("other_thread")) return;
    page[0] = 0xeb;
    page[1] = 0xfe;
    put_return(page + 2, 5);
    runner = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)page, NULL, 0, NULL);
    t = CreateThread(NULL, 0, stop_loop, page + 1, 0, NULL);
    waited = WaitForSingleObject(runner, 3000);
    GetExitCodeThread(runner, &value);
    if (waited) TerminateThread(runner, 0);
    WaitForSingleObject(t, INFINITE);
    check(!waited && value == 5, "other_thread", waited ? "the loop never saw the store" : "left the loop with %lu", value);
}

/* Threads that each rewrite and run a function of their own, all in one page. */
static DWORD WINAPI write_and_run(void *arg)
{
    byte *at = arg;
    int i, bad = 0;
    for (i = 0; i < 3000; i++)
    {
        put_return(at, i);
        if (((code_fn)at)() != i) bad++;
    }
    return bad;
}

static void threads_share_page(void)
{
    HANDLE threads[4];
    DWORD bad = 0, one, waited;
    int i;
    if (!start("threads_share_page")) return;
    for (i = 0; i < 4; i++) threads[i] = CreateThread(NULL, 0, write_and_run, page + i * 0x40, 0, NULL);
    waited = WaitForMultipleObjects(4, threads, TRUE, 30000);
    for (i = 0; i < 4; i++)
    {
        GetExitCodeThread(threads[i], &one);
        bad += one;
    }
    check(waited == WAIT_OBJECT_0 && !bad, "threads_share_page", "%lu of 12000 calls ran old code", bad);
}

/* A jump into the middle of an instruction already run. */
static void overlapping(void)
{
    /* xor eax,eax; L: mov ecx,0x9090c3b0 ... entered at L+1 the bytes are mov al,0xc3; nop; nop */
    static const byte code[] = { 0x31, 0xc0, 0xb9, 0xb0, 0x2a, 0xc3, 0x90, 0xb0, 0x07, 0xeb, 0xf8 };
    int got;
    if (!start("overlapping")) return;
    memcpy(page, code, sizeof(code));
    got = ((code_fn)page)();
    check(got == 0x2a, "overlapping", "returned %d (Windows: 42)", got);
}

static void across_pages(void)
{
    int i, bad = 0;
    if (!start("across_pages")) return;
    for (i = 0; i < 400; i++)
    {
        int v = (int)(i * 0x01010101u);
        put_return(page + 0x1000 - 3, v);   /* the constant lies on both sides */
        if (((code_fn)(page + 0x1000 - 3))() != v) bad++;
        page[0x1000 + 1] ^= 0x55;           /* only the second page changes */
        if (((code_fn)(page + 0x1000 - 3))() != (v ^ 0x55000000)) bad++;
    }
    check(!bad, "across_pages", "%d of 800 calls ran old code", bad);
}

/* pushf; or dword [sp],0x100; popf; nop; nop; nop; ret: a fault behind each instruction after popf's next. */
static void single_step(void)
{
    static const byte code[] = { 0x9c, 0x81, 0x0c, 0x24, 0x00, 0x01, 0x00, 0x00, 0x9d, 0x90, 0x90, 0x90, 0x90,
                                 0xb8, 0x4d, 0x00, 0x00, 0x00, 0xc3 };
    int got;
    if (!start("single_step")) return;
    memcpy(page, code, sizeof(code));
    steps_wanted = 3;
    got = ((code_fn)page)();
    check(got == 77 && faults == 3 && fault_code == EXCEPTION_SINGLE_STEP && steps[0] == page + 10 &&
          steps[1] == page + 11 && steps[2] == page + 12, "single_step",
          "code %08lx, %ld steps at +%d +%d +%d, returned %d (Windows: 80000004, 3 steps at +10 +11 +12)", fault_code,
          faults, steps[0] ? (int)(steps[0] - page) : -1, steps[1] ? (int)(steps[1] - page) : -1,
          steps[2] ? (int)(steps[2] - page) : -1, got);
}

/* A processor breakpoint on an instruction, set through the thread's context. */
static void debug_register(void)
{
    CONTEXT c;
    int got, set;
    if (!start("debug_register")) return;
    page[0] = page[1] = page[2] = 0x90;
    put_return(page + 3, 1);
    put_return(page + 0x100, 77);
    resume = page + 0x100;
    memset(&c, 0, sizeof(c));
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    GetThreadContext(GetCurrentThread(), &c);
    c.Dr0 = (ULONG_PTR)(page + 2);
    c.Dr7 = 1;
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    set = SetThreadContext(GetCurrentThread(), &c);
    memset(&c, 0, sizeof(c));
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    GetThreadContext(GetCurrentThread(), &c);
    got = ((code_fn)page)();
    check(got == 77 && fault_code == EXCEPTION_SINGLE_STEP && fault_at == page + 2, "debug_register",
          "set %d, reads back %s, code %08lx, returned %d (Windows: 80000004, 77)", set,
          c.Dr0 == (ULONG_PTR)(page + 2) ? "yes" : "no", fault_code, got);
    c.Dr0 = c.Dr7 = 0;
    SetThreadContext(GetCurrentThread(), &c);
}

static void protected_page(const char *name, DWORD protect, DWORD want, ULONG_PTR kind)
{
    DWORD old;
    int got;
    if (!start(name)) return;
    put_return(page + 0x4000, 1);
    ((code_fn)(page + 0x4000))();
    put_return(page + 0x100, 77);
    resume = page + 0x100;
    VirtualProtect(page + 0x4000, 0x1000, protect, &old);
    got = ((code_fn)(page + 0x4000))();
    VirtualProtect(page + 0x4000, 0x1000, PAGE_EXECUTE_READWRITE, &old);
    check(got == 77 && fault_code == want && fault_kind == kind && fault_data == (ULONG_PTR)(page + 0x4000), name,
          "code %08lx, kind %lu, address %s, returned %d (Windows: %08lx, kind %lu, 77)", fault_code,
          (unsigned long)fault_kind, fault_data == (ULONG_PTR)(page + 0x4000) ? "right" : "wrong", got, want,
          (unsigned long)kind);
}

/* Registers and flags seen by the handler, and changed by it. */
static LONG CALLBACK edit(EXCEPTION_POINTERS *e)
{
    CONTEXT *c = e->ContextRecord;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    fault_code = (DWORD)c->AX;
    fault_kind = c->EFlags & 0x8d5;
    c->AX += 5;
    c->EFlags ^= 1;
    c->IP += 2;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void context_edited(void)
{
    /* mov eax,0x7fffffff; add eax,1; ud2; adc eax,0; ret */
    static const byte code[] = { 0xb8, 0xff, 0xff, 0xff, 0x7f, 0x83, 0xc0, 0x01, 0x0f, 0x0b, 0x83, 0xd0, 0x00, 0xc3 };
    void *h;
    int got;
    if (!start("context_edited")) return;
    memcpy(page, code, sizeof(code));
    h = AddVectoredExceptionHandler(1, edit);
    got = ((code_fn)page)();
    RemoveVectoredExceptionHandler(h);
    check(fault_code == 0x80000000 && fault_kind == 0x894 && got == (int)0x80000006, "context_edited",
          "eax %08lx, flags %03lx, returned %08x (Windows: 80000000, 894, 80000006)", fault_code,
          (unsigned long)fault_kind, got);
}

/* fldz; fnstenv [sp-28]; the x87 unit's record of its last instruction gives code its own address. */
static void x87_address(void)
{
#ifndef _WIN64
    static const byte code[] = { 0xd9, 0xee, 0xd9, 0x74, 0x24, 0xe4, 0x8b, 0x44, 0x24, 0xf0, 0xdd, 0xd8, 0xc3 };
    byte *got;
    if (!start("x87_address")) return;
    memcpy(page, code, sizeof(code));
    got = (byte *)((code_fn)page)();
    __asm__ volatile("fninit");
    check(got == page, "x87_address", "%p (Windows: %p)", got, page);
#endif
}

int main(int argc, char **argv)
{
    static const byte int3[] = { 0x90, 0xcc, 0x90 }, int3_long[] = { 0x90, 0xcd, 0x03, 0x90 };
    static const byte icebp[] = { 0x90, 0xf1, 0x90 }, int2d[] = { 0x31, 0xc0, 0xcd, 0x2d, 0x90, 0x90 };
    static const byte ud2[] = { 0x90, 0x0f, 0x0b }, hlt[] = { 0x90, 0xf4 }, cli[] = { 0x90, 0xfa };
    static const byte in_al[] = { 0x90, 0xec }, int_ff[] = { 0x90, 0xcd, 0xff };
    static const byte divide[] = { 0x31, 0xc9, 0x31, 0xd2, 0x90, 0xf7, 0xf1 };

    if (argc > 1 && !strcmp(argv[1], "-child")) return child();
    if (argc > 2 && !strcmp(argv[1], "-known"))
    {
        known = argv[2];
        argc -= 2;
        argv += 2;
    }
    if (argc > 1) only = argv[1];
    AddVectoredExceptionHandler(1, handler);

    rewritten("rewritten", 500);
    rewritten("rewritten_often", 20000);
    data_beside("data_same_page", 0x40);
    data_beside("data_next_page", 0x1000);
    data_beside("data_far", 0x8000);
    rewrites_next();
    image_patched();
    own_process_write();
    from_outside("from_outside_paused", 1);
    from_outside("from_outside", 0);
    address_reused();
    two_views(1);
    two_views(0);
    other_thread();
    threads_share_page();
    overlapping();
    across_pages();
    expect_fault("int3", int3, sizeof(int3), EXCEPTION_BREAKPOINT, 1, 1);
    expect_fault("int3_long", int3_long, sizeof(int3_long), EXCEPTION_BREAKPOINT, 2, 2);
    expect_fault("icebp", icebp, sizeof(icebp), EXCEPTION_SINGLE_STEP, 2, 2);
    expect_fault("int2d", int2d, sizeof(int2d), EXCEPTION_BREAKPOINT, 5, 4);
    expect_fault("ud2", ud2, sizeof(ud2), EXCEPTION_ILLEGAL_INSTRUCTION, 1, 1);
    expect_fault("hlt", hlt, sizeof(hlt), EXCEPTION_PRIV_INSTRUCTION, 1, 1);
    expect_fault("cli", cli, sizeof(cli), EXCEPTION_PRIV_INSTRUCTION, 1, 1);
    expect_fault("in", in_al, sizeof(in_al), EXCEPTION_PRIV_INSTRUCTION, 1, 1);
    expect_fault("int_ff", int_ff, sizeof(int_ff), EXCEPTION_ACCESS_VIOLATION, 1, 1);
    expect_fault("divide_by_zero", divide, sizeof(divide), EXCEPTION_INT_DIVIDE_BY_ZERO, 5, 5);
    single_step();
    debug_register();
    protected_page("guard_page", PAGE_EXECUTE_READWRITE | PAGE_GUARD, STATUS_GUARD_PAGE_VIOLATION, 8);
    protected_page("no_execute", PAGE_READWRITE, EXCEPTION_ACCESS_VIOLATION, 8);
    protected_page("no_access", PAGE_NOACCESS, EXCEPTION_ACCESS_VIOLATION, 8);
    context_edited();
    x87_address();
    printf("%d wrong\n", wrong);
    return wrong;
}
