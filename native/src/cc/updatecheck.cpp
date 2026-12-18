// updatecheck.cpp - see updatecheck.h
#include "updatecheck.h"
#include "diag.h"
#include "model/utf8.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // std::min below, not the windows.h macro
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace vti::cc {

namespace {
const char *kApiUrl = "https://api.github.com/repos/derpsn/ti-revive/releases/latest";
// "update-check-rc" (#71): the newest releases, pre-releases included (/releases/latest leaves them out)
const char *kApiListUrl = "https://api.github.com/repos/derpsn/ti-revive/releases?per_page=10";

// "x.y.z" or "x.y.z-rcN": the three numbers and the rc number (0 = final). False for anything else.
bool parse_version(const std::string &v, long n[3], long &rc)
{
    size_t i = 0;
    for (int k = 0; k < 3; k++) {
        if (i >= v.size() || v[i] < '0' || v[i] > '9')
            return false;
        long x = 0;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9' && x < 100000)
            x = x * 10 + (v[i++] - '0');
        n[k] = x;
        if (k < 2) {
            if (i >= v.size() || v[i] != '.')
                return false;
            i++;
        }
    }
    rc = 0;
    if (i == v.size())
        return true;
    if (v.compare(i, 3, "-rc") != 0 || i + 3 >= v.size())
        return false;
    for (i += 3; i < v.size(); i++) {
        if (v[i] < '0' || v[i] > '9' || rc > 100000)
            return false;
        rc = rc * 10 + (v[i] - '0');
    }
    return rc > 0;
}

bool valid_version(const std::string &v) // a final or an rc ("update-check-rc", #71)
{
    long n[3], rc;
    return parse_version(v, n, rc);
}

// the value of "key": "..." (a string) or "key": true/false in a flat JSON object; no full parser needed for the
// three fields we read, and nothing from the answer is ever run or shown unchecked
bool json_field(const std::string &json, const char *key, std::string &value)
{
    const std::string k = std::string("\"") + key + "\"";
    size_t p = json.find(k);
    if (p == std::string::npos)
        return false;
    p = json.find_first_not_of(" \t\r\n", p + k.size());
    if (p == std::string::npos || json[p] != ':')
        return false;
    p = json.find_first_not_of(" \t\r\n", p + 1);
    if (p == std::string::npos)
        return false;
    if (json[p] == '"') {
        const size_t e = json.find('"', p + 1);
        if (e == std::string::npos)
            return false;
        value = json.substr(p + 1, e - p - 1);
        return true;
    }
    const size_t e = json.find_first_of(",} \t\r\n", p);
    value = json.substr(p, e == std::string::npos ? std::string::npos : e - p);
    return true;
}

// a string field with its escapes decoded (the release text has quotes, line breaks and \uXXXX in it)
bool json_string(const std::string &json, const char *key, std::string &out)
{
    const std::string k = std::string("\"") + key + "\"";
    size_t p = json.find(k);
    if (p == std::string::npos)
        return false;
    p = json.find_first_not_of(" \t\r\n", p + k.size());
    if (p == std::string::npos || json[p] != ':')
        return false;
    p = json.find_first_not_of(" \t\r\n", p + 1);
    if (p == std::string::npos || json[p] != '"')
        return false;
    out.clear();
    auto put = [&out](unsigned long c) { // UTF-8
        if (c < 0x80) {
            out += (char)c;
        } else if (c < 0x800) {
            out += (char)(0xC0 | (c >> 6)), out += (char)(0x80 | (c & 63));
        } else if (c < 0x10000) {
            out += (char)(0xE0 | (c >> 12)), out += (char)(0x80 | ((c >> 6) & 63)), out += (char)(0x80 | (c & 63));
        } else {
            out += (char)(0xF0 | (c >> 18)), out += (char)(0x80 | ((c >> 12) & 63));
            out += (char)(0x80 | ((c >> 6) & 63)), out += (char)(0x80 | (c & 63));
        }
    };
    auto hex4 = [&json](size_t at, unsigned long &c) {
        if (at + 4 > json.size())
            return false;
        c = 0;
        for (size_t i = at; i < at + 4; i++) {
            const char h = json[i];
            const int d = h >= '0' && h <= '9'   ? h - '0'
                          : h >= 'a' && h <= 'f' ? h - 'a' + 10
                          : h >= 'A' && h <= 'F' ? h - 'A' + 10
                                                 : -1;
            if (d < 0)
                return false;
            c = c * 16 + (unsigned long)d;
        }
        return true;
    };
    for (size_t i = p + 1; i < json.size(); i++) {
        const char c = json[i];
        if (c == '"')
            return true;
        if (c != '\\') {
            out += c;
            continue;
        }
        if (++i >= json.size())
            return false;
        switch (json[i]) {
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'b': case 'f': out += ' '; break;
        case 'u': {
            unsigned long u = 0, lo = 0;
            if (!hex4(i + 1, u))
                return false;
            i += 4;
            if (u >= 0xD800 && u < 0xDC00 && i + 6 < json.size() && json[i + 1] == '\\' && json[i + 2] == 'u' &&
                hex4(i + 3, lo) && lo >= 0xDC00 && lo < 0xE000) { // a surrogate pair
                u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                i += 6;
            } else if (u >= 0xD800 && u < 0xE000) {
                u = '?';
            }
            put(u);
            break;
        }
        default: out += json[i]; // \" \\ \/
        }
    }
    return false; // no closing quote
}

// the objects of a JSON array (GitHub's releases list), or the text itself when it is no array
std::vector<std::string> json_objects(const std::string &json)
{
    const size_t start = json.find_first_not_of(" \t\r\n");
    if (start == std::string::npos || json[start] != '[')
        return {json};
    std::vector<std::string> objs;
    int depth = 0;
    bool str = false;
    size_t from = 0;
    for (size_t i = start + 1; i < json.size(); i++) {
        const char c = json[i];
        if (str) {
            if (c == '\\')
                i++;
            else if (c == '"')
                str = false;
        } else if (c == '"') {
            str = true;
        } else if (c == '{' || c == '[') {
            if (depth++ == 0)
                from = i;
        } else if (c == '}' || c == ']') {
            if (depth == 0)
                break; // the array's end
            if (--depth == 0)
                objs.push_back(json.substr(from, i - from + 1));
        }
    }
    return objs;
}

std::string url_encode(const std::string &s)
{
    static const char *hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
            c == '.' || c == '~') {
            o += (char)c;
        } else {
            o += '%';
            o += hex[c >> 4];
            o += hex[c & 15];
        }
    }
    return o;
}
} // namespace

