/* Prints the screen a program gets, for tests/embed/session_screen.py: "screen WxH, largest mode WxH". */
#include <stdio.h>
#include <windows.h>

int main(void)
{
    DEVMODEA mode = { .dmSize = sizeof(mode) };
    DWORD i, w = 0, h = 0;
    HWND window = CreateWindowA("static", "screen_size", WS_POPUP | WS_VISIBLE, 0, 0, 200, 100, 0, 0, 0, 0);

    printf("screen %dx%d", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    for (i = 0; EnumDisplaySettingsA(NULL, i, &mode); i++)
    {
        if (mode.dmPelsWidth > w) w = mode.dmPelsWidth;
        if (mode.dmPelsHeight > h) h = mode.dmPelsHeight;
    }
    printf(", largest mode %lux%lu\n", w, h);
    DestroyWindow(window);
    return 0;
}
