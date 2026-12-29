/* A thread that sets its own registers with SetThreadContext goes on with every one of them, the one the call returns
 * its result in included. .NET Framework 4 resumes a 32-bit thread this way after collecting garbage.
 * docs/issues/0024-own-context-loses-the-result-register.md. Exit 1 and "BAD" when a register is lost. */
#include <windows.h>
#include <stdio.h>

static CONTEXT set;
static ULONG_PTR stack[4096];

static void __attribute__((noreturn)) arrived(ULONG_PTR a, ULONG_PTR b, ULONG_PTR c)
{
    int ok = a == 0x12345678 && b == 0x23456789 && c == 0x3456789a;
    printf("%s: %lx %lx %lx, not 12345678 23456789 3456789a\n", ok ? "ok" : "BAD",
           (unsigned long)a, (unsigned long)b, (unsigned long)c);
    fflush(stdout);
    ExitProcess(!ok);
}

extern void landing(void) __asm__("landing");
#ifdef _WIN64
__asm__(".globl landing\nlanding:\n\tmov %rax,%rcx\n\tmov %rbx,%rdx\n\tmov %rsi,%r8\n\tsub $32,%rsp\n\tcall *arrived_ptr(%rip)\n");
#else
__asm__(".globl landing\nlanding:\n\tpush %esi\n\tpush %ebx\n\tpush %eax\n\tcall *arrived_ptr\n");
#endif
void (*arrived_ptr)(ULONG_PTR, ULONG_PTR, ULONG_PTR) __asm__("arrived_ptr") = arrived;

int main(void)
{
    set.ContextFlags = CONTEXT_FULL;
    GetThreadContext(GetCurrentThread(), &set);
#ifdef _WIN64
    set.Rax = 0x12345678; set.Rbx = 0x23456789; set.Rsi = 0x3456789a;
    set.Rsp = (ULONG_PTR)(stack + 4000) & ~15;
    set.Rip = (ULONG_PTR)landing;
#else
    set.Eax = 0x12345678; set.Ebx = 0x23456789; set.Esi = 0x3456789a;
    set.Esp = (ULONG_PTR)(stack + 4000) & ~15;
    set.Eip = (ULONG_PTR)landing;
#endif
    SetThreadContext(GetCurrentThread(), &set);
    printf("BAD: SetThreadContext returned\n");
    return 1;
}