bool latest_from_release_json(const std::string &json, std::string &version)
{
    std::string newin;
    return pick_release(json, false, version, newin);
}

bool pick_release(const std::string &json, bool test_builds, std::string &version, std::string &newin)
{
    std::string best, best_body;
    for (const std::string &o : json_objects(json)) {
        std::string tag, flag, body;
        if (!json_field(o, "tag_name", tag) || tag.size() < 2 || tag[0] != 'v')
            continue;
        if (json_field(o, "draft", flag) && flag == "true")
            continue;
        if (!test_builds && json_field(o, "prerelease", flag) && flag == "true")
            continue;
        const std::string v = tag.substr(1);
        long n[3], rc;
        if (!parse_version(v, n, rc) || (!test_builds && rc != 0))
            continue;
        if (best.empty() || version_newer(v, best)) {
            best = v;
            best_body = json_string(o, "body", body) ? body : std::string();
        }
    }
    if (best.empty())
        return false;
    version = best;
    newin = new_in_text(best_body);
    return true;
}

std::string new_in_text(const std::string &body)
{
    std::string b;
    for (char c : body)
        if (c != '\r')
            b += c;
    const size_t p = b.find("**New in ");
    if (p == std::string::npos)
        return "";
    const size_t e = b.find("\n\n", p);
    std::string t;
    for (size_t i = p; i < (e == std::string::npos ? b.size() : e); i++) {
        if (b.compare(i, 2, "**") == 0) { // markdown bold: plain text only
            i++;
            continue;
        }
        const char c = (unsigned char)b[i] < 0x20 ? ' ' : b[i];
        if (c != ' ' || (!t.empty() && t.back() != ' '))
            t += c;
    }
    while (!t.empty() && t.back() == ' ')
        t.pop_back();
    const size_t kMax = 400;
    if (t.size() <= kMax)
        return t;
    for (size_t i = kMax - 1; i > kMax / 2; i--) // after the last whole sentence that fits
        if ((t[i] == '.' || t[i] == '!' || t[i] == '?') && t[i + 1] == ' ')
            return t.substr(0, i + 1);
    const size_t sp = t.rfind(' ', kMax);
    return t.substr(0, sp == std::string::npos ? kMax : sp) + "..."; // a space never splits a UTF-8 character
}

std::string release_page_url(const std::string &version)
{
    long n[3], rc;
    if (parse_version(version, n, rc) && rc != 0)
        return "https://github.com/derpsn/ti-revive/releases/tag/v" + version;
    return kReleasesUrl;
}

bool version_newer(const std::string &a, const std::string &b)
{
    long na[3], nb[3], ra, rb;
    if (!parse_version(a, na, ra))
        return false;
    if (!parse_version(b, nb, rb))
        return true;
    for (int k = 0; k < 3; k++)
        if (na[k] != nb[k])
            return na[k] > nb[k];
    if (ra == rb)
        return false;
    return ra == 0 || (rb != 0 && ra > rb); // the final after its rcs
}

