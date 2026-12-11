// tirevive-midiports.exe - Windows: the Virus as two MIDI inputs for every MIDI program, "TI Revive Synth" (its keys,
// cable 1) and "TI Revive MIDI" (its DIN MIDI In, cable 0), as the Access driver had them and as TI Revive offers on
// macOS and Linux (src/broker/vtikeyport.h). Windows MIDI Services (Windows 11 25H2 and later) lets an app create a
// virtual MIDI device without a driver; this helper does that and sends what the broker writes to its standard input
// (src/broker/midifeed.h), as UMP (umpconv.h). Both ways since #65 (E620: the original's ports were MIDI In and Out,
// user 2026-12-06): what programs send to a port comes back as MIDI 1.0 bytes (umpconv.h UmpBytes) in the same frames
// on standard output, and the broker hands it through portout.h (F4/F5 dropped, MIDI cable speed) to the Virus;
// nothing on that path reaches flash or the bootloader (USB vendor requests only, E459, E622). Since 0.8.46 the ports stay until
// Windows signs out (#65, see port_pipe_name): later brokers' helpers hand their stream over. Windows' own copy of the API, never one shipped by us (user 2026-11-15); Microsoft's
// preview copy only with the option midi-preview (#65, user 2026-12-05). Without an API, on an older Windows or in
// legacy MIDI mode, it logs why and exits; the installer puts it only on 25H2 or later outside legacy MIDI mode.
// Built with MSVC and C++/WinRT (native/CMakeLists.txt, target tirevive-midiports).
// Follows Microsoft's samples simple-app-to-app-midi and detect-midi-services (microsoft/MIDI, read 2026-11-15).
#include <windows.h>
#include <sddl.h> // ConvertSidToStringSidW, ConvertStringSecurityDescriptorToSecurityDescriptorW (advapi32)
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Midi2.h>
#include <winrt/Windows.Devices.Midi2.Enumeration.h>
#include <winrt/Windows.Devices.Midi2.Transports.Virtual.h>
extern "C" {
#include "midifeed.h"
#include "portwait.h" // a program's notes while no broker is there (#65)
#include "devslot.h" // "-slot N": the ports of Virus N of several (#45)
#include "settingsline.h" // the option midi-preview (#65)
#include "midi2source.h"
}
#include "umpconv.h"

namespace midi2 = winrt::Windows::Devices::Midi2;
using namespace winrt::Windows::Devices::Midi2::Enumeration;
using namespace winrt::Windows::Devices::Midi2::Transports::Virtual;

