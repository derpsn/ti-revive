#!/usr/bin/env python3
"""ctrlcc-gen.py - the CC maps of the option ctrl-cc (#70, src/broker/ctrlcc.h) and their chart for users.

Reads the parameter list of the device model (`vtimodel params`, built from the user's own Access files at runtime,
nothing of them in git) and writes
  src/broker/ctrlcc_map.h        one table per page: parameter number -> CC on that page's channel
  native/docs/controller-cc.md   the same as a chart: parameter -> channel and CC

  python3 -I scripts/ctrlcc-gen.py [params.txt]     (default: runs build-native/bin/Release/vtimodel params)

Page A comes from the Virus as CC, page B as Poly Pressure (note byte = parameter), page C as SysEx 6E (E629).
Page A keeps the Virus' own CC numbers. A translated CC never lands on bank select, data entry, inc/dec, (N)RPN or
the channel mode messages, and on pages B and C never on a common performance CC (1, 2, 4, 7, 10, 11, 64-69): a
parameter whose own number is one of those takes the lowest number its page leaves free outside both sets; one that
finds none is dropped.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RESERVED = {0, 32, 6, 38, *range(96, 102), *range(120, 128)}
# what synths take as mod wheel, breath, foot, volume, pan, expression and pedals on any channel: never a CC of pages B
# and C, and never the target of a moved parameter (page A keeps these: they are the Virus' own CC numbers)
PERFORMANCE = {1, 2, 4, 7, 10, 11, *range(64, 70)}
PASS, DROP = 0xFF, 0xFE
# (page, model message id, names that are no panel parameter: they keep today's way through the port, own numbers kept)
PAGES = [
    ("A", "cc", ("Internal MIDI Standard Parameters/", "Single Patchmanagement/"), True),  # wheels, pedals, volume
    ("B", "pp", ("Single Patch Name/", "Categories/"), False),  # the name's letters and categories: out of v1 (#70)
    ("C", "Bank C (6E) Single-3", (), False),
]
# maintainer's decisions (#70): the panel's navigation buttons pick what the knobs edit, no sound, so they send nothing;
# page B has 98 CCs outside both sets for 99 parameters, so one takes a performance number on purpose
NAVIGATION = {"B": {122, 127}}  # Filters/Select, Oscillators/Select
EXCEPTIONS = {"B": {101: (2, "CC 2 is the breath controller number; the only exception, page B has no other free number")}}
CHANNELS = {"A": 14, "B": 15, "C": 16}  # the defaults of ctrl-cc-ch-a/b/c (ctrlcc.h)
LINE = re.compile(r"(.*?)\s+-?\d+\.\.-?\d+\s+def\s+\S+\s+(.+?)\s+ctl\s+(\d+)\s+part\s")


def parse(text):
    pages = {}
    for line in text.splitlines():
        m = LINE.match(line)
        if m:
            pages.setdefault(m.group(2), {}).setdefault(int(m.group(3)), []).append(m.group(1).strip())
    return pages


def build(params, skip, own, nav=(), exceptions=None):
    """-> (map of 128 entries, {number: names} of the parameters, remapped count, dropped list)"""
    exceptions = exceptions or {}
    m = [PASS] * 128
    for n in nav:
        m[n] = DROP
    names = {}
    for n, ns in params.items():
        real = [x for x in ns if not skip or not x.startswith(skip)]
        if real:
            names[n] = real
    move = RESERVED if own else RESERVED | PERFORMANCE  # numbers a parameter cannot keep on this page
    used = {n for n in names if n not in move}
    for n in used:
        m[n] = n
    open_ = [n for n in range(128) if n not in RESERVED | PERFORMANCE and n not in used]
    # numbers of skipped names stay free for others only after the never-used ones
    free = [n for n in open_ if n not in params] + [n for n in open_ if n in params and n not in names]
    remapped, dropped = 0, []
    for n, (cc, _) in exceptions.items():
        assert cc not in used and n in names, "exception %d -> %d" % (n, cc)
        m[n] = cc
        remapped += 1
    for n in sorted(x for x in names if x in move and x not in nav and x not in exceptions):
        if free:
            m[n] = free.pop(0)
            remapped += 1
        else:
            m[n] = DROP
            dropped.append(n)
    return m, names, remapped, dropped


def c_table(name, m):
    rows = [", ".join("0x%02X" % v for v in m[i:i + 16]) for i in range(0, 128, 16)]
    return "static const uint8_t %s[128] = {\n    %s,\n};\n" % (name, ",\n    ".join(rows))


def main():
    if len(sys.argv) > 1:
        with open(sys.argv[1], encoding="utf-8") as f:
            text = f.read()
    else:
        text = subprocess.run([os.path.join(ROOT, "build-native/bin/Release/vtimodel"), "params"], check=True,
                              capture_output=True, text=True).stdout
    model = parse(text)
    header, chart, stats = [], [], []
    for page, msg, skip, own in PAGES:
        nav, exc = NAVIGATION.get(page, set()), EXCEPTIONS.get(page, {})
        m, names, remapped, dropped = build(model.get(msg, {}), skip, own, nav, exc)
        header.append(c_table("vti_ctrlcc_map_" + page.lower(), m))
        stats.append("Page %s: %d parameters, %d on another CC, %d panel navigation not sent, %d dropped"
                     % (page, len(names), remapped, len(nav), len(dropped)))
        chart.append("\n## Page %s: MIDI channel %d\n\n| Parameter | Number | CC |\n|---|---|---|" % (page, CHANNELS[page]))
        for n in sorted(names, key=lambda n: (m[n] if m[n] < 128 else 999, n)):
            cc = (str(m[n]) + (" (%s)" % exc[n][1] if n in exc else "") if m[n] < 128
                  else "not sent (panel navigation)" if n in nav else "not sent (no free CC)")
            chart.append("| %s | %d | %s |" % (" / ".join(names[n]), n, cc))
    with open(os.path.join(ROOT, "src/broker/ctrlcc_map.h"), "w", encoding="utf-8") as f:
        f.write("// ctrlcc_map.h - GENERATED by scripts/ctrlcc-gen.py from the device model's parameter list; do not edit.\n"
                "// Parameter number -> CC per page (ctrlcc.h). %s.\n" % "; ".join(stats) +
                "#pragma once\n#include <stdint.h>\n\n"
                "#define VTI_CTRLCC_PASS 0xFF // no panel parameter: the message goes on as today\n"
                "#define VTI_CTRLCC_DROP 0xFE // panel navigation or a parameter without a free CC: nothing goes on\n\n" + "\n".join(header))
    with open(os.path.join(ROOT, "native/docs/controller-cc.md"), "w", encoding="utf-8") as f:
        f.write("# The Virus as a controller: CC chart\n\n"
                "With the option \"Panel as MIDI controller\" (`ctrl-cc`, issue #70) the \"TI Revive Synth\" port turns the "
                "Virus' parameter moves into plain MIDI CCs, one MIDI channel per page, so a DAW can MIDI-learn them for "
                "other synths. Notes, wheels, pedals, bank select and program change go on as before, on their own "
                "channel. The channels are 14, 15 and 16 unless the settings file says otherwise (`ctrl-cc-ch-a=`, "
                "`ctrl-cc-ch-b=`, `ctrl-cc-ch-c=`, 1-16). TI Revive's service reads the option when it starts.\n\n"
                "Page A uses the Virus' own CC numbers. Pages B and C never use 0, 6, 32, 38, 96-101 or 120-127 (bank "
                "select, data entry, NRPN/RPN, channel mode) nor 1, 2, 4, 7, 10, 11 or 64-69 (wheels, volume, pan, "
                "expression, pedals): a parameter with one of these numbers gets another CC, listed below. One exception: "
                "page B's Patch Distortion/Intensity is CC 2, because page B has no other free number. Oscillator "
                "Select and Filter Select (page B) pick what the knobs edit and send nothing. Several names on one line share "
                "a number: which one it is depends on the mode (oscillator model, filter type, ...). Parts are not told "
                "apart: in Multi mode every part's moves come on the same channels.\n\n"
                "Generated by `scripts/ctrlcc-gen.py` from the plug-in's device model. %s.\n" % "; ".join(stats) +
                "\n".join(chart) + "\n")
    print("\n".join(stats))


if __name__ == "__main__":
    main()
