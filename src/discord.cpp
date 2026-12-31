// Discord Rich Presence (see discord.h). A frame on the pipe is two little endian numbers, what it is
// and how long, and then JSON. A small thread does it, so the picture never waits. Kept apart because
// windows.h and raylib.h use the same names.

#define WIN32_LEAN_AND_MEAN
#include "discord.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <mutex>
#include <windows.h>

namespace
{
enum Op : unsigned { HANDSHAKE, FRAME, CLOSED, PING, PONG };
const unsigned LONGEST = 64 * 1024;             // of an answer. Anything longer is not Discord.

std::string g_pipe = "discord-ipc-", g_id;
std::mutex g_lock;
std::string g_details, g_state;                 // what is to be shown, nothing = nothing
std::atomic<int> g_now{discord::NO_ID};
std::atomic<bool> g_quit{false};
HANDLE g_call = nullptr, g_thread = nullptr;
const long long g_since = (long long)time(nullptr);

// The number of the application at discord.com/developers. It is not a secret.
void FindId()
{
    static bool done = false;
    if (done) return;
    done = true;
    auto number = [](const std::string &w) { return w.size() >= 15 && w.size() <= 21 && w.find_first_not_of("0123456789") == std::string::npos; };
    if (const char *test = getenv("STARSHIP_TEST_DISCORD"))         // "name of a pipe,id": somebody who only pretends to be Discord
    {
        const std::string t = test;
        const size_t comma = t.find(',');
        if (comma != std::string::npos && number(t.substr(comma + 1))) { g_pipe = t.substr(0, comma); g_id = t.substr(comma + 1); }
    }
    else
    {
        std::ifstream in("assets/discord_id.txt");
        for (std::string w; g_id.empty() && in >> w;) if (number(w)) g_id = w;
    }
    if (!g_id.empty()) g_now = discord::LOOKING;
}

std::string Quoted(const std::string &s)
{
    std::string out = "\"";
    for (const char c : s.substr(0, 120))
    {
        if ((unsigned char)c < 32 || (unsigned char)c > 126) continue;          // the game writes plain letters only
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

// Two texts that differ only in a height are the same news.
std::string WithoutNumbers(const std::string &s)
{
    std::string out;
    for (const char c : s) if (c < '0' || c > '9') out += c;
    return out;
}

struct Link
{
    HANDLE pipe = INVALID_HANDLE_VALUE, done = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    bool ready = false;

    ~Link() { Close(); if (done) CloseHandle(done); }
    bool Open() const { return pipe != INVALID_HANDLE_VALUE; }
    void Close() { if (Open()) CloseHandle(pipe); pipe = INVALID_HANDLE_VALUE; ready = false; }

    // One read or write, for a second at most.
    bool Move(bool write, char *at, DWORD bytes)
    {
        while (bytes)
        {
            OVERLAPPED o = {};
            o.hEvent = done;
            ResetEvent(done);
            DWORD moved = 0;
            const BOOL ok = write ? WriteFile(pipe, at, bytes, nullptr, &o) : ReadFile(pipe, at, bytes, nullptr, &o);
            if (!ok && GetLastError() != ERROR_IO_PENDING) return false;
            const bool late = WaitForSingleObject(done, 1000) != WAIT_OBJECT_0;
            if (late) CancelIo(pipe);
            if (!GetOverlappedResult(pipe, &o, &moved, TRUE) || late || !moved) return false;
            at += moved; bytes -= moved;
        }
        return true;
    }
    bool Send(unsigned op, const std::string &json)
    {
        std::string all(8, 0);                  // in one piece, or Discord hangs up
        const unsigned head[2] = {op, (unsigned)json.size()};
        memcpy(&all[0], head, 8);
        all += json;
        return Move(true, &all[0], (DWORD)all.size());
    }
    bool Connect()
    {
        if (!done) return false;
        for (int i = 0; i < 10 && !Open(); ++i)
            pipe = CreateFileA(("\\\\.\\pipe\\" + g_pipe + char('0' + i)).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);        // whoever is there cannot act in our name
        if (Open() && !Send(HANDSHAKE, "{\"v\":1,\"client_id\":\"" + g_id + "\"}")) Close();
        return Open();
    }
    // Everything that has come in. False: it is over.
    bool Listen()
    {
        while (true)
        {
            DWORD there = 0;
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &there, nullptr)) return false;
            if (there < 8) return true;
            unsigned head[2];
            if (!Move(false, (char *)head, 8) || head[1] > LONGEST) return false;
            std::string json(head[1], 0);
            if (head[1] && !Move(false, &json[0], head[1])) return false;
            if (head[0] == PING && !Send(PONG, json)) return false;
            if (head[0] == CLOSED) { g_now = discord::REFUSED; return false; }          // it does not know this id, or has had enough
            if (head[0] == FRAME && json.find("\"READY\"") != std::string::npos) { ready = true; g_now = discord::CONNECTED; }
        }
    }
};

DWORD WINAPI Work(LPVOID)
{
    Link link;
    std::string sent, news;
    ULONGLONG next = 0, at = 0, opened = 0;
    int number = 0;
    while (!g_quit)
    {
        WaitForSingleObject(g_call, 500);
        std::string details, state;
        { std::lock_guard<std::mutex> hold(g_lock); details = g_details; state = g_state; }
        const ULONGLONG now = GetTickCount64();
        if (g_quit || details.empty())
        {
            if (link.Open()) { link.Close(); g_now = discord::LOOKING; }                // it goes away with the pipe
            next = 0;
            continue;
        }
        if (!link.Open())
        {
            if (now < next) continue;
            next = now + (g_now == discord::REFUSED ? 120000 : 15000);
            if (link.Connect()) { sent.clear(); news.clear(); at = 0; opened = now; }
            else if (g_now == discord::CONNECTED) g_now = discord::LOOKING;
            continue;
        }
        if (!link.Listen() || (!link.ready && now - opened > 10000))
        {
            link.Close();
            if (g_now == discord::CONNECTED) g_now = discord::LOOKING;
            next = now + (g_now == discord::REFUSED ? 120000 : 15000);
            continue;
        }
        const std::string text = "\"details\":" + Quoted(details) + ",\"state\":" + Quoted(state), what = WithoutNumbers(text);
        if (!link.ready || text == sent || (at && now - at < (what != news ? 5000u : 15000u))) continue;       // five times in twenty seconds is the most Discord takes
        if (link.Send(FRAME, "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(GetCurrentProcessId()) + ",\"activity\":{" + text +
                             ",\"timestamps\":{\"start\":" + std::to_string(g_since) + "}}},\"nonce\":\"" + std::to_string(++number) + "\"}")) { sent = text; news = what; at = now; }
        else link.Close();
    }
    return 0;
}
} // namespace

namespace discord
{
State Now() { FindId(); return (State)g_now.load(); }
void Show(const std::string &details, const std::string &state)
{
    if (Now() == NO_ID) return;
    { std::lock_guard<std::mutex> hold(g_lock); g_details = details; g_state = state; }
    if (g_thread) return;
    g_call = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    g_thread = g_call ? CreateThread(nullptr, 0, Work, nullptr, 0, nullptr) : nullptr;
}
void Stop()
{
    if (!g_thread) return;
    std::lock_guard<std::mutex> hold(g_lock);
    g_details.clear(); g_state.clear();
}
void Close()
{
    if (!g_thread) return;
    g_quit = true;
    SetEvent(g_call);
    WaitForSingleObject(g_thread, 2500);
    g_thread = nullptr;
}
}
