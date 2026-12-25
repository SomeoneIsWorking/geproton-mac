/* Play two seconds of a tone, 440 Hz left and 660 Hz right at a quarter of full scale, through one Windows sound API.
   tests/sound_test.py builds it, runs it with Wine's sound probe on and checks what reached the device.
   Build: <arch>-w64-mingw32-gcc -O2 sound_play.c -o sound_play.exe -lwinmm -ldsound -lole32 -lavrt -lm
   Usage: sound_play.exe waveout|dsound|xaudio2|stream|wasapi [PRIORITY]   Exits 0 once the tone has been played.
   PRIORITY is the SetThreadPriority value of stream's refilling thread (default 0). */
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <initguid.h>
#include <windows.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <dsound.h>
#include <xaudio2.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define RATE 44100
#define FRAMES (2 * RATE)

static int priority;
static short tone[FRAMES][2];
static WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, RATE, RATE * 4, 4, 16, 0};

static void check(const char *what, HRESULT hr) {
  if (SUCCEEDED(hr))
    return;
  printf("FAIL: %s returned 0x%08lx\n", what, (unsigned long)hr);
  exit(1);
}

/* Four buffers in turn, refilled as they come back, as old games stream music. */
static void play_waveout(void) {
  enum { COUNT = 4, PART = 2205 };
  WAVEHDR part[COUNT] = {{0}};
  HANDLE done = CreateEventA(NULL, FALSE, FALSE, NULL);
  HWAVEOUT out;
  int sent = 0, i, busy = 1;

  check("waveOutOpen", waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) ? E_FAIL : S_OK);
  while (busy) {
    busy = 0;
    for (i = 0; i < COUNT; i++) {
      if (part[i].lpData && !(part[i].dwFlags & WHDR_DONE)) {
        busy = 1;
        continue;
      }
      if (part[i].lpData)
        waveOutUnprepareHeader(out, &part[i], sizeof(part[i]));
      memset(&part[i], 0, sizeof(part[i]));
      if (sent >= FRAMES)
        continue;
      part[i].lpData = (char *)tone[sent];
      part[i].dwBufferLength = PART * 4;
      check("waveOutPrepareHeader", waveOutPrepareHeader(out, &part[i], sizeof(part[i])) ? E_FAIL : S_OK);
      check("waveOutWrite", waveOutWrite(out, &part[i], sizeof(part[i])) ? E_FAIL : S_OK);
      sent += PART;
      busy = 1;
    }
    if (busy)
      WaitForSingleObject(done, 1000);
  }
  waveOutClose(out);
}

static void play_dsound(void) {
  DSBUFFERDESC desc = {sizeof(desc), DSBCAPS_GLOBALFOCUS | DSBCAPS_GETCURRENTPOSITION2, sizeof(tone), 0, &format};
  IDirectSound8 *sound;
  IDirectSoundBuffer *buffer;
  void *data;
  DWORD size, status;

  check("DirectSoundCreate8", DirectSoundCreate8(NULL, &sound, NULL));
  check("SetCooperativeLevel", IDirectSound8_SetCooperativeLevel(sound, GetDesktopWindow(), DSSCL_PRIORITY));
  check("CreateSoundBuffer", IDirectSound8_CreateSoundBuffer(sound, &desc, &buffer, NULL));
  check("Lock", IDirectSoundBuffer_Lock(buffer, 0, 0, &data, &size, NULL, NULL, DSBLOCK_ENTIREBUFFER));
  memcpy(data, tone, size);
  IDirectSoundBuffer_Unlock(buffer, data, size, NULL, 0);
  check("Play", IDirectSoundBuffer_Play(buffer, 0, 0, 0));
  do {
    Sleep(20);
    check("GetStatus", IDirectSoundBuffer_GetStatus(buffer, &status));
  } while (status & DSBSTATUS_PLAYING);
  Sleep(200);
  IDirectSoundBuffer_Release(buffer);
  IDirectSound8_Release(sound);
}

static IXAudio2 *audio;
static IXAudio2MasteringVoice *master;
static IXAudio2SourceVoice *voice;

