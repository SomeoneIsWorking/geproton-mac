// fna-launch.exe <game.exe> [game arguments]
// Runs an XNA 4.0 game on FNA without changing its files. It hosts .NET Framework 4 with an assembly
// store that serves FNA, FnaLaunch and Mono.Cecil from this folder, plus the game's own assemblies
// once FnaLaunch has relinked them from XNA to FNA in memory. FnaLaunch.Manager then runs the game in
// an AppDomain rooted at the game's folder. Exit status: the game's, 2 for usage, 3 if launching fails.
// FNA_LAUNCH_DEBUG logs binding; FNA_LAUNCH_LOG=<file> appends stdout and stderr to a file.
#include <windows.h>
#include <shlwapi.h>
#include <winternl.h>
#include <io.h>
#include <stdio.h>
#include <wchar.h>
#include <string>
#include <vector>

static const GUID CLSID_CLRMetaHost_ = {0x9280188d, 0x0e8e, 0x4867, {0xb3, 0x0c, 0x7f, 0xa8, 0x38, 0x84, 0xe8, 0xde}};
static const GUID IID_ICLRMetaHost_ = {0xd332db9e, 0xb9b3, 0x4125, {0x82, 0x07, 0xa1, 0x48, 0x84, 0xf5, 0x32, 0x16}};
static const GUID IID_ICLRRuntimeInfo_ = {0xbd39d1d2, 0xba2f, 0x486a, {0x89, 0xb0, 0xb4, 0xb0, 0xcb, 0x46, 0x68, 0x91}};
static const GUID CLSID_CLRRuntimeHost_ = {0x90f1a06e, 0x7712, 0x4762, {0x86, 0xb5, 0x7a, 0x5e, 0xba, 0x6b, 0xdb, 0x02}};
static const GUID IID_ICLRRuntimeHost_ = {0x90f1a06c, 0x7712, 0x4762, {0x86, 0xb5, 0x7a, 0x5e, 0xba, 0x6b, 0xdb, 0x02}};
static const GUID IID_IHostControl_ = {0x02ca073c, 0x7079, 0x4860, {0x88, 0x0a, 0xc2, 0xf7, 0xa4, 0x49, 0xc9, 0x91}};
static const GUID IID_IHostAssemblyManager_ = {0x613dabd7, 0x62b2, 0x493e, {0x9e, 0x65, 0xc1, 0xe3, 0x2a, 0x1e, 0x0c, 0x5e}};
static const GUID IID_IHostAssemblyStore_ = {0x7b102a88, 0x3f7f, 0x496d, {0x8f, 0xa2, 0xc3, 0x53, 0x74, 0xe0, 0x1a, 0xf3}};
// FnaLaunch.IFnaLaunch
static const GUID IID_IFnaLaunch = {0x4f4e4146, 0x2d6c, 0x6175, {0x6e, 0x63, 0x68, 0x00, 0x00, 0x00, 0x00, 0x01}};

// The .NET hosting interfaces fna-launch uses (mscoree's metahost.h and mscoree.h), declared up to the
// last method called; mingw doesn't ship them.
struct ICLRControl;
struct ICLRMetaHost : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetRuntime(LPCWSTR version, REFIID iid, void **out) = 0;
};
struct ICLRRuntimeInfo : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetVersionString(LPWSTR, DWORD *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeDirectory(LPWSTR, DWORD *) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsLoaded(HANDLE, BOOL *) = 0;
    virtual HRESULT STDMETHODCALLTYPE LoadErrorString(UINT, LPWSTR, DWORD *, LONG) = 0;
    virtual HRESULT STDMETHODCALLTYPE LoadLibrary(LPCWSTR, HMODULE *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcAddress(LPCSTR, LPVOID *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetInterface(REFCLSID, REFIID, LPVOID *) = 0;
};
struct IHostControl_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetHostManager(REFIID riid, void **out) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAppDomainManager(DWORD id, IUnknown *manager) = 0;
};
struct ICLRRuntimeHost : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Start() = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetHostControl(IHostControl_ *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCLRControl(ICLRControl **) = 0;
};
struct ICLRControl : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCLRManager(REFIID, void **) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAppDomainManagerType(LPCWSTR assembly, LPCWSTR type) = 0;
};
struct AssemblyBindInfo {
    DWORD dwAppDomainId;
    LPCWSTR lpReferencedIdentity;
    LPCWSTR lpPostPolicyIdentity;
    DWORD ePolicyLevel;
};
struct IHostAssemblyStore : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE ProvideAssembly(AssemblyBindInfo *info, UINT64 *id, UINT64 *context,
                                                      IStream **image, IStream **pdb) = 0;
    virtual HRESULT STDMETHODCALLTYPE ProvideModule(void *info, DWORD *id, IStream **image, IStream **pdb) = 0;
};
struct IHostAssemblyManager : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetNonHostStoreAssemblies(void **list) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAssemblyStore(IHostAssemblyStore **store) = 0;
};
struct IFnaLaunch : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Run(LPCWSTR arg, int *ret) = 0;
};

