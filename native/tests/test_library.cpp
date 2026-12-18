// Patch libraries and the Control Center's export (src/access/library, src/cc/controlcenter) on generated single
// dumps: .mid and .syx round trips keep the patch data; save_library numbers the patches and recomputes the checksums.
#include "access/library.h"
#include "cc/controlcenter.h"
#include "cc/settings.h"
#include "model/utf8.h"
#include "check.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#endif

using namespace vti;
namespace fs = std::filesystem;

namespace {
Dump single(int n)
{
    Dump m(524);
    for (size_t i = 0; i < m.size(); i++)
        m[i] = (uint8_t)((i * 7 + n * 13) & 0x7F);
    const uint8_t head[] = {0xF0, 0x00, 0x20, 0x33, 0x01, 0x10, 0x10, 0x02, 0x55};
    memcpy(m.data(), head, sizeof head);
    char name[11];
    snprintf(name, sizeof name, "Test %-5d", n);
    memcpy(m.data() + 249, name, 10);
    m[9] = 12; // format version 12, what the Virus reads back
    m[523] = 0xF7;
    return m;
}

// everything except the bank/program bytes and the two checksums
bool same_patch(const Dump &a, const Dump &b)
{
    if (a.size() != 524 || b.size() != 524)
        return false;
    for (size_t i = 0; i < 524; i++)
        if (i != 7 && i != 8 && i != 265 && i != 522 && a[i] != b[i])
            return false;
    return true;
}
} // namespace

TEST(library_round_trip)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library";
    fs::remove_all(dir);
    fs::create_directories(dir);
    PatchLibrary lib;
    for (int i = 0; i < 5; i++)
        lib.dumps.push_back(single(i));
    lib.path = (dir / "a.mid").string();
    std::string err;
    CHECK(save_library(lib, err));
    CHECK(cc::write_syx(lib.dumps, (dir / "a.syx").string(), err));

    PatchLibrary mid, syx;
    CHECK(load_library_file((dir / "a.mid").string(), mid));
    CHECK(load_library_file((dir / "a.syx").string(), syx));
    CHECK(mid.dumps.size() == 5 && syx.dumps.size() == 5);
    for (size_t i = 0; i < mid.dumps.size() && i < syx.dumps.size(); i++) {
        CHECK(same_patch(mid.dumps[i], lib.dumps[i]));
        CHECK(syx.dumps[i] == lib.dumps[i]); // .syx keeps the dumps as they are
        CHECK(mid.dumps[i][7] == 1 && mid.dumps[i][8] == i); // library: bank 1, program = position
    }
    CHECK(cc::patch_name(mid.dumps[3]) == "Test 3");
    CHECK(load_libraries(dir.string()).size() == 2);
    fs::remove_all(dir);
}

// #36: "36 patch(es) skipped" in a .syx we do not have; the log line now says why (2026-11-14)
TEST(library_skip_summary_names_the_reasons)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-skips";
    fs::remove_all(dir);
    fs::create_directories(dir);
    auto dump = [](size_t size, uint8_t version) {
        Dump d(size, 0);
        const uint8_t head[] = {0xF0, 0x00, 0x20, 0x33, 0x01, 0x10, 0x10, 0x01, 0x03, version};
        memcpy(d.data(), head, sizeof head);
        d.back() = 0xF7;
        return d;
    };
    Dump file = single(1);
    for (const Dump &d : {dump(200, 6), dump(200, 6), dump(267, 127), dump(267, 6)})
        file.insert(file.end(), d.begin(), d.end());
    {
        std::ofstream o(dir / "Odd.syx", std::ios::binary);
        o.write((const char *)file.data(), (std::streamsize)file.size());
    }
    PatchLibrary with_b, without_b;
    CHECK(load_library_file((dir / "Odd.syx").string(), with_b, std::vector<uint8_t>(256, 0)));
    CHECK_EQ(with_b.skipped, 3);
    CHECK(skip_summary(with_b) == std::string("2 x 200 bytes, 1 x version 127"));
    CHECK(load_library_file((dir / "Odd.syx").string(), without_b));
    CHECK_EQ(without_b.skipped, 4);
    CHECK(skip_summary(without_b) == std::string("2 x 200 bytes, 2 x Virus C without page B"));
    PatchLibrary clean;
    CHECK(skip_summary(clean) == std::string());
    fs::remove_all(dir);
}

TEST(library_edge_cases)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-edge";
    fs::remove_all(dir);
    fs::create_directories(dir / "sub");
    auto write = [](const fs::path &p, const Dump &d) {
        std::ofstream o(p, std::ios::binary);
        o.write((const char *)d.data(), (std::streamsize)d.size());
    };
    // a Virus C dump (page A only, 267 bytes, version 0) between a good one and a cut-off one
    Dump c(267, 0);
    const uint8_t head[] = {0xF0, 0x00, 0x20, 0x33, 0x01, 0x10, 0x10, 0x01, 0x05};
    memcpy(c.data(), head, sizeof head);
    c[266] = 0xF7;
    Dump file = single(1);
    file.insert(file.end(), c.begin(), c.end());
    Dump cut = single(2);
    cut.pop_back(); // no F7: the scan ends here
    file.insert(file.end(), cut.begin(), cut.end());
    write(dir / "sub" / "Mixed.SYX", file);
    write(dir / "notes.txt", single(3));

    auto patches = [](const PatchLibrary &l) {
        return std::count_if(l.dumps.begin(), l.dumps.end(), [](const Dump &d) { return !d.empty(); });
    };
    PatchLibrary plain, upgraded; // each patch at its program byte (E298): single() has 0x55, the Virus C dump 5
    CHECK(load_library_file((dir / "sub" / "Mixed.SYX").string(), plain));
    CHECK(patches(plain) == 1 && plain.dumps.size() == 0x56); // without page B a Virus C dump cannot be upgraded
    CHECK(load_library_file((dir / "sub" / "Mixed.SYX").string(), upgraded, std::vector<uint8_t>(256, 0)));
    CHECK(patches(upgraded) == 2);
    if (upgraded.dumps.size() > 5)
        CHECK(upgraded.dumps[5].size() == 524 && upgraded.dumps[5][9] != 0 && upgraded.dumps[5][523] == 0xF7);
    PatchLibrary none;
    CHECK(!load_library_file((dir / "missing.mid").string(), none));

    auto libs = load_libraries(dir.string()); // subfolders, any case of the extension, other files skipped
    CHECK(libs.size() == 1 && libs[0].name == "sub/Mixed");

    PatchLibrary out;
    out.dumps.push_back(single(4));
    out.dumps.push_back(Dump(10, 0)); // not a single dump: left out
    out.path = (dir / "no-such-folder" / "x.mid").string();
    std::string err;
    CHECK(!save_library(out, err) && !err.empty());
    out.path = (dir / "x.mid").string();
    PatchLibrary back;
    CHECK(save_library(out, err) && load_library_file(out.path, back) && back.dumps.size() == 1);
    fs::remove_all(dir);
}

