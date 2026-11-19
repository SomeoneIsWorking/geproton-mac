/* What Mono's GC does: suspend busy threads, read their context, resume. The workers check their own
   registers/stack survive. Run: wine tests/build/wow64_suspend32.exe [workers] [suspends] [set-context 0|1] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static volatile LONG stop, bad;

static DWORD WINAPI worker(void *arg)
{
    volatile unsigned long long acc = 0;
    unsigned long n = 0;
    while (!stop)
    {
        /* same sequence twice; a register clobbered by a bad suspend/resume makes them differ */
        unsigned long i, r[2];
        int k;
        for (k = 0; k < 2; k++)
        {
            unsigned long a = (unsigned long)(ULONG_PTR)arg, b = a * 3 + 1;
            for (i = 0; i < 5000; i++) { a = a * 1103515245 + 12345; b ^= a >> 3; }
            r[k] = b;
        }
        if (r[0] != r[1]) InterlockedIncrement(&bad);
        acc += r[0];
        if (!(++n % 64)) Sleep(0);   /* also get suspended inside syscalls */
    }
    return (DWORD)acc;
}

int main(int argc, char **argv)
{
    int workers = argc > 1 ? atoi(argv[1]) : 8, suspends = argc > 2 ? atoi(argv[2]) : 20000, i, w;
    int setctx = argc > 3 && atoi(argv[3]);
    HANDLE *h = malloc(sizeof(*h) * workers);
    DWORD start = GetTickCount(), badctx = 0, failed = 0;
    for (w = 0; w < workers; w++) h[w] = CreateThread(NULL, 0, worker, (void *)(ULONG_PTR)(w + 1), 0, NULL);
    for (i = 0; i < suspends; i++)
    {
        CONTEXT ctx;
        w = i % workers;
        if (SuspendThread(h[w]) == (DWORD)-1) { failed++; continue; }
        ctx.ContextFlags = CONTEXT_FULL;
        if (!GetThreadContext(h[w], &ctx)) failed++;
#ifdef _WIN64
        else if (!ctx.Rip || !ctx.Rsp) badctx++;
#else
        /* 32-bit code: 0x23 on Linux, an LDT selector (0x107) on macOS; 0x2b is the 64-bit selector */
        else if (!ctx.Eip || !ctx.Esp || ctx.SegCs == 0x2b || ctx.SegCs == 0x33) { if (badctx < 5) printf("bad ctx: eip %08lx esp %08lx cs %04lx\n", ctx.Eip, ctx.Esp, ctx.SegCs); badctx++; }
#endif
        else if (setctx && !SetThreadContext(h[w], &ctx)) failed++;
        ResumeThread(h[w]);
    }
    stop = 1;
    WaitForMultipleObjects(workers, h, TRUE, 10000);
    printf("%s: %d suspends of %d workers in %lu ms, %lu failed, %lu bad contexts, %ld bad worker states\n",
           failed || badctx || bad ? "FAIL" : "ok", suspends, workers, GetTickCount() - start, failed, badctx, bad);
    return failed || badctx || bad;
}
