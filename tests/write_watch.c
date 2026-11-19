/* MEM_WRITE_WATCH as Boehm GC (Mono) uses it: every written page must be reported, then reset.
   Run: wine tests/build/write_watch32.exe [rounds] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define PAGES 256

int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 200, r, i, missed = 0, extra = 0;
    SYSTEM_INFO si;
    char *mem;
    GetSystemInfo(&si);
    mem = VirtualAlloc(NULL, PAGES * si.dwPageSize, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);
    if (!mem) { printf("VirtualAlloc(MEM_WRITE_WATCH) failed %lu\n", GetLastError()); return 2; }
    for (r = 0; r < rounds; r++)
    {
        void *addrs[PAGES];
        ULONG_PTR count = PAGES;
        ULONG gran;
        char written[PAGES] = {0};
        int n = 0;
        ResetWriteWatch(mem, PAGES * si.dwPageSize);
        for (i = 0; i < PAGES; i++)
            if ((i * 7 + r) % 3 == 0) { mem[i * si.dwPageSize + (r % si.dwPageSize)] = (char)r; written[i] = 1; n++; }
        if (GetWriteWatch(0, mem, PAGES * si.dwPageSize, addrs, &count, &gran)) { printf("GetWriteWatch failed %lu\n", GetLastError()); return 3; }
        {
            char seen[PAGES] = {0};
            ULONG_PTR k;
            for (k = 0; k < count; k++) seen[((char *)addrs[k] - mem) / si.dwPageSize] = 1;
            for (i = 0; i < PAGES; i++) { if (written[i] && !seen[i]) missed++; if (!written[i] && seen[i]) extra++; }
        }
    }
    printf("%s: %d rounds, %d pages each, %d writes missed, %d pages reported unwritten\n", missed ? "FAIL" : "ok", rounds, PAGES, missed, extra);
    return missed != 0;
}
