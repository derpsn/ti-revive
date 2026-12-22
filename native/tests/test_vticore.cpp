// The Linux broker's device access (src/broker/vticore.c) against a stub libusb: how often the port is reset.
// Own binary (coretests) like vlatests: the stubs replace libusb's functions, nothing here links the real library.
#include "check.h"
#include <libusb.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>
extern "C" {
#include "devslot.h"
#include "vticore.h"
}

namespace {
std::mutex mu;
std::vector<libusb_transfer *> submitted, pending;
std::atomic<int> resets{0}, writes{0}, releases{0};
std::atomic<int> closes{0}, exits{0}, audio_releases{0};
libusb_transfer *lost = nullptr; // mu: cancelled at a close, but it never comes back
std::atomic<bool> lose{false};   // the next cancelled transfer is lost
std::atomic<bool> fail_write{false};
std::atomic<int> refuse{0}; // this many OUT transfers time out (NAKed by a busy Virus)
std::string out;            // the bytes of every OUT transfer tried, only the opening thread writes
// Virus 4 of four: its reset stamp is not the one of the user's own broker (slot 1)
libusb_device *list4[] = {(libusb_device *)0x10, (libusb_device *)0x20, (libusb_device *)0x30, (libusb_device *)0x40, nullptr};
void on_rx(void *, uint8_t, const uint8_t *, int) {}
} // namespace

extern "C" {
int LIBUSB_CALL libusb_init(libusb_context **) { return 0; }
void LIBUSB_CALL libusb_exit(libusb_context *) { exits++; }
const char *LIBUSB_CALL libusb_error_name(int) { return "stub"; }
ssize_t LIBUSB_CALL libusb_get_device_list(libusb_context *, libusb_device ***l) { *l = list4; return 4; }
void LIBUSB_CALL libusb_free_device_list(libusb_device **, int) {}
int LIBUSB_CALL libusb_get_device_descriptor(libusb_device *, struct libusb_device_descriptor *d)
{
    *d = {};
    d->idVendor = VTI_VID, d->idProduct = VTI_PID;
    return 0;
}
uint8_t LIBUSB_CALL libusb_get_bus_number(libusb_device *) { return 1; }
uint8_t LIBUSB_CALL libusb_get_port_number(libusb_device *) { return 0; }
int LIBUSB_CALL libusb_get_port_numbers(libusb_device *d, uint8_t *p, int) { p[0] = (uint8_t)(uintptr_t)d; return 1; }
libusb_device *LIBUSB_CALL libusb_get_parent(libusb_device *) { return nullptr; }
libusb_device *LIBUSB_CALL libusb_get_device(libusb_device_handle *) { return list4[3]; }
int LIBUSB_CALL libusb_open(libusb_device *, libusb_device_handle **h) { *h = (libusb_device_handle *)0x1; return 0; }
void LIBUSB_CALL libusb_close(libusb_device_handle *) { closes++; }
int LIBUSB_CALL libusb_set_auto_detach_kernel_driver(libusb_device_handle *, int) { return 0; }
int LIBUSB_CALL libusb_detach_kernel_driver(libusb_device_handle *, int) { return 0; }
int LIBUSB_CALL libusb_attach_kernel_driver(libusb_device_handle *, int) { return 0; }
int LIBUSB_CALL libusb_kernel_driver_active(libusb_device_handle *, int) { return 0; }
int LIBUSB_CALL libusb_get_active_config_descriptor(libusb_device *, struct libusb_config_descriptor **) { return -1; }
void LIBUSB_CALL libusb_free_config_descriptor(struct libusb_config_descriptor *) {}
int LIBUSB_CALL libusb_claim_interface(libusb_device_handle *, int) { return 0; }
int LIBUSB_CALL libusb_release_interface(libusb_device_handle *, int i)
{
    releases++;
    audio_releases += i < 3;
    return 0;
}
int LIBUSB_CALL libusb_reset_device(libusb_device_handle *) { resets++; return 0; }
int LIBUSB_CALL libusb_clear_halt(libusb_device_handle *, unsigned char) { return 0; }
int LIBUSB_CALL libusb_control_transfer(libusb_device_handle *, uint8_t, uint8_t, uint16_t, uint16_t, unsigned char *, uint16_t len, unsigned) { return len; }
int LIBUSB_CALL libusb_bulk_transfer(libusb_device_handle *, unsigned char, unsigned char *, int n, int *got, unsigned) { *got = n; return 0; }
int LIBUSB_CALL libusb_interrupt_transfer(libusb_device_handle *, unsigned char, unsigned char *d, int n, int *got, unsigned)
{
    writes++;
    out.append((const char *)d, (size_t)n);
    if (refuse > 0) {
        refuse--;
        *got = 0;
        return LIBUSB_ERROR_TIMEOUT;
    }
    *got = fail_write ? 0 : n;
    return fail_write ? LIBUSB_ERROR_IO : 0;
}
struct libusb_transfer *LIBUSB_CALL libusb_alloc_transfer(int) { return (libusb_transfer *)calloc(1, sizeof(libusb_transfer)); }
void LIBUSB_CALL libusb_free_transfer(struct libusb_transfer *t) { free(t); }
int LIBUSB_CALL libusb_submit_transfer(struct libusb_transfer *t)
{
    std::lock_guard<std::mutex> lk(mu);
    submitted.push_back(t);
    return 0;
}
int LIBUSB_CALL libusb_cancel_transfer(struct libusb_transfer *t)
{
    std::lock_guard<std::mutex> lk(mu);
    for (size_t i = 0; i < submitted.size(); i++)
        if (submitted[i] == t) {
            submitted.erase(submitted.begin() + (long)i);
            t->status = LIBUSB_TRANSFER_CANCELLED;
            if (lose.exchange(false)) {
                lost = t;
                return 0;
            }
            pending.push_back(t);
            return 0;
        }
    return LIBUSB_ERROR_NOT_FOUND;
}
int LIBUSB_CALL libusb_handle_events_timeout_completed(libusb_context *, struct timeval *, int *)
{
    std::vector<libusb_transfer *> now;
    {
        std::lock_guard<std::mutex> lk(mu);
        now.swap(pending);
    }
    for (auto *t : now)
        t->callback(t);
    std::this_thread::sleep_for(std::chrono::microseconds(200));
    return 0;
}
}

