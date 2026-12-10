// logicfill.h - hidden fillers for Logic (#37, E648). Logic 10.7.4 freezes the track header of the AU parameters at
// positions 25..27 of its parameter list (the AU SDK keeps it sorted by id), whatever parameter sits there: with our
// ids those are part 1's Filter1 Cutoff, EnvAmt and Reso. Read-only parameters with ids below ours fill the first
// positions: Logic counts them but leaves them out of its automation menu (10.7.4 and 12.4). Only for Logic: other
// hosts may list read-only parameters. The real ids stay, so projects keep their automation.
#pragma once
#include <string>

namespace vti {

constexpr int LOGIC_FILL_FIRST = 100; // ids 100..127: the plug-in's lowest part parameter is 128
constexpr int LOGIC_FILL_COUNT = 28;  // every part parameter behind position 27

inline bool logic_needs_fillers(const std::string &host_bundle_id) { return host_bundle_id == "com.apple.logic10"; }

} // namespace vti
