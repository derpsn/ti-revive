// out2route.h: where USB 2 goes when the host gives no usable Out 2 (#74: Maschine 3 passes Out 1 only and Out 1
// stayed silent, because the block was skipped without two output buses).
#include "check.h"
#include "device/out2route.h"

using namespace vti;

namespace {
float L[64], R[64], SL[64], SR[64];
}

TEST(out2route_a_usable_out2_gets_usb2)
{
    float *bus[2] = {L, R}, *dst[2] = {nullptr, nullptr};
    CHECK(usb2_target(bus, 2, SL, SR, 64, 64, dst));
    CHECK(dst[0] == L);
    CHECK(dst[1] == R);
}

// the bug of #74: each of these hosts got no audio at all, also not on Out 1
TEST(out2route_without_a_usable_out2_usb2_goes_to_the_spare)
{
    float *half[2] = {L, nullptr}, *none[2] = {nullptr, nullptr}, *full[2] = {L, R};
    struct {
        const char *host;
        float **out2;
        int channels;
    } rows[] = {{"Out 1 only", nullptr, 0},
                {"Out 2 without channels", full, 0},
                {"Out 2 mono", full, 1},
                {"Out 2 with null buffers", none, 2},
                {"Out 2 with one null buffer", half, 2}};
    for (auto &r : rows) {
        float *dst[2] = {nullptr, nullptr};
        if (!usb2_target(r.out2, r.channels, SL, SR, 64, 64, dst) || dst[0] != SL || dst[1] != SR) {
            printf("  %s: USB 2 not in the spare\n", r.host);
            CHECK(false);
        }
    }
}

// a block larger than announced in setupProcessing: writing it would run past the spare
TEST(out2route_a_block_larger_than_the_spare_stays_silent)
{
    float *dst[2] = {nullptr, nullptr};
    CHECK(usb2_target(nullptr, 0, SL, SR, 64, 64, dst)); // exactly the spare: fits
    CHECK(!usb2_target(nullptr, 0, SL, SR, 64, 65, dst));
    CHECK(!usb2_target(nullptr, 0, nullptr, nullptr, 0, 32, dst)); // before setupProcessing: no spare yet
    float *bus[2] = {L, R};
    CHECK(usb2_target(bus, 2, SL, SR, 64, 65, dst)); // a real Out 2 needs no spare
    CHECK(dst[0] == L);
}