// review item 16: the broker tries to open a Virus that refuses the handshake again and again; each try ended in a
// port reset, about every 6 s without end (E136, E312: resets close together have hung the Virus)
TEST(vticore_resets_the_port_only_after_a_working_session)
{
    setenv("HOME", "/nonexistent", 1); // not the user's option free-midi-in
    setenv("XDG_CONFIG_HOME", "/nonexistent", 1);
    vti_slot = 4;
    const std::string stamp = "/tmp/tirevive-usbreset-" + std::to_string(getuid()) + "-4";
    unlink(stamp.c_str());
    fail_write = true;
    CHECK(vti_open(on_rx, nullptr) == nullptr);
    CHECK(writes > 0);
    CHECK_EQ(resets.load(), 0);
    CHECK(releases >= 5); // all interfaces back to snd-usb-audio
    fail_write = false;
    vti *v = vti_open(on_rx, nullptr);
    CHECK(v != nullptr);
    vti_close(v);
    CHECK_EQ(resets.load(), 1); // a normal give-back still resets (E113)
    unlink(stamp.c_str());
}

// audit 2026-12-22 #9: with audio transfers still in libusb (vla_stuck_on) the close must not take the handle, the
// context or the audio interfaces from under them, nor reset the port; the MIDI side is still given up
TEST(vticore_close_leaves_a_handle_with_live_transfers_open)
{
    setenv("HOME", "/nonexistent", 1);
    setenv("XDG_CONFIG_HOME", "/nonexistent", 1);
    vti_slot = 4;
    const std::string stamp = "/tmp/tirevive-usbreset-" + std::to_string(getuid()) + "-4";
    unlink(stamp.c_str());
    vti *v = vti_open(on_rx, nullptr);
    CHECK(v != nullptr);
    closes = exits = resets = releases = audio_releases = 0;
    vti_leave_open(v);
    vti_close(v);
    CHECK_EQ(closes.load(), 0);
    CHECK_EQ(exits.load(), 0);
    CHECK_EQ(resets.load(), 0);
    CHECK_EQ(audio_releases.load(), 0);
    CHECK_EQ(releases.load(), 2); // interfaces 3 and 4: the broker can open the Virus again for MIDI
    std::lock_guard<std::mutex> lk(mu);
    CHECK(submitted.empty()); // the MIDI reads are back
    unlink(stamp.c_str());
}

