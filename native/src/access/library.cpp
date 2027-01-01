// library.cpp - see library.h.
#include "library.h"
#include "model/bankdrop.h"
#include "model/patchhistory.h"
#include "model/remotedevice.h"
#include "model/utf8.h"
#include "cc/settings.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // std::min/max, not the windows.h macros
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace vti {

namespace fs = std::filesystem;

namespace {
// the extension in lower case (ASCII letters only: tolower on a UTF-8 byte would be undefined)
std::string lower_ext(const fs::path &p)
{
    return ascii_lower(u8str(p.extension()));
}

// FNV-1a, 64 bit: tells one content of a library file from another (PatchLibrary::print)
uint64_t content_print(const std::vector<uint8_t> &d)
{
    uint64_t h = 14695981039346656037ull;
    for (uint8_t b : d)
        h = (h ^ b) * 1099511628211ull;
    return h;
}
} // namespace

std::string skip_summary(const PatchLibrary &lib)
{
    std::string s;
    for (auto &[why, n] : lib.skip_why)
        s += (s.empty() ? "" : ", ") + std::to_string(n) + " x " + why;
    return s;
}

bool load_library_file(const std::string &path, PatchLibrary &lib, const std::vector<uint8_t> &page_b)
{
    std::vector<uint8_t> d;
    if (!u8read(path, d, (size_t)64 << 20)) // a bank is ~70 KB; a .syx of 128 x 524 bytes far less than the cap
        return false;
    lib.path = path;
    lib.print = content_print(d);
    lib.dumps.clear();
    lib.skipped = lib.other = 0;
    lib.skip_why.clear();
    auto skip = [&](const std::string &why) { // the reason goes into the log line (#36: a .syx we did not have)
        lib.skipped++;
        lib.skip_why[why]++;
    };
    std::vector<std::vector<uint8_t>> found; // in file order
    int singles = 0; // complete single dumps, kept or skipped
    // SysEx single dumps anywhere in the file (SMF sysex events or raw .syx): 00 20 33 01 <dev> 10 ... F7
    for (size_t i = 0; i + 8 < d.size(); i++) {
        if (!(d[i] == 0x00 && d[i + 1] == 0x20 && d[i + 2] == 0x33 && d[i + 3] == 0x01 && d[i + 5] == 0x10))
            continue;
        // ends at the first status byte: a dump cut off before its F7 does not run into the next one
        auto end = std::find_if(d.begin() + i, d.end(), [](uint8_t b) { return b & 0x80; });
        if (end == d.end()) { // the file ends inside the dump
            skip("cut off");
            break;
        }
        if (*end != 0xF7) { // a status byte inside (damaged or foreign file): never on the wire
            skip("a byte above 0x7F");
            i = end - d.begin(); // the next dump's header may follow this byte (its F0)
            continue;
        }
        singles++;
        std::vector<uint8_t> m = {0xF0};
        m.insert(m.end(), d.begin() + i, end + 1);
        // other sizes are skipped like the original's decoder does (E356). A version we know no format for stays out
        // too: above 12 (the latest, formats.md), or 8 and up in a 267-byte dump (only a Virus C dump, below 8, gets
        // its pages C/D from the upgrade). The original would list it, but what such a dump does on the Virus is unknown
        const bool virus_c = m.size() == 267;
        const int version = virus_c || m.size() == 524 ? m[9] : -1;
        if (version < 0) {
            skip(std::to_string(m.size()) + " bytes");
        } else if (virus_c && page_b.size() != 256) {
            skip("Virus C without page B");
        } else if (version > 12 || (virus_c && version >= 8)) {
            skip("version " + std::to_string(version));
        } else if (!virus_c) {
            found.push_back(m);
        } else { // page A only -> upgrade like the original
            m.resize(524, 0);
            m[523] = 0xF7;
            m[5]   = 0x10;
            if (RemoteDevice::upgrade_single(m, page_b))
                found.push_back(m);
            else
                skip("version " + std::to_string(version));
        }
        i = end - d.begin();
    }
    // every SysEx ends with F7; counted after the file and track headers, whose lengths may hold that byte. One in a
    // foreign file's delta time counts too: at worst a .bak too many
    const size_t events = d.size() >= 22 && std::equal(d.begin(), d.begin() + 4, "MThd") ? 22 : 0;
    lib.other = std::max(0, (int)std::count(d.begin() + events, d.end(), 0xF7) - singles);
    // the original shows each patch at its program byte (byte 8), gaps stay empty (E298); when the bytes repeat
    // (other tools' exports, several banks in one file) the file order, as before
    std::vector<bool> used(128, false);
    bool by_program = found.size() <= 128;
    for (auto &m : found) {
        if (!by_program)
            break;
        if (used[m[8]])
            by_program = false;
        else
            used[m[8]] = true;
    }
    if (!by_program) {
        lib.dumps = std::move(found);
        return true;
    }
    for (auto &m : found) {
        if (m[8] >= lib.dumps.size())
            lib.dumps.resize(m[8] + 1);
        lib.dumps[m[8]] = std::move(m);
    }
    return true;
}

std::vector<PatchLibrary> load_libraries(const std::string &dir, const std::vector<uint8_t> &page_b)
{
    std::vector<PatchLibrary> out;
    std::error_code ec;
    const fs::path root = u8path(dir);
    // like the original: also the libraries in subfolders (e.g. "Virus TI2 Factory Backup/Rom/Virus TI2 Rom A").
    // increment(ec), not a range-for: its ++ throws on an unreadable entry. Names as UTF-8 (#35: path::string()
    // threw on Windows for a name outside the ANSI code page and crashed the host in initialize())
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
        const fs::directory_entry &e = *it;
        std::error_code fe;
        if (!e.is_regular_file(fe))
            continue;
        const std::string ext = lower_ext(e.path());
        if (ext != ".mid" && ext != ".midi" && ext != ".syx") // as importable_library
            continue;
        PatchLibrary lib;
        if (!load_library_file(u8str(e.path()), lib, page_b))
            continue;
        lib.name = u8generic(e.path().parent_path().lexically_relative(root) / e.path().stem());
        if (lib.name.rfind("./", 0) == 0)
            lib.name = lib.name.substr(2);
        out.push_back(std::move(lib));
    }
    std::sort(out.begin(), out.end(), [](const PatchLibrary &a, const PatchLibrary &b) { return a.name < b.name; });
    return out;
}

