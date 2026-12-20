// Binary Domain "Pad Only" mod - dinput8.dll proxy
// Mutes DirectInput keyboard + mouse devices and drops Windows mouse/keyboard
// messages so the game only ever sees the Xbox controller (XInput).
// Settings: BinaryDomainPadOnly.ini next to the exe.
#define DIRECTINPUT_VERSION 0x0800
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dinput.h>
#include <string.h>

static HMODULE g_real = nullptr;
typedef HRESULT (WINAPI *DI8Create_t)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
static DI8Create_t pDI8Create;
static FARPROC pCanUnload, pGetClassObj, pRegSrv, pUnregSrv;

static bool cfgBlockKeyboard = true, cfgBlockMouse = true;
static bool cfgFilterMessages = true, cfgFreezeCursor = true, cfgForceXboxIcons = true;
static char g_logPath[MAX_PATH];

static void Log(const char* msg) {
    HANDLE f = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD w; WriteFile(f, msg, lstrlenA(msg), &w, nullptr); WriteFile(f, "\r\n", 2, &w, nullptr);
    CloseHandle(f);
}
static int  cfgToggleKey = VK_F12; // Ctrl+F12 toggles the mod in-game (0 = off)
static volatile bool g_enabled = true;

static bool Active() {
    if (cfgToggleKey) {
        static bool was = false;
        bool down = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(cfgToggleKey) & 0x8000);
        if (down && !was) { g_enabled = !g_enabled; MessageBeep(g_enabled ? MB_OK : MB_ICONHAND); }
        was = down;
    }
    return g_enabled;
}

static void LoadReal() {
    if (g_real) return;
    char path[MAX_PATH];
    GetSystemDirectoryA(path, MAX_PATH); // 32-bit process -> redirected to SysWOW64
    strcat(path, "\\dinput8.dll");
    g_real = LoadLibraryA(path);
    if (!g_real) { MessageBoxA(nullptr, "PadOnly: could not load system dinput8.dll", "Binary Domain PadOnly", MB_ICONERROR); return; }
    pDI8Create  = (DI8Create_t)GetProcAddress(g_real, "DirectInput8Create");
    pCanUnload  = GetProcAddress(g_real, "DllCanUnloadNow");
    pGetClassObj= GetProcAddress(g_real, "DllGetClassObject");
    pRegSrv     = GetProcAddress(g_real, "DllRegisterServer");
    pUnregSrv   = GetProcAddress(g_real, "DllUnregisterServer");
}

