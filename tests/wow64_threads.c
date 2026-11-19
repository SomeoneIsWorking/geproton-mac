/* WoW64 stress test: many short 32-bit threads, each with a private heap, plus waits.
   Build: tests/build-tests.sh. Run: wine tests/build/wow64_threads.exe [threads] [rounds] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static volatile LONG done;
static CRITICAL_SECTION cs;

static DWORD WINAPI worker(void *arg)
{
    HANDLE heap = HeapCreate(0, 0, 0);
    int i;
    if (!heap) { printf("HeapCreate failed %lu\n", GetLastError()); return 1; }
    for (i = 0; i < 200; i++)
    {
        void *p = HeapAlloc(heap, 0, 64 + (i * 37) % 4000);
        if (!p) { printf("HeapAlloc failed\n"); return 2; }
        EnterCriticalSection(&cs);
        LeaveCriticalSection(&cs);
        if (!(i % 50)) Sleep(0);
        HeapFree(heap, 0, p);
    }
    HeapDestroy(heap);
    InterlockedIncrement(&done);
    return 0;
}

int main(int argc, char **argv)
{
    int threads = argc > 1 ? atoi(argv[1]) : 64, rounds = argc > 2 ? atoi(argv[2]) : 20, r, t;
    HANDLE *h = malloc(sizeof(*h) * threads);
    DWORD start = GetTickCount();
    InitializeCriticalSection(&cs);
    for (r = 0; r < rounds; r++)
    {
        for (t = 0; t < threads; t++)
            if (!(h[t] = CreateThread(NULL, 0, worker, NULL, 0, NULL))) { printf("CreateThread failed %lu\n", GetLastError()); return 3; }
        for (t = 0; t < threads; t++) { WaitForSingleObject(h[t], INFINITE); CloseHandle(h[t]); }
    }
    printf("ok: %ld of %d threads finished in %lu ms (sizeof(void*)=%u)\n", done, threads * rounds, GetTickCount() - start, (unsigned)sizeof(void*));
    return done == threads * rounds ? 0 : 4;
}