#define NOT_FOUND HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)

static bool debug;
static wchar_t fna_dir[MAX_PATH];
static IUnknown *domain_manager;

// The processor architecture .NET gives an image: x86 when its CLR header requires 32-bit, else msil.
static const wchar_t *image_arch(const BYTE *data, size_t size) {
    if (size < sizeof(IMAGE_DOS_HEADER)) {
        return L"";
    }
    auto dos = (const IMAGE_DOS_HEADER *)data;
    if ((size_t)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS32) > size) {
        return L"";
    }
    auto nt = (const IMAGE_NT_HEADERS32 *)(data + dos->e_lfanew);
    DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress;
    auto section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
        if (rva < section->VirtualAddress || rva >= section->VirtualAddress + section->Misc.VirtualSize) {
            continue;
        }
        DWORD offset = rva - section->VirtualAddress + section->PointerToRawData;
        if (offset + sizeof(IMAGE_COR20_HEADER) > size) {
            return L"";
        }
        auto cor = (const IMAGE_COR20_HEADER *)(data + offset);
        return (cor->Flags & COMIMAGE_FLAGS_32BITREQUIRED) ? L"x86" : L"msil";
    }
    return L"";
}

// .NET asks for an assembly once per processor architecture; only the request naming the image's own
// architecture may be answered, or the bind fails as a reference/definition mismatch.
static bool arch_matches(const wchar_t *request, const wchar_t *image) {
    static const wchar_t key[] = L"processorarchitecture=";
    const wchar_t *arch = wcsstr(request, key);
    return arch && *image && !_wcsnicmp(arch + wcslen(key), image, wcslen(image));
}

static bool name_is(const wchar_t *identity, const wchar_t *name) {
    size_t len = wcscspn(identity, L",");
    return wcslen(name) == len && !_wcsnicmp(identity, name, len);
}

static HRESULT provide_file(const wchar_t *path, const wchar_t *identity, IStream **image) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return NOT_FOUND;
    }
    std::vector<BYTE> head(1 << 16);
    DWORD got = 0;
    ReadFile(file, head.data(), (DWORD)head.size(), &got, nullptr);
    CloseHandle(file);
    if (!arch_matches(identity, image_arch(head.data(), got))) {
        return NOT_FOUND;
    }
    return SHCreateStreamOnFileEx(path, STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, nullptr, image);
}

// The game's assemblies, relinked to FNA in memory by FnaLaunch and handed over through register_image.
struct Image {
    std::wstring name;
    std::vector<BYTE> data;
};
static std::vector<Image> images;

static void WINAPI register_image(LPCWSTR name, const BYTE *data, int size) {
    images.push_back(Image{name, std::vector<BYTE>(data, data + size)});
    if (debug) {
        fwprintf(stderr, L"fna-launch: relinked %ls, %d bytes\n", name, size);
    }
}

