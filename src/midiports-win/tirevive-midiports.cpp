// tirevive-midiports.exe - Windows: the Virus as two MIDI inputs for every MIDI program, "TI Revive Synth" (its keys,
// cable 1) and "TI Revive MIDI" (its DIN MIDI In, cable 0), as the Access driver had them and as TI Revive offers on
// macOS and Linux (src/broker/vtikeyport.h). Windows MIDI Services (Windows 11 25H2 and later) lets an app create a
// virtual MIDI device without a driver; this helper does that and sends what the broker writes to its standard input
// (src/broker/midifeed.h), as UMP (umpconv.h). Read-only (user 2026-11-15): both function blocks are outputs of the
// device, so no program can send anything to the Virus through them (rule 2). Since 0.8.46 the ports stay until
// Windows signs out (#65, see port_pipe_name): later brokers' helpers hand their stream over. Windows' own copy of the API, never one shipped by us (user 2026-11-15); Microsoft's
// preview copy only with the option midi-preview (#65, user 2026-12-05). Without an API, on an older Windows or in
// legacy MIDI mode, it logs why and exits; the installer puts it only on 25H2 or later outside legacy MIDI mode.
// Built with MSVC and C++/WinRT (native/CMakeLists.txt, target tirevive-midiports).
// Follows Microsoft's samples simple-app-to-app-midi and detect-midi-services (microsoft/MIDI, read 2026-11-15).
#include <windows.h>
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

// The option "midi-preview" (Control Center Options, #65, user 2026-12-05) in the plug-in's settings file
// (native/src/cc/settings.h, %LOCALAPPDATA%\virus-ti-native\settings); VTI_MIDI2_ALLOW_SDK=1 (the VM test of
// 2026-11-15) counts the same
bool preview_allowed()
{
    const char *env = getenv("VTI_MIDI2_ALLOW_SDK");
    if (env && !strcmp(env, "1"))
        return true;
    const wchar_t *base = _wgetenv(L"LOCALAPPDATA");
    FILE *f = base ? _wfopen((std::wstring(base) + L"\\virus-ti-native\\settings").c_str(), L"rb") : nullptr;
    if (!f)
        return false;
    char text[16384]; // shortcut: a settings file over 16 KB is read only in part; it holds a few short lines
    const size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    return vti_settings_flag_on(text, "midi-preview") != 0;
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
    MidiVirtualDeviceCreationConfig config(info.Name(), L"Access Virus TI through TI Revive (read-only)", L"TI Revive",
                                           info);
    MidiFunctionBlock b;
    b.Number(0);
    b.IsActive(true);
    b.Name(name);
    b.FirstGroup(midi2::MidiGroup(static_cast<uint8_t>(0)));
    b.GroupCount(1);
    b.Direction(MidiFunctionBlockDirection::BlockOutput); // the device sends, programs receive: read-only
    b.RepresentsMidi10Connection(MidiFunctionBlockRepresentsMidi10Connection::YesBandwidthUnrestricted);
    config.FunctionBlocks().Append(b);
    return config;
}

// Creates the device and opens its connection. Right after EnsureServiceAvailable() started the service, creation
// failed twice on the VM (null after about 10 s) and worked with the service already running: so a few tries.
midi2::MidiEndpointConnection open_port(midi2::MidiSession const &session, const wchar_t *name, const wchar_t *instance,
                                        MidiVirtualDevice &device)
{
    for (int attempt = 1; attempt <= 10; attempt++) {
        device = MidiVirtualDeviceManager::CreateVirtualDevice(port_config(name, instance));
        if (device) {
            auto conn = session.CreateEndpointConnection(device.DeviceEndpointDeviceId());
            if (conn && conn.AddMessageProcessingPlugin(device) == midi2::MidiMessageProcessingPluginAddResult::Succeeded) {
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

// a later broker's helper: its standard input to the owner of the ports, until the broker closes it. No log of its
// own: the file belongs to the owner, which logs every broker that comes and goes.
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
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    uint8_t buf[4096];
    DWORD n = 0, w = 0;
    while (ReadFile(in, buf, sizeof buf, &n, nullptr) && n > 0)
        if (!WriteFile(p, buf, n, &w, nullptr))
            break;
    CloseHandle(p);
    return 0;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    int slot = 1; // the broker passes "-slot N" for Virus N > 1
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
    HANDLE server = CreateNamedPipeW(pipe.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                     PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0,
                                     64 * 1024, 0, nullptr);
    const DWORD pipe_error = server == INVALID_HANDLE_VALUE ? GetLastError() : 0;
    // with one instance allowed, an existing owner answers PIPE_BUSY (231, win11 VM 2026-12-06: both later helpers
    // became owners, made second devices and the ports vanished), not the documented ACCESS_DENIED of
    // FILE_FLAG_FIRST_PIPE_INSTANCE; both mean the ports are there
    if (pipe_error == ERROR_ACCESS_DENIED || pipe_error == ERROR_PIPE_BUSY)
        return relay(pipe);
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
        feed.conn[1] = open_port(session, wide(synth_name).c_str(), (L"TIRevive-VirusTI-Synth" + wide(sfx)).c_str(), synth);
        feed.conn[0] = open_port(session, wide(din_name).c_str(), (L"TIRevive-VirusTI-MIDI" + wide(sfx)).c_str(), din);
        if (!feed.conn[0] && !feed.conn[1])
            return 4;
        hlog("MIDI ports there (read-only):%s%s%s%s%s%s", feed.conn[1] ? " \"" : "", feed.conn[1] ? synth_name : "",
             feed.conn[1] ? "\"" : "", feed.conn[0] ? " \"" : "", feed.conn[0] ? din_name : "", feed.conn[0] ? "\"" : "");
        HANDLE in = GetStdHandle(STD_INPUT_HANDLE); // the broker that started this helper, then the pipe's ones
        for (;;) {
            vti_midifeed_reader reader; // each broker is a new stream: no half frame, running status or SysEx left
            vti_midifeed_init(&reader);
            feed.conv[0] = feed.conv[1] = vti::UmpConv(0);
            feed.sent = feed.failed = 0;
            uint8_t buf[4096];
            DWORD n = 0;
            while (ReadFile(in, buf, sizeof buf, &n, nullptr) && n > 0) // ends when the broker closes the pipe
                vti_midifeed_read(&reader, buf, (int)n, on_frame, &feed);
            if (server == INVALID_HANDLE_VALUE) { // no pipe: as before 0.8.46, the ports go with the broker
                hlog("the broker closed the pipe: %u messages sent, %u failed; closing the ports (no pipe: %lu)",
                     feed.sent, feed.failed, pipe_error);
                break;
            }
            hlog("the broker left: %u messages sent, %u failed; the ports stay until Windows signs out (#65)",
                 feed.sent, feed.failed);
            if (in == server)
                DisconnectNamedPipe(server);
            while (!ConnectNamedPipe(server, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
                if (GetLastError() == ERROR_NO_DATA) // one came and went before we listened: free the instance
                    DisconnectNamedPipe(server);
                else
                    Sleep(1000); // not expected; never a reason to close the ports
            }
            in = server;
            hlog("a broker is there again");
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
