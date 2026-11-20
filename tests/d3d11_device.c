/* Create a window and a D3D11 device with a swap chain (what a D3D11 game does first), print the
   adapter and feature level and present a few cleared frames. With DXMT installed it runs on Metal.
   An optional argument keeps it presenting with vsync for that many seconds (a stand-in game).
   Run: tests/run.sh <wine> tests/build/d3d11_device64.exe [seconds] */
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    WNDCLASSA wc = {0};
    HWND hwnd;
    DXGI_SWAP_CHAIN_DESC sd = {0};
    IDXGISwapChain *sc = NULL;
    ID3D11Device *dev = NULL;
    ID3D11DeviceContext *ctx = NULL;
    ID3D11Texture2D *back = NULL;
    ID3D11RenderTargetView *rtv = NULL;
    IDXGIDevice *dxgidev = NULL;
    IDXGIAdapter *ad = NULL;
    DXGI_ADAPTER_DESC desc;
    D3D_FEATURE_LEVEL fl;
    HRESULT hr;
    int i, frames = 30;

    wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "d3d11test"; wc.hInstance = GetModuleHandleA(NULL);
    RegisterClassA(&wc);
    hwnd = CreateWindowA("d3d11test", "d3d11test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL, wc.hInstance, NULL);
    sd.BufferCount = 2; sd.BufferDesc.Width = 640; sd.BufferDesc.Height = 480;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &sd, &sc, &dev, &fl, &ctx);
    if (FAILED(hr)) { printf("FAIL: D3D11CreateDeviceAndSwapChain %#lx\n", hr); return 1; }
    if (SUCCEEDED(ID3D11Device_QueryInterface(dev, &IID_IDXGIDevice, (void **)&dxgidev)) &&
        SUCCEEDED(IDXGIDevice_GetAdapter(dxgidev, &ad)) && SUCCEEDED(IDXGIAdapter_GetDesc(ad, &desc)))
        printf("adapter: %ls vendor %04x device %04x, feature level %#x\n", desc.Description, desc.VendorId, desc.DeviceId, fl);
    if (FAILED(hr = IDXGISwapChain_GetBuffer(sc, 0, &IID_ID3D11Texture2D, (void **)&back))) { printf("FAIL: GetBuffer %#lx\n", hr); return 2; }
    if (FAILED(hr = ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)back, NULL, &rtv))) { printf("FAIL: CreateRenderTargetView %#lx\n", hr); return 2; }
    if (argc > 1) frames = atoi(argv[1]) * 60;
    for (i = 0; i < frames; i++)
    {
        float h = (i % 120) / 120.0f;
        float c[4] = {h, 1.0f - h, 0.5f, 1.0f};
        ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, NULL);
        ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, c);
        if (FAILED(hr = IDXGISwapChain_Present(sc, 1, 0))) { printf("FAIL: Present %#lx\n", hr); return 3; }
    }
    printf("ok: device created, %d frames presented\n", frames);
    ID3D11RenderTargetView_Release(rtv); ID3D11Texture2D_Release(back);
    if (ad) IDXGIAdapter_Release(ad);
    if (dxgidev) IDXGIDevice_Release(dxgidev);
    ID3D11DeviceContext_Release(ctx); IDXGISwapChain_Release(sc); ID3D11Device_Release(dev); DestroyWindow(hwnd);
    return 0;
}
