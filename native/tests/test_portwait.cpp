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
std::vector<bytes> flush(vti_portwait *w)
{
    std::vector<bytes> out;
    vti_portwait_flush(
        w, [](void *u, const uint8_t *f, int n) { ((std::vector<bytes> *)u)->push_back(bytes(f, f + n)); }, &out);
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
    const auto out = flush(&w); // one piece: the pipe is a byte stream of frames
    CHECK(out.size() == 1 && out[0] == bytes({1, 0x90, 60, 100, 1, 0x80, 60, 0}));
    CHECK(flush(&w).empty()); // handed on once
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
    const auto out = flush(&w);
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
    CHECK(flush(&w)[0].size() == sizeof w.buf);
}