// ---------------- muted device wrapper ----------------
template <class IDev, class DIDI, class DOI, class EFFI, class ECB_OBJ, class ECB_EFF, class DAF>
struct MutedDevice : IDev {
    IDev* r; LONG ref = 1;
    explicit MutedDevice(IDev* real) : r(real) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** o) override {
        HRESULT h = r->QueryInterface(id, o);
        if (SUCCEEDED(h) && *o == r) { *o = this; r->Release(); AddRef(); }
        return h;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG n = InterlockedDecrement(&ref);
        if (!n) { r->Release(); delete this; }
        return n;
    }
    HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS a) override { return r->GetCapabilities(a); }
    HRESULT STDMETHODCALLTYPE EnumObjects(ECB_OBJ a, LPVOID b, DWORD c) override { return r->EnumObjects(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID a, LPDIPROPHEADER b) override { return r->GetProperty(a, b); }
    HRESULT STDMETHODCALLTYPE SetProperty(REFGUID a, LPCDIPROPHEADER b) override { return r->SetProperty(a, b); }
    HRESULT STDMETHODCALLTYPE Acquire() override { return r->Acquire(); }
    HRESULT STDMETHODCALLTYPE Unacquire() override { return r->Unacquire(); }
    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD cb, LPVOID data) override {
        HRESULT h = r->GetDeviceState(cb, data);
        if (Active() && data) { memset(data, 0, cb); if (FAILED(h)) h = DI_OK; }
        return h;
    }
    HRESULT STDMETHODCALLTYPE GetDeviceData(DWORD cb, LPDIDEVICEOBJECTDATA d, LPDWORD n, DWORD f) override {
        HRESULT h = r->GetDeviceData(cb, d, n, f);
        if (Active() && n) { *n = 0; if (FAILED(h)) h = DI_OK; }
        return h;
    }
    HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT a) override { return r->SetDataFormat(a); }
    HRESULT STDMETHODCALLTYPE SetEventNotification(HANDLE a) override { return r->SetEventNotification(a); }
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND a, DWORD b) override {
        // never let a muted keyboard/mouse grab exclusive access
        b &= ~DISCL_EXCLUSIVE; b |= DISCL_NONEXCLUSIVE;
        return r->SetCooperativeLevel(a, b);
    }
    HRESULT STDMETHODCALLTYPE GetObjectInfo(DOI a, DWORD b, DWORD c) override { return r->GetObjectInfo(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetDeviceInfo(DIDI a) override { return r->GetDeviceInfo(a); }
    HRESULT STDMETHODCALLTYPE RunControlPanel(HWND a, DWORD b) override { return r->RunControlPanel(a, b); }
    HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE a, DWORD b, REFGUID c) override { return r->Initialize(a, b, c); }
    HRESULT STDMETHODCALLTYPE CreateEffect(REFGUID a, LPCDIEFFECT b, LPDIRECTINPUTEFFECT* c, LPUNKNOWN d) override { return r->CreateEffect(a, b, c, d); }
    HRESULT STDMETHODCALLTYPE EnumEffects(ECB_EFF a, LPVOID b, DWORD c) override { return r->EnumEffects(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetEffectInfo(EFFI a, REFGUID b) override { return r->GetEffectInfo(a, b); }
    HRESULT STDMETHODCALLTYPE GetForceFeedbackState(LPDWORD a) override { return r->GetForceFeedbackState(a); }
    HRESULT STDMETHODCALLTYPE SendForceFeedbackCommand(DWORD a) override { return r->SendForceFeedbackCommand(a); }
    HRESULT STDMETHODCALLTYPE EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK a, LPVOID b, DWORD c) override { return r->EnumCreatedEffectObjects(a, b, c); }
    HRESULT STDMETHODCALLTYPE Escape(LPDIEFFESCAPE a) override { return r->Escape(a); }
    HRESULT STDMETHODCALLTYPE Poll() override { return r->Poll(); }
    HRESULT STDMETHODCALLTYPE SendDeviceData(DWORD a, LPCDIDEVICEOBJECTDATA b, LPDWORD c, DWORD d) override { return r->SendDeviceData(a, b, c, d); }
    HRESULT STDMETHODCALLTYPE EnumEffectsInFile(DAF a, LPDIENUMEFFECTSINFILECALLBACK b, LPVOID c, DWORD d) override { return r->EnumEffectsInFile(a, b, c, d); }
    HRESULT STDMETHODCALLTYPE WriteEffectToFile(DAF a, DWORD b, LPDIFILEEFFECT c, DWORD d) override { return r->WriteEffectToFile(a, b, c, d); }
};
typedef MutedDevice<IDirectInputDevice8A, LPDIDEVICEINSTANCEA, LPDIDEVICEOBJECTINSTANCEA, LPDIEFFECTINFOA,
    LPDIENUMDEVICEOBJECTSCALLBACKA, LPDIENUMEFFECTSCALLBACKA, LPCSTR> MutedDevA;
typedef MutedDevice<IDirectInputDevice8W, LPDIDEVICEINSTANCEW, LPDIDEVICEOBJECTINSTANCEW, LPDIEFFECTINFOW,
    LPDIENUMDEVICEOBJECTSCALLBACKW, LPDIENUMEFFECTSCALLBACKW, LPCWSTR> MutedDevW;

// BuildActionMap/SetActionMap/GetImageInfo are IDirectInputDevice8-only; add them via derived structs
struct MutedDev8A : MutedDevA {
    using MutedDevA::MutedDevA;
    HRESULT STDMETHODCALLTYPE BuildActionMap(LPDIACTIONFORMATA a, LPCSTR b, DWORD c) override { return r->BuildActionMap(a, b, c); }
    HRESULT STDMETHODCALLTYPE SetActionMap(LPDIACTIONFORMATA a, LPCSTR b, DWORD c) override { return r->SetActionMap(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA a) override { return r->GetImageInfo(a); }
};
struct MutedDev8W : MutedDevW {
    using MutedDevW::MutedDevW;
    HRESULT STDMETHODCALLTYPE BuildActionMap(LPDIACTIONFORMATW a, LPCWSTR b, DWORD c) override { return r->BuildActionMap(a, b, c); }
    HRESULT STDMETHODCALLTYPE SetActionMap(LPDIACTIONFORMATW a, LPCWSTR b, DWORD c) override { return r->SetActionMap(a, b, c); }
    HRESULT STDMETHODCALLTYPE GetImageInfo(LPDIDEVICEIMAGEINFOHEADERW a) override { return r->GetImageInfo(a); }
};

template <class IDev, class DIDI_T>
static bool ShouldMute(IDev* dev) {
    DIDI_T info; memset(&info, 0, sizeof(info)); info.dwSize = sizeof(info);
    if (FAILED(dev->GetDeviceInfo(&info))) return false;
    BYTE t = GET_DIDEVICE_TYPE(info.dwDevType);
    if (t == DI8DEVTYPE_KEYBOARD) return cfgBlockKeyboard;
    if (t == DI8DEVTYPE_MOUSE)    return cfgBlockMouse;
    return false;
}

// ---------------- IDirectInput8 wrapper ----------------
#define DEFINE_DIWRAP(NAME, IDI, IDEV, DIDI_T, MUTED, CH, SFX) \
struct NAME : IDI { \
    IDI* r; LONG ref = 1; \
    explicit NAME(IDI* real) : r(real) {} \
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** o) override { \
        HRESULT h = r->QueryInterface(id, o); \
        if (SUCCEEDED(h) && *o == r) { *o = this; r->Release(); AddRef(); } \
        return h; } \
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref); } \
    ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&ref); if (!n) { r->Release(); delete this; } return n; } \
    HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID g, IDEV** out, LPUNKNOWN outer) override { \
        HRESULT h = r->CreateDevice(g, out, outer); \
        if (SUCCEEDED(h) && out && *out && ShouldMute<IDEV, DIDI_T>(*out)) *out = new MUTED(*out); \
        return h; } \
    HRESULT STDMETHODCALLTYPE EnumDevices(DWORD a, LPDIENUMDEVICESCALLBACK##SFX b, LPVOID c, DWORD d) override { return r->EnumDevices(a, b, c, d); } \
    HRESULT STDMETHODCALLTYPE GetDeviceStatus(REFGUID a) override { return r->GetDeviceStatus(a); } \
    HRESULT STDMETHODCALLTYPE RunControlPanel(HWND a, DWORD b) override { return r->RunControlPanel(a, b); } \
    HRESULT STDMETHODCALLTYPE Initialize(HINSTANCE a, DWORD b) override { return r->Initialize(a, b); } \
    HRESULT STDMETHODCALLTYPE FindDevice(REFGUID a, const CH* b, LPGUID c) override { return r->FindDevice(a, b, c); } \
    HRESULT STDMETHODCALLTYPE EnumDevicesBySemantics(const CH* a, LPDIACTIONFORMAT##SFX b, LPDIENUMDEVICESBYSEMANTICSCB##SFX c, LPVOID d, DWORD e) override { return r->EnumDevicesBySemantics(a, b, c, d, e); } \
    HRESULT STDMETHODCALLTYPE ConfigureDevices(LPDICONFIGUREDEVICESCALLBACK a, LPDICONFIGUREDEVICESPARAMS##SFX b, DWORD c, LPVOID d) override { return r->ConfigureDevices(a, b, c, d); } \
};
DEFINE_DIWRAP(DIWrapA, IDirectInput8A, IDirectInputDevice8A, DIDEVICEINSTANCEA, MutedDev8A, CHAR, A)
DEFINE_DIWRAP(DIWrapW, IDirectInput8W, IDirectInputDevice8W, DIDEVICEINSTANCEW, MutedDev8W, WCHAR, W)

// ---------------- Win32 message filter + cursor freeze (IAT hooks on the game exe) ----------------
typedef BOOL (WINAPI *PeekMessageA_t)(LPMSG, HWND, UINT, UINT, UINT);
typedef BOOL (WINAPI *GetCursorPos_t)(LPPOINT);
static PeekMessageA_t oPeekMessageA;
static GetCursorPos_t oGetCursorPos;

static bool IsBlockedMsg(UINT m) {
    if (cfgBlockMouse && ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT)) return true;
    // WM_SYSKEY* (Alt+Tab, Alt+F4, Alt+Enter) are left alone on purpose
    if (cfgBlockKeyboard && (m == WM_KEYDOWN || m == WM_KEYUP || m == WM_CHAR || m == WM_DEADCHAR)) return true;
    return false;
}

static BOOL WINAPI hkPeekMessageA(LPMSG msg, HWND w, UINT mn, UINT mx, UINT rm) {
    for (;;) {
        BOOL got = oPeekMessageA(msg, w, mn, mx, rm);
        if (!got || !Active() || !IsBlockedMsg(msg->message)) return got;
        if (!(rm & PM_REMOVE)) { MSG tmp; oPeekMessageA(&tmp, msg->hwnd, msg->message, msg->message, PM_REMOVE | (rm & ~PM_REMOVE & ~PM_NOREMOVE)); }
        // discarded; look at the next one
    }
}

static BOOL WINAPI hkGetCursorPos(LPPOINT p) {
    static POINT frozen; static bool have = false;
    if (!Active()) return oGetCursorPos(p);
    if (!have) { if (!oGetCursorPos(&frozen)) return FALSE; have = true; }
    if (p) *p = frozen;
    return TRUE;
}

static void* PatchIAT(HMODULE mod, const char* dll, const char* fn, void* hook) {
    BYTE* base = (BYTE*)mod;
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    void* target = (void*)GetProcAddress(GetModuleHandleA(dll), fn);
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (lstrcmpiA((char*)(base + imp->Name), dll)) continue;
        auto thunk = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        auto orig  = imp->OriginalFirstThunk ? (IMAGE_THUNK_DATA*)(base + imp->OriginalFirstThunk) : nullptr;
        for (int i = 0; thunk[i].u1.Function; ++i) {
            bool match = (void*)thunk[i].u1.Function == target;
            if (!match && orig && !IMAGE_SNAP_BY_ORDINAL(orig[i].u1.Ordinal)) {
                auto ibn = (IMAGE_IMPORT_BY_NAME*)(base + orig[i].u1.AddressOfData);
                match = !strcmp((char*)ibn->Name, fn);
            }
            if (!match) continue;
            DWORD old; void* prev = (void*)thunk[i].u1.Function;
            VirtualProtect(&thunk[i], sizeof(thunk[i]), PAGE_READWRITE, &old);
            thunk[i].u1.Function = (DWORD_PTR)hook;
            VirtualProtect(&thunk[i], sizeof(thunk[i]), old, &old);
            return prev;
        }
    }
    return nullptr;
}