namespace {

// the same patches in the same slots (the slot layout is the user's); the bank/program bytes and the checksums may
// differ (save_library sets them)
bool same_patches(const PatchLibrary &a, const PatchLibrary &b)
{
    static const std::vector<uint8_t> gap;
    const size_t n = std::max(a.dumps.size(), b.dumps.size());
    for (size_t i = 0; i < n; i++) {
        const auto &x = i < a.dumps.size() ? a.dumps[i] : gap, &y = i < b.dumps.size() ? b.dumps[i] : gap;
        if (!PatchHistory::same(x, y))
            return false;
    }
    return true;
}
} // namespace

bool importable_library(const std::string &path)
{
    const fs::path p = u8path(path);
    const std::string ext = lower_ext(p);
    return !p.stem().empty() && (ext == ".mid" || ext == ".midi" || ext == ".syx");
}

// errors are short: the plug-in shows them on the LCD's second line (20 characters)
LibraryImport import_library(const std::string &src, const std::string &dir, const std::vector<uint8_t> &page_b)
{
    LibraryImport r;
    const fs::path from = u8path(src), folder = u8path(dir);
    if (dir.empty()) { // no documents folder known: a relative path would land in the host's working folder
        r.error = "No library folder";
        return r;
    }
    PatchLibrary lib;
    if (!importable_library(src) || !load_library_file(src, lib, page_b)) {
        r.error = "Cannot read file";
        return r;
    }
    r.skipped = lib.skipped;
    r.patches = (int)std::count_if(lib.dumps.begin(), lib.dumps.end(), [](const std::vector<uint8_t> &d) { return !d.empty(); });
    if (r.patches == 0) {
        r.error = "No Virus patches";
        return r;
    }
    std::error_code ec;
    // already in the folder (a drop from Personal Libraries itself): listed under its own name
    const fs::path base = fs::weakly_canonical(folder, ec), canon = fs::weakly_canonical(from, ec);
    const fs::path rel = canon.lexically_relative(base);
    if (!rel.empty() && *rel.begin() != "..") {
        r.existed = true;
        r.path = src;
        r.name = u8generic(rel.parent_path() / rel.stem());
        return r;
    }
    // a .syx becomes a .mid unless it holds more than one bank (save_library writes 128 positions)
    const bool as_mid = lower_ext(from) != ".syx" || lib.dumps.size() <= 128;
    const std::string ext = as_mid ? ".mid" : ".syx", stem = u8str(from.stem());
    for (int n = 1; n < 1000; n++) {
        const std::string name = n == 1 ? stem : stem + " " + std::to_string(n);
        const fs::path mid = folder / u8path(name + ".mid"), syx = folder / u8path(name + ".syx");
        bool taken = false;
        for (const fs::path &p : {mid, syx, folder / u8path(name + ".midi")}) { // all would be listed as `name`
            if (!fs::exists(p, ec))
                continue;
            taken = true;
            PatchLibrary there;
            if (load_library_file(u8str(p), there, page_b) && same_patches(there, lib)) {
                r.existed = true;
                r.path = u8str(p);
                r.name = name;
                return r;
            }
        }
        if (taken)
            continue;
        const fs::path to = ext == ".mid" ? mid : syx;
        fs::create_directories(folder, ec);
        std::string err;
        if (as_mid && lower_ext(from) == ".syx") {
            PatchLibrary out = lib;
            out.path = u8str(to);
            if (!save_library(out, err)) {
                r.error = "Cannot write file";
                return r;
            }
        } else if (std::vector<uint8_t> d; !u8read(src, d) || !u8write_atomic(u8str(to), d)) { // whole or not at all
            r.error = "Cannot copy file";
            return r;
        }
        r.path = u8str(to);
        r.name = name;
        return r;
    }
    r.error = "No free file name";
    return r;
}

