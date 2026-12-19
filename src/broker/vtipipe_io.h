// vtipipe_io.h - blocking read/write helpers on an OVERLAPPED pipe handle, used by vtibroker.c. It reads on one
// thread and writes from others: on a handle opened without
// FILE_FLAG_OVERLAPPED Windows serializes the I/O, so a pending ReadFile blocks every WriteFile on the same
// handle (first broker test deadlocked, E047). With overlapped handles they run concurrently.
#pragma once
#include <windows.h>

// Waits for `ov` as long as *alive is set (looked at twice a second), then cancels it. A CancelIoEx from the thread that
// drops the client is not enough: it misses an operation that starts just after it, and that one waited for ever.
static int vtipipe_done(HANDLE h, OVERLAPPED *ov, DWORD *n, volatile LONG *alive)
{
    while (WaitForSingleObject(ov->hEvent, 500) == WAIT_TIMEOUT)
        if (!*alive)
            CancelIoEx(h, ov);
    return GetOverlappedResult(h, ov, n, TRUE);
}

// Read exactly n bytes. Returns 0, or -1 on error/disconnect or when *alive went to 0.
static int vtipipe_read(HANDLE h, void *buf, DWORD n, volatile LONG *alive)
{
    OVERLAPPED ov = {0};
    ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    DWORD got = 0;
    int rc = 0;
    while (got < n) {
        DWORD r = 0;
        ResetEvent(ov.hEvent);
        if (!ReadFile(h, (BYTE *)buf + got, n - got, NULL, &ov) && GetLastError() != ERROR_IO_PENDING) {
            rc = -1;
            break;
        }
        if (!vtipipe_done(h, &ov, &r, alive) || !r) {
            rc = -1;
            break;
        }
        got += r;
    }
    CloseHandle(ov.hEvent);
    return rc;
}

// Write all n bytes. Returns 0, or -1 on error/disconnect or when *alive went to 0.
static int vtipipe_write(HANDLE h, const void *buf, DWORD n, volatile LONG *alive)
{
    OVERLAPPED ov = {0};
    ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    DWORD w = 0;
    int rc = 0;
    if (!WriteFile(h, buf, n, NULL, &ov) && GetLastError() != ERROR_IO_PENDING)
        rc = -1;
    else if (!vtipipe_done(h, &ov, &w, alive) || w != n)
        rc = -1;
    CloseHandle(ov.hEvent);
    return rc;
}
