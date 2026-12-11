// `tirevive-broker -free-midi-in` (#64): Linux' snd-usb-audio links the Virus at every probe, so the unlink must come after
// all five interfaces are taken and nothing may give them back. Hardware-free: the order, and that a refused claim
// (a running broker holds 3 and 4) sends nothing and detaches nothing else.
#include "check.h"
extern "C" {
#include "freemidi.h"
#include "seqretry.h"
}
#include <cerrno>
#include <string>

struct rec {
    std::string calls;
    int refuse = -1;   // this interface's claim fails
    int unbound = -1;  // no kernel driver on this interface: detach fails (LIBUSB_ERROR_NOT_FOUND, e.g. a broker's claim)
    int unlink_err = 0;
};
static int rec_detach(void *ctx, int i)
{
    rec *r = (rec *)ctx;
    r->calls += "d" + std::to_string(i);
    return i == r->unbound ? -5 : 0;
}
static int rec_claim(void *ctx, int i)
{
    rec *r = (rec *)ctx;
    r->calls += "c" + std::to_string(i);
    return i == r->refuse ? -6 : 0; // LIBUSB_ERROR_BUSY
}
static int rec_unlink(void *ctx) { ((rec *)ctx)->calls += "U"; return ((rec *)ctx)->unlink_err; }
static int rec_release(void *ctx, int i) { ((rec *)ctx)->calls += "r" + std::to_string(i); return 0; }
static int rec_attach(void *ctx, int i) { ((rec *)ctx)->calls += "a" + std::to_string(i); return 0; }
static const vti_freemidi_ops ops = {rec_detach, rec_claim, rec_unlink, rec_release, rec_attach};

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
    r.unbound = 3; // the broker's usbfs claim, not a kernel driver: nothing detached, nothing to give back
    CHECK(vti_free_midi_in(&ops, &r) == -6);
    CHECK(r.calls == "d3c3");
}

TEST(freemidi_late_refusal_releases_what_it_took)
{
    rec r;
    r.refuse = 1;
    CHECK(vti_free_midi_in(&ops, &r) == -6);
    CHECK(r.calls == "d3c3d4c4d0c0d1c1r3r4r0a3a4a0a1"); // every detached interface gets its driver back
}

TEST(freemidi_failed_unlink_reattaches_the_kernel_driver)
{
    // review finding 9: a failed unlink (e.g. the wrong transfer type on a Snow, E387) must not leave the Virus without
    // snd-usb-audio until a replug
    rec r;
    r.unlink_err = -1; // LIBUSB_ERROR_IO
    r.unbound = 2;     // never had a driver: not attached either
    CHECK(vti_free_midi_in(&ops, &r) == -1);
    CHECK(r.calls == "d3c3d4c4d0c0d1c1d2c2Ur3r4r0r1r2a3a4a0a1");
}

// the plug-in/start trigger: wait until snd-usb-audio holds interface 4 (its last probe, each probe links again)
struct waiter {
    int bound_after = 0, asked = 0, naps = 0;
};
static int w_bound(void *ctx, int i)
{
    waiter *w = (waiter *)ctx;
    CHECK(i == 4);
    return ++w->asked > w->bound_after ? 1 : 0;
}
static void w_nap(void *ctx) { ((waiter *)ctx)->naps++; }

TEST(freemidi_wait_returns_once_the_kernel_holds_4)
{
    waiter w;
    w.bound_after = 3;
    CHECK(vti_wait_kernel_bound(w_bound, w_nap, &w, 100) == 1);
    CHECK(w.naps == 3);
}

TEST(freemidi_wait_gives_up_after_its_tries)
{
    waiter w; // snd-usb-audio not loaded or blacklisted: unlink anyway after the wait
    w.bound_after = 1000;
    CHECK(vti_wait_kernel_bound(w_bound, w_nap, &w, 5) == 0);
    CHECK(w.naps == 5);
}

TEST(freemidi_exit_code_no_virus_is_fine_only_for_auto)
{
    // #64: install.sh and the login start run the unit with the Virus off; that must not be a failed unit
    CHECK(vti_free_midi_in_exit(VTI_FREEMIDI_NO_VIRUS, 1) == 0);
    CHECK(vti_free_midi_in_exit(VTI_FREEMIDI_NO_VIRUS, 0) == 1); // the manual command says it did nothing
    CHECK(vti_free_midi_in_exit(0, 0) == 0 && vti_free_midi_in_exit(0, 1) == 0);
    CHECK(vti_free_midi_in_exit(-1, 1) == 1 && vti_free_midi_in_exit(-1, 0) == 1); // libusb errors stay failures
    // #64 (E643): BUSY = a running broker holds the Virus (a session, or ctrl-cc keeps it): nothing to do for the
    // auto start; the manual command still says it did nothing
    CHECK(vti_free_midi_in_exit(-6, 1) == 0 && vti_free_midi_in_exit(-6, 0) == 1);
}

// #70 (E643): the broker opens /dev/snd/seq at sign-in a moment before logind gives the user access; those errors are
// worth another try, anything else is not
TEST(seq_open_retry_only_for_access)
{
    CHECK(vti_seq_open_retry(EACCES) && vti_seq_open_retry(EPERM) && vti_seq_open_retry(ENOENT));
    CHECK(!vti_seq_open_retry(ENODEV) && !vti_seq_open_retry(EINVAL) && !vti_seq_open_retry(0));
}

// #70 (E643): the retry loop itself. A fake open that fails `fails` times with `err`, then works; naps counted
struct seqfake {
    int fails, err, tries = 0, naps = 0;
};
static int seq_try(void *c, int quiet)
{
    seqfake *f = (seqfake *)c;
    (void)quiet;
    return f->tries++ < f->fails ? f->err : 0;
}
static void seq_nap(void *c) { ((seqfake *)c)->naps++; }

TEST(seq_wait_retries_until_access_comes)
{
    seqfake f{2, EACCES}; // the session's ACL arrives after two more tries
    CHECK(vti_seq_wait(seq_try, seq_nap, &f, EACCES) == 1);
    CHECK(f.tries == 3 && f.naps == 3);
}

TEST(seq_wait_gives_up_on_an_error_that_will_not_change)
{
    seqfake f{0, 0};
    CHECK(vti_seq_wait(seq_try, seq_nap, &f, ENODEV) == 0); // no sequencer device: no tries, no naps
    CHECK(f.tries == 0 && f.naps == 0);
    seqfake g{5, EINVAL}; // access came, then the open fails for another reason: stop there
    CHECK(vti_seq_wait(seq_try, seq_nap, &g, EACCES) == 0);
    CHECK(g.tries == 1 && g.naps == 1);
}

TEST(seq_wait_after_a_first_success_does_nothing)
{
    seqfake f{0, 0};
    CHECK(vti_seq_wait(seq_try, seq_nap, &f, 0) == 1);
    CHECK(f.tries == 0 && f.naps == 0);
}