std::string library_file_name(const std::string &chosen)
{
    auto ends = [&](const std::string &e) {
        return chosen.size() >= e.size() && chosen.compare(chosen.size() - e.size(), e.size(), e) == 0;
    };
    if (ends(".midi"))
        return chosen.substr(0, chosen.size() - 1);
    return ends(".mid") ? chosen : chosen + ".mid";
}

int listed_library(const std::vector<std::string> &paths, const std::string &path)
{
    const auto it = std::find(paths.begin(), paths.end(), path);
    if (it != paths.end())
        return (int)(it - paths.begin());
    const fs::path p = u8path(path);
    for (size_t i = 0; i < paths.size(); i++) {
        std::error_code ec;
        if (fs::equivalent(u8path(paths[i]), p, ec))
            return (int)i;
    }
    return -1;
}

bool write_empty_library(const std::string &path, std::string &error)
{
    // byte for byte the original's empty file (Virus Control 0x180065900 writes it): the end of track at delta 120
    static const std::vector<uint8_t> empty = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0,
                                              'M', 'T', 'r', 'k', 0, 0, 0, 4, 0x78, 0xFF, 0x2F, 0x00};
    return u8write_atomic(path, empty, &error); // a library of that name stays whole when the disk is full
}

// the content save_library writes for `lib`; false: refused, `error` says why
static bool library_bytes(const PatchLibrary &lib, std::vector<uint8_t> &f, std::string &error)
{
    std::vector<uint8_t> trk;
    auto varlen = [&](uint32_t v) {
        uint8_t b[5];
        int n = 0;
        b[n++] = v & 0x7F;
        while (v >>= 7)
            b[n++] = (uint8_t)(0x80 | (v & 0x7F));
        while (n)
            trk.push_back(b[--n]);
    };
    std::vector<uint8_t> syx; // the same dumps for a .syx library (import keeps a .syx of several banks as it is)
    for (size_t i = 0; i < lib.dumps.size(); i++) {
        std::vector<uint8_t> m = lib.dumps[i];
        if (m.size() != 524) // a gap: no patch at this position (the original leaves it out, E298)
            continue;
        if (i >= 128) { // the program byte ends at 127: refused rather than losing the patches after it
            error = "More than 128 patches";
            return false;
        }
        m[7] = 1, m[8] = (uint8_t)i;
        vti::BankDrop::checksums(m);
        syx.insert(syx.end(), m.begin(), m.end());
        varlen(120);
        trk.push_back(0xF0);
        varlen((uint32_t)m.size() - 1);
        trk.insert(trk.end(), m.begin() + 1, m.end());
    }
    varlen(120);
    trk.insert(trk.end(), {0xFF, 0x2F, 0x00});
    f = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 0x60, 'M', 'T', 'r', 'k'};
    for (int s = 24; s >= 0; s -= 8)
        f.push_back((uint8_t)(trk.size() >> s));
    f.insert(f.end(), trk.begin(), trk.end());
    if (lower_ext(u8path(lib.path)) == ".syx")
        f = std::move(syx);
    return true;
}

