// The sign-in port helper's accept decision (porthelper.h, #65): which connect replaces the current one.
// Hardware-free.
#include "check.h"
extern "C" {
#include "porthelper.h"
#ifndef _WIN32
#include "posixutil.h"
#endif
}
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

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

#ifndef _WIN32
// P2 and C3 (security review 2026-12-18): the logs in /tmp. A name another account made first must not send our lines
// into another file, block on a pipe, or hand a spawned broker a descriptor its file actions overwrite
TEST(log_in_tmp_only_into_our_own_plain_file)
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "vtitests-log-open";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const unsigned me = (unsigned)getuid();
    auto refused = [&](const char *name, unsigned uid) {
        const int fd = vti_log_open((dir / name).c_str(), uid);
        if (fd >= 0)
            close(fd);
        return fd < 0;
    };
    const fs::path log = dir / "own.log";
    for (int i = 0; i < 2; i++) { // made, then appended to
        const int fd = vti_log_open(log.c_str(), me);
        CHECK(fd > 2 && (fcntl(fd, F_GETFD) & FD_CLOEXEC));
        CHECK(write(fd, "line\n", 5) == 5);
        close(fd);
    }
    std::ifstream f(log);
    CHECK(std::string(std::istreambuf_iterator<char>(f), {}) == "line\nline\n");

    CHECK(refused("own.log", me + 1)); // another user's file
    fs::create_symlink(log, dir / "symlink.log");
    CHECK(refused("symlink.log", me));
    fs::create_hard_link(log, dir / "hardlink.log");
    CHECK(refused("hardlink.log", me));
    CHECK(mkfifo((dir / "fifo.log").c_str(), 0600) == 0);
    const int reader = open((dir / "fifo.log").c_str(), O_RDONLY | O_NONBLOCK);
    CHECK(refused("fifo.log", me));
    close(reader);

    const int in = dup(0); // a host with a closed stdin: the lowest free descriptor is 0
    close(0);
    const int fd = vti_log_open((dir / "low.log").c_str(), me);
    CHECK(fd > 2);
    if (fd >= 0)
        close(fd);
    if (in >= 0) {
        dup2(in, 0);
        close(in);
    }
    fs::remove_all(dir);
}
#endif
