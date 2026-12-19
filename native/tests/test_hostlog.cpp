// hostlog.h: the plug-in writes to stderr only when our own tools ask for it (#75: Maschine's scan helper never reads
// its stderr pipe, ~10 kB of per-library lines filled it and the scan hung).
#include "check.h"
#include "model/hostlog.h"

TEST(hostlog_stderr_is_closed_unless_a_tool_asks)
{
    CHECK(!vti::stderr_wanted(nullptr)); // a DAW: the variable is not set
    CHECK(!vti::stderr_wanted(""));
    CHECK(!vti::stderr_wanted("0"));
    CHECK(vti::stderr_wanted("1")); // nativehost sets this for itself
}