bool save_library(const PatchLibrary &lib, std::string &error)
{
    std::vector<uint8_t> f;
    return library_bytes(lib, f, error) && u8write_atomic(lib.path, f, &error);
}

std::string xdg_documents_dir(const std::string &home, const std::string &user_dirs)
{
    std::istringstream in(user_dirs);
    std::string line;
    while (std::getline(in, line)) {
        size_t k = line.find_first_not_of(" \t");
        if (k == std::string::npos || line.compare(k, 19, "XDG_DOCUMENTS_DIR=\"") != 0)
            continue;
        size_t b = k + 19, e = line.find('"', b);
        if (e == std::string::npos)
            return {};
        std::string v = line.substr(b, e - b);
        if (v.rfind("$HOME", 0) == 0)
            v = home + v.substr(5);
        while (v.size() > 1 && v.back() == '/')
            v.pop_back();
        if (v.empty() || v[0] != '/' || v == home)
            return {}; // XDG: "$HOME/" means "no documents folder"
        return v;
    }
    return {};
}

bool refresh_library(PatchLibrary &lib, const std::vector<uint8_t> &page_b)
{
    std::error_code ec;
    return load_library_file(lib.path, lib, page_b) || (!fs::exists(u8path(lib.path), ec) && !ec);
}

// the library file at `path`, content `print`, copied beside it under a name load_libraries does not list
static bool keep_original(const std::string &path, uint64_t print, std::string &error)
{
    std::vector<uint8_t> d, there;
    if (!u8read(path, d) || content_print(d) != print) {
        error = "the file changed while it was saved";
        return false;
    }
    for (int n = 1; n < 100; n++) {
        const std::string bak = path + (n == 1 ? "" : "." + std::to_string(n)) + ".bak";
        std::error_code ec;
        if (!fs::exists(u8path(bak), ec) && !ec)
            return u8write_atomic(bak, d, &error);
        if (u8read(bak, there) && there == d)
            return true;
    }
    error = "no free name for the backup";
    return false;
}

LibraryWrite commit_library(PatchLibrary &lib, std::vector<std::vector<uint8_t>> &cur,
                            const std::vector<std::vector<uint8_t>> &after, std::string &error,
                            const std::vector<uint8_t> &page_b)
{
    // the instances in one DAW take turns. shortcut: another process can still write between the check and the rename
    // below (milliseconds); a lock file beside the library if that ever happens to someone
    static std::mutex one_at_a_time;
    std::lock_guard<std::mutex> lk(one_at_a_time);
    PatchLibrary disk;
    disk.path = lib.path, disk.print = lib.print; // what stays when the file is gone
    if (!refresh_library(disk, page_b)) {
        error = "the file cannot be read";
        return LibraryWrite::Failed;
    }
    if (disk.print != lib.print) {
        error = "the file was changed by another instance or program, loaded again";
        cur = std::move(disk.dumps);
        lib.print = disk.print;
        return LibraryWrite::Changed;
    }
    PatchLibrary out;
    out.path = lib.path, out.dumps = after;
    std::vector<uint8_t> f;
    if (!library_bytes(out, f, error) || (disk.skipped + disk.other > 0 && !keep_original(lib.path, disk.print, error)) ||
        !u8write_atomic(lib.path, f, &error))
        return LibraryWrite::Failed;
    cur = after;
    lib.print = content_print(f);
    return LibraryWrite::Written;
}

std::string documents_library_dir()
{
    const std::string tail = "/Access Music/Virus TI/Patches";
    std::vector<std::string> c;
#ifdef _WIN32
    // the Documents folder Windows names, like the original's {mydocuments} (E307): a Documents folder moved to D:
    // is followed (#76); %USERPROFILE%\Documents only when Windows names none. Wide + narrow: UTF-8 user names
    wchar_t docs[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, docs)))
        c.push_back(narrow(docs) + tail);
    const std::string up = u8env("USERPROFILE");
    if (c.empty() && !up.empty())
        c.push_back(up + "/Documents" + tail);
