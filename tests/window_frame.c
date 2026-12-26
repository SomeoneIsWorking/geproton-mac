/* A new window's frame is left out of its client area, and controls keep the font they are given. Args: none.
   Exit 0 if so. */
#include <windows.h>
#include <stdio.h>
int main(void)
{
    static const char *const controls[] = { "static", "button", "edit" };
    WNDCLASSA class = { .lpfnWndProc = DefWindowProcA, .lpszClassName = "frame" };
    HFONT font = CreateFontA(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, 0, "Tahoma");
    RECT outer, client;
    HWND window;
    int i, bad;
    RegisterClassA(&class);
    window = CreateWindowA("frame", "", WS_POPUP | WS_CAPTION | WS_SYSMENU, 10, 10, 200, 150, 0, 0, 0, 0);
    GetWindowRect(window, &outer);
    GetClientRect(window, &client);
    bad = client.right >= outer.right - outer.left || client.bottom >= outer.bottom - outer.top;
    printf("window %ldx%ld, client %ldx%ld %s\n", outer.right - outer.left, outer.bottom - outer.top, client.right,
           client.bottom, bad ? "NO FRAME" : "ok");
    for (i = 0; i < 3; i++)
    {
        HWND control = CreateWindowA(controls[i], "abc", WS_CHILD, 0, 0, 50, 20, window, 0, 0, 0);
        HFONT kept;
        SendMessageA(control, WM_SETFONT, (WPARAM)font, 0);
        kept = (HFONT)SendMessageA(control, WM_GETFONT, 0, 0);
        printf("%s's font %s\n", controls[i], kept == font ? "ok" : "LOST");
        bad |= kept != font;
    }
    return bad;
}