static void open_xaudio2(IXAudio2VoiceCallback *callback) {
  HRESULT(WINAPI * create)(IXAudio2 **, UINT32, XAUDIO2_PROCESSOR);

  check("CoInitializeEx", CoInitializeEx(NULL, COINIT_MULTITHREADED));
  create = (void *)GetProcAddress(LoadLibraryA("xaudio2_9.dll"), "XAudio2Create");
  check("loading xaudio2_9.dll", create ? S_OK : E_FAIL);
  check("XAudio2Create", create(&audio, 0, XAUDIO2_DEFAULT_PROCESSOR));
  check("CreateMasteringVoice", IXAudio2_CreateMasteringVoice(audio, &master, 2, RATE, 0, NULL, NULL, 0));
  check("CreateSourceVoice", IXAudio2_CreateSourceVoice(audio, &voice, &format, 0, 2.0f, callback, NULL, NULL));
}

static void close_xaudio2(void) {
  Sleep(200);
  IXAudio2SourceVoice_DestroyVoice(voice);
  IXAudio2MasteringVoice_DestroyVoice(master);
  IXAudio2_Release(audio);
}

static void play_xaudio2(void) {
  XAUDIO2_BUFFER buffer = {0};
  XAUDIO2_VOICE_STATE state;

  open_xaudio2(NULL);
  buffer.Flags = XAUDIO2_END_OF_STREAM;
  buffer.AudioBytes = sizeof(tone);
  buffer.pAudioData = (const BYTE *)tone;
  check("SubmitSourceBuffer", IXAudio2SourceVoice_SubmitSourceBuffer(voice, &buffer, NULL));
  check("Start", IXAudio2SourceVoice_Start(voice, 0, XAUDIO2_COMMIT_NOW));
  do {
    Sleep(20);
    IXAudio2SourceVoice_GetState(voice, &state, 0);
  } while (state.BuffersQueued);
  close_xaudio2();
}

static HANDLE part_done;

static void WINAPI on_pass_start(IXAudio2VoiceCallback *iface, UINT32 needed) { (void)iface, (void)needed; }
static void WINAPI on_event(IXAudio2VoiceCallback *iface) { (void)iface; }
static void WINAPI on_buffer(IXAudio2VoiceCallback *iface, void *context) { (void)iface, (void)context; }
static void WINAPI on_buffer_end(IXAudio2VoiceCallback *iface, void *context) {
  (void)iface, (void)context;
  SetEvent(part_done);
}
static void WINAPI on_error(IXAudio2VoiceCallback *iface, void *context, HRESULT hr) {
  (void)iface, (void)context, (void)hr;
}

/* A thread that keeps four buffers of 256 frames queued, 23 ms, as LIMBO's sound engine (Wwise) does. */
static DWORD WINAPI refill(void *arg) {
  enum { COUNT = 4, PART = 256 };
  XAUDIO2_BUFFER buffer = {0};
  XAUDIO2_VOICE_STATE state;
  LARGE_INTEGER hz, last, now;
  int sent = 0, late = 0, worst = 0, ms;

  (void)arg;
  check("SetThreadPriority", SetThreadPriority(GetCurrentThread(), priority) ? S_OK : E_FAIL);
  QueryPerformanceFrequency(&hz);
  last.QuadPart = 0;
  for (;;) {
    IXAudio2SourceVoice_GetState(voice, &state, 0);
    if (sent == FRAMES && !state.BuffersQueued)
      break;
    if (sent && sent < FRAMES && !state.BuffersQueued)
      late++;
    for (; state.BuffersQueued < COUNT && sent < FRAMES; state.BuffersQueued++) {
      buffer.AudioBytes = min(PART, FRAMES - sent) * 4;
      buffer.pAudioData = (const BYTE *)tone[sent];
      sent += buffer.AudioBytes / 4;
      buffer.Flags = sent == FRAMES ? XAUDIO2_END_OF_STREAM : 0;
      check("SubmitSourceBuffer", IXAudio2SourceVoice_SubmitSourceBuffer(voice, &buffer, NULL));
    }
    if (sent <= COUNT * PART)
      check("Start", IXAudio2SourceVoice_Start(voice, 0, XAUDIO2_COMMIT_NOW));
    WaitForSingleObject(part_done, 1000);
    QueryPerformanceCounter(&now);
    ms = (int)((now.QuadPart - last.QuadPart) * 1000 / hz.QuadPart);
    if (last.QuadPart) /* the first wait holds the start of the voice */
      worst = max(worst, ms);
    last = now;
  }
  printf("priority %d: ran dry %d times, longest wait %d ms\n", priority, late, worst);
  return 0;
}

