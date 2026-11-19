/* Load vulkan-1.dll (winevulkan, on MoltenVK here), create an instance and list the physical devices
   with their API version. No Vulkan SDK needed: the few types used are declared below.
   Run: tests/run.sh <wine> tests/build/vulkan_info64.exe */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

typedef void *VkInstance, *VkPhysicalDevice;
typedef int32_t VkResult;
typedef void (*PFN_void)(void);
typedef PFN_void (WINAPI *PFN_gipa)(VkInstance, const char *);
typedef struct { int sType; const void *pNext; const char *app; uint32_t appv; const char *eng; uint32_t engv; uint32_t api; } AppInfo;
typedef struct { int sType; const void *pNext; uint32_t flags; const AppInfo *app; uint32_t nl; const char *const *l; uint32_t ne; const char *const *e; } InstInfo;
typedef struct { uint32_t api, driver, vendor, device, type; char name[256]; uint8_t uuid[16]; char rest[1024]; } Props;
typedef VkResult (WINAPI *PFN_create)(const InstInfo *, const void *, VkInstance *);
typedef VkResult (WINAPI *PFN_enum)(VkInstance, uint32_t *, VkPhysicalDevice *);
typedef void (WINAPI *PFN_props)(VkPhysicalDevice, Props *);
typedef void (WINAPI *PFN_destroy)(VkInstance, const void *);

int main(void)
{
    HMODULE vk = LoadLibraryA("vulkan-1.dll");
    PFN_gipa gipa;
    AppInfo app = {0, NULL, "vulkan_info", 1, "none", 1, (1u << 22) | (3u << 12)};
    InstInfo ci = {1, NULL, 0, &app, 0, NULL, 0, NULL};
    VkInstance inst;
    VkPhysicalDevice devs[8];
    uint32_t n = 8, i;
    VkResult r;

    if (!vk) { printf("FAIL: vulkan-1.dll not loaded (%lu)\n", GetLastError()); return 1; }
    gipa = (PFN_gipa)GetProcAddress(vk, "vkGetInstanceProcAddr");
    if ((r = ((PFN_create)gipa(NULL, "vkCreateInstance"))(&ci, NULL, &inst))) { printf("FAIL: vkCreateInstance %d\n", r); return 2; }
    if ((r = ((PFN_enum)gipa(inst, "vkEnumeratePhysicalDevices"))(inst, &n, devs)) < 0 || !n) { printf("FAIL: no physical devices (%d)\n", r); return 3; }
    for (i = 0; i < n; i++)
    {
        Props p;
        ((PFN_props)gipa(inst, "vkGetPhysicalDeviceProperties"))(devs[i], &p);
        printf("device %u: %s, Vulkan %u.%u.%u, vendor %04x\n", i, p.name, p.api >> 22, (p.api >> 12) & 0x3ff, p.api & 0xfff, p.vendor);
    }
    ((PFN_destroy)gipa(inst, "vkDestroyInstance"))(inst, NULL);
    printf("ok: %u device(s)\n", n);
    return 0;
}