#else
    if (const char *home = getenv("HOME")) {
        std::string h = home, docs = h + "/Documents" + tail;
        const char *cfg = getenv("XDG_CONFIG_HOME");
        std::ifstream f((cfg && *cfg ? std::string(cfg) : h + "/.config") + "/user-dirs.dirs");
        std::string xdg;
        if (f) {
            std::stringstream t;
            t << f.rdbuf();
            xdg = xdg_documents_dir(h, t.str());
        }
        std::error_code ec;
        if (!fs::is_directory(docs, ec) && !xdg.empty())
            c.push_back(xdg + tail);
        c.push_back(docs);
        if (const char *user = getenv("USER")) // an existing Access installation under Wine (Linux)
            c.push_back(h + "/.wine/drive_c/users/" + user + "/Documents" + tail);
    }
#endif
    std::error_code ec;
    for (auto &d : c)
        if (fs::is_directory(u8path(d), ec))
            return d;
    return c.empty() ? std::string() : c.front();
}

std::string library_dir()
{
    const std::string store = cc::setting("library-store");
    return store.empty() ? documents_library_dir() : store;
}

// `dir` is `root` or lies inside it, compared as written (shortcut: case and links not resolved on Windows/macOS,
// so a differently written same folder is listed twice; resolve with fs::equivalent of u8path() if users run into it)
static bool same_or_inside(const std::string &dir, const std::string &root)
{
    auto norm = [](const std::string &x) {
        std::string g = u8generic(u8path(x).lexically_normal());
        return g.empty() || g.back() == '/' ? g : g + '/';
    };
    const std::string d = norm(dir), r = norm(root);
    return d.compare(0, r.size(), r) == 0;
}

std::vector<LibraryRoot> library_roots_for(const std::string &personal, const std::string &user,
                                           const std::string &shared, const std::vector<std::string> &more)
{
    const std::string tail = "/Access Music/Virus TI/Patches";
    std::vector<LibraryRoot> r;
    auto add = [&r](const char *menu, const std::string &dir, bool inside) {
        if (dir.empty() || std::any_of(r.begin(), r.end(), [&](const LibraryRoot &x) {
                return inside ? same_or_inside(dir, x.dir) : x.dir == dir;
            }))
            return;
        r.push_back({menu, dir});
    };
    add("Personal Libraries", personal, false);
    add("User Libraries", user.empty() ? user : user + tail, false);
    add("Public Libraries", shared.empty() ? shared : shared + tail, false);
    for (auto &d : more)
        add("Personal Libraries", d, true);
    return r;
}

std::vector<LibraryRoot> library_roots()
{
    std::string user, shared;
#ifdef _WIN32
    user = u8env("APPDATA");
    shared = u8env("PROGRAMDATA");
#elif defined(__APPLE__)
    if (const char *home = getenv("HOME"))
        user = std::string(home) + "/Library/Application Support";
    shared = "/Library/Application Support";
#endif
    std::vector<std::string> more;
    const std::string store = library_dir(), docs = documents_library_dir();
    if (docs != store) // the user's own save place: the Documents folder's libraries stay listed (#76)
        more.push_back(docs);
    for (auto &d : more_library_folders())
        more.push_back(d);
    return library_roots_for(store, user, shared, more);
}

std::vector<std::string> more_library_folders()
{
    const cc::Settings s = cc::load_settings(); // one read for all lines
    std::vector<std::string> f;
    for (int i = 1;; i++) {
        auto it = s.find("library-folder-" + std::to_string(i));
        if (it == s.end() || it->second.empty())
            return f;
        f.push_back(it->second);
    }
}

bool set_more_library_folders(const std::vector<std::string> &folders, std::string &error)
{
    const size_t had = more_library_folders().size();
    cc::Settings ch;
    for (size_t i = 0; i < std::max(had, folders.size()); i++)
        ch["library-folder-" + std::to_string(i + 1)] = i < folders.size() ? folders[i] : "";
    return ch.empty() || cc::set_settings(ch, error);
}

std::vector<std::string> numbered_library_names(const std::vector<std::string> &names)
{
    std::map<std::string, int> count, seen;
    for (auto &n : names)
        count[n]++;
    std::vector<std::string> out;
    for (auto &n : names)
        out.push_back(count[n] > 1 ? n + " (" + std::to_string(++seen[n]) + ")" : n);
    return out;
}

std::vector<size_t> library_order(const std::vector<std::string> &names)
{
    std::vector<size_t> o(names.size());
    std::vector<std::string> key;
    for (size_t i = 0; i < names.size(); i++)
        o[i] = i, key.push_back(ascii_lower(names[i]));
    std::stable_sort(o.begin(), o.end(), [&key](size_t a, size_t b) { return key[a] < key[b]; });
    return o;
}

} // namespace vti
