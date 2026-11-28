# Side project: the Modern skin (branch `skin-modern`)

Separate from the weekly rounds (user 2026-11-27): work here, merge into a round only when the user says so. This
file is the side project's state (the round's HANDOFF.md stays untouched on this branch).

## Goal

A TI Revive skin of our own in the style of design concept 5 (canvas claude.ai/artifact/JykvmPXdB8WSpnXDNmB1kf, the
"Modern" artboard): the original's layout and every feature, our own artwork. Rule 1: no Access pixel is used; the
user's own editor layout only says where each control sits and what it controls.

## How it works

- `native/tools/vtiskin.cpp OUTDIR` draws a new bitmap for every bitmap name the TI and Snow layouts use (412):
  page cards with titles, labels placed clear of other controls, arc knobs, segmented buttons, sliders, menus, the
  6 px text font, browser program numbers, REMOTE key names, start-up and sync progress.
- The plug-in (`viruseditor.cpp`) and `vtirender` load those files instead of the Access ones when the skin is on:
  `skin-modern.on` in the plug-in folder or `$VTI_SKIN_MODERN`; files in `<plug-in folder>/skin-modern` or
  `$VTI_SKIN_DIR` (`cc::skin_file`).
- The displays drawn in code take their colours from `EditorRenderer::graph` (defaults = the original's;
  `modern_graph()` for the skin); popup menus and the info pages switch to dark colours with the skin.

## State (2026-11-27)

- All pages and their variants checked in vtirender and in nativehost on Xvfb (TI and Snow, live data from our TI2).
  Popup menus and the info page could not be captured there (separate windows): not seen drawn.
- 1087 unit tests pass (Linux). vtiskin itself has no tests yet.
- The user: "there are still a lot of bugs left" - list not given yet; next: go through the pages interactively and
  against the original state by state, or work from the user's list.
- 2026-11-28: main (0.8.45) merged in. Foundation for the bug hunt: every page and variant rendered with vtirender,
  original and Modern, TI and Snow, plus side-by-side sheets: `work/skin-baseline/` (git-ignored, Access look;
  `compare/{ti,snow}/`; regenerate with `work/skin-baseline/shots.sh OUT SKINDIR` after `vtiskin SKINDIR`).
  Page values: SelectedPage 0-7, 9, 11 (8 and 10 render empty); "Patch Utility" = Selected Section 1 with
  SelectedUtilityPage 0/1. Default parameter values, not a live patch; popups and the info window not covered.
- 2026-11-28, first pass over the sheets (vtiskin only): labels on a background two containers share (chorus
  Off/Classic, classic/wavetable FM) and on in-place alternatives are back (chorus Delay/FB/Rate/Depth, FM amt,
  Env > FM, Vel, Analog, Saturation); new names: Source (matrix), Main out, USB audio mode, Surround output, Bands,
  Direct (Snow); the stray "FM Mode WaveTable" text and the "FM" caption are gone; own texts for the arp hint (pattern
  editor off) and the diagnostics title. Installed into the plug-in folder (old bitmaps in skin-modern.bak-20261128).
  Seen in vtirender only, not yet in a DAW.
- Left from the sheets: the REMOTE panel shows only its 31 keys (the original's buttons and LEDs are painted, not
  controls; a panel sketch would be design work); some labels shorter than the original's; Randomize caption missing.
- Open: the plug-in does not make the bitmaps itself (vtiskin by hand; cairo is Linux only), Windows/macOS not
  built, some labels shorter than the original's, a few small toggles without a label.
