/* A program starting another: CreateProcess with a pipe as the child's output, then reading the child's
   memory, writing memory allocated in it and running a thread there. Run the 32-bit and the 64-bit build: each starts itself and the program named as argument.
   Run: wine child_process32.exe [other.exe] */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static char marker[32] = "marker";

static DWORD WINAPI remote(void *arg)
{
    lstrcpyA(marker, arg);
    return 5;
}

static int start(const char *exe)
{
    SECURITY_ATTRIBUTES inherit = { sizeof(inherit), NULL, TRUE };
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    HANDLE in, out;
    char cmd[MAX_PATH + 16], text[256] = "", copy[32] = "";
    DWORD got, len = 0, code = ~0u, ran = ~0u, err = 0;
    void *addr, *func, *mem;
    HANDLE thread;
    const char *step = NULL;
    int bits, ok;

    if (!CreatePipe(&in, &out, &inherit, 0)) return printf("FAIL %s: CreatePipe %lu\n", exe, GetLastError()), 1;
    SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = out;
    sprintf(cmd, "\"%s\" --child", exe);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &si, &pi))
        return printf("FAIL %s: CreateProcess %lu\n", exe, GetLastError()), 1;
    CloseHandle(out);
    ResumeThread(pi.hThread);
    while (!strchr(text, '\n') && ReadFile(in, text + len, sizeof(text) - 1 - len, &got, NULL) && got) len += got;
    ok = sscanf(text, "child %d %p %p", &bits, &addr, &func) == 3;
    /* a 32-bit program cannot name an address of a 64-bit one */
    if (ok && bits <= (int)sizeof(void *) * 8)
    {
        SetLastError(0);
        if (!ReadProcessMemory(pi.hProcess, addr, copy, sizeof(copy), NULL) || strcmp(copy, "child marker"))
            step = "read";
        else if (!(mem = VirtualAllocEx(pi.hProcess, NULL, 4096, MEM_COMMIT, PAGE_READWRITE))) step = "allocate";
        else if (!WriteProcessMemory(pi.hProcess, mem, "from outside", 13, NULL)) step = "write";
        else if (!(thread = CreateRemoteThread(pi.hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)func, mem, 0, NULL)))
            step = "start a thread";
        else if (WaitForSingleObject(thread, 10000) || !GetExitCodeThread(thread, &ran) || ran != 5)
            step = "run a thread";
        else if (!ReadProcessMemory(pi.hProcess, addr, copy, sizeof(copy), NULL) || strcmp(copy, "from outside"))
            step = "read again";
        ok = !step;
        if (!ok) err = GetLastError();
    }
    TerminateProcess(pi.hProcess, 7);
    WaitForSingleObject(pi.hProcess, 10000);
    GetExitCodeProcess(pi.hProcess, &code);
    ok = ok && code == 7;
    printf("%s %d-bit starts %s: said \"%.*s\", memory \"%s\", failed step %s (error %lu, thread %lx), exit code %lu\n", ok ? "ok" : "FAIL",
           (int)sizeof(void *) * 8, exe, (int)strcspn(text, "\r\n"), text, copy, step ? step : "none", err, ran, code);
    CloseHandle(in);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return !ok;
}

int main(int argc, char **argv)
{
    char self[MAX_PATH];
    int failed;

    if (argc > 1 && !strcmp(argv[1], "--child"))
    {
        strcpy(marker, "child marker");
        printf("child %d %p %p\n", (int)sizeof(void *) * 8, marker, (void *)remote);
        fflush(stdout);
        Sleep(20000);
        return 0;
    }
    GetModuleFileNameA(NULL, self, sizeof(self));
    failed = start(self);
    if (argc > 1) failed += start(argv[1]);
    return failed;
}