// #41: a library change stays in memory only when its file was written - a failed save (folder not writable) left the
// patch in the browser until the project was reopened, with no message
TEST(library_commit_keeps_memory_and_file_alike)
{
    fs::path dir = fs::temp_directory_path() / "vti_libcommit_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::vector<Dump> cur = {single(1)}, after = {single(1), single(2)};
    std::string err;
    PatchLibrary lib;
    lib.name = "Mine";
    lib.path = (dir / "no-such-folder" / "Mine.mid").string();
    CHECK(commit_library(lib, cur, after, err) == LibraryWrite::Failed && !err.empty());
    CHECK(cur.size() == 1 && same_patch(cur[0], single(1))); // unchanged: the browser shows what the file holds
    lib.path = (dir / "Mine.mid").string();
    err.clear();
    CHECK(commit_library(lib, cur, after, err) == LibraryWrite::Written && err.empty());
    CHECK(cur.size() == 2 && same_patch(cur[1], single(2)));
    PatchLibrary back;
    CHECK(load_library_file(lib.path, back) && back.dumps.size() == 2 && same_patch(back.dumps[1], single(2)));
    fs::remove_all(dir);
}

#ifndef _WIN32
#include <unistd.h>
// an environment variable set for one test, restored after it
struct Env {
    std::string k, old;
    bool had;
    Env(const char *key, const std::string &v) : k(key), had(getenv(key) != nullptr)
    {
        if (had)
            old = getenv(key);
        setenv(key, v.c_str(), 1);
    }
    ~Env() { had ? setenv(k.c_str(), old.c_str(), 1) : unsetenv(k.c_str()); }
};

