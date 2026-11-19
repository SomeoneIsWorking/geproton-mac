/* Threads created suspended, their context read (and optionally written back) before the first resume,
   as Mono does. Run: wine tests/build/wow64_newthread32.exe [threads] [set-context 0|1] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static volatile LONG ran;
static DWORD WINAPI worker(void *arg) { InterlockedIncrement(&ran); return (DWORD)(ULONG_PTR)arg; }

int main(int argc, char **argv)
{
    int threads = argc > 1 ? atoi(argv[1]) : 2000, setctx = argc > 2 && atoi(argv[2]), t, badctx = 0, badexit = 0;
    DWORD start = GetTickCount();
    for (t = 0; t < threads; t++)
    {
        CONTEXT ctx;
        DWORD code = 0;
        HANDLE h = CreateThread(NULL, 0, worker, (void *)(ULONG_PTR)(t + 1), CREATE_SUSPENDED, NULL);
        if (!h) { printf("CreateThread failed %lu\n", GetLastError()); return 3; }
        ctx.ContextFlags = CONTEXT_FULL;
        if (!GetThreadContext(h, &ctx)) badctx++;
#ifndef _WIN64
        else if (ctx.SegCs == 0x2b || ctx.SegCs == 0x33 || !ctx.Eip) { if (badctx < 5) printf("new thread ctx: eip %08lx esp %08lx cs %04lx\n", ctx.Eip, ctx.Esp, ctx.SegCs); badctx++; }
#endif
        else if (setctx && !SetThreadContext(h, &ctx)) badctx++;
        ResumeThread(h);
        if (WaitForSingleObject(h, 5000)) { printf("thread %d hung\n", t); return 4; }
        GetExitCodeThread(h, &code);
        if (code != (DWORD)(t + 1)) { if (badexit < 5) printf("thread %d exit code %08lx\n", t, code); badexit++; }
        CloseHandle(h);
    }
    printf("%s: %d suspended-start threads (setctx=%d), %ld ran, %d bad contexts, %d bad exits, %lu ms\n",
           badctx || badexit || ran != threads ? "FAIL" : "ok", threads, setctx, ran, badctx, badexit, GetTickCount() - start);
    return badctx || badexit || ran != threads;
}
