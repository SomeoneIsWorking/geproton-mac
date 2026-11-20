/* teb_switch: arm64 Windows threads check that NtCurrentTeb() still names their own TEB after
 * sleeps, yields and busy work, i.e. after the host has switched them out. Built with Wine's own
 * headers (winegcc -b aarch64-windows), because that is the code the TEB fix covers.
 * Usage: teb_switch.exe [threads] [rounds]   Prints "ok" or the first mismatch. */
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <stdlib.h>

static LONG failures;
static int rounds = 2000;

static DWORD WINAPI worker(void *arg)
{
    TEB *teb = NtCurrentTeb();
    DWORD id = GetCurrentThreadId();
    volatile unsigned long spin = 0;
    int i;

    for (i = 0; i < rounds; i++)
    {
        switch (i % 3)
        {
        case 0: Sleep(0); break;
        case 1: SwitchToThread(); break;
        default: for (spin = 0; spin < 20000; spin++); break;
        }
        if (NtCurrentTeb() != teb || (DWORD)(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread != id)
        {
            printf("thread %lu round %d: TEB %p, expected %p\n", id, i, NtCurrentTeb(), teb);
            InterlockedIncrement(&failures);
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 8, i;
    HANDLE threads[64];

    if (argc > 2) rounds = atoi(argv[2]);
    if (n > 64) n = 64;
    for (i = 0; i < n; i++) threads[i] = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    WaitForMultipleObjects(n, threads, TRUE, INFINITE);
    if (failures) printf("FAILED: %ld of %d threads lost their TEB\n", failures, n);
    else printf("ok: %d threads x %d rounds kept their TEB\n", n, rounds);
    return failures != 0;
}