std::string format_update_state(const UpdateState &s)
{
    std::ostringstream o;
    o << "checked " << s.checked << "\n";
    if (!s.latest.empty())
        o << "latest " << s.latest << "\n";
    if (!s.seen.empty())
        o << "seen " << s.seen << "\n";
    if (!s.newin.empty())
        o << "newin " << s.newin << "\n";
    return o.str();
}

bool parse_update_state(const std::string &text, UpdateState &s)
{
    s = UpdateState();
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t sp = line.find(' ');
        if (sp == std::string::npos)
            continue;
        const std::string key = line.substr(0, sp), val = line.substr(sp + 1);
        if (key == "checked") {
            char *end = nullptr;
            const long long t = strtoll(val.c_str(), &end, 10);
            if (end && *end == 0 && t >= 0)
                s.checked = t;
        } else if (key == "latest" && valid_version(val)) {
            s.latest = val;
        } else if (key == "seen" && valid_version(val)) {
            s.seen = val;
        } else if (key == "newin" && val.size() <= 1000) {
            s.newin.clear();
            for (char c : val) // one line of plain text: the file is ours, but check anyway
                s.newin += (unsigned char)c < 0x20 ? ' ' : c;
        }
    }
    return true;
}

bool check_due(long long now, const UpdateState &s)
{
    return s.checked <= 0 || now < s.checked || now - s.checked >= 86400;
}

std::string update_available(const std::string &current, const UpdateState &s)
{
    return !s.latest.empty() && version_newer(s.latest, current) ? s.latest : std::string();
}

bool show_update_note(const std::string &current, const UpdateState &s)
{
    const std::string v = update_available(current, s);
    return !v.empty() && v != s.seen;
}

std::string bug_report_url(const std::string &version, const std::string &os)
{
    return "https://github.com/derpsn/ti-revive/issues/new?template=bug_report.yml&versions=" +
           url_encode("TI Revive " + version + ", " + os);
}

const char *os_family()
{
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

std::string update_state_path() { return plugin_file("update.txt"); }

UpdateState read_update_state()
{
    UpdateState s;
    std::vector<uint8_t> d;
    if (u8read(update_state_path(), d, 4095))
        parse_update_state(std::string(d.begin(), d.end()), s);
    return s;
}

bool write_update_state(const UpdateState &s)
{
    if (plugin_dir().empty())
        return false;
    std::error_code ec;
    std::filesystem::create_directories(u8path(plugin_dir()), ec);
    const std::string text = format_update_state(s);
    return u8write_atomic(update_state_path(), std::vector<uint8_t>(text.begin(), text.end())); // the plug-in may read it meanwhile
}

namespace {
// Runs a program (no shell) and returns its standard output, at most `cap` bytes. `ok` = it ran and exited with 0.
#ifdef _WIN32
bool run_capture(const std::wstring &exe, std::wstring cmdline, std::string &out, size_t cap)
{
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0))
        return false;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessW(exe.c_str(), &cmdline[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                        nullptr, &si, &pi);
    CloseHandle(wr);
    if (!started) {
        CloseHandle(rd);
        return false;
    }
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(rd, buf, sizeof buf, &n, nullptr) && n > 0)
        if (out.size() < cap)
            out.append(buf, std::min<size_t>(n, cap - out.size()));
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, 30000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0;
}
#else
bool run_capture(const std::vector<std::string> &args, std::string &out, size_t cap, bool &missing)
{
    int fd[2];
    if (pipe(fd) != 0)
        return false;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fd[1], 1);
    posix_spawn_file_actions_addclose(&fa, fd[0]);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    std::vector<char *> argv;
    for (auto &a : args)
        argv.push_back(const_cast<char *>(a.c_str()));
    argv.push_back(nullptr);
    pid_t pid = 0;
    const int e = posix_spawnp(&pid, argv[0], &fa, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    close(fd[1]);
    if (e != 0) {
        close(fd[0]);
        missing = e == ENOENT;
        return false;
    }
    char buf[4096];
    ssize_t n;
    while ((n = read(fd[0], buf, sizeof buf)) > 0 || (n < 0 && errno == EINTR))
        if (n > 0 && out.size() < cap)
            out.append(buf, std::min<size_t>((size_t)n, cap - out.size()));
    close(fd[0]);
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {
    }
    if (WIFEXITED(st) && WEXITSTATUS(st) == 127) // posix_spawnp on glibc reports a missing program this way
        missing = true;
    return WIFEXITED(st) && WEXITSTATUS(st) == 0;
}
#endif
} // namespace

