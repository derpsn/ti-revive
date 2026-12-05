// `vtibroker -free-midi-in` (#64): Linux' snd-usb-audio links the Virus at every probe, so the unlink must come after
// all five interfaces are taken and nothing may give them back. Hardware-free: the order, and that a refused claim
// (a running broker holds 3 and 4) sends nothing and detaches nothing else.
#include "check.h"
extern "C" {
#include "freemidi.h"
}
#include <string>

struct rec {
    std::string calls;
    int refuse = -1; // this interface's claim fails
};
static int rec_detach(void *ctx, int i) { ((rec *)ctx)->calls += "d" + std::to_string(i); return 0; }
static int rec_claim(void *ctx, int i)
{
    rec *r = (rec *)ctx;
    r->calls += "c" + std::to_string(i);
    return i == r->refuse ? -6 : 0; // LIBUSB_ERROR_BUSY
}
static int rec_unlink(void *ctx) { ((rec *)ctx)->calls += "U"; return 0; }
static int rec_release(void *ctx, int i) { ((rec *)ctx)->calls += "r" + std::to_string(i); return 0; }
static const vti_freemidi_ops ops = {rec_detach, rec_claim, rec_unlink, rec_release};

TEST(freemidi_unlinks_after_all_claims)
{
    rec r;
    CHECK(vti_free_midi_in(&ops, &r) == 0);
    CHECK(r.calls == "d3c3d4c4d0c0d1c1d2c2Ur3r4r0r1r2");
}

TEST(freemidi_busy_broker_sends_nothing)
{
    rec r;
    r.refuse = 3;
    CHECK(vti_free_midi_in(&ops, &r) == -6);
    CHECK(r.calls == "d3c3");
}

TEST(freemidi_late_refusal_releases_what_it_took)
{
    rec r;
    r.refuse = 1;
    CHECK(vti_free_midi_in(&ops, &r) == -6);
    CHECK(r.calls == "d3c3d4c4d0c0d1c1r3r4r0");
}
