// settingsline.h - one on/off line of the settings file (native/src/cc/settings.h: "key=value" lines), for the C
// readers outside the plug-in: the broker (snow-idle-slow, idlepace.h) and the Windows MIDI port helper
// (midi-preview, src/midiports-win). Only a whole "key=on" line counts; a CR before the line end is fine.
#pragma once
#include <string.h>

static inline int vti_settings_flag_on(const char *text, const char *key)
{
    if (!key)
        return 0;
    const size_t n = strlen(key);
    for (const char *p = text; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : NULL)
        if (!strncmp(p, key, n) && !strncmp(p + n, "=on", 3) && (p[n + 3] == 0 || p[n + 3] == '\n' || p[n + 3] == '\r'))
            return 1;
    return 0;
}

// a number line "key=<lo..hi>" (ctrl-cc-ch-a=14, ctrlcc.h); `def` when there is none or it is out of range
static inline int vti_settings_int(const char *text, const char *key, int def, int lo, int hi)
{
    const size_t n = strlen(key);
    for (const char *p = text; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : NULL)
        if (!strncmp(p, key, n) && p[n] == '=') {
            int v = 0, digits = 0;
            for (p += n + 1; *p >= '0' && *p <= '9' && digits < 4; p++, digits++)
                v = v * 10 + (*p - '0');
            return digits && (*p == 0 || *p == '\n' || *p == '\r') && v >= lo && v <= hi ? v : def;
        }
    return def;
}
