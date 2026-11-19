/* VirtualAlloc churn: reserve/commit/free regions of mixed sizes (top-down, bottom-up, at a hinted
   address), stamp every page with its owner, and check no two live regions share memory.
   Run: wine tests/build/valloc_alias32.exe [rounds] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define LIVE 128

int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 20000, r, i, bad = 0, allocfail = 0;
    struct { char *p; SIZE_T size; unsigned tag; } live[LIVE] = {{0}};
    unsigned seed = 12345;
    SYSTEM_INFO si;
    DWORD start = GetTickCount();
    GetSystemInfo(&si);
    for (r = 0; r < rounds; r++)
    {
        int s;
        seed = seed * 1103515245 + 12345;
        s = (seed >> 8) % LIVE;
        if (live[s].p)
        {
            SIZE_T off;
            for (off = 0; off < live[s].size; off += si.dwPageSize)
                if (*(unsigned *)(live[s].p + off) != live[s].tag) { if (bad < 5) printf("region %p+%lx overwritten: %08x, want %08x\n", live[s].p, (unsigned long)off, *(unsigned *)(live[s].p + off), live[s].tag); bad++; break; }
            VirtualFree(live[s].p, 0, MEM_RELEASE);
            live[s].p = NULL;
        }
        else
        {
            SIZE_T size = (SIZE_T)si.dwPageSize * (1 + (seed >> 16) % 64);
            DWORD type = MEM_RESERVE | MEM_COMMIT;
            void *hint = NULL;
            SIZE_T off;
            switch ((seed >> 4) & 3)
            {
            case 1: type |= MEM_TOP_DOWN; break;
            case 2: hint = (void *)(ULONG_PTR)(0x10000000 + ((seed >> 12) & 0xfff) * 0x10000); break;
            }
            live[s].p = VirtualAlloc(hint, size, type, PAGE_READWRITE);
            if (!live[s].p && hint) live[s].p = VirtualAlloc(NULL, size, type, PAGE_READWRITE);
            if (!live[s].p) { allocfail++; continue; }
            live[s].size = size;
            live[s].tag = seed | 1;
            for (off = 0; off < size; off += si.dwPageSize) *(unsigned *)(live[s].p + off) = live[s].tag;
            for (i = 0; i < LIVE; i++)
                if (i != s && live[i].p && live[s].p < live[i].p + live[i].size && live[i].p < live[s].p + size)
                { if (bad < 5) printf("overlap: %p+%lx and %p+%lx\n", live[s].p, (unsigned long)size, live[i].p, (unsigned long)live[i].size); bad++; }
        }
    }
    printf("%s: %d rounds, %d overlaps/overwrites, %d allocation failures, %lu ms\n", bad ? "FAIL" : "ok", rounds, bad, allocfail, GetTickCount() - start);
    return bad != 0;
}
