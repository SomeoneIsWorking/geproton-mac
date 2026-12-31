/* A window that reports what reaches it, for the openSU embedding socket test: the screen size it
   sees (at start and on WM_DISPLAYCHANGE), focus, keys, characters, clicks, the wheel, and
   GetCursorPos at each click. Draws a colour that cycles, so a hosted picture can be checked.
   The keys H, C, U, W and S hide the cursor, clip it to the client area, release the clip, warp it
   to client (100,100) and show it again, B gives it a cursor with nothing in it, and M prints the last move received, for client.py --cursor.
   With "capture" after the seconds it takes the mouse alone (DirectInput, exclusive, no cursor from the
   start), with "share" as Resident Evil 5 does (not exclusive, its cursor shown), and M prints the motion DirectInput gave; for client.py --capture. It also
   prints the largest display mode.
   With "full" its window covers the screen, as a game's menu does, and L clips the cursor to the left half; for client.py --menu.
   Run: uv run --frozen python tests/embed/client.py --cursor -- <runner>/bin/wine embed_input64.exe [seconds] */
#define DIRECTINPUT_VERSION 0x0800
#define COBJMACROS
#include <windows.h>
#include <dinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void say(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    fflush(stdout);
}

static LPARAM last_move;
static IDirectInputDevice8A *mouse;
static LONG moved_x, moved_y;
static int buttons_seen;

static void capture_mouse(HWND hwnd, DWORD level)
{
    IDirectInput8A *dinput;

    if (FAILED(DirectInput8Create(GetModuleHandleA(NULL), DIRECTINPUT_VERSION, &IID_IDirectInput8A, (void **)&dinput, NULL)) ||
        FAILED(IDirectInput8_CreateDevice(dinput, &GUID_SysMouse, &mouse, NULL)) ||
        FAILED(IDirectInputDevice8_SetDataFormat(mouse, &c_dfDIMouse)) ||
        FAILED(IDirectInputDevice8_SetCooperativeLevel(mouse, hwnd, level)))
    {
        say("no DirectInput mouse\n");
        mouse = NULL;
    }
}

static void read_mouse(void)
{
    DIMOUSESTATE state;
    int i;

    if (!mouse) return;
    if (FAILED(IDirectInputDevice8_Poll(mouse)) || FAILED(IDirectInputDevice8_GetDeviceState(mouse, sizeof(state), &state)))
    {
        IDirectInputDevice8_Acquire(mouse);
        return;
    }
    moved_x += state.lX;
    moved_y += state.lY;
    for (i = 0; i < 3; i++) if (state.rgbButtons[i]) buttons_seen |= 1 << i;
}

static void say_largest_mode(void)
{
    DEVMODEA mode = {.dmSize = sizeof(mode)};
    DWORD i, w = 0, h = 0;

    for (i = 0; EnumDisplaySettingsA(NULL, i, &mode); i++)
        if (mode.dmPelsWidth * mode.dmPelsHeight > w * h) { w = mode.dmPelsWidth; h = mode.dmPelsHeight; }
    say("largest mode %lux%lu\n", w, h);
}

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
    case 'L':
        SetRect(&rc, 0, 0, GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN));
        ClipCursor(&rc);
        say("cursor clipped to the left half\n");
        break;
    case 'M':
        if (mouse) say("directinput moved %ld,%ld buttons %d\n", moved_x, moved_y, buttons_seen);
        else say("last move at %d,%d\n", (short)LOWORD(last_move), (short)HIWORD(last_move));
        break;
    case 'B':
    {
        BYTE and_bits[128], xor_bits[128] = {0};
        HCURSOR blank;

        memset(and_bits, 0xff, sizeof(and_bits));
        blank = CreateCursor(GetModuleHandleA(NULL), 0, 0, 32, 32, and_bits, xor_bits);
        SetClassLongPtrA(hwnd, GCLP_HCURSOR, (LONG_PTR)blank);
        SetCursor(blank);
        say("cursor blank\n");
        break;
    }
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
    if (argc <= 2 || strcmp(argv[2], "capture")) wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    RegisterClassA(&wc);
    say("start screen %dx%d\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (argc > 2 && !strcmp(argv[2], "full"))
        hwnd = CreateWindowA("embedinput", "embed input", WS_POPUP | WS_VISIBLE, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
                             NULL, NULL, wc.hInstance, NULL);
    else
        hwnd = CreateWindowA("embedinput", "embed input", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 640, 400, NULL, NULL, wc.hInstance, NULL);
    say_largest_mode();
    if (argc > 2 && !strcmp(argv[2], "capture")) capture_mouse(hwnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
    if (argc > 2 && !strcmp(argv[2], "share")) capture_mouse(hwnd, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND);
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
        read_mouse();
        Sleep(16);
    }
    say("done\n");
    return 0;
}
