#pragma once
#include <string>

// Puts a file on the clipboard, as if it had been copied in the Explorer: it can be pasted into a chat.
bool ClipFile(const std::wstring &path);