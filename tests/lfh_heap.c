/* A private heap switched to the low-fragmentation heap (as Mono does), hammered by several threads
   with small allocations, then checked with HeapValidate. Run: wine tests/build/lfh_heap32.exe [threads] [ops] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static HANDLE heap;
static int ops;
static volatile LONG failures;

static DWORD WINAPI worker(void *arg)
{
    void *slots[256] = {0};
    unsigned seed = (unsigned)(ULONG_PTR)arg * 2654435761u;
    int i;
    for (i = 0; i < ops; i++)
    {
        int s;
        seed = seed * 1103515245 + 12345;
        s = (seed >> 8) & 255;
        if (slots[s])
        {
            if (*(unsigned *)slots[s] != (unsigned)(ULONG_PTR)slots[s]) InterlockedIncrement(&failures);
            if (!HeapFree(heap, 0, slots[s])) InterlockedIncrement(&failures);
            slots[s] = NULL;
        }
        else
        {
            SIZE_T size = 8 + ((seed >> 16) % 500);
            if (!(slots[s] = HeapAlloc(heap, (seed & 1) ? HEAP_ZERO_MEMORY : 0, size))) { InterlockedIncrement(&failures); continue; }
            *(unsigned *)slots[s] = (unsigned)(ULONG_PTR)slots[s];
        }
    }
    for (i = 0; i < 256; i++) if (slots[i]) HeapFree(heap, 0, slots[i]);
    return 0;
}

int main(int argc, char **argv)
{
    int threads = argc > 1 ? atoi(argv[1]) : 8, t;
    ULONG lfh = 2, info = 0;
    HANDLE h[64];
    DWORD start = GetTickCount();
    BOOL valid;
    ops = argc > 2 ? atoi(argv[2]) : 200000;
    if (threads > 64) threads = 64;
    heap = HeapCreate(0, 0, 0);
    if (!HeapSetInformation(heap, HeapCompatibilityInformation, &lfh, sizeof(lfh))) printf("HeapSetInformation failed %lu\n", GetLastError());
    for (t = 0; t < threads; t++) h[t] = CreateThread(NULL, 0, worker, (void *)(ULONG_PTR)(t + 1), 0, NULL);
    WaitForMultipleObjects(threads, h, TRUE, INFINITE);
    valid = HeapValidate(heap, 0, NULL);
    HeapQueryInformation(heap, HeapCompatibilityInformation, &info, sizeof(info), NULL);
    printf("%s: %d threads x %d ops, %ld failures, HeapValidate %d, compat %lu, %lu ms\n",
           failures || !valid ? "FAIL" : "ok", threads, ops, failures, valid, info, GetTickCount() - start);
    return failures || !valid;
}