static void LoadConfig(HMODULE self) {
    char ini[MAX_PATH];
    GetModuleFileNameA(self, ini, MAX_PATH);
    char* slash = strrchr(ini, '\\'); if (slash) slash[1] = 0;
    strcat(ini, "BinaryDomainPadOnly.ini");
    cfgBlockKeyboard  = GetPrivateProfileIntA("PadOnly", "BlockKeyboard", 1, ini) != 0;
    cfgBlockMouse     = GetPrivateProfileIntA("PadOnly", "BlockMouse", 1, ini) != 0;
    cfgFilterMessages = GetPrivateProfileIntA("PadOnly", "FilterWindowMessages", 1, ini) != 0;
    cfgFreezeCursor   = GetPrivateProfileIntA("PadOnly", "FreezeCursor", 1, ini) != 0;
    cfgToggleKey      = GetPrivateProfileIntA("PadOnly", "ToggleKeyWithCtrl", VK_F12, ini);
    cfgForceXboxIcons = GetPrivateProfileIntA("PadOnly", "ForceXboxIcons", 1, ini) != 0;
    strcpy(g_logPath, ini);
    strcpy(strrchr(g_logPath, '.'), ".log");
    DeleteFileA(g_logPath);
}

// ---------------- Xbox 360 button icons ----------------
// The launcher writes savedata\IconCFG.txt: icons="0" plus keyboard-key pictures that the
// game pastes over its own (Xbox 360) button art. The game's loader keeps icons=1 (Xbox) and
// "custom icons loaded = false" if that file can't be read. We make the loader always take
// that "file not found" branch, so the original Xbox 360 prompts are used.
// Steam BinaryDomain.exe: RVA 0x28F005  je rel32 (0F 84 BF 08 00 00) -> jmp rel32 (E9 C0 08 00 00 90)
static void ForceXboxIcons(HMODULE exe) {
    BYTE* base = (BYTE*)exe;
    // sanity: the instruction just before must push the "savedata\IconCFG.txt" string
    const BYTE sig[]   = { 0xE8, 0x5D, 0xE2, 0xFF, 0xFF, 0x84, 0xC0, 0x0F, 0x84, 0xBF, 0x08, 0x00, 0x00 };
    const BYTE patch[] = { 0xE9, 0xC0, 0x08, 0x00, 0x00, 0x90 };
    BYTE* at = base + 0x28EFFE;
    const char* path = nullptr;
    if (memcmp(at, sig, sizeof(sig)) != 0) { Log("ForceXboxIcons: exe version not recognised, icons left alone"); return; }
    if (base[0x28EFDA] == 0xB8) path = *(const char**)(base + 0x28EFDB);
    if (!path || IsBadReadPtr(path, 21) || strcmp(path, "savedata\\IconCFG.txt") != 0) { Log("ForceXboxIcons: IconCFG loader not found, icons left alone"); return; }
    BYTE* j = at + 7;
    DWORD old;
    VirtualProtect(j, sizeof(patch), PAGE_EXECUTE_READWRITE, &old);
    memcpy(j, patch, sizeof(patch));
    VirtualProtect(j, sizeof(patch), old, &old);
    FlushInstructionCache(GetCurrentProcess(), j, sizeof(patch));
    Log("ForceXboxIcons: patched, using built-in Xbox 360 button icons");
}

