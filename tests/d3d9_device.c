/* Create a window and a D3D9 HAL device (what a D3D9 game does first), print the adapter and
   render a few cleared frames. Run: WINEDEBUG=warn+d3d,warn+wgl tests/run.sh build/wine tests/build/d3d9_device32.exe */
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>

int main(void)
{
    WNDCLASSA wc = {0};
    HWND hwnd;
    IDirect3D9 *d3d;
    IDirect3DDevice9 *dev = NULL;
    D3DADAPTER_IDENTIFIER9 id;
    D3DPRESENT_PARAMETERS pp = {0};
    HRESULT hr;
    int i;

    wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "d3d9test"; wc.hInstance = GetModuleHandleA(NULL);
    RegisterClassA(&wc);
    hwnd = CreateWindowA("d3d9test", "d3d9test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL, wc.hInstance, NULL);
    if (!(d3d = Direct3DCreate9(D3D_SDK_VERSION))) { printf("FAIL: Direct3DCreate9\n"); return 1; }
    IDirect3D9_GetAdapterIdentifier(d3d, 0, 0, &id);
    printf("adapter: %s (%s) vendor %04lx device %04lx\n", id.Description, id.Driver, id.VendorId, id.DeviceId);
    pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_UNKNOWN; pp.hDeviceWindow = hwnd;
    hr = IDirect3D9_CreateDevice(d3d, 0, D3DDEVTYPE_HAL, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev);
    if (FAILED(hr)) { printf("FAIL: CreateDevice %#lx\n", hr); return 2; }
    for (i = 0; i < 30; i++)
    {
        IDirect3DDevice9_Clear(dev, 0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 64 + i * 6, 128), 1.0f, 0);
        IDirect3DDevice9_BeginScene(dev); IDirect3DDevice9_EndScene(dev);
        if (FAILED(hr = IDirect3DDevice9_Present(dev, NULL, NULL, NULL, NULL))) { printf("FAIL: Present %#lx\n", hr); return 3; }
    }
    printf("ok: device created, 30 frames presented\n");
    IDirect3DDevice9_Release(dev); IDirect3D9_Release(d3d); DestroyWindow(hwnd);
    return 0;
}
