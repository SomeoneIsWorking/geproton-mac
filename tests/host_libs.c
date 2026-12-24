/* Do the runner's own copies of the Mac libraries work: FreeType (text), GnuTLS (https), MoltenVK (Vulkan) and
   FFmpeg (video, through winedmo)? Prints a line for each and exits with the number that failed.
   Fetches https://example.com/.
   Build: x86_64-w64-mingw32-gcc -O2 host_libs.c -o host_libs.exe -lwinhttp -lgdi32   Usage: host_libs.exe */
#include <windows.h>
#include <winhttp.h>
#include <stdint.h>
#include <stdio.h>

static int failed;
static void report(const char *what, int ok, const char *detail, long n) {
  printf("%-8s %s  %s %ld\n", what, ok ? "ok    " : "FAILED", detail, n);
  failed += !ok;
}

static void text(void) {
  HDC dc = CreateCompatibleDC(NULL);
  HFONT f = CreateFontA(-32, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, 0, ANTIALIASED_QUALITY, 0, "Tahoma");
  MAT2 id = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
  GLYPHMETRICS gm;
  static uint8_t bits[65536];
  long lit = 0;
  SelectObject(dc, f);
  DWORD n = GetGlyphOutlineA(dc, 'W', GGO_GRAY8_BITMAP, &gm, sizeof bits, bits, &id);
  if (n != GDI_ERROR) for (DWORD i = 0; i < n; i++) lit += bits[i] != 0;
  report("text", lit > 50, "lit pixels in a W:", lit);
}

static void https(void) {
  DWORD status = 0, size = sizeof status;
  HINTERNET s = WinHttpOpen(L"host_libs", WINHTTP_ACCESS_TYPE_NO_PROXY, NULL, NULL, 0);
  HINTERNET c = WinHttpConnect(s, L"example.com", 443, 0);
  HINTERNET r = WinHttpOpenRequest(c, L"GET", L"/", NULL, NULL, NULL, WINHTTP_FLAG_SECURE);
  BOOL ok = WinHttpSendRequest(r, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL) &&
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &size, NULL);
  report("https", ok && status == 200, ok ? "status" : "error", ok ? status : GetLastError());
}

typedef struct { int type; const void *next; int flags; const void *app; uint32_t nl; const void *l; uint32_t ne; const void *e; } InstanceInfo;
static void vulkan(void) {
  HMODULE m = LoadLibraryA("vulkan-1.dll");
  int (WINAPI *create)(const InstanceInfo *, const void *, void **) = (void *)GetProcAddress(m, "vkCreateInstance");
  int (WINAPI *devices)(void *, uint32_t *, void **) = (void *)GetProcAddress(m, "vkEnumeratePhysicalDevices");
  InstanceInfo info = {1};
  void *instance;
  uint32_t n = 0;
  int rc = create ? create(&info, NULL, &instance) : -1000;
  if (!rc) rc = devices(instance, &n, NULL);
  report("vulkan", !rc && n, rc ? "result" : "devices:", rc ? rc : (long)n);
}

static void video(void) {
  HMODULE m = LoadLibraryA("winedmo.dll");
  report("video", m != NULL, m ? "winedmo loaded," : "winedmo, error", m ? 0 : GetLastError());
}

int main(void) {
  text();
  https();
  vulkan();
  video();
  return failed;
}