// ---------------- exports ----------------
extern "C" {
HRESULT WINAPI DirectInput8Create_Proxy(HINSTANCE h, DWORD v, REFIID riid, LPVOID* out, LPUNKNOWN outer) {
    LoadReal();
    if (!pDI8Create) return E_FAIL;
    HRESULT hr = pDI8Create(h, v, riid, out, outer);
    if (FAILED(hr) || !out || !*out) return hr;
    if (riid == IID_IDirectInput8A) *out = static_cast<IDirectInput8A*>(new DIWrapA((IDirectInput8A*)*out));
    else if (riid == IID_IDirectInput8W) *out = static_cast<IDirectInput8W*>(new DIWrapW((IDirectInput8W*)*out));
    return hr;
}
HRESULT WINAPI DllCanUnloadNow_Proxy() { LoadReal(); return pCanUnload ? ((HRESULT(WINAPI*)())pCanUnload)() : S_FALSE; }
HRESULT WINAPI DllGetClassObject_Proxy(REFCLSID c, REFIID i, LPVOID* o) { LoadReal(); return pGetClassObj ? ((HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*))pGetClassObj)(c, i, o) : CLASS_E_CLASSNOTAVAILABLE; }
HRESULT WINAPI DllRegisterServer_Proxy() { LoadReal(); return pRegSrv ? ((HRESULT(WINAPI*)())pRegSrv)() : E_FAIL; }
HRESULT WINAPI DllUnregisterServer_Proxy() { LoadReal(); return pUnregSrv ? ((HRESULT(WINAPI*)())pUnregSrv)() : E_FAIL; }
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        LoadConfig(self);
        HMODULE exe = GetModuleHandleA(nullptr);
        Log("PadOnly loaded");
        if (cfgForceXboxIcons) ForceXboxIcons(exe);
        if (cfgFilterMessages) {
            void* p = PatchIAT(exe, "USER32.dll", "PeekMessageA", (void*)hkPeekMessageA);
            if (p) oPeekMessageA = (PeekMessageA_t)p;
        }
        if (cfgFreezeCursor && cfgBlockMouse) {
            void* p = PatchIAT(exe, "USER32.dll", "GetCursorPos", (void*)hkGetCursorPos);
            if (p) oGetCursorPos = (GetCursorPos_t)p;
        }
    } else if (reason == DLL_PROCESS_DETACH && g_real) {
        FreeLibrary(g_real);
    }
    return TRUE;
}
