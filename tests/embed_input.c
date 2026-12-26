/* A window that reports what reaches it, for the openSU embedding socket test: the screen size it
   sees (at start and on WM_DISPLAYCHANGE), focus, keys, characters, clicks, the wheel, and
   GetCursorPos at each click. Draws a colour that cycles, so a hosted picture can be checked.
   The keys H, C, U, W and S hide the cursor, clip it to the client area, release the clip, warp it
   to client (100,100) and show it again, and M prints the last move received, for client.py --cursor.
   Run: uv run --frozen python tests/embed/client.py --cursor -- <runner>/bin/wine embed_input64.exe [seconds] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static void say(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    fflush(stdout);
}

static LPARAM last_move;

static void cursor_key(HWND hwnd, int vk)
{
    RECT rc;
    POINT pt = {100, 100};

    switch (vk)
    {
    case 'H': ShowCursor(FALSE); say("cursor hidden\n"); break;
    case 'S': ShowCursor(TRUE); say("cursor shown\n"); break;
    case 'C':
        GetClientRect(hwnd, &rc);
        MapWindowPoints(hwnd, NULL, (POINT *)&rc, 2);
        ClipCursor(&rc);
        say("cursor clipped to %ld,%ld-%ld,%ld\n", rc.left, rc.top, rc.right, rc.bottom);
        break;
    case 'M': say("last move at %d,%d\n", (short)LOWORD(last_move), (short)HIWORD(last_move)); break;
    case 'U': ClipCursor(NULL); say("cursor released\n"); break;
    case 'W':
        ClientToScreen(hwnd, &pt);
        SetCursorPos(pt.x, pt.y);
        say("cursor warped to client 100,100\n");
        break;
    }
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    POINT pt;
    switch (msg)
    {
    case WM_DISPLAYCHANGE: say("displaychange %dx%d screen %dx%d\n", LOWORD(lp), HIWORD(lp), GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)); break;
    case WM_SETFOCUS: say("setfocus\n"); break;
    case WM_KILLFOCUS: say("killfocus\n"); break;
    case WM_ACTIVATEAPP: say("activateapp %d\n", (int)wp); break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: say("keydown vk %#x\n", (int)wp); cursor_key(hwnd, (int)wp); break;
    case WM_KEYUP: case WM_SYSKEYUP: say("keyup vk %#x\n", (int)wp); break;
    case WM_CHAR: say("char '%c'\n", (char)wp); break;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        GetCursorPos(&pt);
        say("%s at %d,%d cursor %ld,%ld screen %dx%d\n", msg == WM_LBUTTONDOWN ? "lbuttondown" : "rbuttondown",
            (short)LOWORD(lp), (short)HIWORD(lp), pt.x, pt.y, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        break;
    case WM_LBUTTONUP: say("lbuttonup\n"); break;
    case WM_MOUSEMOVE: last_move = lp; break;
    case WM_MOUSEWHEEL: say("wheel %d\n", (short)HIWORD(wp)); break;
    case WM_DESTROY: PostQuitMessage(0); break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int main(int argc, char **argv)
{
    WNDCLASSA wc = {0};
    HWND hwnd;
    MSG msg;
    DWORD end = GetTickCount() + (argc > 1 ? atoi(argv[1]) : 20) * 1000, frame = 0;

    wc.lpfnWndProc = proc; wc.lpszClassName = "embedinput"; wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    RegisterClassA(&wc);
    say("start screen %dx%d\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    hwnd = CreateWindowA("embedinput", "embed input", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 640, 400, NULL, NULL, wc.hInstance, NULL);
    while (GetTickCount() < end)
    {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        {
            HDC dc = GetDC(hwnd);
            RECT rc;
            int h = (frame++ * 2) % 256;
            HBRUSH br = CreateSolidBrush(RGB(h, 255 - h, 128));
            GetClientRect(hwnd, &rc);
            FillRect(dc, &rc, br);
            DeleteObject(br);
            ReleaseDC(hwnd, dc);
        }
        Sleep(16);
    }
    say("done\n");
    return 0;
}