// With no non-host-store list .NET binds from the GAC first, then asks this store, then probes the
// game's folder: no game asks for XNA any more, so FNA's and the relinked names only reach the store.
struct Store : IHostAssemblyStore {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override {
        if (riid == IID_IUnknown || riid == IID_IHostAssemblyStore_) {
            *out = this;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE ProvideAssembly(AssemblyBindInfo *info, UINT64 *id, UINT64 *context, IStream **image,
                                              IStream **pdb) override {
        const wchar_t *identity = info->lpPostPolicyIdentity;
        *image = nullptr;
        if (pdb) {
            *pdb = nullptr;
        }
        *context = 0;
        static const wchar_t *own[] = {L"FNA", L"FNA.NetStub", L"FnaLaunch", L"Mono.Cecil"};
        for (unsigned i = 0; i < sizeof(own) / sizeof(own[0]); i++) {
            if (!name_is(identity, own[i])) {
                continue;
            }
            std::wstring path = std::wstring(fna_dir) + L"\\" + own[i] + L".dll";
            HRESULT hr = provide_file(path.c_str(), identity, image);
            if (debug) {
                fwprintf(stderr, L"fna-launch: %ls -> %ls (0x%08lx)\n", identity, path.c_str(), hr);
            }
            *id = 0x464e4100 + i;
            return hr;
        }
        for (unsigned i = 0; i < images.size(); i++) {
            const Image &relinked = images[i];
            if (!name_is(identity, relinked.name.c_str())) {
                continue;
            }
            if (!arch_matches(identity, image_arch(relinked.data.data(), relinked.data.size()))) {
                return NOT_FOUND;
            }
            *image = SHCreateMemStream(relinked.data.data(), (UINT)relinked.data.size());
            if (debug) {
                fwprintf(stderr, L"fna-launch: %ls -> relinked in memory\n", identity);
            }
            *id = 0x464e4200 + i;
            return *image ? S_OK : E_OUTOFMEMORY;
        }
        return NOT_FOUND;
    }
    HRESULT STDMETHODCALLTYPE ProvideModule(void *, DWORD *, IStream **image, IStream **pdb) override {
        *image = nullptr;
        if (pdb) {
            *pdb = nullptr;
        }
        return NOT_FOUND;
    }
} store;

struct AssemblyManager : IHostAssemblyManager {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override {
        if (riid == IID_IUnknown || riid == IID_IHostAssemblyManager_) {
            *out = this;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetNonHostStoreAssemblies(void **list) override {
        *list = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetAssemblyStore(IHostAssemblyStore **out) override {
        *out = &store;
        return S_OK;
    }
} assembly_manager;

struct Control : IHostControl_ {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **out) override {
        if (riid == IID_IUnknown || riid == IID_IHostControl_) {
            *out = this;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetHostManager(REFIID riid, void **out) override {
        if (riid == IID_IHostAssemblyManager_) {
            *out = &assembly_manager;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    // FnaLaunch.Manager registers the default domain's manager here.
    HRESULT STDMETHODCALLTYPE SetAppDomainManager(DWORD, IUnknown *manager) override {
        if (!domain_manager && manager) {
            manager->AddRef();
            domain_manager = manager;
        }
        return S_OK;
    }
} control;

// Drops fna-launch's own path from the process command line, so the game's GetCommandLine and
// Environment.CommandLine start with its exe as they would without the launcher.
static void drop_own_command_line_token() {
    UNICODE_STRING &line = NtCurrentTeb()->ProcessEnvironmentBlock->ProcessParameters->CommandLine;
    wchar_t *text = line.Buffer;
    size_t len = line.Length / sizeof(wchar_t);
    size_t i = 0;
    if (i < len && text[i] == L'"') {
        for (i++; i < len && text[i] != L'"'; i++) {
        }
        i++;
    } else {
        for (; i < len && text[i] != L' ' && text[i] != L'\t'; i++) {
        }
    }
    for (; i < len && (text[i] == L' ' || text[i] == L'\t'); i++) {
    }
    if (i > len) {
        i = len;
    }
    memmove(text, text + i, (len - i) * sizeof(wchar_t));
    text[len - i] = 0;
    line.Length = (USHORT)((len - i) * sizeof(wchar_t));
}

typedef HRESULT(WINAPI *CLRCreateInstanceFn)(REFCLSID, REFIID, void **);

int wmain(int argc, wchar_t **argv) {
    if (argc < 2) {
        fwprintf(stderr, L"usage: fna-launch <game.exe> [game arguments]\n");
        return 2;
    }
    debug = GetEnvironmentVariableW(L"FNA_LAUNCH_DEBUG", nullptr, 0) > 0;
    wchar_t log_path[MAX_PATH];
    if (GetEnvironmentVariableW(L"FNA_LAUNCH_LOG", log_path, MAX_PATH)) {
        // One handle, the CRT's stderr, behind stdout and stderr: an append-only handle of our own lost
        // the game's Console.Out lines.
        if (_wfreopen(log_path, L"a", stderr)) {
            HANDLE log = (HANDLE)_get_osfhandle(_fileno(stderr));
            SetStdHandle(STD_OUTPUT_HANDLE, log);
            SetStdHandle(STD_ERROR_HANDLE, log);
        }
    }
    wchar_t game[MAX_PATH], game_dir[MAX_PATH];
    GetModuleFileNameW(nullptr, fna_dir, MAX_PATH);
    *wcsrchr(fna_dir, L'\\') = 0;
    GetFullPathNameW(argv[1], MAX_PATH, game, nullptr);
    wcscpy(game_dir, game);
    *wcsrchr(game_dir, L'\\') = 0;
    // Native DLLs: FNA's beside this exe first, then the game's own folder.
    SetDllDirectoryW(game_dir);

    // FnaLaunch.Manager.Run gets register_image's address, this folder, the game's path and its
    // arguments, one per line.
    std::wstring arg = std::to_wstring((unsigned long long)(UINT_PTR)register_image) + L"\n" + fna_dir + L"\n" + game;
    for (int i = 2; i < argc; i++) {
        arg += L"\n";
        arg += argv[i];
    }
    drop_own_command_line_token();

    HMODULE mscoree = LoadLibraryW(L"mscoree.dll");
    auto create = mscoree ? (CLRCreateInstanceFn)GetProcAddress(mscoree, "CLRCreateInstance") : nullptr;
    ICLRMetaHost *meta = nullptr;
    ICLRRuntimeInfo *info = nullptr;
    ICLRRuntimeHost *host = nullptr;
    HRESULT hr = create ? create(CLSID_CLRMetaHost_, IID_ICLRMetaHost_, (void **)&meta) : E_FAIL;
    if (SUCCEEDED(hr)) {
        hr = meta->GetRuntime(L"v4.0.30319", IID_ICLRRuntimeInfo_, (void **)&info);
    }
    if (SUCCEEDED(hr)) {
        hr = info->GetInterface(CLSID_CLRRuntimeHost_, IID_ICLRRuntimeHost_, (void **)&host);
    }
    if (FAILED(hr)) {
        fwprintf(stderr, L"fna-launch: .NET Framework 4 isn't available in this prefix (0x%08lx)\n", hr);
        return 3;
    }
    ICLRControl *clr_control = nullptr;
    hr = host->SetHostControl(&control);
    if (SUCCEEDED(hr)) {
        hr = host->GetCLRControl(&clr_control);
    }
    if (SUCCEEDED(hr)) {
        hr = clr_control->SetAppDomainManagerType(
            L"FnaLaunch, Version=1.0.0.0, Culture=neutral, PublicKeyToken=caf3de3aa2bb5a19", L"FnaLaunch.Manager");
    }
    if (SUCCEEDED(hr)) {
        hr = host->Start();
    }
    if (FAILED(hr)) {
        fwprintf(stderr, L"fna-launch: .NET didn't start (0x%08lx)\n", hr);
        return 3;
    }
    int ret = 3;
    IFnaLaunch *launch = nullptr;
    hr = domain_manager ? domain_manager->QueryInterface(IID_IFnaLaunch, (void **)&launch) : E_NOINTERFACE;
    if (SUCCEEDED(hr)) {
        hr = launch->Run(arg.c_str(), &ret);
    }
    if (FAILED(hr)) {
        fwprintf(stderr, L"fna-launch: running %ls failed (0x%08lx)\n", game, hr);
        return 3;
    }
    return ret;
}