// audit 2026-12-22 #10: the handshake was tried for 30 s without asking whether the broker is to end
TEST(vticore_refused_handshake_stops_when_the_caller_says_so)
{
    setenv("HOME", "/nonexistent", 1);
    setenv("XDG_CONFIG_HOME", "/nonexistent", 1);
    vti_slot = 4;
    const std::string stamp = "/tmp/tirevive-usbreset-" + std::to_string(getuid()) + "-4";
    unlink(stamp.c_str());
    const std::string handshake("\x4e\x73\x52\x01", 4);
    writes = resets = closes = 0;
    out.clear();
    refuse = 1000;
    int asked = 0;
    CHECK(vti_open_keep(on_rx, nullptr, [](void *n) { return int(++*(int *)n < 3); }, &asked) == nullptr);
    CHECK_EQ(asked, 3);
    CHECK_EQ(writes.load(), 3);
    CHECK(out == handshake + handshake + handshake); // nothing else was sent, no unlink either
    CHECK_EQ(resets.load(), 0);
    CHECK_EQ(closes.load(), 1); // given back

    // a Virus that takes it late, inside the tries: one open, without closing and claiming it again
    out.clear();
    refuse = 20;
    vti *v = vti_open_keep(on_rx, nullptr, [](void *) { return 1; }, nullptr);
    CHECK(v != nullptr);
    CHECK_EQ(out.size(), 21 * handshake.size());
    CHECK_EQ(closes.load(), 1);
    vti_close(v);
    unlink(stamp.c_str());
}

// audit 2026-12-22 #20: the unlink of a close was tried for 30 s on a Virus that refuses data, and the broker's exit
// waited for it. The rest of the give-back must still happen
TEST(vticore_close_tries_the_unlink_once_on_a_virus_that_refuses)
{
    setenv("HOME", "/nonexistent", 1);
    setenv("XDG_CONFIG_HOME", "/nonexistent", 1);
    vti_slot = 4;
    const std::string stamp = "/tmp/tirevive-usbreset-" + std::to_string(getuid()) + "-4";
    const std::string unlink_msg("\x4e\x73\x52\x00", 4);
    for (int refused : {0, 1000}) {
        unlink(stamp.c_str());
        refuse = 0;
        vti *v = vti_open(on_rx, nullptr);
        CHECK(v != nullptr);
        out.clear();
        closes = resets = 0;
        refuse = refused;
        vti_close(v);
        CHECK(out == unlink_msg);
        CHECK_EQ(resets.load(), 1);
        CHECK_EQ(closes.load(), 1);
    }
    refuse = 0;
    unlink(stamp.c_str());
}

// audit 2026-12-22 #21: a MIDI read that does not come back within the close's 2 s is still libusb's, but the close
// took its handle and context away and reset the port under it
TEST(vticore_close_leaves_the_handle_open_under_a_lost_midi_transfer)
{
    setenv("HOME", "/nonexistent", 1);
    setenv("XDG_CONFIG_HOME", "/nonexistent", 1);
    vti_slot = 4;
    const std::string stamp = "/tmp/tirevive-usbreset-" + std::to_string(getuid()) + "-4";
    unlink(stamp.c_str());
    vti *v = vti_open(on_rx, nullptr);
    CHECK(v != nullptr);
    closes = exits = resets = releases = audio_releases = 0;
    lose = true;
    vti_close(v);
    CHECK_EQ(closes.load(), 0);
    CHECK_EQ(exits.load(), 0);
    CHECK_EQ(resets.load(), 0);
    CHECK_EQ(audio_releases.load(), 0);
    CHECK_EQ(releases.load(), 2); // interfaces 3 and 4: the broker can open the Virus again
    CHECK(lost != nullptr);
    if (lost)
        lost->callback(lost); // late after all: its memory must still be there (AddressSanitizer)
    vti *again = vti_open(on_rx, nullptr);
    CHECK(again != nullptr);
    vti_close(again);
    CHECK_EQ(closes.load(), 1); // the next close is a normal one
    CHECK_EQ(resets.load(), 1);
    unlink(stamp.c_str());
}