bool run_update_check(UpdateState &s, std::string &error)
{
    return run_update_check(s, error, plugin_option("update-check-rc"));
}

bool run_update_check(UpdateState &s, std::string &error, bool test_builds)
{
    std::string json;
    const size_t cap = 1024 * 1024; // one release is a few KB, the list of 10 some 100 KB; never more into memory
    const char *url = test_builds ? kApiListUrl : kApiUrl;
    bool ok = false;
#ifdef _WIN32
    // curl.exe is part of Windows 10 1803 and later and of Windows 11
    wchar_t sys[MAX_PATH];
    const UINT n = GetSystemDirectoryW(sys, MAX_PATH);
    const std::wstring curl = std::wstring(sys, n) + L"\\curl.exe";
    ok = n > 0 && run_capture(curl, L"curl.exe -fsSL --max-time 20 -H \"Accept: application/vnd.github+json\" " +
                                        widen(url), json, cap);
    if (!ok)
        error = GetFileAttributesW(curl.c_str()) == INVALID_FILE_ATTRIBUTES ? "curl.exe not found" : "no answer";
#else
    bool missing = false;
    ok = run_capture({"curl", "-fsSL", "--max-time", "20", "-H", "Accept: application/vnd.github+json", url}, json,
                     cap, missing);
#ifndef __APPLE__ // macOS always has curl; some Linux desktops have only wget
    if (!ok && missing) {
        json.clear();
        missing = false;
        ok = run_capture({"wget", "-q", "-T", "20", "-t", "1", "-O", "-", "--header=Accept: application/vnd.github+json", url},
                         json, cap, missing);
        if (!ok && missing)
            error = "neither curl nor wget found";
    }
#endif
    if (!ok && error.empty())
        error = "no answer";
#endif
    if (!ok)
        return false;
    std::string v, newin;
    if (!pick_release(json, test_builds, v, newin)) {
        error = "an answer without a release";
        return false;
    }
    s.checked = (long long)time(nullptr);
    s.latest = v;
    s.newin = newin;
    return true;
}

bool store_update_result(const UpdateState &answer)
{
    UpdateState s = read_update_state();
    s.checked = answer.checked, s.latest = answer.latest, s.newin = answer.newin;
    return write_update_state(s);
}

bool clear_test_build_offer()
{
    UpdateState s = read_update_state();
    long n[3], rc = 0;
    if (!parse_version(s.latest, n, rc) || rc == 0)
        return true; // a final release (or none) stays offered
    s.latest.clear(), s.newin.clear();
    return write_update_state(s);
}

namespace {
std::atomic<bool> g_check_running{false}; // one check at a time

// The check's thread is detached: the program does not wait for curl when it ends. What it does besides curl (options,
// files) runs under this mutex, and not any more once exit() has begun, where the statics it uses are destroyed
std::mutex &exit_mutex()
{
    static std::mutex &m = *new std::mutex; // never destroyed: the thread may outlive every static
    return m;
}
bool g_exiting = false; // exit_mutex()

template <class F> bool unless_exiting(F f)
{
    std::lock_guard<std::mutex> l(exit_mutex());
    if (!g_exiting)
        f();
    return !g_exiting;
}
} // namespace

bool update_check_running() { return g_check_running; }

bool start_update_check_if_due(bool now)
{
    // one check at a time: switching the option on during the start's check does not start a second one
    if (!plugin_option("update-check") || (!now && !check_due((long long)time(nullptr), read_update_state())))
        return false;
    if (g_check_running.exchange(true))
        return false;
    static const int at_exit = std::atexit([] { // here: plugin_options' list exists, so it is destroyed after this ran
        std::lock_guard<std::mutex> l(exit_mutex());
        g_exiting = true;
    });
    (void)at_exit;
    try {
        std::thread([] {
            // "Include test builds" switched during the check: a second start is refused while this one runs, so this
            // thread asks again with the option as it is now (once: a second switch has its own start then)
            for (int run = 0; run < 2; run++) {
                bool rc = false, again = false;
                UpdateState s;
                std::string err;
                if (!unless_exiting([&] { rc = plugin_option("update-check-rc"); }))
                    return;
                const bool ok = run_update_check(s, err, rc);
                if (!unless_exiting([&] {
                        if (ok)
                            store_update_result(s);
                        const bool on = plugin_option("update-check-rc");
                        again = on != rc;
                        if (!on) // switched off during the check: its test build is not offered
                            clear_test_build_offer();
                    }))
                    return;
                if (!again)
                    break;
            }
            // no answer (offline, no curl): nothing written, so the next start of the Control Center tries again
            g_check_running = false;
        }).detach();
        return true;
    } catch (const std::system_error &) { // no thread: no check this time
        g_check_running = false;
        return false;
    }
}

} // namespace vti::cc
