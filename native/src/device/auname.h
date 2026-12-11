// auname.h - the Audio Unit groups a part parameter like the original AU (E639): Virus Control names it
// "Part NN/[N] <name>" with category part + 1, and the original AU shows "[N] <name>" in clump NN named "Part NN". Our
// VST3 titles are "[N] <name>" (virusplugin.cpp), so the AU reads the part from them. Pure logic (test_auname.cpp).
#pragma once
#include <cstdio>
#include <string>

namespace vti {

// "[N] name" with N = 1..16 and a non-empty name: true, part = N, name = the rest; anything else: false
inline bool split_part_title(const std::string &title, int &part, std::string &name)
{
    if (title.size() < 5 || title[0] != '[')
        return false;
    size_t close = title.find(']');
    if (close < 2 || close > 3 || close + 2 >= title.size() || title[close + 1] != ' ')
        return false;
    int n = 0;
    for (size_t i = 1; i < close; i++) {
        if (title[i] < '0' || title[i] > '9')
            return false;
        n = n * 10 + (title[i] - '0');
    }
    if (n < 1 || n > 16)
        return false;
    part = n;
    name = title.substr(close + 2);
    return true;
}

// the clump's name for part 1..16, as the original AU shows it ("Part 01"); empty for anything else
inline std::string clump_name(int part)
{
    if (part < 1 || part > 16)
        return {};
    char b[16];
    std::snprintf(b, sizeof b, "Part %02d", part);
    return b;
}

// the part of a channel's Aftertouch or Pitchbend parameter (IDs 0x100000 + channel * 0x1000 + 0x80 / 0x81, see
// MIDI_MAP_BASE in virusplugin.cpp; part n listens on channel n), 0 for any other ID. The original has no such
// parameters; grouped with their part, Logic does not list 32 bare "Aftertouch"/"Pitchbend" entries (rc15).
inline int midi_param_part(unsigned id)
{
    const unsigned base = 0x100000, ch = (id - base) / 0x1000, ctl = (id - base) % 0x1000;
    if (id < base || ch > 15 || (ctl != 0x80 && ctl != 0x81))
        return 0;
    return (int)ch + 1;
}

} // namespace vti
