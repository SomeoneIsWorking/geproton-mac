/* Code rewritten in a page that a system call has written to before. Args: none. Exit 0 if the new code runs. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void put(BYTE *at, int value)
{
    BYTE code[] = { 0xb8, 0, 0, 0, 0, 0xc3 };
    memcpy(code + 1, &value, 4);
    memcpy(at, code, sizeof(code));
}
static int run(BYTE *at) { return ((int (*)(void))at)(); }
int main(void)
{
    int with, bad = 0;
    for (with = 0; with < 2; with++)
    {
        BYTE *page = VirtualAlloc(NULL, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        BYTE *other = VirtualAlloc(NULL, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        int first, second;
        put(page, 1);
        first = run(page);
        if (with) VirtualProtect(other, 0x1000, PAGE_READONLY, (DWORD *)(page + 0x800));
        put(page, 2);
        second = run(page);
        printf("%s: %d then %d %s\n", with ? "system call wrote to the page" : "plain rewrite", first, second, second == 2 ? "ok" : "OLD CODE");
        bad |= second != 2;
    }
    return bad;
}
