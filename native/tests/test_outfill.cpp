// The brokers' audio OUT source (outfill.h): playback waits for a pre-fill, ends on a dry ring, and drops the oldest
// frames when the writer got too far ahead (review A11: one copy for both brokers). Hardware-free.
#include "check.h"
extern "C" {
#include "outfill.h"
}

TEST(outfill_waits_for_the_prefill_then_plays)
{
    vti_outfill s{};
    int64_t r = 0;
    CHECK_EQ(vti_outfill_take(&s, VTI_OUT_PREFILL - 1, &r, 64), 0u); // not enough yet: silence
    CHECK_EQ(r, 0);
    CHECK_EQ(vti_outfill_take(&s, VTI_OUT_PREFILL, &r, 64), 64u);
    CHECK_EQ(s.playing, 1);
}

TEST(outfill_dry_ring_counts_an_underrun_and_refills)
{
    vti_outfill s{};
    int64_t r = 0;
    CHECK_EQ(vti_outfill_take(&s, VTI_OUT_PREFILL, &r, VTI_OUT_PREFILL + 10), (uint32_t)VTI_OUT_PREFILL);
    CHECK_EQ(s.underruns, 1u);
    CHECK_EQ(s.playing, 0);
}

// A writer that stays too far ahead (after a stall) for a whole window is cut back to the prefill.
TEST(outfill_drops_the_oldest_when_far_ahead)
{
    vti_outfill s{};
    int64_t r = 0, w = VTI_OUT_MAX + 100;
    uint64_t taken = 0;
    while (taken < 2 * VTI_OUT_WINDOW && !s.dropped) { // the writer keeps its lead: one packet in, one out
        taken += vti_outfill_take(&s, w, &r, 44);
        r += 44, w += 44;
    }
    CHECK(s.dropped > 0);
    CHECK_EQ(w - r, (int64_t)VTI_OUT_PREFILL);
    CHECK_EQ(s.underruns, 0u);
}

// ASIO at 2048 frames (E664): a block of 2048 lands on a 512 cushion, then the broker takes 44 per packet until the
// next block. The peak right after a write (2560) is no excess latency. Bug caught: every write was cut back to the
// prefill (2048 limit on the peak), so the queue ran dry before each next block - the Virus' outputs were chopped.
TEST(outfill_large_blocks_on_a_cushion_play_through)
{
    vti_outfill s{};
    int64_t r = 0, w = VTI_OUT_PREFILL; // the driver's silence before its first block
    const int block = 2048;
    int64_t played = 0, next = 0;
    for (int i = 0; i < 400; i++) { // ~18 blocks
        if (played >= next)
            w += block, next += block;
        const uint32_t n = vti_outfill_take(&s, w, &r, 44);
        r += n, played += 44;
    }
    CHECK_EQ(s.dropped, 0u);
    CHECK_EQ(s.underruns, 0u);
}

TEST(outfill_writer_restart_resynchronises)
{
    vti_outfill s{};
    s.playing = 1;
    int64_t r = 5000;
    CHECK_EQ(vti_outfill_take(&s, 100, &r, 64), 0u); // write index went back
    CHECK_EQ(r, 100);
    CHECK_EQ(s.playing, 0);
}

// The ASIO driver and the broker together (E664): the Virus' input arrives in 176-frame pieces, the driver writes one
// buffer when a whole one came in, with asio_out_pad's silence first when the queue is empty; the broker takes 44
// frames per packet. At 256 and at 2048 frames the outputs never run dry and keep about the 512 the driver reports
// as output latency. Bug caught: at 2048 the first block started playing at once (cushion 0), so the queue was
// empty before every later block ("out queued 0..108" in the win11 VM) and late pieces left gaps.
#include "device/asioclock.h"
TEST(outfill_asio_writes_keep_a_cushion_at_every_buffer_size)
{
    for (const long bs : {256L, 2048L}) {
        vti_outfill s{};
        int64_t r = 0, w = 0, in = 0, pos = 0, qmin = INT64_MAX;
        for (int64_t t = 0; t < 400000; t += 44) {
            if (t % 176 == 0)
                in += 176;
            while (in - pos >= bs) {
                const int64_t q = w - r;
                if (t > 44100)
                    qmin = std::min(qmin, q);
                w += vti::asio_out_pad(q) + bs, pos += bs;
            }
            r += vti_outfill_take(&s, w, &r, 44);
        }
        CHECK_EQ(s.underruns, 0u);
        CHECK_EQ(s.dropped, 0u);
        CHECK(qmin >= VTI_OUT_PREFILL - 176 && qmin <= VTI_OUT_PREFILL + 176);
    }
}
