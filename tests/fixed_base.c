/* A 64-bit program that has to load at one address: no relocations, base 0x140000000 like most linkers give, or
   0x100000000 like the DirectX installer's infinst.exe. Prints where it is and calls through a stored pointer.
   Build: x86_64-w64-mingw32-gcc fixed_base.c -Wl,--disable-dynamicbase,--disable-reloc-section,--image-base=0x140000000 */
#include <windows.h>
#include <stdio.h>

#ifndef SIZE_MB
#define SIZE_MB 300 /* as big as a large game's */
#endif
static volatile char image[(size_t)SIZE_MB << 20];
static int answer(void) { return 42; }
static int (*volatile stored)(void) = answer;

int main(void)
{
    IMAGE_NT_HEADERS *nt = (void *)((char *)GetModuleHandleA(NULL) + ((IMAGE_DOS_HEADER *)GetModuleHandleA(NULL))->e_lfanew);
    int fixed = nt->FileHeader.Characteristics & IMAGE_FILE_RELOCS_STRIPPED;

    image[0] = image[sizeof(image) / 2] = image[sizeof(image) - 1] = 1;
    printf("%s fixed base: loaded at %p, %lu MB, %s relocations\n", fixed && stored() == 42 ? "ok" : "FAIL",
           (void *)GetModuleHandleA(NULL), nt->OptionalHeader.SizeOfImage >> 20, fixed ? "no" : "has");
    return !(fixed && stored() == 42);
}
