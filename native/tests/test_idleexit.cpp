// When the broker quits (idleexit.h, #65): 30 s after its last client and its last MIDI port message, never with
// -stay; the clock may wrap (Windows' GetTickCount). Hardware-free.
#include "check.h"
extern "C" {
#include "idleexit.h"
}

TEST(idleexit_quits_after_the_limit_without_clients_or_ports)
{
    uint32_t last = 1000;
    CHECK(!vti_idle_exit(0, 0, 0, 1000 + 30, &last, 30));
    CHECK(vti_idle_exit(0, 0, 0, 1000 + 31, &last, 30));
}

TEST(idleexit_a_client_keeps_it)
{
    uint32_t last = 1000;
    CHECK(!vti_idle_exit(0, 1, 0, 5000, &last, 30));
    CHECK(last == 5000); // the 30 s start again when the client leaves
    CHECK(!vti_idle_exit(0, 0, 0, 5030, &last, 30));
    CHECK(vti_idle_exit(0, 0, 0, 5031, &last, 30));
}

TEST(idleexit_port_traffic_keeps_it)
{
    // #65: a program playing the Virus over "TI Revive Synth" with no plug-in open
    uint32_t last = 1000;
    CHECK(!vti_idle_exit(0, 0, 1, 1025, &last, 30));
    CHECK(last == 1025);
    CHECK(!vti_idle_exit(0, 0, 0, 1050, &last, 30));
    CHECK(vti_idle_exit(0, 0, 0, 1056, &last, 30));
}

TEST(idleexit_stay_never_quits)
{
    uint32_t last = 0;
    CHECK(!vti_idle_exit(1, 0, 0, 1000000, &last, 30));
}

TEST(idleexit_clock_wrap)
{
    uint32_t last = 0xFFFFFFF0u; // GetTickCount wraps after 49.7 days
    CHECK(!vti_idle_exit(0, 0, 0, 10, &last, 30000)); // 26 ms later
    CHECK(vti_idle_exit(0, 0, 0, 30000, &last, 30000));
}
