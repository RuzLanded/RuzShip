// Vibration of a game controller. raylib has none on the desktop, so this talks to the
// hardware itself: XInput for Xbox controllers and everything that behaves like one, and a
// PlayStation controller on its cable directly (motors and light bar). Kept apart because
// windows.h and raylib.h use the same names.
//
// A write can take a few milliseconds, so a small thread does it and the picture never waits.
// Over Bluetooth a PlayStation controller is left alone: the first command would switch it to
// another way of reporting its buttons, and no game could read them until it is turned off.

#define WIN32_LEAN_AND_MEAN
#include <initializer_list>
#include <atomic>
#include <cstring>
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>

namespace
{
struct Vibration { WORD left, right; };
typedef DWORD(WINAPI *SetState)(DWORD, Vibration *);

template <class F> F Find(HMODULE m, const char *name) { return m ? reinterpret_cast<F>(reinterpret_cast<void *>(GetProcAddress(m, name))) : nullptr; }

// ------------------------------------------------------------------ Xbox
void ToXbox(float low, float high)
{
    static const SetState set = []()
    {
        for (const char *dll : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"})
            if (const SetState f = Find<SetState>(LoadLibraryA(dll), "XInputSetState")) return f;
        return (SetState) nullptr;
    }();
    static int slot = -1;
    static DWORD asked = 0;
    if (!set) return;
    Vibration v = {(WORD)(65535.0f * low), (WORD)(65535.0f * high)};
    if (slot >= 0) { if (set((DWORD)slot, &v) == ERROR_SUCCESS) return; slot = -1; }
    if (asked && GetTickCount() - asked < 1000) return;         // asking an empty slot is slow
    asked = GetTickCount() | 1;
    for (int i = 0; i < 4 && slot < 0; ++i) if (set((DWORD)i, &v) == ERROR_SUCCESS) slot = i;
}

// ------------------------------------------------------------------ PlayStation, on the cable
struct Sony { HANDLE h = INVALID_HANDLE_VALUE; bool five = false; DWORD bytes = 0; };

Sony OpenSony()
{
    typedef HDEVINFO(WINAPI *ClassDevs)(const GUID *, PCSTR, HWND, DWORD);
    typedef BOOL(WINAPI *Enumerate)(HDEVINFO, PSP_DEVINFO_DATA, const GUID *, DWORD, PSP_DEVICE_INTERFACE_DATA);
    typedef BOOL(WINAPI *Detail)(HDEVINFO, PSP_DEVICE_INTERFACE_DATA, PSP_DEVICE_INTERFACE_DETAIL_DATA_A, DWORD, PDWORD, PSP_DEVINFO_DATA);
    typedef BOOL(WINAPI *Destroy)(HDEVINFO);
    typedef BOOLEAN(WINAPI *Attributes)(HANDLE, PHIDD_ATTRIBUTES);
    typedef BOOLEAN(WINAPI *Prepared)(HANDLE, PHIDP_PREPARSED_DATA *);
    typedef BOOLEAN(WINAPI *Free)(PHIDP_PREPARSED_DATA);
    typedef NTSTATUS(WINAPI *Caps)(PHIDP_PREPARSED_DATA, PHIDP_CAPS);
    static const HMODULE setup = LoadLibraryA("setupapi.dll"), hid = LoadLibraryA("hid.dll");
    static const ClassDevs classDevs = Find<ClassDevs>(setup, "SetupDiGetClassDevsA");
    static const Enumerate enumerate = Find<Enumerate>(setup, "SetupDiEnumDeviceInterfaces");
    static const Detail detail = Find<Detail>(setup, "SetupDiGetDeviceInterfaceDetailA");
    static const Destroy destroy = Find<Destroy>(setup, "SetupDiDestroyDeviceInfoList");
    static const Attributes attributes = Find<Attributes>(hid, "HidD_GetAttributes");
    static const Prepared prepared = Find<Prepared>(hid, "HidD_GetPreparsedData");
    static const Free release = Find<Free>(hid, "HidD_FreePreparsedData");
    static const Caps caps = Find<Caps>(hid, "HidP_GetCaps");
    Sony found;
    if (!classDevs || !enumerate || !detail || !destroy || !attributes || !prepared || !release || !caps) return found;

    static const GUID HID = {0x4D1E55B2, 0xF16F, 0x11CF, {0x88, 0xCB, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30}};
    const HDEVINFO all = classDevs(&HID, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (all == INVALID_HANDLE_VALUE) return found;
    SP_DEVICE_INTERFACE_DATA one;
    one.cbSize = sizeof(one);
    for (DWORD i = 0; found.h == INVALID_HANDLE_VALUE && enumerate(all, nullptr, &HID, i, &one); ++i)
    {
        alignas(8) char room[1024];
        PSP_DEVICE_INTERFACE_DETAIL_DATA_A d = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_A>(room);
        d->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (!detail(all, &one, d, sizeof(room), nullptr, nullptr)) continue;
        CharLowerA(d->DevicePath);
        if (!strstr(d->DevicePath, "vid_054c")) continue;       // over Bluetooth the path reads "vid&0002054c"
        const HANDLE h = CreateFileA(d->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        HIDD_ATTRIBUTES a;
        a.Size = sizeof(a);
        PHIDP_PREPARSED_DATA p = nullptr;
        HIDP_CAPS c = {};
        const bool known = attributes(h, &a) && a.VendorID == 0x054C, four = known && (a.ProductID == 0x05C4 || a.ProductID == 0x09CC), five = known && (a.ProductID == 0x0CE6 || a.ProductID == 0x0DF2);
        if ((four || five) && prepared(h, &p)) { caps(p, &c); release(p); }
        if (c.UsagePage == 1 && c.Usage == 5 && c.OutputReportByteLength >= (five ? 48 : 32) && c.OutputReportByteLength <= 256) { found.h = h; found.five = five; found.bytes = c.OutputReportByteLength; }
        else CloseHandle(h);
    }
    destroy(all);
    return found;
}

bool ToSony(float low, float high, const unsigned char rgb[3])
{
    static Sony s;
    static DWORD asked = 0;
    if (s.h == INVALID_HANDLE_VALUE)
    {
        if (asked && GetTickCount() - asked < 2000) return false;
        asked = GetTickCount() | 1;
        s = OpenSony();
        if (s.h == INVALID_HANDLE_VALUE) return false;
    }
    unsigned char b[256] = {};
    const unsigned char heavy = (unsigned char)(255.0f * low), light = (unsigned char)(255.0f * high);
    if (s.five)
    {
        b[0] = 0x02; b[1] = 0x03; b[2] = 0x04;                  // the motors, and the light bar
        b[3] = light; b[4] = heavy;
        memcpy(b + 45, rgb, 3);
    }
    else
    {
        b[0] = 0x05; b[1] = 0x03;
        b[4] = light; b[5] = heavy;
        memcpy(b + 6, rgb, 3);
    }
    DWORD done = 0;
    if (WriteFile(s.h, b, s.bytes, &done, nullptr)) return true;
    CloseHandle(s.h);
    s.h = INVALID_HANDLE_VALUE;
    return false;
}

// ------------------------------------------------------------------ the thread
const unsigned long long SONY = 1ull << 40;
std::atomic<unsigned long long> g_order{0};         // low, high, r, g, b, and which kind of controller
std::atomic<bool> g_quit{false};
HANDLE g_call = nullptr, g_thread = nullptr;

DWORD WINAPI Work(LPVOID)
{
    unsigned long long done = 0;
    while (true)
    {
        WaitForSingleObject(g_call, 1000);
        const bool last = g_quit;
        const unsigned long long o = last ? g_order.load() & SONY : g_order.load();
        if (o != done || last)
        {
            const float low = (o & 255) / 255.0f, high = (o >> 8 & 255) / 255.0f;
            const unsigned char rgb[3] = {(unsigned char)(o >> 16), (unsigned char)(o >> 24), (unsigned char)(o >> 32)};
            if (!(o & SONY) || !ToSony(low, high, rgb)) ToXbox(low, high);
            done = o;
        }
        if (last) return 0;
        Sleep(12);
    }
}
} // namespace

void RumbleHardware(float low, float high, bool sony, const unsigned char light[3])
{
    const unsigned long long o = (unsigned long long)(255.0f * low + 0.5f) | (unsigned long long)(255.0f * high + 0.5f) << 8 |
                                 (sony ? (unsigned long long)light[0] << 16 | (unsigned long long)light[1] << 24 | (unsigned long long)light[2] << 32 | SONY : 0ull);
    if (o == g_order) return;
    if (!g_thread)
    {
        g_call = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        g_thread = g_call ? CreateThread(nullptr, 0, Work, nullptr, 0, nullptr) : nullptr;
        if (!g_thread) return;
    }
    g_order = o;
    SetEvent(g_call);
}

void RumbleClose()
{
    if (!g_thread) return;
    g_quit = true;
    SetEvent(g_call);
    WaitForSingleObject(g_thread, 400);
    g_thread = nullptr;
}
