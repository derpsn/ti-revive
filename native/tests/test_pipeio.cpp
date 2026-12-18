// The Windows broker's pipe helpers (src/broker/vtipipe_io.h): a dropped client's blocked read and write end.
#include "check.h"
#ifdef _WIN32
#include <windows.h>

#include "vtipipe_io.h"
#include <thread>
#include <vector>

namespace {
struct Pipe {
    HANDLE server = INVALID_HANDLE_VALUE, peer = INVALID_HANDLE_VALUE;
    explicit Pipe(const char *name)
    {
        server = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE, 1, 4096, 4096, 0, nullptr);
        peer = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    }
    ~Pipe() { CloseHandle(peer), CloseHandle(server); }
};
} // namespace

// review item 50: the broker cancelled a dropped client's pipe once; a read or write that started just after that
// waited for ever and the client stayed registered. `alive` is 0 before they start here, so that moment is certain
TEST(pipeio_a_dropped_client_ends_the_read_and_the_write)
{
    Pipe p("\\\\.\\pipe\\vtitests-pipeio");
    CHECK(p.server != INVALID_HANDLE_VALUE && p.peer != INVALID_HANDLE_VALUE);
    volatile LONG alive = 1;
    const char hi[] = "hi";
    DWORD n = 0;
    char got[4] = {};
    CHECK(WriteFile(p.peer, hi, 2, &n, nullptr) && vtipipe_read(p.server, got, 2, &alive) == 0 && got[0] == 'h');
    CHECK(vtipipe_write(p.server, hi, 2, &alive) == 0);
    alive = 0;
    HANDLE done = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    int rd = 0, wr = 0;
    std::thread t([&] {
        rd = vtipipe_read(p.server, got, 1, &alive); // the peer sends nothing
        std::vector<char> big(1 << 20);
        wr = vtipipe_write(p.server, big.data(), (DWORD)big.size(), &alive); // and reads nothing
        SetEvent(done);
    });
    const bool ended = WaitForSingleObject(done, 20000) == WAIT_OBJECT_0;
    CHECK(ended);
    while (WaitForSingleObject(done, 100) == WAIT_TIMEOUT) // only when the check failed: let the thread go
        CancelIoEx(p.server, nullptr);
    t.join();
    CloseHandle(done);
    CHECK(rd == -1 && wr == -1);
}
#endif