namespace {

FILE *g_log = nullptr; // %TEMP%\tirevive-midiports.log, replaced at each start

void hlog(const char *fmt, ...)
{
    if (!g_log)
        return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

DWORD windows_build()
{
    using RtlGetVersionProc = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
    auto get = reinterpret_cast<RtlGetVersionProc>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    RTL_OSVERSIONINFOW info{sizeof info};
    return get && get(&info) == 0 ? info.dwBuildNumber : 0;
}

bool legacy_midi_mode() // the user (or an app) switched Windows back to the old MIDI stack
{
    DWORD v = 0, size = sizeof v;
    return RegGetValueW(HKEY_LOCAL_MACHINE, LR"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32)",
                        L"UseLegacyMidi", RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS &&
           v == 1;
}

// an option of the Control Center (Options) in the plug-in's settings file (native/src/cc/settings.h,
// %LOCALAPPDATA%\virus-ti-native\settings): only a "key=on" line counts, so both read here are off by default
bool option_on(const char *key)
{
    const wchar_t *base = _wgetenv(L"LOCALAPPDATA");
    FILE *f = base ? _wfopen((std::wstring(base) + L"\\virus-ti-native\\settings").c_str(), L"rb") : nullptr;
    if (!f)
        return false;
    char text[16384]; // shortcut: a settings file over 16 KB is read only in part; it holds a few short lines
    const size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    return vti_settings_flag_on(text, key) != 0;
}

// "midi-preview" (#65, user 2026-12-05); VTI_MIDI2_ALLOW_SDK=1 (the VM test of 2026-11-15) counts the same
bool preview_allowed()
{
    const char *env = getenv("VTI_MIDI2_ALLOW_SDK");
    return (env && !strcmp(env, "1")) || option_on("midi-preview");
}

// Microsoft's preview Tools installer (microsoft/MIDI releases) puts its copy of the API next to its apps, not into
// Windows. Loaded here by its full path (its own folder first for what it needs), C++/WinRT's activation then gets
// this module: the loader hands out a loaded module again for the same file name. Never unloaded.
bool load_preview_api()
{
    wchar_t path[MAX_PATH];
    const DWORD n = ExpandEnvironmentStringsW(LR"(%ProgramFiles%\Windows MIDI Services\Tools\Windows.Devices.Midi2.dll)",
                                              path, MAX_PATH);
    if (!n || n > MAX_PATH)
        return false;
    const HMODULE m =
        LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    hlog("Microsoft's preview copy of the API (%ls): %s", path, m ? "loaded" : "not found");
    return m != nullptr;
}

// Why this Windows cannot have the ports, or "" when it can (and the MIDI service runs)
std::string unsupported()
{
    const DWORD build = windows_build();
    if (build < 26200) // 25H2; 24H2 (26100) never gets the API (microsoft/MIDI release notes)
        return "Windows build " + std::to_string(build) + " (needs Windows 11 25H2, build 26200, or later)";
    if (legacy_midi_mode())
        return "Windows is in legacy MIDI mode (UseLegacyMidi = 1)";
    const bool preview = preview_allowed();
    winrt::hresult_error error{};
    auto statics = winrt::try_get_activation_factory<midi2::MidiApi, midi2::IMidiApiStatics>(error);
    if (!statics && preview && load_preview_api())
        statics = winrt::try_get_activation_factory<midi2::MidiApi, midi2::IMidiApiStatics>(error);
    auto statics2 = statics ? statics.try_as<midi2::IMidiApiStatics2>() : nullptr;
    switch (vti_midi2_source(statics != nullptr, statics2 && statics2.IsSystemProvided(), preview)) {
    case VTI_MIDI2_SYSTEM:
        hlog("Windows' own copy of the Windows MIDI Services API");
        break;
    case VTI_MIDI2_PREVIEW:
        hlog("option midi-preview: using a copy of the API that is not Windows' own (preview, #65)");
        break;
    default:
        return statics ? "the Windows MIDI Services API found is not Windows' own copy (option midi-preview is off)"
                       : preview ? "no Windows MIDI Services API: not in Windows yet, and Microsoft's preview Tools are "
                                   "not installed"
                                 : "this Windows has no Windows MIDI Services API yet (it comes with a Windows update; "
                                   "the option midi-preview takes Microsoft's preview, #65)";
    }
    if (!statics.EnsureServiceAvailable())
        return "the Windows MIDI service (midisrv) does not start";
    return "";
}

// One port = one virtual device with one output block on group 1. On our 26H2 VM (2026-11-15) Windows named the
// MIDI 1.0 ports of ONE device with two blocks "Virus TI" and "Virus TI Gr 2" (device name, then group number), not
// after the blocks; a device's first port carries the device's name, so each port gets a device of its own.
MidiVirtualDeviceCreationConfig port_config(const wchar_t *name, const wchar_t *instance)
{
    MidiDeclaredEndpointInfo info;
    info.HasStaticFunctionBlocks(true);
    info.Name(name);
    info.ProductInstanceId(instance); // the same at every start, so programs find the port again
    info.SupportsMidi10Protocol(true);
    info.SupportsMidi20Protocol(false);
    info.SupportsReceivingJitterReductionTimestamps(false);
    info.SupportsSendingJitterReductionTimestamps(false);
    info.SpecificationVersionMajor(1);
    info.SpecificationVersionMinor(1);
    MidiVirtualDeviceCreationConfig config(info.Name(), L"Access Virus TI through TI Revive", L"TI Revive", info);
    MidiFunctionBlock b;
    b.Number(0);
    b.IsActive(true);
    b.Name(name);
    b.FirstGroup(midi2::MidiGroup(static_cast<uint8_t>(0)));
    b.GroupCount(1);
    b.Direction(MidiFunctionBlockDirection::Bidirectional); // MIDI In and Out, as the original's ports (E620, #65)
    b.RepresentsMidi10Connection(MidiFunctionBlockRepresentsMidi10Connection::YesBandwidthUnrestricted);
    config.FunctionBlocks().Append(b);
    return config;
}

// #65: the way back to the broker that is there now - our standard output for the one that started us, the "-out"
// pipe for later ones (port_pipe_name), none while no broker is there. Windows calls the receive handlers on its own
// threads, so the handle and the converters are under a lock. A blocking write: when the broker's reader waits at
// MIDI cable speed (portout.h), the program's MIDI waits here, as on a cable.
struct Back {
    SRWLOCK lock = SRWLOCK_INIT;
    HANDLE h = INVALID_HANDLE_VALUE;
    vti::UmpBytes conv[2]; // [0] "TI Revive MIDI", [1] "TI Revive Synth"
    unsigned in = 0, lost = 0;
    vti_portwait wait; // while h is INVALID_HANDLE_VALUE (#65)
    HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr); // write_back's, used under the lock only
};
Back g_back;
int g_slot = 1; // the broker passes "-slot N" for Virus N > 1

// #65: a program sends to the ports and no broker is there (it quit 30 s after its last client and port message, or
// none ran yet: the helper started at sign-in): start one, detached and without a window, as the plug-in does. It
// opens the Virus, its own helper hands its stream to us (relay), and set_back gives it what was held meanwhile.
void start_broker()
{
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    wchar_t *slash = n && n < MAX_PATH ? wcsrchr(path, L'\\') : nullptr;
    if (!slash)
        return;
    wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path), L"tirevive-broker.exe"); // installed next to us (TIRevive.wxs)
    std::wstring cmd = L"\"" + std::wstring(path) + L"\"";
    if (g_slot > 1)
        cmd += L" -slot " + std::to_wstring(g_slot);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    const DWORD flags = DETACHED_PROCESS | CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP;
    if (!CreateProcessW(path, &cmd[0], nullptr, nullptr, FALSE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, nullptr, &si,
                        &pi) &&
        !CreateProcessW(path, &cmd[0], nullptr, nullptr, FALSE, flags, nullptr, nullptr, &si, &pi)) {
        hlog("the broker did not start (%lu)", GetLastError());
        return;
    }
    hlog("no broker is there: started one");
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

// a blocking write to the way back, under g_back.lock. The "-out" pipe is overlapped (its connect has a timeout in
// wmain), which needs an OVERLAPPED on every write; on our standard output (synchronous) it completes in WriteFile.
bool write_back(HANDLE h, const uint8_t *b, DWORD n)
{
    OVERLAPPED ov{};
    ov.hEvent = g_back.ev;
    DWORD wr = 0;
    if (!WriteFile(h, b, n, nullptr, &ov) && GetLastError() != ERROR_IO_PENDING)
        return false;
    return GetOverlappedResult(h, &ov, &wr, TRUE) && wr == n;
}

void write_held(void *h, const uint8_t *b, int n)
{
    write_back(static_cast<HANDLE>(h), b, (DWORD)n);
}

void set_back(HANDLE h)
{
    AcquireSRWLockExclusive(&g_back.lock);
    g_back.h = h;
    if (h != INVALID_HANDLE_VALUE) { // the notes held for this broker first, in order (they began in a whole frame)
        const int held = g_back.wait.len;
        const unsigned dropped = g_back.wait.dropped;
        vti_portwait_flush(&g_back.wait, write_held, h, GetTickCount());
        if (held)
            hlog(g_back.wait.dropped != dropped ? "%d bytes held over 10 s dropped (a late note would hang)"
                                                : "%d bytes held for the broker handed to it",
                 held);
    } else {
        g_back.conv[0] = g_back.conv[1] = vti::UmpBytes(); // the next broker: no SysEx left open
    }
    g_back.in = g_back.lost = 0;
    ReleaseSRWLockExclusive(&g_back.lock);
}

// one UMP message a program sent to port `port`: its MIDI 1.0 bytes, in frames of 1-3 bytes, to the broker
void on_received(int port, midi2::MidiMessageReceivedEventArgs const &args)
{
    uint32_t w[4] = {};
    const int n = args.FillWords(w[0], w[1], w[2], w[3]);
    AcquireSRWLockExclusive(&g_back.lock);
    uint8_t b[16];
    const int len = g_back.conv[port & 1].pull(w, n, b, (int)sizeof b);
    bool start = false;
    for (int i = 0; i < len; i += 3) {
        uint8_t f[5];
        const int fl = vti_midifeed_frame(port & 1, b + i, len - i < 3 ? len - i : 3, f, (int)sizeof f);
        if (g_back.h == INVALID_HANDLE_VALUE) { // no broker: held until one is there (#65)
            start |= vti_portwait_hold(&g_back.wait, f, fl, GetTickCount()) != 0;
            continue;
        }
        if (!write_back(g_back.h, f, (DWORD)fl)) {
            if (g_back.lost++ == 0)
                hlog("a message from a program could not go to the broker (%lu)", GetLastError());
            break;
        }
    }
    if (len > 0 && g_back.in++ == 0)
        hlog("first message from a program, port %d, %s", port & 1,
             g_back.h != INVALID_HANDLE_VALUE ? "handed to the broker" : "held until a broker is there");
    ReleaseSRWLockExclusive(&g_back.lock);
    if (start)
        start_broker(); // outside the lock: Windows' MIDI threads keep going while it starts
}

// Creates the device and opens its connection. Right after EnsureServiceAvailable() started the service, creation
// failed twice on the VM (null after about 10 s) and worked with the service already running: so a few tries.
midi2::MidiEndpointConnection open_port(midi2::MidiSession const &session, const wchar_t *name, const wchar_t *instance,
                                        MidiVirtualDevice &device, int port)
{
    for (int attempt = 1; attempt <= 10; attempt++) {
        device = MidiVirtualDeviceManager::CreateVirtualDevice(port_config(name, instance));
        if (device) {
            auto conn = session.CreateEndpointConnection(device.DeviceEndpointDeviceId());
            if (conn && conn.AddMessageProcessingPlugin(device) == midi2::MidiMessageProcessingPluginAddResult::Succeeded) {
                // what programs send to the device arrives on its connection (Microsoft's app-to-app sample)
                conn.MessageReceived([port](midi2::IMidiMessageReceivedEventSource const &,
                                            midi2::MidiMessageReceivedEventArgs const &a) { on_received(port, a); });
                conn.Open();
                if (attempt > 1)
                    hlog("\"%ls\": created at attempt %d", name, attempt);
                return conn;
            }
        }
        Sleep(1000);
    }
    hlog("no MIDI port \"%ls\": the virtual device was not created (10 attempts)", name);
    return nullptr;
}

// the stream from the broker: frame by frame to its port's device, as UMP
struct Feed {
    midi2::MidiEndpointConnection conn[2] = {nullptr, nullptr}; // [0] "TI Revive MIDI", [1] "TI Revive Synth"
    vti::UmpConv conv[2] = {vti::UmpConv(0), vti::UmpConv(0)};  // group 1 on each device
    unsigned sent = 0, failed = 0;
};

void on_frame(void *user, int port, const uint8_t *msg, int n)
{
    auto *f = static_cast<Feed *>(user);
    auto &conn = f->conn[port & 1];
    if (!conn)
        return;
    uint32_t w[8];
    const int words = f->conv[port & 1].push(msg, n, w, 8);
    for (int i = 0; i < words;) {
        const int size = (w[i] >> 28) == 3 ? 2 : 1; // type 3 (SysEx) packets are two words, types 1 and 2 one
        if (i + size > words)
            break;
        const auto r = size == 2 ? conn.SendSingleMessageWords(0, w[i], w[i + 1]) // 0: send at once
                                 : conn.SendSingleMessageWords(0, w[i]);
        if (midi2::MidiEndpointConnection::SendMessageSucceeded(r)) {
            if (f->sent++ == 0)
                hlog("first message sent to Windows");
        } else if (f->failed++ == 0) {
            hlog("a message was not sent (result 0x%x)", (unsigned)r);
        }
        i += size;
    }
}

// #65: the ports stay for the whole Windows session. Closing them is what goes wrong on a Windows without Microsoft's
// fix (microsoft/MIDI#1047): one port stayed listed, and Windows' MIDI service hung, so Ableton hung at its next start
// until MidiSrv.exe was ended (our Windows 11 26H2, build 26300, Microsoft's preview Tools, 2026-12-06). The first
// helper of a Windows session keeps the ports and serves this pipe; the helper of every later broker only hands its
// standard input over. A pipe name is machine-wide, so it carries the Windows session.
std::wstring port_pipe_name(const std::wstring &sfx)
{
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    return L"\\\\.\\pipe\\tirevive-midiports-" + std::to_wstring(session) + sfx;
}

// the pipes' access: this user and SYSTEM, nobody else (a pipe name is machine-wide; nullptr = the default, read access
// for everyone). A copy of pipe_security in src/broker/vtibroker.c, which is C and static there
SECURITY_ATTRIBUTES *pipe_security()
{
    static SECURITY_ATTRIBUTES sa;
    union {
        TOKEN_USER u;
        char b[256];
    } tu;
    HANDLE tok;
    DWORD n;
    wchar_t *sid = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok))
        return nullptr;
    const BOOL ok = GetTokenInformation(tok, TokenUser, &tu, sizeof tu, &n) && ConvertSidToStringSidW(tu.u.User.Sid, &sid);
    CloseHandle(tok);
    if (!ok)
        return nullptr;
    const std::wstring sddl = L"D:P(A;;GA;;;SY)(A;;GA;;;" + std::wstring(sid) + L")";
    LocalFree(sid);
    sa.nLength = sizeof sa;
    return ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sa.lpSecurityDescriptor,
                                                                nullptr)
               ? &sa
               : nullptr;
}