static void play_stream(void) {
  static IXAudio2VoiceCallbackVtbl vtbl = {on_pass_start, on_event,  on_event, on_buffer,
                                           on_buffer_end, on_buffer, on_error};
  static IXAudio2VoiceCallback callback = {&vtbl};
  HANDLE thread;

  part_done = CreateEventA(NULL, FALSE, FALSE, NULL);
  open_xaudio2(&callback);
  Sleep(200); /* the engine fills the device's buffer at once when it starts */
  thread = CreateThread(NULL, 0, refill, NULL, 0, NULL);
  WaitForSingleObject(thread, INFINITE);
  close_xaudio2();
}

/* Event-driven, in this program's own format, as a newer engine does it. */
static void play_wasapi(void) {
  IMMDeviceEnumerator *devices;
  IMMDevice *device;
  IAudioClient *client;
  IAudioRenderClient *render;
  HANDLE ready = CreateEventA(NULL, FALSE, FALSE, NULL);
  UINT32 size, queued, room, sent = 0;
  DWORD task = 0;
  HANDLE audio_task;
  BYTE *data;

  audio_task = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
  check("AvSetMmThreadCharacteristics", audio_task ? S_OK : E_FAIL);
  check("CoInitializeEx", CoInitializeEx(NULL, COINIT_MULTITHREADED));
  check("MMDeviceEnumerator", CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator,
                                               (void **)&devices));
  check("GetDefaultAudioEndpoint", IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices, eRender, eConsole, &device));
  check("Activate", IMMDevice_Activate(device, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&client));
  check("Initialize", IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED,
                                              AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                                  AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                              500000, 0, &format, NULL));
  IAudioClient_SetEventHandle(client, ready);
  IAudioClient_GetBufferSize(client, &size);
  check("GetService", IAudioClient_GetService(client, &IID_IAudioRenderClient, (void **)&render));
  for (;;) {
    IAudioClient_GetCurrentPadding(client, &queued);
    room = min(size - queued, FRAMES - sent);
    if (room) {
      check("GetBuffer", IAudioRenderClient_GetBuffer(render, room, &data));
      memcpy(data, tone[sent], room * 4);
      IAudioRenderClient_ReleaseBuffer(render, room, 0);
      if (!sent)
        check("Start", IAudioClient_Start(client));
      sent += room;
    } else if (!queued)
      break;
    check("the device asking for more", WaitForSingleObject(ready, 1000) ? E_FAIL : S_OK);
  }
  IAudioClient_Stop(client);
  check("AvRevertMmThreadCharacteristics", AvRevertMmThreadCharacteristics(audio_task) ? S_OK : E_FAIL);
  IAudioRenderClient_Release(render);
  IAudioClient_Release(client);
}

int main(int argc, char **argv) {
  static const struct {
    const char *name;
    void (*play)(void);
  } apis[] = {{"waveout", play_waveout}, {"dsound", play_dsound}, {"xaudio2", play_xaudio2},
              {"stream", play_stream},   {"wasapi", play_wasapi}};
  DWORD start;
  int i;

  priority = argc > 2 ? atoi(argv[2]) : 0;
  setvbuf(stdout, NULL, _IONBF, 0);
  for (i = 0; i < FRAMES; i++) {
    tone[i][0] = (short)lrint(8192 * sin(2 * M_PI * 440 * i / RATE));
    tone[i][1] = (short)lrint(8192 * sin(2 * M_PI * 660 * i / RATE));
  }
  for (i = 0; i < ARRAYSIZE(apis); i++) {
    if (argc < 2 || strcmp(argv[1], apis[i].name))
      continue;
    start = GetTickCount();
    apis[i].play();
    printf("played through %s in %lu ms\n", apis[i].name, GetTickCount() - start);
    return 0;
  }
  printf("usage: sound_play.exe waveout|dsound|xaudio2|stream|wasapi [PRIORITY]\n");
  return 2;
}
