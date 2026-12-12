// hostlog.h - the plug-in's lines for stderr. A host gets none of them: Maschine 3 scans plug-ins in a helper whose
// stderr is a pipe nobody reads, and one line per library with skipped patches (~10 kB with 42 of them) filled it,
// so the scan hung (issue #75, reported by GitHub user joelcarlo, E654). Only our own tools ask for the lines:
// nativehost sets VTI_NATIVE_STDERR=1 for itself (hil.sh and the ctest checks read them there). Every stderr write
// of the plug-in and of the vticore parts in it goes through errf(); the diag.log copies do not depend on it.
#pragma once
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace vti {

// the value of VTI_NATIVE_STDERR: unset, empty or "0" keeps stderr closed
inline bool stderr_wanted(const char *env)
{
    return env && *env && !(env[0] == '0' && !env[1]);
}

inline bool stderr_open()
{
    static const bool on = stderr_wanted(getenv("VTI_NATIVE_STDERR")); // read once (called on hot paths)
    return on;
}

#if defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
inline void errf(const char *fmt, ...)
{
    if (!stderr_open())
        return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

} // namespace vti