// Linux: the documents folder from the XDG user dirs (localized, e.g. ~/Dokumente), an existing ~/Documents library
// folder first (installs before this change put the factory libraries there)
TEST(library_dir_xdg_documents)
{
    CHECK(vti::xdg_documents_dir("/h", "XDG_DOCUMENTS_DIR=\"$HOME/Dokumente\"\n") == "/h/Dokumente");
    CHECK(vti::xdg_documents_dir("/h", "# comment\nXDG_MUSIC_DIR=\"$HOME/Musik\"\n  XDG_DOCUMENTS_DIR=\"/data/docs\"\n") ==
          "/data/docs");
    CHECK(vti::xdg_documents_dir("/h", "XDG_MUSIC_DIR=\"$HOME/Musik\"\n").empty());
    CHECK(vti::xdg_documents_dir("/h", "XDG_DOCUMENTS_DIR=\"$HOME/\"\n").empty()); // = the home itself: unusable
    CHECK(vti::xdg_documents_dir("/h", "XDG_DOCUMENTS_DIR=\"relative\"\n").empty());

    fs::path dir = fs::temp_directory_path() / ("vtitests-libdir-" + std::to_string(getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir / "cfg");
    Env home("HOME", dir.string()), cfg("XDG_CONFIG_HOME", (dir / "cfg").string());
    const std::string tail = "/Access Music/Virus TI/Patches";
    CHECK(vti::library_dir() == dir.string() + "/Documents" + tail); // no user-dirs.dirs: ~/Documents
    std::ofstream(dir / "cfg/user-dirs.dirs") << "XDG_DOCUMENTS_DIR=\"$HOME/Dokumente\"\n";
    CHECK(vti::library_dir() == dir.string() + "/Dokumente" + tail);
    fs::create_directories(dir.string() + "/Documents" + tail); // an earlier install's folder wins
    CHECK(vti::library_dir() == dir.string() + "/Documents" + tail);
    auto roots = vti::library_roots(); // Linux: only the personal one (no Access installer puts libraries elsewhere)
    CHECK(roots.size() == 1 && roots[0].menu == "Personal Libraries" && roots[0].dir == vti::library_dir());
    fs::remove_all(dir);
}
// #76: the save place and more load places from the settings file (the Control Center's Options page). The save
// place ("library-store") is "Personal Libraries": imports and Create Empty Library go there. The Documents folder
// stays loaded when it is not the save place, and so does each "library-folder-N": all of them in "Personal
// Libraries", one list (user 2026-12-14), the save place first
TEST(library_store_and_more_folders)
{
    fs::path dir = fs::temp_directory_path() / ("vtitests-libmore-" + std::to_string(getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir / "cfg");
    Env home("HOME", dir.string()), cfg("XDG_CONFIG_HOME", (dir / "cfg").string());
    const std::string tail = "/Access Music/Virus TI/Patches", docs = dir.string() + "/Documents" + tail;
    CHECK(vti::library_dir() == docs && vti::documents_library_dir() == docs); // nothing set: Documents
    std::string err;
    const std::string store = (dir / "D/Virus Patches").string(), extra = (dir / "Old Banks").string();
    CHECK(vti::cc::set_settings({{"library-store", store}, {"library-folder-1", extra},
                                 {"library-folder-2", store + "/sub"}}, err));
    CHECK(vti::library_dir() == store);         // the save place
    CHECK(vti::documents_library_dir() == docs); // Remote Templates and Backups stay next to Documents
    auto ours = [] { // without the macOS User / Public Libraries (E307), which do not depend on these settings
        auto r = vti::library_roots();
        r.erase(std::remove_if(r.begin(), r.end(),
                               [](const vti::LibraryRoot &x) { return x.menu == "User Libraries" || x.menu == "Public Libraries"; }),
                r.end());
        return r;
    };
    auto r = ours();
    CHECK(r.size() == 3); // library-folder-2 lies inside the save place: its libraries are listed there already
    if (r.size() == 3) {
        CHECK(r[0].menu == "Personal Libraries" && r[0].dir == store);
        CHECK(r[1].menu == "Personal Libraries" && r[1].dir == docs);
        CHECK(r[2].menu == "Personal Libraries" && r[2].dir == extra);
    }
    CHECK(vti::cc::set_settings({{"library-store", docs}, {"library-folder-2", ""}}, err)); // = Documents: listed once
    r = ours();
    CHECK(r.size() == 2 && r[0].dir == docs && r[1].dir == extra);
    fs::remove_all(dir);
}

// #76: the Control Center keeps the list of more folders as library-folder-1..n without gaps:
// the plug-in stops at the first missing number, so a removed folder in the middle must not hide the ones after it
TEST(library_more_folders_without_gaps)
{
    fs::path dir = fs::temp_directory_path() / ("vtitests-libgaps-" + std::to_string(getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    Env home("HOME", dir.string());
    std::string err;
    CHECK(vti::set_more_library_folders({"/a", "/b", "/c"}, err));
    CHECK((vti::more_library_folders() == std::vector<std::string>{"/a", "/b", "/c"}));
    CHECK(vti::set_more_library_folders({"/a", "/c"}, err)); // "/b" removed: "/c" moves up, no third line is left
    CHECK((vti::more_library_folders() == std::vector<std::string>{"/a", "/c"}));
    CHECK(vti::cc::setting("library-folder-3").empty());
    CHECK(vti::set_more_library_folders({}, err) && vti::more_library_folders().empty());
    fs::remove_all(dir);
}
#endif

// the original's three roots (E307), in its order: Personal (Documents), User (%APPDATA%, ~/Library/Application
// Support), Public (C:\ProgramData, /Library/Application Support), each + "/Access Music/Virus TI/Patches"; a missing
// base or a folder already listed is left out
TEST(library_roots_three)
{
    const std::string tail = "/Access Music/Virus TI/Patches";
    auto r = vti::library_roots_for("/d" + tail, "/u", "/p");
    CHECK(r.size() == 3);
    if (r.size() == 3) {
        CHECK(r[0].menu == "Personal Libraries" && r[0].dir == "/d" + tail);
        CHECK(r[1].menu == "User Libraries" && r[1].dir == "/u" + tail);
        CHECK(r[2].menu == "Public Libraries" && r[2].dir == "/p" + tail);
    }
    r = vti::library_roots_for("/d" + tail, "", "/d");
    CHECK(r.size() == 1 && r[0].menu == "Personal Libraries");
}

// "Create Empty Library" (E217): the name from the save dialog gets ".mid" like in the original (".midi" -> ".mid",
// anything else + ".mid"); the file is the original's empty library (a standard MIDI file with one empty track, 26
// bytes), written over an existing file (the dialog asked); it loads as a library without patches
TEST(library_create_empty)
{
    CHECK(library_file_name("/a/New Library.mid") == "/a/New Library.mid");
    CHECK(library_file_name("/a/x.midi") == "/a/x.mid");
    CHECK(library_file_name("/a/x") == "/a/x.mid");
    CHECK(library_file_name("/a/x.syx") == "/a/x.syx.mid");
    fs::path dir = fs::temp_directory_path() / "vtitests-library-empty";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const std::string path = (dir / "New Library.mid").string();
    std::string err;
    std::ofstream(path) << "old";
    CHECK(write_empty_library(path, err));
    const Dump want = {0x4D, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0,
                       0x4D, 0x54, 0x72, 0x6B, 0, 0, 0, 4, 0x78, 0xFF, 0x2F, 0x00};
    Dump got;
    {
        std::ifstream f(path, std::ios::binary); // closed before remove_all: Windows cannot delete an open file
        got.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    CHECK(got == want);
    PatchLibrary lib;
    CHECK(load_library_file(path, lib) && lib.dumps.empty());
    CHECK(load_libraries(dir.string()).size() == 1);
    CHECK(!write_empty_library((dir / "no-such-folder" / "x.mid").string(), err) && !err.empty());
    CHECK(err == "cannot write x.mid"); // the text goes into diag.log: no folder names (rule 5)
    // an existing library is replaced in one step, never cut short first: its second name keeps the old content
    const std::string old = (dir / "Old.mid").string(), second = (dir / "second.bin").string();
    std::ofstream(old) << "patches";
    std::filesystem::create_hard_link(old, second);
    CHECK(write_empty_library(old, err) && std::filesystem::file_size(old) == 26);
    CHECK_EQ((int)std::filesystem::file_size(second), 7);
    fs::remove_all(dir);
}

// Create Empty Library and a drop on a file that is listed under another spelling listed it a second time; on Windows
// the spelling differs by its separators already
TEST(library_listed_whatever_the_spelling)
{
    const fs::path dir = u8path(u8temp_name((fs::temp_directory_path() / "vtitests-library-listed").string()));
    fs::create_directories(dir / "sub");
    std::string err;
    const std::string a = u8str(dir / "A.mid"), b = u8str(dir / u8path("B\xC3\xA4 \xE3\x83\x89.mid")); // "Bä ド"
    CHECK(write_empty_library(a, err) && write_empty_library(b, err));
    const std::vector<std::string> paths = {u8str(dir / "gone.mid"), a, b};
    CHECK_EQ(listed_library(paths, b), 2);
    CHECK_EQ(listed_library(paths, u8str(dir / "sub" / ".." / u8path("B\xC3\xA4 \xE3\x83\x89.mid"))), 2);
    CHECK_EQ(listed_library(paths, u8str(dir / "C.mid")), -1);
    CHECK_EQ(listed_library(paths, u8str(dir / "gone.mid")), 0); // the same text, the file need not exist
    fs::remove_all(dir);
}

// a library position is the dump's program byte, as in the original (E298): gaps stay empty (a deleted patch, a copy
// from RAM A 27 shown at 27); the writer keeps each patch at its position and leaves the gaps out of the file
TEST(library_position_is_program_byte)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-pos";
    fs::remove_all(dir);
    fs::create_directories(dir);
    PatchLibrary lib;
    lib.dumps.resize(28);
    lib.dumps[0] = single(0), lib.dumps[1] = single(1), lib.dumps[27] = single(27);
    lib.path = (dir / "gaps.mid").string();
    std::string err;
    CHECK(save_library(lib, err));
    PatchLibrary back;
    CHECK(load_library_file(lib.path, back));
    CHECK(back.dumps.size() == 28);
    if (back.dumps.size() == 28) {
        CHECK(same_patch(back.dumps[0], single(0)) && same_patch(back.dumps[1], single(1)));
        CHECK(same_patch(back.dumps[27], single(27)) && back.dumps[27][8] == 27);
        for (int p = 2; p < 27; p++)
            CHECK(back.dumps[p].empty());
    }
    CHECK(fs::file_size(lib.path) == 18 + 4 + 3 * (1 + 1 + 2 + 523) + 4); // three patches, no gap entries

    // repeated program bytes (other tools' exports, several banks in one .syx): the file order, as before
    Dump a = single(5), b = single(6), c = single(7);
    a[8] = 0, b[8] = 0, c[8] = 5;
    CHECK(cc::write_syx({a, b, c}, (dir / "dup.syx").string(), err));
    PatchLibrary dup;
    CHECK(load_library_file((dir / "dup.syx").string(), dup));
    CHECK(dup.dumps.size() == 3 && dup.dumps[0] == a && dup.dumps[1] == b && dup.dumps[2] == c);
    fs::remove_all(dir);
}

// the original's decoder (CPatchLibrarySMFDecoder 0x18006b360, E356) keeps only single dumps of exactly 267 or 524
// bytes and skips the rest without a word; ours counts what it leaves out (damaged dumps, Virus C without page B,
// versions it cannot convert) so load_banks can name the library in diag.log
TEST(library_counts_skipped_dumps)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-skip";
    fs::remove_all(dir);
    fs::create_directories(dir);
    Dump good = single(0), cut = single(1), virus_c = single(2);
    cut.erase(cut.begin() + 100, cut.begin() + 164); // a dump 64 bytes short, like "Incubation V3 ... .mid.mid"
    virus_c.resize(267);
    virus_c[266] = 0xF7;
    std::string err;
    CHECK(cc::write_syx({good, cut, virus_c}, (dir / "mixed.syx").string(), err));
    PatchLibrary lib;
    CHECK(load_library_file((dir / "mixed.syx").string(), lib)); // no page B: the Virus C dump cannot be upgraded
    CHECK(std::count_if(lib.dumps.begin(), lib.dumps.end(), [](const Dump &d) { return !d.empty(); }) == 1);
    CHECK(lib.skipped == 2);
    PatchLibrary clean;
    CHECK(cc::write_syx({good}, (dir / "clean.syx").string(), err));
    CHECK(load_library_file((dir / "clean.syx").string(), clean) && clean.skipped == 0);
    CHECK(load_library_file((dir / "mixed.syx").string(), lib) && lib.skipped == 2); // a reload starts from 0
    fs::remove_all(dir);
}

// a library file dropped on the browser (TI Revive's own addition, E357; the original refuses file drops, E355):
// .mid/.midi copied byte for byte, .syx written as the original's .mid; nothing is overwritten, the same patches
// already there are only shown, a file without Virus patches is not copied
// was library_import (the name in older evidence and logs)
TEST(library_import_copies_mid_converts_syx_never_overwrites)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-import";
    fs::remove_all(dir);
    fs::create_directories(dir / "Patches");
    fs::create_directories(dir / "Downloads");
    const std::string patches = (dir / "Patches").string(), dl = (dir / "Downloads").string();
    CHECK(importable_library("a/Bank.mid") && importable_library("Bank.MIDI") && importable_library("x.SyX"));
    CHECK(!importable_library("notes.txt") && !importable_library("mid") && !importable_library("a.mid.txt"));

    PatchLibrary src;
    src.dumps = {single(0), single(1)};
    src.path = dl + "/Bank.mid";
    std::string err;
    CHECK(save_library(src, err));
    auto r = import_library(src.path, patches);
    CHECK(r.error.empty() && !r.existed && r.patches == 2 && r.skipped == 0 && r.name == "Bank");
    CHECK(r.path == (fs::path(patches) / "Bank.mid").string());
    auto bytes = [](const std::string &p) {
        std::ifstream f(p, std::ios::binary);
        return Dump((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    CHECK(bytes(r.path) == bytes(src.path)); // a .mid is copied as it is

    auto again = import_library(src.path, patches); // the same file again: shown, not copied
    CHECK(again.existed && again.path == r.path && again.name == "Bank");
    CHECK(!fs::exists(fs::path(patches) / "Bank 2.mid"));
    auto inside = import_library(r.path, patches); // a file from the Personal Libraries folder itself
    CHECK(inside.existed && inside.path == r.path);

    PatchLibrary other; // another bank of the same name: next to it, never over it
    other.dumps = {single(5)};
    fs::create_directories(dir / "Downloads" / "b");
    other.path = dl + "/b/Bank.mid";
    CHECK(save_library(other, err));
    auto second = import_library(other.path, patches);
    CHECK(second.error.empty() && !second.existed && second.name == "Bank 2" && second.patches == 1);
    CHECK(bytes(r.path) == bytes(src.path));

    CHECK(cc::write_syx({single(3), single(4)}, dl + "/Sys.syx", err)); // .syx -> the original's .mid
    auto syx = import_library(dl + "/Sys.syx", patches);
    CHECK(syx.error.empty() && syx.name == "Sys" && syx.path == (fs::path(patches) / "Sys.mid").string());
    PatchLibrary back;
    CHECK(load_library_file(syx.path, back));
    CHECK(std::count_if(back.dumps.begin(), back.dumps.end(), [](const Dump &d) { return !d.empty(); }) == 2);
    CHECK(import_library(dl + "/Sys.syx", patches).existed); // the same patches as the converted file

    std::ofstream(dl + "/empty.mid") << "MThd but no Virus";
    auto none = import_library(dl + "/empty.mid", patches);
    CHECK(!none.error.empty() && none.path.empty() && !fs::exists(fs::path(patches) / "empty.mid"));
    auto missing = import_library(dl + "/missing.mid", patches);
    CHECK(!missing.error.empty());
    CHECK(none.error.size() <= 20 && missing.error.size() <= 20); // the LCD's second line holds 20 characters

    Dump cut = single(6); // damaged patches: imported, counted
    cut.resize(300);
    cut[299] = 0xF7;
    CHECK(cc::write_syx({single(7), cut}, dl + "/Part.syx", err));
    auto part = import_library(dl + "/Part.syx", patches);
    CHECK(part.error.empty() && part.patches == 1 && part.skipped == 1);
    fs::remove_all(dir);
}

// review of E357: the same patches in other slots are another library (the slot layout is the user's); without a
// Personal Libraries folder (no HOME/USERPROFILE) nothing is written (not into the host's working folder)
// review item 34: a dropped .midi in the folder was listed until the next start, which looked for .mid and .syx only
TEST(library_midi_extension_is_listed)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-midi";
    fs::remove_all(dir);
    fs::create_directories(dir / "Patches");
    PatchLibrary lib;
    lib.dumps = {single(0)};
    lib.path = (dir / "Patches" / "Pads.midi").string();
    std::string err;
    CHECK(save_library(lib, err));
    const auto all = load_libraries((dir / "Patches").string());
    CHECK(all.size() == 1 && all[0].name == "Pads");
    lib.dumps = {single(1)}; // another "Pads" must not be listed under the same name
    lib.path = (dir / "Pads.mid").string();
    CHECK(save_library(lib, err));
    CHECK(import_library(lib.path, (dir / "Patches").string()).name == "Pads 2");
    fs::remove_all(dir);
}

#ifndef _WIN32
// review item 33: a copy that fails half way (disk full) left a cut library in the folder, listed at the next start
TEST(library_import_leaves_nothing_when_the_copy_fails)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-cut";
    fs::remove_all(dir);
    fs::create_directories(dir / "Patches");
    PatchLibrary lib;
    for (int i = 0; i < 20; i++)
        lib.dumps.push_back(single(i));
    lib.path = (dir / "Big.mid").string();
    std::string err;
    CHECK(save_library(lib, err));
    auto old = signal(SIGXFSZ, SIG_IGN);
    rlimit was{}, small{};
    getrlimit(RLIMIT_FSIZE, &was);
    small = was, small.rlim_cur = 4096;
    setrlimit(RLIMIT_FSIZE, &small);
    const auto r = import_library(lib.path, (dir / "Patches").string());
    setrlimit(RLIMIT_FSIZE, &was);
    signal(SIGXFSZ, old);
    CHECK(r.error == "Cannot copy file");
    CHECK(r.path.empty() && fs::is_empty(dir / "Patches"));
    fs::remove_all(dir);
}
#endif

TEST(library_import_slots_and_no_folder)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-import2";
    fs::remove_all(dir);
    fs::create_directories(dir / "Patches");
    const std::string patches = (dir / "Patches").string();
    std::string err;
    PatchLibrary a, b;
    a.dumps = {single(0), single(1)};
    b.dumps.resize(10);
    b.dumps[5] = single(0), b.dumps[9] = single(1);
    a.path = (dir / "Bank.mid").string();
    fs::create_directories(dir / "other");
    b.path = (dir / "other" / "Bank.mid").string();
    CHECK(save_library(a, err) && save_library(b, err));
    CHECK(!import_library(a.path, patches).existed);
    auto moved = import_library(b.path, patches);
    CHECK(!moved.existed && moved.name == "Bank 2");
    auto none = import_library(a.path, "");
    CHECK(!none.error.empty() && none.path.empty() && none.error.size() <= 20);
    fs::remove_all(dir);
}

// #19: the arrows next to the browser's bank menu step through the banks in the menu's order - the Virus' banks,
// then the libraries as the menu lists them (folders included); before, they added 1 to the bank number and clamped
// it to the device banks, so from a personal library they jumped back into the factory banks
TEST(browser_bank_step_follows_the_menu)
{
    const std::vector<int> order = {0, 1, 2, 3, 4, 5, 100, 103, 101, 102};
    CHECK(browser_bank_step(order, 100, 1) == 103);
    CHECK(browser_bank_step(order, 103, 1) == 101);
    CHECK(browser_bank_step(order, 101, -1) == 103);
    CHECK(browser_bank_step(order, 100, -1) == 5);  // from the first library back to the last device bank
    CHECK(browser_bank_step(order, 102, 1) == 102); // the end: stays, like a clamped value
    CHECK(browser_bank_step(order, 0, -1) == 0);
    CHECK(browser_bank_step(order, 77, 1) == 0);     // not in the list (a search): the first entry
    CHECK(browser_bank_step({}, 3, 1) == 3);
}

// audit 2026-11-17 #3: a dump with a status byte inside (a damaged or foreign file) never reaches the Virus: the
// loader found F0 .. F7 by the first F7 only, a stray F4 or F0 in between went out as an "unknown SysEx" (rule 2)
TEST(library_skips_a_dump_with_a_status_byte_inside)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-status";
    fs::remove_all(dir);
    fs::create_directories(dir);
    Dump good = single(0), bad = single(1), worse = single(2);
    bad[300] = 0xF4;
    worse[100] = 0xF0;
    std::string err;
    CHECK(cc::write_syx({good, bad, worse}, (dir / "damaged.syx").string(), err));
    PatchLibrary lib;
    CHECK(load_library_file((dir / "damaged.syx").string(), lib));
    CHECK(std::count_if(lib.dumps.begin(), lib.dumps.end(), [](const Dump &d) { return !d.empty(); }) == 1);
    CHECK(lib.skipped == 2);
    CHECK(lib.skip_why.count("a byte above 0x7F") == 1);
    fs::remove_all(dir);
}

namespace {
void write_file(const fs::path &p, const Dump &d)
{
    std::ofstream o(p, std::ios::binary);
    o.write((const char *)d.data(), (std::streamsize)d.size());
}
Dump read_file(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    return Dump((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
} // namespace

// review 2026-11-25 M1: a library of more than 128 patches (a .syx of several banks) lost every patch after the 128th
// on any edit, and a .syx library was rewritten as a MIDI file under its .syx name
TEST(library_save_keeps_large_and_syx_libraries)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-large";
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::vector<Dump> big;
    for (int i = 0; i < 130; i++)
        big.push_back(single(i));
    std::string err;
    CHECK(cc::write_syx(big, (dir / "Big.syx").string(), err));
    const Dump before = read_file(dir / "Big.syx");
    PatchLibrary lib;
    CHECK(load_library_file((dir / "Big.syx").string(), lib) && lib.dumps.size() == 130);
    CHECK(!save_library(lib, err) && !err.empty()); // refused: positions past 128 cannot be written
    CHECK(read_file(dir / "Big.syx") == before);
    CHECK(!fs::exists(dir / "Big.syx.tmp"));

    PatchLibrary small;
    small.path = (dir / "Small.syx").string();
    small.dumps = {single(1), {}, single(3)};
    err.clear();
    CHECK(save_library(small, err) && err.empty());
    const Dump raw = read_file(small.path);
    CHECK(raw.size() == 2 * 524 && raw[0] == 0xF0); // still a .syx: the dumps, no MIDI file
    PatchLibrary back;
    CHECK(load_library_file(small.path, back) && back.dumps.size() == 3 && back.dumps[1].empty());
    CHECK(back.dumps[2].size() == 524 && back.dumps[2][8] == 2 && same_patch(back.dumps[2], single(3)));
    fs::remove_all(dir);
}

// review 2026-11-25 M2 (rule 2): a 267-byte dump of version 8 or later got no page B (the upgrade fills it only below
// 8) and went out with zeros and a stray F7 inside; 524-byte dumps of versions the Virus does not use (13..127) were
// listed. Both stay out now, like the unknown version 127 (E356)
TEST(library_skips_dumps_of_unknown_versions)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-versions";
    fs::remove_all(dir);
    fs::create_directories(dir);
    auto dump = [](size_t size, uint8_t version) {
        Dump d(size, 0);
        const uint8_t head[] = {0xF0, 0x00, 0x20, 0x33, 0x01, 0x10, 0x10, 0x01, 0x03, version};
        memcpy(d.data(), head, sizeof head);
        d.back() = 0xF7;
        return d;
    };
    Dump file;
    for (const Dump &d : {dump(267, 7), dump(267, 8), dump(524, 12), dump(524, 13), dump(524, 127)})
        file.insert(file.end(), d.begin(), d.end());
    write_file(dir / "Versions.syx", file);
    PatchLibrary lib;
    CHECK(load_library_file((dir / "Versions.syx").string(), lib, std::vector<uint8_t>(256, 0)));
    CHECK(lib.dumps.size() == 2); // the version 7 Virus C dump (upgraded) and the version 12 one
    CHECK_EQ(lib.skipped, 3);
    CHECK(skip_summary(lib) == std::string("1 x version 127, 1 x version 13, 1 x version 8"));
    for (auto &d : lib.dumps)
        CHECK(d.size() == 524 && std::count(d.begin(), d.end(), 0xF7) == 1);
    fs::remove_all(dir);
}

// review 2026-11-25 M5: a dump cut off before its F7 ran on to the next dump's F7, so the intact dump after it was
// lost with it
TEST(library_cut_dump_keeps_the_next_one)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-cut";
    fs::remove_all(dir);
    fs::create_directories(dir);
    Dump cut = single(1);
    cut.resize(300);
    Dump file = cut;
    const Dump next = single(2);
    file.push_back(0x78); // an SMF delta before the next SysEx event
    file.insert(file.end(), next.begin(), next.end());
    write_file(dir / "Cut.syx", file);
    PatchLibrary lib;
    CHECK(load_library_file((dir / "Cut.syx").string(), lib));
    CHECK(std::count_if(lib.dumps.begin(), lib.dumps.end(), [](const Dump &d) { return !d.empty(); }) == 1);
    CHECK(lib.skipped == 1 && !lib.dumps.empty() && same_patch(lib.dumps.back(), next));
    fs::remove_all(dir);
}

// review 2026-11-25 M3: the temporary file was checked before it was closed, so a failed flush (disk full) still
// replaced the library with a cut file; a failed rename left the .tmp behind
TEST(library_save_failure_keeps_the_file)
{
    fs::path dir = fs::temp_directory_path() / "vtitests-library-flush";
    fs::remove_all(dir);
    fs::create_directories(dir / "Folder.mid");
    PatchLibrary lib;
    lib.dumps = {single(1)};
    std::string err;
    lib.path = (dir / "Folder.mid").string(); // a folder of that name: the rename fails
    CHECK(!save_library(lib, err) && !err.empty());
    CHECK(!fs::exists(dir / "Folder.mid.tmp"));
#ifndef _WIN32
    { // the disk is full when the buffered data is flushed at fclose: a file size limit (SIGXFSZ ignored -> EFBIG)
        const Dump old = single(9);
        write_file(dir / "Full.mid", old);
        lib.path = (dir / "Full.mid").string();
        err.clear();
        struct rlimit was, small;
        getrlimit(RLIMIT_FSIZE, &was);
        void (*was_sig)(int) = signal(SIGXFSZ, SIG_IGN);
        small = was, small.rlim_cur = 100;
        setrlimit(RLIMIT_FSIZE, &small);
        const bool saved = save_library(lib, err);
        setrlimit(RLIMIT_FSIZE, &was);
        signal(SIGXFSZ, was_sig);
        CHECK(!saved && !err.empty());
        CHECK(read_file(dir / "Full.mid") == old);
    }
    size_t left = 0; // no temp file behind (its name is unique per save, review B9)
    for (auto &e : fs::directory_iterator(dir))
        left += e.path().extension() == ".tmp";
    CHECK_EQ(left, 0u);
#endif
    fs::remove_all(dir);
}

// #76: one Personal Libraries list from several folders - a name found more than once gets its number in the list's
// order ("My Patches (1)", "My Patches (2)"); names inside a library's own subfolder count with that subfolder
TEST(library_names_numbered)
{
    CHECK((vti::numbered_library_names({"My Patches", "Leads/Bass", "Test", "My Patches", "Bass", "My Patches"}) ==
           std::vector<std::string>{"My Patches (1)", "Leads/Bass", "Test", "My Patches (2)", "Bass", "My Patches (3)"}));
    CHECK(vti::numbered_library_names({}).empty());
}

// #76: Personal Libraries from several folders, sorted like one folder: by name, case ignored, a library's subfolder
// ("Leads/...") among the names; equal names keep their order, so "My Patches (1)" stays before "(2)"
TEST(library_order_by_name)
{
    const std::vector<std::string> names = {"Test", "My Patches (1)", "inside/Test", "Leads/Hard", "atomizer",
                                            "My Patches (2)", "Lofi"};
    std::vector<std::string> sorted;
    for (size_t i : vti::library_order(names))
        sorted.push_back(names[i]);
    CHECK((sorted == std::vector<std::string>{"atomizer", "inside/Test", "Leads/Hard", "Lofi", "My Patches (1)",
                                              "My Patches (2)", "Test"}));
    CHECK(vti::library_order({}).empty());
}

namespace {
fs::path fresh_dir(const char *name)
{
    const fs::path dir = fs::temp_directory_path() / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

// a library as one plug-in instance has it: read once, edited through commit_library
struct Instance {
    PatchLibrary lib;
    std::vector<Dump> cur;
    std::string err;
    explicit Instance(const fs::path &p)
    {
        CHECK(load_library_file(p.string(), lib));
        cur = lib.dumps;
    }
    LibraryWrite add(int n)
    {
        std::vector<Dump> after = cur;
        after.push_back(single(n));
        err.clear();
        return commit_library(lib, cur, after, err);
    }
};

std::vector<Dump> patches_in(const fs::path &p)
{
    PatchLibrary lib;
    CHECK(load_library_file(p.string(), lib));
    return lib.dumps;
}

void write_library(const fs::path &p, const std::vector<Dump> &dumps)
{
    PatchLibrary lib;
    lib.path = p.string(), lib.dumps = dumps;
    std::string err;
    CHECK(save_library(lib, err));
}
} // namespace

// security review C1 (2026-12-18): each instance reads the libraries once and writes its whole copy back, so a second
// instance's edit removed what the first had saved since. Its edit is refused, it gets the file's patches, and the
// next try adds to those
TEST(library_edit_on_an_old_copy_is_refused_and_reloads)
{
    const fs::path dir = fresh_dir("vtitests-library-two"), file = dir / "Bank.mid";
    write_library(file, {single(1)});
    Instance a(file), b(file);
    CHECK(a.add(2) == LibraryWrite::Written);
    CHECK(a.add(3) == LibraryWrite::Written); // its own write is no foreign change

    CHECK(b.add(4) == LibraryWrite::Changed && !b.err.empty());
    CHECK(patches_in(file).size() == 3); // not written
    CHECK(b.cur.size() == 3 && same_patch(b.cur[2], single(3)));

    CHECK(b.add(4) == LibraryWrite::Written);
    const auto now = patches_in(file);
    CHECK(now.size() == 4 && same_patch(now[1], single(2)) && same_patch(now[3], single(4)));
    fs::remove_all(dir);
}

// a deleted file holds nothing newer, and this instance's copy is the only one left: it is written again in full. A
// file that is there but cannot be read may hold newer patches: never replaced
TEST(library_edit_of_a_deleted_or_unreadable_file)
{
    const fs::path dir = fresh_dir("vtitests-library-gone"), file = dir / "Bank.mid";
    write_library(file, {single(1)});
    Instance a(file);
    fs::remove(file);
    CHECK(a.add(2) == LibraryWrite::Written);
    CHECK(patches_in(file).size() == 2);

    fs::resize_file(file, ((uintmax_t)64 << 20) + 1); // over the reader's cap: unreadable on every system, root too
    CHECK(a.add(3) == LibraryWrite::Failed && !a.err.empty());
    CHECK(a.cur.size() == 2);
    CHECK_EQ(fs::file_size(file), ((uintmax_t)64 << 20) + 1);
    fs::remove_all(dir);
}

// the RAM backup adds to the day's library from this: a copy in memory lacked another instance's backups
TEST(library_refresh_takes_the_file_not_the_copy)
{
    const fs::path dir = fresh_dir("vtitests-library-refresh"), file = dir / "RAM Backup.mid";
    write_library(file, {single(1), single(2)});
    PatchLibrary lib;
    lib.path = file.string(), lib.dumps = {single(1)};
    CHECK(refresh_library(lib) && lib.dumps.size() == 2 && same_patch(lib.dumps[1], single(2)));
    fs::remove(file);
    CHECK(refresh_library(lib) && lib.dumps.size() == 2); // gone: the copy is the only one left
    fs::create_directories(file);
    CHECK(!refresh_library(lib) && lib.dumps.size() == 2);
    fs::remove_all(dir);
}

// security review C2 (2026-12-18): dumps the loader skips (damaged, unknown version) were gone with the first edit.
// The original stays beside the library, once, not listed and never written over
TEST(library_first_rewrite_keeps_the_file_with_skipped_dumps)
{
    const fs::path dir = fresh_dir("vtitests-library-bak"), file = dir / "Mixed.mid", bak = dir / "Mixed.mid.bak";
    Dump foreign = single(1), cut = single(2);
    foreign[9] = 127; // a version we know no format for
    cut.resize(300);  // the file ends inside this dump
    Dump raw = single(0);
    raw.insert(raw.end(), foreign.begin(), foreign.end());
    write_file(file, raw);
    Instance a(file);
    CHECK(a.add(3) == LibraryWrite::Written);
    CHECK(fs::exists(bak) && read_file(bak) == raw);
    CHECK(a.add(4) == LibraryWrite::Written);
    CHECK(read_file(bak) == raw && !fs::exists(dir / "Mixed.mid.2.bak")); // once
    CHECK(load_libraries(dir.string()).size() == 1);

    Dump other = single(5); // another damaged file under the same name: the first backup stays
    other.insert(other.end(), cut.begin(), cut.end());
    write_file(file, other);
    Instance b(file);
    CHECK(b.add(6) == LibraryWrite::Written);
    CHECK(read_file(bak) == raw);
    CHECK(fs::exists(dir / "Mixed.mid.2.bak") && read_file(dir / "Mixed.mid.2.bak") == other);

    write_library(dir / "Clean.mid", {single(1)});
    Instance c(dir / "Clean.mid");
    CHECK(c.add(2) == LibraryWrite::Written && !fs::exists(dir / "Clean.mid.bak")); // nothing to lose
    fs::remove_all(dir);
}

// the same for SysEx that is no patch (a multi, another maker's dump): saving writes patches only. Our own files have
// none, whatever their size: 120 patches give a track length with the byte 0xF7 in it
TEST(library_first_rewrite_keeps_the_file_with_other_sysex)
{
    const fs::path dir = fresh_dir("vtitests-library-other"), file = dir / "Multi.mid";
    Dump raw = single(0);
    const Dump multi = {0xF0, 0x00, 0x20, 0x33, 0x01, 0x00, 0x11, 0x01, 0x05, 0x00, 0xF7};
    raw.insert(raw.end(), multi.begin(), multi.end());
    write_file(file, raw);
    Instance a(file);
    CHECK(a.lib.skipped == 0); // not a patch: not in the skipped count
    CHECK(a.add(3) == LibraryWrite::Written);
    CHECK(fs::exists(dir / "Multi.mid.bak") && read_file(dir / "Multi.mid.bak") == raw);

    write_library(dir / "Own.mid", std::vector<Dump>(120, single(1)));
    Instance b(dir / "Own.mid");
    CHECK(b.add(2) == LibraryWrite::Written && !fs::exists(dir / "Own.mid.bak"));
    fs::remove_all(dir);
}

#ifndef _WIN32
// no backup, no rewrite: the disk has room for the rewritten library but not for the larger original
TEST(library_edit_refused_when_the_backup_cannot_be_written)
{
    const fs::path dir = fresh_dir("vtitests-library-nobak"), file = dir / "Mixed.mid";
    Dump raw = single(0), bad = single(1);
    bad[9] = 127;
    for (int i = 0; i < 20; i++)
        raw.insert(raw.end(), bad.begin(), bad.end());
    write_file(file, raw);
    Instance a(file);
    const std::vector<Dump> before = a.cur;
    struct rlimit was, small;
    getrlimit(RLIMIT_FSIZE, &was);
    void (*was_sig)(int) = signal(SIGXFSZ, SIG_IGN);
    small = was, small.rlim_cur = 5000;
    setrlimit(RLIMIT_FSIZE, &small);
    const LibraryWrite r = a.add(2);
    setrlimit(RLIMIT_FSIZE, &was);
    signal(SIGXFSZ, was_sig);
    CHECK(r == LibraryWrite::Failed && !a.err.empty());
    CHECK(a.cur == before && read_file(file) == raw);
    CHECK(!fs::exists(dir / "Mixed.mid.bak"));
    fs::remove_all(dir);
}
#endif
