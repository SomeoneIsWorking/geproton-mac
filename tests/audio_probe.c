/* Open the default render and capture endpoints through mmdevapi (what winmm does at start-up) and
   time each IsFormatSupported/Initialize. Arg "render" or "capture" picks one; default both.
   Run: tests/run.sh <wine> tests/build/audio_probe32.exe capture */
#define COBJMACROS
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

/* the SDK headers declare these without defining them */
const CLSID CLSID_MMDeviceEnumerator = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
const IID IID_IMMDeviceEnumerator = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
const IID IID_IAudioClient = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
#include <stdio.h>
#include <string.h>

static int probe(IMMDeviceEnumerator *en, EDataFlow flow, const char *name)
{
    IMMDevice *dev = NULL;
    IAudioClient *ac = NULL;
    WAVEFORMATEX *mix = NULL, *closest = NULL;
    DWORD t0 = GetTickCount();
    HRESULT hr;

    if (FAILED(hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, flow, eConsole, &dev))) { printf("%s: no default device %#lx\n", name, hr); return 0; }
    if (FAILED(hr = IMMDevice_Activate(dev, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&ac))) { printf("FAIL: %s Activate %#lx\n", name, hr); return 1; }
    printf("%s: activated after %lu ms\n", name, GetTickCount() - t0); fflush(stdout);
    IAudioClient_GetMixFormat(ac, &mix);
    hr = IAudioClient_IsFormatSupported(ac, AUDCLNT_SHAREMODE_SHARED, mix, &closest);
    printf("%s: IsFormatSupported %#lx after %lu ms\n", name, hr, GetTickCount() - t0); fflush(stdout);
    hr = IAudioClient_Initialize(ac, AUDCLNT_SHAREMODE_SHARED, 0, 200000, 0, mix, NULL);
    printf("ok: %s Initialize %#lx after %lu ms\n", name, hr, GetTickCount() - t0); fflush(stdout);
    IAudioClient_Release(ac); IMMDevice_Release(dev);
    return 0;
}

int main(int argc, char **argv)
{
    IMMDeviceEnumerator *en;
    int rc = 0;

    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&en))) { printf("FAIL: no enumerator\n"); return 1; }
    if (argc < 2 || !strcmp(argv[1], "render")) rc |= probe(en, eRender, "render");
    if (argc < 2 || !strcmp(argv[1], "capture")) rc |= probe(en, eCapture, "capture");
    IMMDeviceEnumerator_Release(en);
    return rc;
}
