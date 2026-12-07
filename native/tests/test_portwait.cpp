// What the Windows port helper does with a program's MIDI while no broker is there (portwait.h, #65): it holds the
// frames, asks for one broker start (again only after 10 s), and hands them on in order once a broker is there.
// Hardware-free.
#include "check.h"
#include <vector>
extern "C" {
#include "portwait.h"
}

namespace {
typedef std::vector<uint8_t> bytes;
std::vector<bytes> flush(vti_portwait *w, uint32_t now_ms)
{
    std::vector<bytes> out;
    vti_portwait_flush(
        w, [](void *u, const uint8_t *f, int n) { ((std::vector<bytes> *)u)->push_back(bytes(f, f + n)); }, &out,
        now_ms);
    return out;
}
} // namespace

TEST(portwait_first_frame_starts_one_broker)
{
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t on[] = {1, 0x90, 60, 100}, off[] = {1, 0x80, 60, 0};
    CHECK(vti_portwait_hold(&w, on, 4, 1000) == 1); // start one
    CHECK(vti_portwait_hold(&w, off, 4, 1200) == 0); // already starting
    const auto out = flush(&w, 1500); // one piece: the pipe is a byte stream of frames
    CHECK(out.size() == 1 && out[0] == bytes({1, 0x90, 60, 100, 1, 0x80, 60, 0}));
    CHECK(flush(&w, 1500).empty()); // handed on once
    CHECK(vti_portwait_hold(&w, on, 4, 1300) == 1); // that broker left later: the next frame starts a new one
}

TEST(portwait_retries_after_10_s_and_drops_the_stale_frames)
{
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t on[] = {1, 0x90, 60, 100}, on2[] = {1, 0x90, 62, 100};
    CHECK(vti_portwait_hold(&w, on, 4, 0) == 1);
    CHECK(vti_portwait_hold(&w, on, 4, 10000) == 0);
    CHECK(vti_portwait_hold(&w, on2, 4, 10001) == 1); // no broker came: try again, without notes 10 s old
    CHECK(w.dropped == 2);
    const auto out = flush(&w, 10002);
    CHECK(out.size() == 1 && out[0] == bytes(on2, on2 + 4));
}

TEST(portwait_full_drops_new_frames_whole)
{
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t f[] = {1, 0xF8};
    for (int i = 0; i < (int)sizeof w.buf / 2; i++)
        vti_portwait_hold(&w, f, 2, 5);
    CHECK(w.len == (int)sizeof w.buf && w.dropped == 0);
    const uint8_t on[] = {1, 0x90, 60, 100};
    CHECK(vti_portwait_hold(&w, on, 4, 6) == 0 && w.dropped == 1); // whole frames only: no half note in the pipe
    CHECK(flush(&w, 7)[0].size() == sizeof w.buf);
}

TEST(portwait_flush_drops_frames_older_than_10_s)
{
    // the broker start failed and no further frame came: a broker minutes later must not play the old note-on
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t on[] = {1, 0x90, 60, 100};
    CHECK(vti_portwait_hold(&w, on, 4, 0) == 1);
    CHECK(flush(&w, 11000).empty());
    CHECK(w.dropped == 1 && w.len == 0 && w.frames == 0 && !w.starting);
    CHECK(vti_portwait_hold(&w, on, 4, 11100) == 1); // reset as after a normal flush: the next frame starts one
}

TEST(portwait_flush_within_10_s_hands_on)
{
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t on[] = {1, 0x90, 60, 100};
    CHECK(vti_portwait_hold(&w, on, 4, 0) == 1);
    const auto out = flush(&w, 5000);
    CHECK(out.size() == 1 && out[0] == bytes(on, on + 4) && w.dropped == 0);
}
