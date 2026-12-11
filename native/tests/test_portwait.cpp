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
    const int room = (int)sizeof w.buf - VTI_PORTWAIT_VOID_LEN; // the end is kept for the two F4 frames
    for (int i = 0; i < room / 2; i++)
        vti_portwait_hold(&w, f, 2, 5);
    CHECK(w.len == room && w.dropped == 0);
    const uint8_t on[] = {1, 0x90, 60, 100};
    CHECK(vti_portwait_hold(&w, on, 4, 6) == 0 && w.dropped == 1); // whole frames only: no half note in the pipe
    CHECK(flush(&w, 7)[0].size() == sizeof w.buf);
}

TEST(portwait_after_a_dropped_frame_drops_every_later_one)
{
    // Bug (review 2026-12-10 #1): each frame was dropped alone, so a short SysEx tail (.. F7) after a dropped frame
    // still fit and portout.h spliced the start of one SysEx to the end of another. Once full, nothing more is held
    // until the flush, and two F4 frames (both ports) void a SysEx left open in the held bytes.
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t clock[] = {0xA0, 1, 0xF8};
    const int room = (int)sizeof w.buf - VTI_PORTWAIT_VOID_LEN;
    while (w.len < room - 4)
        vti_portwait_hold(&w, clock, 3, 5);
    const int held = w.len;
    CHECK(held == room - 4); // room for one more 4-byte frame, not for 5 bytes
    const uint8_t five[] = {0xA1, 3, 0x10, 0x20, 0x30}, tail[] = {0xA1, 2, 0x30, 0xF7};
    CHECK(vti_portwait_hold(&w, five, 5, 6) == 0 && w.dropped == 1);
    CHECK(vti_portwait_hold(&w, tail, 4, 7) == 0 && w.dropped == 2); // would fit, must not
    const bytes want_void = {0xA0, 1, 0xF4, 0xA1, 1, 0xF4};
    const auto out = flush(&w, 8);
    CHECK(out.size() == 1 && (int)out[0].size() == held + 6);
    CHECK(bytes(out[0].end() - 6, out[0].end()) == want_void);
    CHECK(vti_portwait_hold(&w, tail, 4, 9) == 1 && w.len == 4); // after the flush frames are held again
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

TEST(portwait_queue_sends_in_order_and_takes_frames_again_once_empty)
{
    // the POSIX sign-in helper's queue to a broker that reads slowly (review 2026-12-10 #9): what the socket took
    // leaves the front; while frames were dropped for room nothing new is queued until the void frames went out
    static vti_portwait w;
    vti_portwait_init(&w);
    const uint8_t clock[] = {0xA0, 1, 0xF8}, on[] = {0xA1, 3, 0x90, 60, 100};
    const int room = (int)sizeof w.buf - VTI_PORTWAIT_VOID_LEN;
    while (w.len < room - 4)
        CHECK(vti_portwait_add(&w, clock, 3) == 1);
    CHECK(vti_portwait_add(&w, on, 5) == 0); // full: dropped, the F4 frames follow the last clock
    vti_portwait_took(&w, 3000);
    CHECK(w.len == room - 4 + 6 - 3000 && w.buf[0] == 0xA0 && w.buf[2] == 0xF8);
    CHECK(vti_portwait_add(&w, on, 5) == 0 && w.dropped == 2); // room again, but the F4 frames are still queued
    vti_portwait_took(&w, w.len);
    CHECK(w.len == 0);
    CHECK(vti_portwait_add(&w, on, 5) == 1 && w.len == 5 && w.buf[2] == 0x90);
    vti_portwait_took(&w, 2); // a partial send: the frame's rest stays first
    CHECK(w.len == 3 && w.buf[0] == 0x90 && w.buf[2] == 100);
}
