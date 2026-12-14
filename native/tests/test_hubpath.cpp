// The USB hubs between the Virus and the computer (E660): the original walks up from the Virus at every open; behind an
// external hub (a transaction translator) the Virus' USB link is more fragile (#9, #69, #77). The broker does the same
// walk read-only on every OS and names the hubs; these tests use a fake device tree, no USB.
#include "check.h"
extern "C" {
#include "hubpath.h"
}
#include <cstring>
#include <map>
#include <string>

// node 0 = none; each node has a parent, a root-hub flag and what describe() reports
struct Tree {
    std::map<uintptr_t, uintptr_t> parent;
    std::map<uintptr_t, bool> root;
    std::map<uintptr_t, vti_hub> hub;
};
static uintptr_t t_parent(void *ctx, uintptr_t n) { return ((Tree *)ctx)->parent[n]; }
static int t_is_root(void *ctx, uintptr_t n) { return ((Tree *)ctx)->root[n]; }
static void t_describe(void *ctx, uintptr_t n, vti_hub *h) { *h = ((Tree *)ctx)->hub[n]; }
static vti_hub hub(uint16_t vid, uint16_t pid, uint16_t bcd, const char *name)
{
    vti_hub h = {vid, pid, bcd, {0}};
    strncpy(h.name, name, sizeof h.name - 1);
    return h;
}
static const vti_hub_ops ops = {t_parent, t_is_root, t_describe};

// the Virus straight on a root hub (a port on the computer): no hub, empty text, nothing in INFO
TEST(hubpath_direct_on_root_hub)
{
    Tree t;
    t.parent[1] = 2, t.root[2] = true, t.parent[2] = 3; // Virus 1 -> root hub 2 -> controller 3
    vti_hub hubs[VTI_HUBS_MAX];
    CHECK_EQ(vti_hub_walk(&ops, &t, 1, hubs, VTI_HUBS_MAX), 0);
    char text[256];
    CHECK_EQ(vti_hub_text(hubs, 0, text, sizeof text), 0);
    CHECK(text[0] == 0);
}

// two hubs (a front panel behind a dock): both, nearest the Virus first, the walk stops at the root hub
TEST(hubpath_two_hubs_nearest_first)
{
    Tree t;
    t.parent[1] = 2, t.parent[2] = 3, t.parent[3] = 4, t.root[4] = true, t.parent[4] = 5;
    t.hub[2] = hub(0x05e3, 0x0610, 0x0200, "Generic USB Hub");
    t.hub[3] = hub(0x2109, 0x2817, 0x0210, "");
    t.hub[5] = hub(0xdead, 0xbeef, 0, "beyond the root"); // must never be read
    vti_hub hubs[VTI_HUBS_MAX];
    const int n = vti_hub_walk(&ops, &t, 1, hubs, VTI_HUBS_MAX);
    CHECK_EQ(n, 2);
    char text[256];
    const int len = vti_hub_text(hubs, n, text, sizeof text);
    CHECK(std::string(text) == "Generic USB Hub (05e3:0610, USB 2.0); 2109:2817 (USB 2.1)");
    CHECK_EQ(len, (int)strlen(text));
}

// no parent at all (the OS gives none, or a device on a bus without a root hub entry): no hub claimed
TEST(hubpath_no_parent)
{
    Tree t;
    vti_hub hubs[VTI_HUBS_MAX];
    CHECK_EQ(vti_hub_walk(&ops, &t, 1, hubs, VTI_HUBS_MAX), 0);
}

// a loop in a broken tree or more hubs than USB allows (5 tiers): bounded, never more than the array
TEST(hubpath_bounded)
{
    Tree t;
    for (uintptr_t i = 1; i < 20; i++)
        t.parent[i] = i + 1, t.hub[i + 1] = hub(1, (uint16_t)i, 0, "h");
    t.parent[30] = 31, t.parent[31] = 30; // a loop
    vti_hub hubs[VTI_HUBS_MAX];
    CHECK_EQ(vti_hub_walk(&ops, &t, 1, hubs, VTI_HUBS_MAX), VTI_HUBS_MAX);
    CHECK_EQ(vti_hub_walk(&ops, &t, 30, hubs, VTI_HUBS_MAX), VTI_HUBS_MAX);
}

// the text goes into INFO's tab-separated "key=value" fields and into one log line: a tab or a line break in a name
// from the OS becomes a space; a small buffer cuts the text but reports what is in it
TEST(hubpath_text_safe_and_cut)
{
    vti_hub hubs[1] = {hub(0x05e3, 0x0610, 0x0200, "Bad\tName\nHub")};
    char text[256];
    vti_hub_text(hubs, 1, text, sizeof text);
    CHECK(std::string(text) == "Bad Name Hub (05e3:0610, USB 2.0)");
    char small[8];
    CHECK_EQ(vti_hub_text(hubs, 1, small, sizeof small), 7);
    CHECK(strlen(small) == 7);
}

// INFO carries the hubs after the version when there are any (old plug-ins read only version=)
TEST(hubpath_info_field)
{
    char buf[200];
    const int n = vti_info_text_hubs(buf, sizeof buf, "Generic USB Hub (05e3:0610, USB 2.0)");
    CHECK(std::string(buf).rfind("version=", 0) == 0);
    CHECK(std::string(buf).find("\thub=Generic USB Hub (05e3:0610, USB 2.0)") != std::string::npos);
    CHECK_EQ(n, (int)strlen(buf));
    vti_info_text_hubs(buf, sizeof buf, "");
    CHECK(std::string(buf).find("hub=") == std::string::npos);
}
