// The sign-in port helper's accept decision (porthelper.h, #65): which connect replaces the current one.
// Hardware-free.
#include "check.h"
extern "C" {
#include "porthelper.h"
}

TEST(porthelper_no_connection_takes_the_new_one)
{
    CHECK(!vti_porthelper_refuse(-1, 0, 1));
    CHECK(!vti_porthelper_refuse(-1, 1, 1)); // greeted left over from a broker that left
}

TEST(porthelper_greeted_broker_stays_a_second_helpers_check_is_refused)
{
    CHECK(vti_porthelper_refuse(5, 1, 1));
}

TEST(porthelper_not_greeted_yet_makes_room)
{
    CHECK(!vti_porthelper_refuse(5, 0, 1));
}

TEST(porthelper_another_users_connect_is_always_refused)
{
    CHECK(vti_porthelper_refuse(-1, 0, 0));
    CHECK(vti_porthelper_refuse(5, 0, 0));
    CHECK(vti_porthelper_refuse(5, 1, 0));
}