// a pipe we opened is served by a process of our own Windows session: another session's user could have made it first
bool own_session_server(HANDLE pipe)
{
    ULONG pid = 0;
    DWORD theirs = 0, ours = 0;
    return GetNamedPipeServerProcessId(pipe, &pid) && ProcessIdToSessionId(pid, &theirs) &&
           ProcessIdToSessionId(GetCurrentProcessId(), &ours) && theirs == ours;
}

// the way back through a relay: the owner's "-out" pipe to our standard output (the broker's reader), until either ends
DWORD WINAPI relay_back(void *arg)
{
    HANDLE from = static_cast<HANDLE>(arg), to = GetStdHandle(STD_OUTPUT_HANDLE);
    uint8_t buf[4096];
    DWORD n = 0, w = 0;
    while (ReadFile(from, buf, sizeof buf, &n, nullptr) && n > 0)
        if (!WriteFile(to, buf, n, &w, nullptr))
            break;
    return 0;
}

// a later broker's helper: its standard input to the owner of the ports, and the owner's "-out" pipe back (#65),
// until the broker closes it. No log of its own: the file belongs to the owner, which logs every broker that comes
// and goes.
int relay(const std::wstring &pipe)
{
    HANDLE p = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 100 && p == INVALID_HANDLE_VALUE; i++) { // up to 10 s: the owner may still let the last go
        p = CreateFileW(pipe.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (p == INVALID_HANDLE_VALUE)
            Sleep(100);
    }
    if (p == INVALID_HANDLE_VALUE)
        return 6;
    if (!own_session_server(p)) {
        CloseHandle(p);
        return 6;
    }
    // right after the in pipe, as the owner expects. An owner from before #65 (it lives until sign-out) has no "-out"
    // pipe: after 2 s without, the ports work one way as before
    HANDLE back = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 20 && back == INVALID_HANDLE_VALUE; i++) {
        back = CreateFileW((pipe + L"-out").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (back == INVALID_HANDLE_VALUE)
            Sleep(100);
    }
    if (back != INVALID_HANDLE_VALUE && !own_session_server(back)) {
        CloseHandle(back);
        back = INVALID_HANDLE_VALUE;
    }
    if (back != INVALID_HANDLE_VALUE) {
        HANDLE t = CreateThread(nullptr, 0, relay_back, back, 0, nullptr);
        if (t)
            CloseHandle(t);
    }
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    uint8_t buf[4096];
    DWORD n = 0, w = 0;
    while (ReadFile(in, buf, sizeof buf, &n, nullptr) && n > 0)
        if (!WriteFile(p, buf, n, &w, nullptr))
            break;
    CloseHandle(p); // the owner sees the broker leave and lets the "-out" pipe go, which ends relay_back
    return 0;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    int &slot = g_slot;
    // "-signin": started at sign-in (Control Center option, #65), not by a broker: the ports without one, and the
    // first program message starts the broker (start_broker)
    const bool signin = argc == 2 && !wcscmp(argv[1], L"-signin");
    if (signin && option_on("ctrl-cc"))
        start_broker(); // #70: the panel as a controller needs a broker from sign-in on; it stays while the option is on
    if (signin && !option_on("midi-signin"))
        return 0; // the MSI runs us at every sign-in (native.wxs); the option is off: nothing more to do
    if (argc == 3 && !wcscmp(argv[1], L"-slot") && argv[2][0] && !argv[2][1]) {
        const char s[2] = {(char)argv[2][0], 0};
        const int p = vti_slot_parse(s);
        slot = p ? p : 1;
    }
    char sfx[4], synth_name[32], din_name[32];
    vti_slot_suffix(sfx, slot);
    vti_slot_port_name(synth_name, sizeof synth_name, "Synth", slot);
    vti_slot_port_name(din_name, sizeof din_name, "MIDI", slot);
    const auto wide = [](const char *a) { return std::wstring(a, a + strlen(a)); }; // ASCII names
    // the first helper of this Windows session owns the pipe (and then the ports); a pipe that is there already: relay
    const std::wstring pipe = port_pipe_name(wide(sfx));
    SECURITY_ATTRIBUTES *const sec = pipe_security(); // once: both pipes share the descriptor
    HANDLE server = CreateNamedPipeW(pipe.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                     PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0,
                                     64 * 1024, 0, sec);
    const DWORD pipe_error = server == INVALID_HANDLE_VALUE ? GetLastError() : 0;
    // with one instance allowed, an existing owner answers PIPE_BUSY (231, win11 VM 2026-12-06: both later helpers
    // became owners, made second devices and the ports vanished), not the documented ACCESS_DENIED of
    // FILE_FLAG_FIRST_PIPE_INSTANCE; both mean the ports are there
    if (pipe_error == ERROR_ACCESS_DENIED || pipe_error == ERROR_PIPE_BUSY)
        return signin ? 0 : relay(pipe); // at sign-in: the ports are there already
    if (signin && server == INVALID_HANDLE_VALUE)
        return 6; // without the pipe no broker could reach the ports
    // the way back for later brokers (#65): their relay opens it right after the in pipe
    HANDLE out_server = server == INVALID_HANDLE_VALUE
                            ? INVALID_HANDLE_VALUE
                            : CreateNamedPipeW((pipe + L"-out").c_str(),
                                               PIPE_ACCESS_OUTBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE |
                                                   FILE_FLAG_OVERLAPPED, // for the connect timeout below
                                               PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 64 * 1024, 0,
                                               0, sec);
    wchar_t tmp[MAX_PATH];
    if (GetTempPathW(MAX_PATH, tmp))
        g_log = _wfopen((std::wstring(tmp) + L"tirevive-midiports" + wide(sfx) + L".log").c_str(), L"w");
    hlog("tirevive-midiports starting (Windows build %lu)", windows_build());
    try {
        winrt::init_apartment();
        const std::string why = unsupported();
        if (!why.empty()) {
            hlog("no MIDI ports: %s", why.c_str());
            return 3;
        }
        auto session = midi2::MidiSession::Create(L"TI Revive MIDI ports");
        if (!session) {
            hlog("no MIDI ports: no MIDI session");
            return 4;
        }
        Feed feed;
        MidiVirtualDevice synth{nullptr}, din{nullptr};
        // Virus 1 keeps the IDs programs remember; Virus N gets "-N"
        vti_portwait_init(&g_back.wait);
        set_back(signin ? INVALID_HANDLE_VALUE : GetStdHandle(STD_OUTPUT_HANDLE)); // the broker that started us reads it
        feed.conn[1] =
            open_port(session, wide(synth_name).c_str(), (L"TIRevive-VirusTI-Synth" + wide(sfx)).c_str(), synth, 1);
        feed.conn[0] = open_port(session, wide(din_name).c_str(), (L"TIRevive-VirusTI-MIDI" + wide(sfx)).c_str(), din, 0);
        if (!feed.conn[0] && !feed.conn[1])
            return 4;
        hlog("MIDI ports there (in and out%s):%s%s%s%s%s%s",
             out_server == INVALID_HANDLE_VALUE ? "; out only for this broker: no \"-out\" pipe" : "",
             feed.conn[1] ? " \"" : "", feed.conn[1] ? synth_name : "", feed.conn[1] ? "\"" : "",
             feed.conn[0] ? " \"" : "", feed.conn[0] ? din_name : "", feed.conn[0] ? "\"" : "");
        HANDLE in = signin ? INVALID_HANDLE_VALUE : GetStdHandle(STD_INPUT_HANDLE); // the broker that started us,
        if (signin)                                                                 // then the pipe's ones
            hlog("started at sign-in: the ports wait for a program (no broker yet)");
        const HANDLE connect_ev = CreateEventW(nullptr, TRUE, FALSE, nullptr); // the "-out" connect's (manual reset)
        for (;;) {
            vti_midifeed_reader reader; // each broker is a new stream: no half frame, running status or SysEx left
            vti_midifeed_init(&reader);
            feed.conv[0] = feed.conv[1] = vti::UmpConv(0);
            feed.sent = feed.failed = 0;
            uint8_t buf[4096];
            DWORD n = 0;
            while (in != INVALID_HANDLE_VALUE && ReadFile(in, buf, sizeof buf, &n, nullptr) && n > 0) // until the
                vti_midifeed_read(&reader, buf, (int)n, on_frame, &feed); // broker closes the pipe
            if (server == INVALID_HANDLE_VALUE) { // no pipe: as before 0.8.46, the ports go with the broker
                hlog("the broker closed the pipe: %u messages sent, %u failed; closing the ports (no pipe: %lu)",
                     feed.sent, feed.failed, pipe_error);
                break;
            }
            if (in != INVALID_HANDLE_VALUE)
                hlog("the broker left: %u messages sent, %u failed, %u from programs; the ports stay until Windows "
                     "signs out (#65)", feed.sent, feed.failed, g_back.in);
            const bool had_out = g_back.h == out_server && out_server != INVALID_HANDLE_VALUE;
            set_back(INVALID_HANDLE_VALUE); // until the next broker: what programs send goes nowhere
            if (had_out)
                DisconnectNamedPipe(out_server); // ends that broker relay's way back
            if (in == server)
                DisconnectNamedPipe(server);
            while (!ConnectNamedPipe(server, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
                if (GetLastError() == ERROR_NO_DATA) // one came and went before we listened: free the instance
                    DisconnectNamedPipe(server);
                else
                    Sleep(1000); // not expected; never a reason to close the ports
            }
            in = server;
            // its relay opens "-out" right after the in pipe (relay(), up to 2 s). One that never does (a relay from
            // before #65, one that died or refused us in its session check) must not hold us here: after 3 s the
            // broker gets the ports one way, and we go on reading the in pipe
            if (out_server != INVALID_HANDLE_VALUE) {
                OVERLAPPED ov{};
                ov.hEvent = connect_ev;
                const BOOL ok = ConnectNamedPipe(out_server, &ov);
                const DWORD err = ok ? 0 : GetLastError();
                bool connected = ok || err == ERROR_PIPE_CONNECTED;
                if (err == ERROR_IO_PENDING) {
                    if (WaitForSingleObject(connect_ev, 3000) != WAIT_OBJECT_0)
                        CancelIo(out_server);
                    DWORD unused = 0;
                    connected = GetOverlappedResult(out_server, &ov, &unused, TRUE) != FALSE; // also waits the cancel
                }
                if (connected)
                    set_back(out_server);
                else
                    DisconnectNamedPipe(out_server); // listening again, clean, for the next broker
            }
            hlog("a broker is there again%s", g_back.h == out_server ? " (both ways)" : " (to programs only)");
        }
        for (auto &c : feed.conn)
            if (c)
                session.DisconnectEndpointConnection(c.ConnectionId());
        session.Close();
    } catch (const winrt::hresult_error &e) {
        hlog("no MIDI ports: Windows MIDI Services error 0x%08x: %ls", (unsigned)e.code(), e.message().c_str());
        return 5;
    }
    return 0;
}
