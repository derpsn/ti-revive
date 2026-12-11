// logicfill.h - the original's parameter list for Logic and GarageBand, in every Audio Unit (#37, E648, E649). Logic
// (10.7.4 and 12.4) ties AU automation to the position in the parameter list, not to the id, and the AU SDK keeps that
// list sorted by id. In Logic the original Access AU lists every id 0..10371 (Virus Control's full table), unused ones
// named "(free)" and neither readable nor writable, so position == id: projects made with it keep their lanes with
// ours, and part 1's Filter1 sits at 153, not on positions 25..27 where Logic 10.x froze the header. Every AU gets it:
// Logic 12.4 runs the AU in AUHostingService, where the host is not known (E649); other AU hosts go by id. VST3: none.
#pragma once
#include <cstring>
#include <string>
#include <vector>

namespace vti {

constexpr int ORIGINAL_LOGIC_PARAMS = 10372; // Virus Control's numParams with its parameter mapping off (E649)
constexpr const char *LOGIC_FILL_NAME = "(free)";
constexpr unsigned LOGIC_FILL_ID_END = 0x100000; // our MIDI map ids start here and are never fillers

// our AU wrapper names itself to the plug-in (auwrapper.mm getName); a VST3 host gives its own name
inline bool au_needs_fillers(const std::string &host_name) { return host_name == "VST3-AU Wrapper"; }

// every id in 0..count-1 that is not one of ours, ascending
inline std::vector<int> logic_fillers(const std::vector<int> &real_ids, int count)
{
    std::vector<char> used(count > 0 ? count : 0);
    for (int id : real_ids)
        if (id >= 0 && id < count)
            used[id] = 1;
    std::vector<int> out;
    for (int id = 0; id < count; id++)
        if (!used[id])
            out.push_back(id);
    return out;
}

inline bool is_logic_filler(const char *name, unsigned id)
{
    return id < LOGIC_FILL_ID_END && name && std::strcmp(name, LOGIC_FILL_NAME) == 0;
}

} // namespace vti
