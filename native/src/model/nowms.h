// nowms.h - the steady clock in milliseconds
#pragma once
#include <chrono>
#include <cstdint>

namespace vti {

inline int64_t now_ms()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

} // namespace vti
