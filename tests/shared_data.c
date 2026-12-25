/* Read Windows' shared data page (KUSER_SHARED_DATA) straight from its fixed address, the ways programs do. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define PAGE 0x7ffe0000

static int failed;

static void check( const char *what, int ok )
{
    printf( "%-34s %s\n", what, ok ? "ok" : "FAILED" );
    failed |= !ok;
}

int main(void)
{
    volatile ULONG_PTR opaque = PAGE;
    ULONG_PTR page = opaque;
    ULONGLONG before, tick, tick2;
    ULONG mult, major;
    WCHAR root[8];
    char vec[16];
    int i, moved = 0;

    before = GetTickCount64();
#ifdef __x86_64__
    __asm__( "movq 0x7ffe0320, %0; movl 0x7ffe0004, %1" : "=r"(tick), "=r"(mult) );
    __asm__( "movl $0x7ffe0000, %%ecx; movl 0x26c(%%rcx), %0" : "=r"(major) :: "rcx" );
#else
    ULONG low;
    __asm__( "movl 0x7ffe0320, %0" : "=r"(low) );
    __asm__( "movl 0x7ffe0004, %0" : "=r"(mult) );
    __asm__( "movl $0x7ffe0000, %%ecx; movl 0x26c(%%ecx), %0" : "=r"(major) :: "ecx" );
    tick = low;
#endif
    tick = (tick * mult) >> 24;
    check( "address in the instruction", tick + 1000 >= before && tick <= before + 1000 );
    check( "address in a constant register", major >= 5 && major < 20 );

    major = *(volatile ULONG *)(page + 0x26c);
    check( "address from memory", major >= 5 && major < 20 );
    check( "byte, zero extended", *(volatile BYTE *)(page + 0x26c) == major );
    check( "byte, sign extended", *(volatile signed char *)(page + 0x26c) == (int)major );
    check( "16 bits, sign extended", *(volatile short *)(page + 0x26c) == (int)major );
    for (i = 0; i < 7; i++) root[i] = ((volatile WCHAR *)(page + 0x30))[i];
    root[7] = 0;
    check( "array of 16 bits", !wcsicmp( root, L"C:\\wind" ) );
    __asm__( "movdqu (%1), %%xmm0; movdqu %%xmm0, (%2)" : "=m"(vec) : "r"(page + 0x30), "r"(vec) : "xmm0", "memory" );
    check( "16 bytes to a vector register", !memcmp( vec, root, 14 ) );
    memcpy( vec, (void *)(page + 0x30), 14 );
    check( "memcpy", !memcmp( vec, root, 14 ) );

    /* a clock has to move, whichever way it is read */
    tick = *(volatile ULONGLONG *)(page + 0x320);
    for (i = 0; i < 200 && !moved; i++)
    {
        Sleep( 1 );
        tick2 = *(volatile ULONGLONG *)(page + 0x320);
        moved = tick2 != tick;
    }
    check( "tick count moves", moved );
    printf( "%s\n", failed ? "failed" : "passed" );
    return failed;
}
