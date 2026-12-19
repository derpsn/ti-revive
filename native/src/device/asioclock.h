// asioclock.h - the ASIO driver's per-buffer rules (asio/asiodriver.cpp), header only: the driver builds on Windows
// only, the tests run them everywhere.
#pragma once
#include <cstdint>
#include <string>
extern "C" {
#include "vtiaudioshm.h"
#include "outfill.h"
}

namespace vti {

// the read position starts again at the newest frame: at the start, after a stall (more than 8192 frames behind) and
// on a new stream (the ring went back)
inline bool asio_resync(int64_t pos, int64_t newest) { return pos < 0 || newest - pos > 8192 || newest < pos; }

// the Virus' 16-bit input samples to the host's 32-bit integers, and the host's outputs back to 16 bits (rounded, the
// top clipped: full scale + half a step would wrap to the bottom)
inline int32_t asio_in32(int16_t s) { return (int32_t)s * 65536; }
inline int16_t asio_out16(int32_t s)
{
    const int64_t v = ((int64_t)s + 32768) >> 16;
    return (int16_t)(v > 32767 ? 32767 : v);
}

// the input latency reported to the host (R5-5): a buffer's first frame is `buffer` frames old once the buffer is complete,
// and its last frame came in one USB packet (1 ms) and then waited in the broker for the rest of its piece (0 to
// VTI_AUDIO_NP packets, half of that on average): buffer + (VTI_AUDIO_NP / 2 + 1) ms of frames. Inferred from the path,
// not measured (a loopback test through the Virus would tell); 4 ms pieces at 256: 388 (44.1 kHz), 400 (48 kHz)
inline long asio_in_latency(long buffer, int rate) { return buffer + (long)(VTI_AUDIO_NP + 2) * rate / 2000; }

// the buffer size chosen in the driver's panel (setting asio-buffer), the preferred size for hosts that take the
// driver's (Live, Cubase): a power of two in 64..2048, else 256 like the original (E086)
const long ASIO_BUFFER_DEFAULT = 256;
inline long asio_buffer_choice(const std::string &v)
{
    for (long b = 64; b <= 2048; b *= 2)
        if (v == std::to_string(b))
            return b;
    return ASIO_BUFFER_DEFAULT;
}

// silence to write before a buffer when the output queue towards the Virus is empty (the start, or the broker ran
// dry): the broker starts as soon as VTI_OUT_PREFILL frames wait, so a buffer of that size or more would start with
// no cushion and the next late piece of input would leave a gap (E664: 2048). With it the outputs lag by the prefill
// at every buffer size, as getLatencies reports.
inline long asio_out_pad(int64_t queued) { return queued > 0 ? 0 : VTI_OUT_PREFILL; }

} // namespace vti
