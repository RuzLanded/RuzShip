// On its own: windows.h and raylib.h use the same names.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include "clip_file.h"
#include <cstring>

bool ClipFile(const std::wstring &path)
{
    const size_t letters = path.size() + 2;             // two zeros end the list of files
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DROPFILES) + letters * sizeof(wchar_t));
    if (!memory) return false;
    char *p = (char *)GlobalLock(memory);
    if (!p) { GlobalFree(memory); return false; }
    DROPFILES head{};
    head.pFiles = sizeof(DROPFILES);
    head.fWide = TRUE;
    std::memcpy(p, &head, sizeof head);
    std::memcpy(p + sizeof head, path.data(), path.size() * sizeof(wchar_t));
    GlobalUnlock(memory);
    if (!OpenClipboard(GetActiveWindow())) { GlobalFree(memory); return false; }
    EmptyClipboard();
    const bool done = SetClipboardData(CF_HDROP, memory) != nullptr;       // from here on it belongs to Windows
    CloseClipboard();
    if (!done) GlobalFree(memory);
    return done;
}