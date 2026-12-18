// Nerd mode's live view and recording (ccapp/nerdlive.h) against a fake broker. POSIX only, as the fake broker.
#include "check.h"
#ifndef _WIN32
#include "../ccapp/nerdlive.h"
#include "fakebroker.h"
#include <fstream>
#include <sstream>

using namespace vti;

namespace {
int line_count(tirevive::Live &live, std::string *status = nullptr)
{
    std::string s;
    uint64_t serial;
    const int n = live.count(true, s, serial);
    if (status)
        *status = s;
    return n;
}
std::string slurp(const std::string &path)
{
    std::ostringstream o;
    o << std::ifstream(path).rdbuf();
    return o.str();
}
} // namespace

// the tab left and opened again while the first connection was still being made: the first one saw the second's
// "running" and stayed connected next to it
TEST(nerdlive_a_restart_while_connecting_ends_the_first_connection)
{
    FakeBroker fb;
    fb.present = false; // Broker::open then waits a second for the Virus
    tirevive::Live live(fb.path);
    live.start();
    CHECK(eventually([&] { return !fb.messages(VTIMSG_HELLO).empty(); }, 5000));
    live.stop();
    live.start();
    CHECK(eventually([&] { return fb.client_gone.load(); }, 6000));
}

TEST(nerdlive_a_lost_broker_ends_the_recording_and_says_so)
{
    const std::string path =
        (std::filesystem::temp_directory_path() / ("vtitests-nerdlive-" + std::to_string(getpid()) + ".txt")).string();
    auto fb = std::make_unique<FakeBroker>();
    tirevive::Live live(fb->path);
    CHECK(live.start_record(path, "test"));
    CHECK(eventually([&] { return line_count(live) == 1; }, 5000)); // the fake broker's "hi"
    CHECK(live.recording());
    fb->stop();
    CHECK(eventually([&] { return !live.recording(); }, 5000));
    const std::string text = slurp(path);
    CHECK(text.find("log     hi\nENDED: the connection to the broker was lost here\n---- summary ----\n") !=
          std::string::npos);
    std::string status;
    line_count(live, &status);
    CHECK(status.find("lost, the recording ended there") != std::string::npos);
    // coming back to the view connects again
    fb.reset(); // before the next one: it removes the socket's path
    fb = std::make_unique<FakeBroker>();
    live.start();
    CHECK(eventually([&] { return line_count(live) == 2; }, 5000));
    std::filesystem::remove(path);
}

#ifdef __linux__
// review item 41: "Recording saved" also when nothing reached the disk
TEST(nerdlive_a_full_disk_is_told_when_the_recording_stops)
{
    FakeBroker fb;
    tirevive::Live live(fb.path);
    CHECK(live.start_record("/dev/full", "test"));
    CHECK(eventually([&] { return line_count(live) == 1; }, 5000));
    CHECK(!live.stop_record());
    CHECK(live.stop_record()); // none running
}
#endif

TEST(nerdlive_a_recording_that_cannot_be_written_leaves_the_live_view_on)
{
    FakeBroker fb;
    tirevive::Live live(fb.path);
    live.start();
    CHECK(eventually([&] { return line_count(live) == 1; }, 5000));
    CHECK(!live.start_record("/nonexistent-folder/capture.txt", "test"));
    CHECK(!live.recording());
    fb.reply(VTIMSG_OBS_LOG, Bytes{'h', 'o'});
    CHECK(eventually([&] { return line_count(live) == 2; }, 5000));
}
#endif
