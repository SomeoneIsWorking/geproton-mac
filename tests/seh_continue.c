/* What Mono does with null references: a vectored handler catches an access violation, rewrites the
   context (new Eip/Rip and registers) and returns EXCEPTION_CONTINUE_EXECUTION. Checks the resumed
   thread sees exactly the registers the handler set, many times and from several threads.
   Run: wine tests/build/seh_continue32.exe [faults] [threads] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static volatile LONG bad, handled;

#ifdef _WIN64
#define IP(c) (c)->Rip
#define SP(c) (c)->Rsp
#else
#define IP(c) (c)->Eip
#define SP(c) (c)->Esp
#endif

/* Faults on a null load; the handler redirects to resume_point with eax/ebx/... set to magic values. */
static __declspec(noinline) int fault_and_check(unsigned salt);
extern void resume_point(void);

#ifndef _WIN64
__asm__(
    ".att_syntax prefix\n.text\n"
    ".globl _fault_and_check\n"
    "_fault_and_check:\n"
    "  pushl %ebx\n pushl %esi\n pushl %edi\n pushl %ebp\n"
    "  movl 20(%esp), %ebp\n"          /* salt */
    "  xorl %eax, %eax\n"
    "  movl (%eax), %eax\n"            /* fault */
    ".globl _resume_point\n"
    "_resume_point:\n"
    /* handler set eax=salt^1, ebx=salt^2, ecx=salt^3, edx=salt^4, esi=salt^5, edi=salt^6 */
    "  xorl %ebp, %eax\n cmpl $1, %eax\n jne 1f\n"
    "  xorl %ebp, %ebx\n cmpl $2, %ebx\n jne 1f\n"
    "  xorl %ebp, %ecx\n cmpl $3, %ecx\n jne 1f\n"
    "  xorl %ebp, %edx\n cmpl $4, %edx\n jne 1f\n"
    "  xorl %ebp, %esi\n cmpl $5, %esi\n jne 1f\n"
    "  xorl %ebp, %edi\n cmpl $6, %edi\n jne 1f\n"
    "  xorl %eax, %eax\n jmp 2f\n"
    "1: movl $1, %eax\n"
    "2: popl %ebp\n popl %edi\n popl %esi\n popl %ebx\n ret\n");
#else
__asm__(
    ".att_syntax prefix\n.text\n"
    ".globl fault_and_check\n"
    "fault_and_check:\n"
    "  pushq %rbx\n pushq %rsi\n pushq %rdi\n pushq %rbp\n pushq %r12\n subq $8, %rsp\n"
    "  movl %ecx, %ebp\n"
    "  xorl %eax, %eax\n"
    "  movl (%rax), %eax\n"
    ".globl resume_point\n"
    "resume_point:\n"
    "  xorl %ebp, %eax\n cmpl $1, %eax\n jne 1f\n"
    "  xorl %ebp, %ebx\n cmpl $2, %ebx\n jne 1f\n"
    "  xorl %ebp, %ecx\n cmpl $3, %ecx\n jne 1f\n"
    "  xorl %ebp, %edx\n cmpl $4, %edx\n jne 1f\n"
    "  xorl %ebp, %esi\n cmpl $5, %esi\n jne 1f\n"
    "  xorl %ebp, %edi\n cmpl $6, %edi\n jne 1f\n"
    "  xorl %eax, %eax\n jmp 2f\n"
    "1: movl $1, %eax\n"
    "2: addq $8, %rsp\n popq %r12\n popq %rbp\n popq %rdi\n popq %rsi\n popq %rbx\n ret\n");
#endif

static LONG CALLBACK handler(EXCEPTION_POINTERS *ep)
{
    CONTEXT *c = ep->ContextRecord;
    unsigned salt;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
#ifdef _WIN64
    salt = (unsigned)c->Rbp;
    c->Rax = salt ^ 1; c->Rbx = salt ^ 2; c->Rcx = salt ^ 3; c->Rdx = salt ^ 4; c->Rsi = salt ^ 5; c->Rdi = salt ^ 6;
#else
    salt = c->Ebp;
    c->Eax = salt ^ 1; c->Ebx = salt ^ 2; c->Ecx = salt ^ 3; c->Edx = salt ^ 4; c->Esi = salt ^ 5; c->Edi = salt ^ 6;
#endif
    IP(c) = (ULONG_PTR)resume_point;
    InterlockedIncrement(&handled);
    return EXCEPTION_CONTINUE_EXECUTION;
}

static int faults;
static DWORD WINAPI worker(void *arg)
{
    int i;
    for (i = 0; i < faults; i++)
        if (fault_and_check(0x5a5a0000u + (unsigned)(ULONG_PTR)arg * 0x100 + (i & 0xff))) InterlockedIncrement(&bad);
    return 0;
}

int main(int argc, char **argv)
{
    int threads = argc > 2 ? atoi(argv[2]) : 4, t;
    HANDLE h[64];
    DWORD start = GetTickCount();
    faults = argc > 1 ? atoi(argv[1]) : 20000;
    if (threads > 64) threads = 64;
    AddVectoredExceptionHandler(1, handler);
    for (t = 0; t < threads; t++) h[t] = CreateThread(NULL, 0, worker, (void *)(ULONG_PTR)(t + 1), 0, NULL);
    WaitForMultipleObjects(threads, h, TRUE, INFINITE);
    printf("%s: %d threads x %d faults, %ld handled, %ld wrong registers after resume, %lu ms\n",
           bad || handled != (LONG)threads * faults ? "FAIL" : "ok", threads, faults, handled, bad, GetTickCount() - start);
    return bad != 0;
}
