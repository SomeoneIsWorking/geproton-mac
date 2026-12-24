/* Filter names that are also HLSL keywords: compiles pixel shaders whose sampler_state sets its filters in lower
   and mixed case, through the d3dcompiler DLL named (default d3dcompiler_43.dll). Old Direct3D 9 games write them so.
   Build: <arch>-w64-mingw32-gcc -O1 -o shader_names<bits>.exe tests/shader_names.c
   Run: wine shader_names<bits>.exe [dll]; exits 0 when each shader does what Microsoft's compiler does with it. */
#define COBJMACROS
#include <windows.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>

typedef HRESULT(WINAPI *compile_fn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT,
                                    UINT, ID3DBlob **, ID3DBlob **);

static const struct
{
    const char *states;
    int compiles;
} shaders[] = {
    {"MinFilter = Linear; MagFilter = Point;", 1},
    {"MinFilter = linear;", 1},
    {"MinFilter = LINEAR;", 1},
    {"MinFilter = point; MagFilter = linear; MipFilter = none;", 1},
    {"Texture = <picture>; AddressU = Clamp; MinFilter = linear;", 1},
    {"MinFilter = <linear>;", 1},
    {"MinFilter = (linear);", 1},
    {"MinFilter = {linear};", 1},
    {"MinFilter = texture;", 1},
    {"MinFilter = triangle;", 0},
    {"MinFilter = centroid;", 0},
    {"MinFilter = linear linear;", 0},
    {"MinFilter = ;", 0},
};

int main(int argc, char **argv)
{
    const char *name = argc > 1 ? argv[1] : "d3dcompiler_43.dll";
    compile_fn compile = (compile_fn)(void *)GetProcAddress(LoadLibraryA(name), "D3DCompile");
    int wrong = 0;

    if (!compile)
    {
        printf("no D3DCompile in %s\n", name);
        return 2;
    }
    for (size_t i = 0; i < sizeof(shaders) / sizeof(*shaders); i++)
    {
        ID3DBlob *code = NULL, *errors = NULL;
        char source[512];
        int compiled;

        snprintf(source, sizeof(source),
                 "texture picture; sampler2D s : register(s0) = sampler_state { %s };\n"
                 "float4 main(float2 at : TEXCOORD0) : COLOR0 { return tex2D(s, at); }\n",
                 shaders[i].states);
        compiled = SUCCEEDED(compile(source, strlen(source), NULL, NULL, NULL, "main", "ps_3_0", 0, 0, &code, &errors));
        wrong += compiled != shaders[i].compiles;
        printf("%s %s  %s  %s\n", compiled == shaders[i].compiles ? "ok   " : "WRONG", compiled ? "compiles" : "refused",
               shaders[i].states, errors ? (char *)ID3D10Blob_GetBufferPointer(errors) : "");
        if (code) ID3D10Blob_Release(code);
        if (errors) ID3D10Blob_Release(errors);
    }
    printf("%s: %d of %d wrong\n", name, wrong, (int)(sizeof(shaders) / sizeof(*shaders)));
    return wrong != 0;
}
