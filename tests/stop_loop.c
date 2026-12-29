/* Stops a thread that never leaves a loop, 200 times, and reads its registers, as a garbage collector does.
 * The loop counts up in one register and keeps a copy in another, so each stop has to show it further on with both
 * alike. docs/issues/0025-looping-threads-cannot-be-stopped.md. Exit 1 and "BAD" when it can't be stopped or is wrong. */
#include <windows.h>
#include <stdio.h>

static DWORD WINAPI loop(void *arg)
{
    /* the only way back is a conditional jump */
#ifdef _WIN64
    __asm__ volatile("xor %%ebx,%%ebx\n1:\tinc %%rbx\n\tmov %%rbx,%%rsi\n\ttest %%rbx,%%rbx\n\tjne 1b" ::: "rbx", "rsi", "cc");
#else
    __asm__ volatile("xor %%ebx,%%ebx\n1:\tinc %%ebx\n\tmov %%ebx,%%esi\n\tcmp $-1,%%ebx\n\tjne 1b" ::: "ebx", "esi", "cc");
#endif
    return 0;
}

static DWORD WINAPI watch(void *arg)
{
    Sleep(20000);
    printf("BAD: the loop can't be stopped\n");
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 1);
    return 0;
}

int main(void)
{
    HANDLE thread = CreateThread(NULL, 0, loop, NULL, 0, NULL);
    ULONG_PTR count, copy, last = 0;
    int i, stuck = 0;

    CreateThread(NULL, 0, watch, NULL, 0, NULL);
    Sleep(50);
    for (i = 0; i < 200; i++)
    {
        CONTEXT context = { .ContextFlags = CONTEXT_FULL };
        if (SuspendThread(thread) == (DWORD)-1 || !GetThreadContext(thread, &context)) { printf("BAD: error %lu\n", GetLastError()); return 1; }
#ifdef _WIN64
        count = context.Rbx; copy = context.Rsi;
#else
        count = context.Ebx; copy = context.Esi;
#endif
        ResumeThread(thread);
        if (count - copy > 1) { printf("BAD: stop %d, %lx and %lx\n", i, (unsigned long)count, (unsigned long)copy); return 1; }
        stuck += count == last;
        last = count;
        Sleep(1);
    }
    if (stuck > 10) { printf("BAD: no progress in %d of 200 stops\n", stuck); return 1; }
    printf("ok: stopped 200 times, up to %lx\n", (unsigned long)last);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 0);
}
