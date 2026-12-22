// The writer thread of the plug-in's log (src/device/logwriter.h, audit 2026-12-22 #7). The disk is a fake that
// stands still until the test lets it go; no test depends on how long anything takes.
#include "check.h"
#include "device/logwriter.h"
#include <atomic>
#include <condition_variable>
#include <fstream>
#include <memory>
#include <mutex>
#include <thread>

using namespace vti;
namespace fs = std::filesystem;
using Lines = std::vector<std::string>;

namespace {
struct SlowDisk {
    std::mutex mu;
    std::condition_variable cv;
    bool open = false, reached = false, on_caller = false;
    Lines lines;
    const std::thread::id caller = std::this_thread::get_id();

    LogWriter::Sink sink()
    {
        return [this](const std::string &l) {
            std::unique_lock<std::mutex> lk(mu);
            reached = true;
            cv.notify_all();
            if (std::this_thread::get_id() == caller)
                on_caller = true; // waiting here would hang the test instead of failing it
            else
                cv.wait(lk, [this] { return open; });
            lines.push_back(l);
        };
    }
    void wait_reached()
    {
        std::unique_lock<std::mutex> lk(mu);
        cv.wait(lk, [this] { return reached; });
    }
    void let_go()
    {
        std::lock_guard<std::mutex> lk(mu);
        open = true;
        cv.notify_all();
    }
    Lines written()
    {
        std::lock_guard<std::mutex> lk(mu);
        return lines;
    }
};

// lets the disk go once `go` is set, a little later: the main thread is then inside the call under test
std::thread release_later(SlowDisk &disk, std::atomic<bool> &go)
{
    return std::thread([&] {
        while (!go)
            std::this_thread::yield();
        for (int i = 0; i < 20000; i++)
            std::this_thread::yield();
        disk.let_go();
    });
}

Lines file_lines(const fs::path &p)
{
    std::ifstream f(p);
    Lines v;
    for (std::string l; std::getline(f, l);)
        v.push_back(l);
    return v;
}
} // namespace

// the bug: each line opened, wrote and closed the file on the thread that sends the notes
TEST(logwriter_push_returns_while_the_disk_stands_still)
{
    SlowDisk disk;
    LogWriter w(disk.sink());
    w.push("a\n");
    disk.wait_reached(); // written promptly: the push alone wakes the writer
    w.push("b\n");       // a push that waited for the disk would never come back
    CHECK(!disk.on_caller);
    CHECK(disk.written().empty());
    disk.let_go();
}

// the bug: the lines of the close (RAM writes cut short, the close sequence) missing after a normal shutdown
TEST(logwriter_the_end_writes_every_line_in_order)
{
    SlowDisk disk;
    std::atomic<bool> closing{false};
    std::thread t = release_later(disk, closing);
    Lines want;
    {
        LogWriter w(disk.sink());
        for (int i = 0; i < 100; i++) {
            want.push_back("line " + std::to_string(i) + "\n");
            w.push(want.back());
            if (i == 0)
                disk.wait_reached(); // the rest is still queued when the end comes
        }
        closing = true;
    }
    t.join();
    CHECK(disk.written() == want);
}

// the bugs: a queue that grows without end on a hanging disk; lines gone without a trace, or with it in the wrong place
TEST(logwriter_a_full_queue_says_how_many_lines_are_lost_and_where)
{
    SlowDisk disk;
    LogWriter w(disk.sink(), 3);
    w.push("a\n");
    disk.wait_reached(); // "a" is with the disk, the queue is empty
    for (const char *l : {"b\n", "c\n", "d\n", "lost 1\n", "lost 2\n"})
        w.push(l);
    disk.let_go();
    w.flush();
    w.push("e\n");
    w.flush();
    const Lines got = disk.written();
    CHECK_EQ(got.size(), 6u);
    if (got.size() != 6)
        return;
    CHECK((Lines(got.begin(), got.begin() + 4) == Lines{"a\n", "b\n", "c\n", "d\n"}));
    CHECK(got[4].find(" 2 log line(s) lost") != std::string::npos && got[4].back() == '\n');
    CHECK(got[5] == "e\n");
}

// the bug: "Prepare a Bug Report" reads diag.log while the newest line is still on its way to the disk
TEST(logwriter_flush_waits_for_the_line_being_written)
{
    SlowDisk disk;
    LogWriter w(disk.sink());
    std::atomic<bool> flushing{false};
    std::thread t = release_later(disk, flushing);
    w.push("newest\n");
    disk.wait_reached(); // out of the queue, not yet on the disk
    flushing = true;
    w.flush();
    CHECK((disk.written() == Lines{"newest\n"}));
    t.join();
}

// the bugs: a long session's log grows without end, or the rotation loses the line that triggers it
TEST(logwriter_file_sink_rotates_between_two_lines)
{
    const fs::path dir = check::temp("vti-logwriter");
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path log = dir / "diag.log";
    {
        LogWriter w(log_file_sink(log.string(), 20));
        for (const char *l : {"line one\n", "line two\n", "line 3\n", "line 4\n"})
            w.push(l);
    }
    CHECK((file_lines(dir / "diag.log.1") == Lines{"line one", "line two", "line 3"}));
    CHECK((file_lines(log) == Lines{"line 4"}));
    fs::remove_all(dir);
}
