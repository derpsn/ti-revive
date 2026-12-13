# Side project: the Modern skin (branch `skin-modern`)

Separate from the weekly rounds (user 2026-11-27): work here, merge into a round only when the user says so. This
file is the side project's state (the round's HANDOFF.md stays untouched on this branch).

## START HERE (state 2026-12-01 evening, written for a fresh session)

Branch `skin-modern`, pushed to origin 2026-11-29 for a Windows CI build (user's OK; not merged, the user decides when), 72 commits ahead of main
(0.8.45). Work with the user goes in rounds: change, check, show, wait for their notes (memory:
feedback-skin-review-rounds; the comparison page claude.ai/artifact/EN2wNusUBESwfKo4BbkkNa, notes in its db
collection `notes`, keys `<model>__<page>`; read it with the Artifact tool before republishing, its local files
are gone).

- **CANVAS REVIEW (2026-12-11 night, round-0.8.47, user: "good first version"; continue next session):**
  - How we work: design canvas claude.ai/artifact/UvERV2ZB75Fc1VTVDMgW1p (Design type). Boards: Main (inventory of
    controls, b5d94dc1 state), Practices (research), After / After2 (2x shots of every page from the real plug-in,
    with what changed per round), Tabs (tab bar ideas; user picked A3). The user writes notes into the orange sticky
    notes beside each page (canvas.json `notes`, read with read_file; they overwrite old notes), then says so in the
    chat. Each round: one Fable agent implements the notes (TDD, no install/commit), then we rebuild, run ctest, install
    with cp -a, reopen both skins side by side (nativehost --pos 60 150 / 1000 150, FAKE_PRESENT, --seconds 7200), and
    swap the shots on the boards. Comments on the canvas do not wake a local session.
  - Research (4 agents): labels 11 px (never < 10), 3 sizes + 2 weights, no shrink-to-fit, caps get +0.7 px
    tracking, APCA Lc 75 for small labels; IBM Plex Sans recommended for bundling (equal-width digits by default,
    I/l/1 distinct, VSTGUI loads Resources/Fonts on all OS, OFL) - NOT done yet.
  - Built (modernskin.inc, modernlayout.cpp/.h, viruseditor.cpp, settingspage.h, vtirender.cpp): sizes 11 / 13
    (values, Easy) / 16 (ring values), 10 only as listed last resort, 9 for browser numbers, 10 for LOAD/SAVE; colour
    roles title #f5f6f8, value #f2f4f6, label #d0d4da, secondary #b4bac3, disabled #7d848f, accent text #ff8a66
    (#ff5a36 fills only), sub panel #2b3036; labels 4 px from their control, 6 px from card edges, one baseline per
    row, names centred on menu+keys; one right edge for tab bar, cards and bottom bar; part list full height (logo
    gone), LIVE left of the display; 20 px step keys and menus; tab bar A3 (thin dividers, words centred, whole
    column clickable); HyperSaw scale; LFO display box; ENV MODE above its key.
  - Checks: vtirender VTIRENDER_LIVE_CHECK (ctest skin_live_complete_TI/Snow) fails on off-scale sizes, removed
    colours, dropped labels, label gaps, titles wider than cards, stacked names, names off centre, text out of its
    box, tab words off centre, short menus; test_modernlayout.cpp checks the shared columns; gui_pages.py clicks tab
    edges. ctest 15/15 (-E gui_duplicate_editors) on Linux after round 4. Not seen: Snow in a shot, Windows/macOS,
    a DAW, hardware.
  - Done 2026-12-12 (user's decisions; NOT committed, not installed, seen only in vtirender renders and one Xvfb
    run on Linux): IBM Plex Sans bundled (native/resources/fonts, Regular + Bold from IBM's release
    @ibm/plex-sans@1.3.6, OFL; the bundle's Contents/Resources/Fonts on every system, the MSI lists them; vtirender
    loads the same files and fails when fontconfig gives another file; the skin's drawings and the editor's own
    pages use it, menus and text fields keep the system font); Osc 3 / Unison menus centred on their knobs was
    tried and REVERTED by the user the same day (round 4 place kept, one baseline per row stays without exception); the 12 far-below names and the 11 off-centre ones put right in the layout patches and taken off
    vtirender's known lists (both lists are gone); the saturation type's menu is named SAT TYPE; tab faces 22 px
    (centred in the 30 px bar); the diagnostics pages' lines 14 px apart (space_lines); no "[]" in the status
    display after a message without an old value (lcd_before). ctest 17/17 (-E gui_duplicate_editors).
  - NEXT (open): Windows and macOS not built or seen with the bundled font (Windows needs the font folder path
    fix in VirusEditor::open to work: untested); Browser names clip with Plex (wider than the old font); the two
    ctest tests gui_wayland_answer + gui_editor_reopen start the plug-in without VTI_NATIVE_FAKE_PRESENT (may reach
    the real Virus); user 2026-12-12: settings out of the CONFIG page into an Options modal from the "?" menu; help overlay texts and
    README/site not updated for the new look.
  - Round 6 (2026-12-13, user's plan from the canvas; NOT committed, not installed, seen only in vtirender renders
    of TI and Snow on Linux): R1 - in a row of knobs, menus and on/off keys everything stands on the knobs' middle
    line and the names on one name line under the row's lowest control (Osc 3, Unison - the centring reverted on
    2026-12-12 is back on the user's word -, Arp settings with HOLD, FX 1's menus, the reverb's CLOCK, SYNC, the
    LFOs' MONO; ENV MODE keeps its name above its key and moved down; ANALOG MODE and the LFO page's ASSIGN beside
    its unnamed knob are left out). R2 - groups of keys in a titled sub panel: SUB OSC (title on two lines), the
    delay LFO's SHAPE (card colour, inside the LFO panel), the vocoder's MODE + BANDS. Every knob with its value
    inside is a wheel (ridged rim turning with the value, one orange mark, the value in a dark window, no arc);
    every other knob keeps its look with the value arc (FX 1's first knobs as wheels and small knobs without an
    arc were tried and taken back the same day on the user's word). On/off keys ("K4"):
    17 x 13, #2b3036 with a #3d434b edge, on #ff5a36; the element is the key (small click target). Balance
    faders (round 6c: every slider whose parameter shows a negative or left value at its lowest - OSC1/2 BALANCE,
    OSC VOL on both pages, FILTER BALANCE, LFO CONTOUR, the vocoder's two balances, SURROUND BALANCE, the matrix
    amounts, the Snow's part PAN): filled from the middle to the thumb, a small mark at the middle; level faders
    filled from the left. Knobs, keys and menus on a sub panel get "..._Sub" bitmap names (modernlayout
    panel_menus) and are drawn lighter by the step between card and sub panel (modernskin g_sub / lift). Easy: soft
    knob, its parameter's field, its name (on the effects' name line). Arp editor: VEL / LEN gone, RANDOMIZE ends
    before its keys. Shape keys at rest have the keys' edge.
    New checks (VTIRENDER_LIVE_CHECK): an arc on a wheel or on a ringless knob, a missing arc on any other knob
    (faded "_Trs" pictures not read); faders by what their parameter shows: a balance not filled from its
    middle, filled when centred or without its mark, a level not filled from the left; "sub-card step": a knob,
    key or menu on a sub panel whose body or edge (3 % of its pixels, no text or accent) is less lighter than
    #2b3036 than a body #2c3036 is than a card #1c1f24; BANDS nearer the menu above than twice its gap to its field; an on/off key not 17 x 13 or with another face; a menu or on/off key off its
    row's knob line (check_page); a name not under its row's lowest control or off the row's baseline; the three
    key groups outside a titled panel or sharing it with a knob (check_groups); a soft knob's field or name out of
    place; a caption reaching into a control.
    Round 6d: a value strip shows the right frames only on a control of its own size (the renderer divides the
    strip's height by the control's): the mixer's 125 x 22 balance shared FDR_113_Bip with the 133 x 14 balances,
    which jumped while dragged - it has its own picture (FDR_Mixer) again; checks: strip size = control size for
    every knob and slider, a fader's thumb in every frame where the 1:1 drag expects it. The filter routing
    display sizes its boxes from their words (SPLIT ran over its boxes) and checks itself (word in box, no box
    on another, arrows >= 5 px). An LFO's MONO keeps its name right under its own key (own_line).
    Round 6e: the routing diagram and its four keys use the panel's inner width (157 px); the diagram's words at
    10 px with 4 px to their boxes' sides, not squeezed with the bundled typeface (self-check); the keys' words keep
    4 px too. vtirender VTIRENDER_HELP_SWEEP=1 (not a ctest: 10 s per page): every control a click reaches is
    the one the help mode finds at its middle and has a note - 0 faults on all pages in both looks; the user's
    "help mode does not react to hovering" was NOT reproduced on Xvfb (current build both looks, resized, rc2).
    It is host-dependent (user: works in REAPER 7.86, in Bitwig 6.1.10 only the first control after the pointer
    comes in; not a skin matter): VSTGUI's X11 window asked for motion hints (one move, then on request); patch
    native/patches/vstgui-x11-motion.patch takes the hint out, and the editor's 50 ms timer polls the pointer and
    hovers there when no event told (src/editor/hoverpoll.h, test_hoverpoll.cpp). Why Bitwig does not re-arm the
    hint is not proven; NOT tried in Bitwig yet.
    ctest 15/15 (-E 'gui_duplicate_editors|gui_wayland_answer|gui_editor_reopen'). Not seen: the plug-in window
    itself, Windows, macOS, a DAW, hardware.
- **TEXT ROUND 2 (2026-12-11, merged into round-0.8.47, user side by side with the original):** small texts one
  step larger (labels 10.5 px, Easy 12, lighter LABEL colour; buttons, displays, fields shrink less), then on the
  user's word "all CAPS look and texts 1:1 like the original": every control label in the original's words and
  upper case (original_label() in modernskin.inc: 212 words read off the original's pictures by eye, per page where
  they differ, e.g. envelope A D S SLOPE R on the Filter page; the big rings stay unnamed like the original's),
  buttons and captions upper case, card titles the original's section names (Osc 1/2 keep "OSC 1/2": the full
  name does not fit beside the model menu), the arp note in the original's sentence. Labels keep a 3 px gap, may
  shrink 2 px and slide inside their panel. Check: skin_live_complete (no lower case, samples, no label lost
  except twins and card-named ones). NOT seen yet by the user after the CAPS change; Snow pages and other window
  sizes not looked at.
- **STATE 2026-12-01 (read this first):** the branch is pushed (d83b8393 + this note), tree clean, nothing in work.
  Today: (1) the part list accordion and the symbol-key rows were REMOVED, the TI's part list is the original's 16
  rows again with the real font (user in REAPER: "feels good for now as it is"); (2) a ring knob's white dot can be
  dragged around the ring (user in REAPER: "works"). Both bullets below ("RING KNOB DOT", "PART LIST BACK") have the
  details. Installed on Linux: ~/.vst3 .so 5f8421be = this branch. NO Windows or macOS build of this state exists.
  Nothing waits on the user. Possible next steps, none decided: a Windows + macOS build of this state (CI run with
  `-f version=0.8.45`, then the test machines); step (3b) macOS and (4) the double-click section lock below; the
  part list's small text only as a mock-up first (two built tries were rejected); Shift-fine and a help text for
  the dot drag; when the user wants the skin in a release: merge into the round branch is THEIR decision.
  Pitfall: gui_pages_after_resize fails in a full ctest run with the Virus attached and passes alone ("Test
  pitfalls" below).
- **Where things are:** every page of TI and Snow reviewed and accepted. The plug-in draws the whole Modern skin
  LIVE (sharp at every size, section "VECTOR PIPELINE"): `src/editor/modernskin.inc` is the drawing code (also
  compiled into vtirender with real cairo), `plugin/source/skincairo.h` the cairo calls on VSTGUI,
  `plugin/source/modernvector.{h,cpp}` the recipes per bitmap name (single pictures recorded once, replayed).
  THE MODERN SKIN HAS NO PNG FILES (user 2026-11-29: "should not work with PNGs at all"): vtiskin, the skin folder
  reader (cc::skin_file, VTI_SKIN_DIR), VTI_SKIN_PNG and the --mini picture are gone; a name without a drawing is
  not drawn (never an Access or PNG fallback). ctest skin_live_complete_TI/_Snow (vtirender
  VTIRENDER_LIVE_CHECK=1) fails for any picture the renderer or plug-in draws that has no drawing.
- **Done today (2026-11-29), user-tested in REAPER on Linux unless marked:** live drawing stages 1-3; the REMOTE
  panel as our own 1:1 drawing of the Virus front panel (`remote_panel()`, no Access logo); REAPER bugs (browser
  selection font, delay Mode width, LFO link pressed picture); section locks on the card titles (layout
  `place_headers`, locked = accent frame + padlock) and the help mode in the skin's look ("works awesome");
  popup menus grow with the editor's size; right-click "Editor Back to 100 % Size"; the help hint off the
  bottom bar's display. The last three were seen under Xvfb only so far.
- **NOW (2026-11-29):** (3) Windows: CI test run 46269429798 (`gh workflow run build.yml --ref skin-modern -f
  version=0.8.45`), then MSI /quiet in the win11 VM, skin-modern.on in the guest's %LOCALAPPDATA%\virus-ti-native,
  nativehost with VTI_NATIVE_FAKE_PRESENT=1 via C:\vti\runit.ps1 (interactive task), screenshots with vti-shot.
  Done: setup /quiet exit 0 (VST3 21fac728). nativehost --editor in the guest paints NOTHING (black window, diag
  "draws full 0") with BOTH skins: a host problem, not the skin (scripts are blocked there: call schtasks directly).
  REAPER started in the guest via task vti-reaper (C:\vti\skin\reaper.cmd, FAKE_PRESENT=1): user checks the look.
  CI: native-linux failed only because skin_live_complete needs vtirender (added to build.yml's target list).
  RESULT (user 2026-11-29): Ableton in the win11 VM with our TI2 attached, Modern skin "works without any issues"
  (Direct2D drawing, text, menus as on Linux). Left: (3b) macOS (CoreGraphics), (4) the double-click section lock.
  macOS 27.2.1: the same run's package (pkg 59f92ec5) in ~/Downloads/TI-Revive-0.8.45-skin with "Install test
  build.command"; skin-modern.on created in ~/Library/Application Support/virus-ti-native. User installs.
- **Next:** (1)+(2) DONE 2026-11-29, not yet seen by the user in REAPER: the diagnostics picture is drawn live. The skin emits an
  "editor" op (skincairo.h `cairo_live_editor`) in its box; the editor answers it (ModernVector::editor_picture)
  by rendering its own Easy page at the parameters' defaults (like vtirender's --mini picture) through the box's
  transform. Seen under Xvfb at 200 % with the broker out of reach (`XDG_RUNTIME_DIR` = an empty folder: "No
  Virus" page, the device untouched): same picture as the PNG, sharp. The Snow now shows its own Easy page there
  (the PNG had the TI's). The clip is square (shim), invisible at that size. vtirender draws the same picture
  (g_live_editor). The PNG path went the same day (see above); review sheets: `work/skin-baseline/shots.sh OUT`
  (no skin folder argument any more, 34 pages per model). Left: (3) Windows
  and macOS: never built or seen with the live drawing (Direct2D arcs, CoreGraphics text, the gradient path
  through the context transform), nor the menu scaling there. (4) A real double-click section lock in a DAW.
- **RING KNOB DOT DRAGGABLE, BUILT 2026-12-01, USER IN REAPER ON LINUX: "works" (user on the restored rows: "feels good for
  now as it is"; wish: "make this white indicator clickable to drag around").** Modern skin only, ring knobs
  (MaskedKnob: Easy volumes / cutoff / resonance, LFO rates): a press on the white dot (5 px around it count) makes
  it follow the mouse around the ring; a press elsewhere on the knob is the usual up/down drag. Across the open
  bottom the value stays at the end it came from. `src/editor/ringdrag.h` (ring_on_dot, ring_value; the ring's
  geometry repeated from modernskin.inc knob()), wired in viruseditor.cpp (ring_grab_); goes through drag_set, so
  one message per value as before. Tests ringdrag_* (3). No Shift-fine mode while on the dot, no help text.
  Installed in ~/.vst3 (.so 5f8421be). NOT seen: Windows, macOS; by me nothing of it with a mouse.
- **PART LIST BACK TO THE ORIGINAL'S ROWS (user 2026-12-01, after trying the accordion in REAPER: "This doesnt feel
  good. Can we go back to the initial part where we replicated the original?").** Removed: the accordion (commits
  cc766724, 85cac964, 6bfda07e, bef3e5eb: PartList, PartHover, the card beside the list, Clip / TopChild in the
  renderer, the 128-level meter pictures) and text round 1's row patches (square Load / Save symbol keys, 67 px
  slider; the user on those: "it does not look good"). modernlayout.{h,cpp} are again as before 32bad7f9: the TI's
  16 rows in the original's layout, in the Modern look. KEPT: the real font per field (text round 1, below).
  Mock-ups of both tries stay at claude.ai/artifact/2zh9QMXMGqErV1efffdr3m and /1Lz8FZPbiTJxJm5iaaeFyw; the code
  is in git history. ctest 13/13 on Linux (gui_pages_after_resize failed once on its first five clicks, passed on
  the rerun); installed in ~/.vst3 (.so d3dbaaa0). Seen by the user in REAPER on Linux (2026-12-01); not on Windows or macOS.
  The small-text wish for the part list (brief below) is open again: next idea as a mock-up first.
- **TEXT ROUND 1 BUILT 2026-11-29 (the real font stays; its part row patches are removed, see above):** the
  user chose option (a) plus a new part row (mock-ups and the built renders: claude.ai/artifact/1Lz8FZPbiTJxJm5iaaeFyw).
  (a) `Canvas::draw_text`: the renderer hands a font's whole string to the canvas; a font's Drawing carries a
  `text` recipe (modernskin.inc `field_text`: the skin's Sans, 10 px in fields up to 10 px high, else up to
  12 px; a string wider than the field + 4 px overhang gets smaller, never below 8 px); VstguiCanvas and vtirender
  draw it, the Access look returns false and keeps the glyph grid. Names are no longer folded to ASCII in the
  skin (UTF-8 goes to the font; not looked at with a real umlaut name). Part rows (TI only, modernlayout, root
  BG_Channels.png): Load / Save are 18 x 18 symbol keys (folder, disk) on the pan knob's centre line, Mute and
  Direct together 18 px, the name field 67 px, the volume slider 67 px (was 110). The Snow's part panel keeps
  its layout. Tests: editor_render_text_whole_strings, modernlayout_part_row_keys_as_high_as_the_pan_knob;
  vtitests 1145, ctest 12/12 without gui_duplicate_editors. Seen: vtirender (Easy, Browser, Osc, FX 2, Snow
  Easy) and nativehost under Xvfb at 200 % (no device). NOT seen: a DAW, Windows, macOS, real patch names in
  the rows, the name editor, a dragged slider at 67 px. Open points for the user: menu text is now 12 px,
  larger than the 11 px knob labels; the Snow's output menu ("USB1 L+R") stands close to its chevron.
  On this machine the switch file is named `skin-modern.on.off` (not by this session): the skin is off in a DAW
  until it is `skin-modern.on` again.
- **(history) the design round's brief: bigger small text (user 2026-11-29, after Windows + Mac "work great"; the user asks a
  Fable session for design ideas).** Too small: the part list (patch names, Load/Save, M/D), knob values (+43,
  124), the soft knobs' ">Para" fields, the LCD in the bottom bar. Readable: card titles and knob labels (drawn
  as text in the page pictures). Screenshot: work/skin-baseline/mac-ableton-20261129.png (git-ignored; Ableton,
  macOS 27.2.1, Retina, editor at 100 %). WHY a new approach is needed: all small text goes through
  EditorRenderer::text (editorrender.cpp:72), which places glyphs in the original's fixed 6 x 10 px grid (bitmap
  font strip, 96 glyphs); the skin only redraws each glyph (Skin::font: 9 px MONO in a 6 px cell), so the grid
  caps size and spacing. Load/Save and M/D are key drawings (Skin::menu/button, ~8 px in their keys). Options to
  weigh (not decided): (a) a Canvas text call the Modern skin answers with whole strings in a real font sized to
  the field (proportional sans, e.g. 9-11 px; the Access look keeps the glyph grid) - the clean way, touches the
  renderer and both canvases (VSTGUI + vtirender); (b) wider cells / bigger glyphs inside the grid - cheap but
  still monospaced and clipped by field widths from the layout; (c) layout patches (modernlayout) that give the
  part list and value fields more room, e.g. a taller row or a slimmer part column; (d) a larger default editor
  size for the skin (125-150 %), which scales everything and needs no text work. Constraints: the layout's
  field rectangles (from the user's Access editor XML) say where text sits; 10-char patch names must fit the
  name field (~75 px at 100 %); everything stays drawn live (no PNG); help mode and hit areas follow the layout.
- **On merge:** README "Editor size" (and line 243 "next to the editor sizes") and the site's "Editor sizes from
  100 to 200 %" still describe the size menu: now the window's handle (100-300 %), the right-click entry "Editor
  Back to 100 % Size", popup menus at the editor's size. Section locks: the help text was updated for both looks.
- **Lessons:** VSTGUI's cairo backend dies silently on degenerate shapes (arc of radius 0: nothing drawn until a
  resize) and IGNORES fillLinearGradient's transform argument (skincairo.h pushes it on the context). A layout
  patch that gives a key its own bitmap must give its pressed state one too (shared PressedBack bitmaps). The
  reviewed label layout depends on the section headers' ORIGINAL rectangles (attribute WasRect). Run
  `ctest -R "gui_pages|skin_live"` after every change to the live drawing; for refactors compare vtirender
  renders of the pages (shots.sh) byte for byte before and after (`cmp`). The renderer only draws NormalBack,
  DisabledBack, PressedBack, NormalHandle and the three font attributes, and never a 0 x 0 element (REMOTE's
  "MIDI Channel Behaviour" menu in the TI layout).
- **Test pitfalls:** with the Virus attached, nativehost runs cut off by `--seconds` can leave a bank sync
  unfinished: every next start shows the start-up screen again and gui_pages_after_resize fails ("lit tab at
  None"); one run of ~90 s lets the read-only sync finish. Clicks in the editor reach the real Virus (a browser
  click loads into the part's edit buffer, a menu choice sets a parameter: known writes, never a store). Menus
  are now as large as the editor and open upward near the screen's bottom: click positions in scripts change.
- **How to check the look without the Virus** (the user's REAPER may hold it; never start a second instance
  against the device while it runs): `VTI_NATIVE_FAKE_PRESENT=1` shows the pages without a device,
  `XDG_RUNTIME_DIR=<empty folder>` keeps the broker out of reach (the "No Virus" diagnostics page),
  `VTI_NATIVE_DEBUG=1` logs "no live drawing for NAME",
  `VTI_NATIVE_ZOOM=1` fixes the start size (never saved), `nativehost PLUGIN --editor --resize W H --seconds N`
  resizes like a DAW. vtirender renders a page with values: `--set VirusControl/SelectedPage=N --set
  "Locks/Oscillator 2=1"`. Scripts in the git-ignored `work/skin-baseline/tools/`: `pages2.sh`, `grab2.sh`,
  `xclick.py` (left clicks only; for a right click set `b.button = 3` in a copy), `sig.py`.
- **Installed on this machine:** `~/.vst3/TI Revive.vst3` = the dev build of this branch without the PNG path
  (release 0.8.45 kept in `~/.local/share/virus-ti-native/TI Revive.vst3.release-0.8.45`); `skin-modern.on` in
  `~/.local/share/virus-ti-native`. The old bitmap folder `skin-modern` next to it is read by nothing any more
  (left in place; delete it when the user agrees). Install a new .so with cp to a temp name + mv (cp over a loaded library can crash the DAW).
- **Tests:** `ctest --test-dir build-native` 12/12 without gui_duplicate_editors (needs the Virus free), vtitests
  1143. Linux only.
- **Loose ends:** a `git stash` entry from 2026-11-28 (identical to a commit, can be dropped); one more point in
  work/HANDOFF-private.md (2026-11-28).

## Goal

A TI Revive skin of our own in the style of design concept 5 (canvas claude.ai/artifact/JykvmPXdB8WSpnXDNmB1kf, the
"Modern" artboard): the original's layout and every feature, our own artwork. Rule 1: no Access pixel is used (the REMOTE panel was the user's recoloured picture from
2026-11-28 to 2026-11-29; now our own drawing of it); the user's own editor layout only says where each control sits and what it controls.

## How it works

- `src/editor/modernskin.inc` (Skin::write_all) makes a drawing for every bitmap name the TI and Snow layouts use:
  page cards with titles, labels placed clear of other controls, arc knobs, segmented buttons, sliders, menus, the
  6 px text font, browser program numbers, REMOTE key names and front panel, start-up and sync progress, the
  diagnostics picture (the editor's own Easy page).
- The plug-in (`modernvector.cpp`, VSTGUI) and `vtirender` (cairo) draw those live instead of the Access bitmaps
  when the skin is on: `skin-modern.on` in the plug-in folder or `$VTI_SKIN_MODERN`. No files.
- (Until 2026-11-29 the tool vtiskin wrote them as PNGs into a skin folder; the history below still says so.)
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
- 2026-11-28 user review (review page claude.ai/artifact/EN2wNusUBESwfKo4BbkkNa, notes in its db, TI only). Decided
  (user): pictures first, then a small layout patch table for controls that must move or grow. Plan:
  1. cards: grouping contrast like the original, sub-panels with titles (Volume, FM, delay Filter, Common parts),
     one new title style for all cards, bigger label text;
  2. one combobox style (menu + up/down) with larger targets;
  3. pictures where the original has them: LFO and osc waveforms, arp keys, search icon, pulse width display;
  4. lines and arrows: mixer, Vel > Osc, envelope amounts, matrix source -> destinations;
  5. pages: round +/- , even envelope keys, LFO rings bigger and centred, arp card when off, Common finished, the
     whole Virus panel on REMOTE with knob markers, a fuller Config page, own No-Virus page later;
  6. 2x bitmaps for HiDPI (vtiskin draws at 2x, the plug-in loads them when zoomed);
  7. layout patches: bigger LFO knobs, envelope keys, browser top bar, search field size.
  Done: 1 (darker page, cards with a fine edge and bigger titles, sub-panels after the original's inner groups:
  Volume, FM, Routing, distortion Filter, phaser LFO, EQ bands, delay Filter, Predelay, Carrier, Modulator, the
  Common fields; labels 9.5 px and shrinking to 8.5 before switching sides). The FM panel has no title: its knob
  labels must sit above (the wavetable menu blocks below), so the title waits for the layout patches (7).
  Done 2026-11-28 as well: 2 (menus and their up/down keys as one control), 3 (waveform pictures on LFO and sub osc
  keys and in the LFO display, a pulse width display 50-100 %, arp shift arrows, browser magnifier and Category),
  4 (mixer, matrix and reso velocity lines; velocity labels name their target), 5 in part (round +/- with "+" at the
  default Positive (value list "Val Name Envelope Polarity"), visible unselected keys, faint steps behind the arp
  hint, the REMOTE panel sketched in sections with keys and knob pointers, Common soft knob panels, Config card full
  width). Left: 5 bigger LFO rings and a fuller Config page (both need 7), the own No-Virus page; 6 and 7.
- Page by page from 2026-11-28 (user: follow the notes word by word, the layout need not follow the original).
  Layout patches (7) exist: src/editor/modernlayout (tests: test_modernlayout), applied once when an instance loads
  with the skin on (plug-in, vtirender) and always in vtiskin; the editor takes the skin decision from the instance,
  so layout and bitmaps match. Easy done: Volume / Filter / Amp envelope panels with larger controls (80 px rings,
  150 px cutoff), soft knobs in panels with name fields, larger effect knobs, 11 px labels.
  VTI_SKIN_MODERN=0 now switches the skin off even with skin-modern.on (vtirender's original-look renders were
  Modern after the switch file was set; baseline re-rendered).
  Easy round 2 (user notes: title padding, orange, upper case, centred; filter like an oscilloscope; nicer cards):
  reworked pages (vtiskin reworked_pages) get centred accent title tabs and upper-case panel titles; every big ring
  showed an oscilloscope graticule (reverted in round 3: "doesn't fit"); every card a soft gradient with a fine
  top highlight. Easy round 3: the title is a banner over the card's whole width.
  Easy round 4 (on Fable; user: "still lacks a good UI/UX", banner "not fitting"): redesigned as the signal's
  way - Sources > Filter > Amp cards with flow chevrons, a 176 px cutoff ring with a larger response display,
  six equal 64 px knobs below (effects and soft knobs centred in their cards, round 5; user: "looks good for now");
  no nested panels; titles = small caps behind a short accent mark (reworked pages).
- Browser round 1 (2026-11-28): one toolbar line per list - bank menu, previous/next keys of their own, Category and
  a search box (magnifier + field as one box) as high as the menus; each list in its own card. The list itself
  (8 x 16 names, 11 px rows) is drawn by the renderer and keeps its size. Round 2: magnifier and field join with
  square edges, 8 px between all toolbar items.
- Browser accepted ("look good"). Osc round 1 (2026-11-28): patches can address a group container by bitmap and
  condition (test: modernlayout_moves_a_group_by_bitmap_and_condition); oscillator 2's FM / sync knobs in a titled
  panel drawn in the container's own bitmap ("FM" / "SYNC"), labels below, FM mode menu inside; labels fixed from
  the mode renders (HyperSaw: Detune, Sync, Sync amt, Vel > Sync; grain: F-shift, F-spread; a label next to a
  container's left edge is allowed); cards with 8 px gaps and the reworked titles; lock indicators are a line over
  the title; smaller knobs in the Noise and Punch cards. shots.sh renders the Osc page in all seven modes
  (02-osc-wave, -hsaw, -wt, -pwm, -simple, -complex), also on the review page.
  Osc round 2 (user: titles too close on osc 1/2, combobox and keys look divided, Noise/Punch tight): every menu
  with up/down keys is joined into one control on all pages (modernlayout join_menu_keys, tested; apply_modern =
  patches + join); osc 1/2 titles sit on the mode menu's line (Card.ty); Noise/Punch knobs 34 px with more room.
  Osc round 3 (classic view accepted; wave select: selector over the whole width at the bottom, better vertical
  alignment, the display circle "choppy"): patches reach nested elements from a root group (tested); the classic
  box (wave select, pulse width, HyperSaw fields) spans the card with its contents on one centre line; the
  DSP_BG_Osc_View bitmaps draw nothing, so the ring's ground is a clean circle in every mode. Round 4: the wave
  box's menu key is a 16 px square in the box's middle, its chevron centred ("the rest looks good").
  Round 5: the kind of oscillator (CLASSIC / HYPERSAW / WAVETABLE) stands in the ring's display again.
- Osc accepted ("OSC page is good now"). Filter round 1 (2026-11-28): titles on the mode keys' line, 8 px card
  gaps; the routing display is a block diagram per mode and the keybase a keyboard under a marker (what the
  original's displays show, seen in vtirender renders of the user's files; drawn anew); envelope keys F/3/4 are
  26 x 23 px (were 15 x 28, "hard to hit"); displays and amplifier knobs lower under the titles.
  The Analog light is lit in analog mode (the layout's reversed bitmap BTN_Alu_LED_REV: its resting frame is the
  lit one). shots.sh also renders 03-filter-par and 03-filter-split (analog mode).
  Round 2: envelope and key follow knobs higher, their labels were cut at the cards' lower edge. Round 3: key
  follow centred under each filter's ring.
- Filter accepted ("looks good"). LFO round 1 (2026-11-28): rate rings 100 px in rows 1-2 with a plain dark centre,
  card rows of equal height with 7 px gaps, knob rows and sliders placed so that every label ends inside its card,
  a clock on the tempo sync key, labels Mono (lit = Mono per value list "Val Name LFO PolyMode"; was "Poly Mode")
  and Link (was "LFO1 Mod Link"). Round 2: the link is a chain key between the two knobs it links, a bracket from
  each knob's label down to it. Round 3: shape pictures as the original's display draws them (the sawtooth one
  falling ramp, S&H held random steps, S&G random glides); the S&H and S&G keys carry their names.
- LFO: no further notes after round 3. Matrix round 1 (2026-11-28): a slot reads source -> destination -> amount
  (source menu on the header line beside the title, per row the destination menu, then the amount slider; the
  original has the slider first); a trunk with an arrow into each row; a patch that renames a control's bitmap
  renames its disabled-state bitmap too (<name>_Trs.png, tested). shots.sh also renders 05-matrix-used.
  Round 2 (user: content not vertically aligned; "sliders first and then combobox"): rows back in the original's
  order, slider then destination menu; header and rows centred in the card's height.
- Matrix: round 2 shown. Arp round 1 (2026-11-28): the pattern editor's shift and randomize keys moved into its
  card's header line with the "Randomize" caption; the editor's background has its own bitmap name
  (BG_Arp_User_Pattern.png; the layout shares one with the "switch to User" state), so the knob rows are named
  there (VEL above the bars, LEN below) without showing in the off state; bars 140 px high (were 128); Hold key
  as high as the menus; action keys (KickButton) have a key face.
  Round 2 (user: "buttons and randomize should be on the bottom"; knob labels close to the panel's border): the
  keys back in a row at the bottom (bars 118 px), Note length and Swing higher in the settings card.
- Arp: round 2 shown. FX 1 round 1 (2026-11-28), from renders of seven combined states (chorus, filter bank and
  distortion types; shots.sh 07-fx1-s1..s6): the distortion's first knob is named by its container (Drive /
  Intensity / Cutoff; it read "Intensity" always), labels no longer doubled (two containers and a knob 1-2 px
  apart, now in one place), the Filter panel comes with the two filter containers' bitmaps (was drawn for every
  type), a Slow / Fast switch for the rotary speaker (value list "Val Slow/Fast": low = Slow), Vowel, LP - BP - HP,
  a Stages caption; cards with 8 px gaps, the EQ's three bands as cards of their own.
  Round 2 (user: "the symbols on top right are wrong"): the chorus shape keys' disabled and pressed bitmaps end in
  _DIS / _PRS, which the label lookup did not strip, so SH and SG fell back to tiny glyphs while the chorus is off.
- FX 1: round 2 shown. FX 2 round 1 (2026-11-28), from renders of the delay types (shots.sh 11-fx2-classic,
  11-fx2-ratio): the delay's second panel is titled by its container (LFO for the classic delay, Filter for tape
  delays; it read "Filter" always), Ratio labelled, the delay menu without its squeezed "Type" label, the big
  rings labelled Send, the delay's and reverb's on / off lights beside their cards' titles (20 px, own bitmap),
  the vocoder link as the chain key with a bracket; card rows of equal height. All panel titles on reworked pages
  now stand at the panel's left. Round 2 (user): the delay display box's labels above its menus.
  Round 3 (user: "bands is missing the indicator for up down"): Bands is a field box; every value field carries
  up / down marks at its right end (the original's triangles: the value is stepped by dragging). Round 4: field boxes
  1 px
  higher (the value text stood above their middle), the vocoder's Mode label above its menu.
  Round 5 (user: "type and mode are flipped"): the reverb's menus named as the original names them - the first
  (parameter Reverb/Mode) "Type", the second (parameter Reverb/Type) "Mode".
- FX 2: round 5 shown. Common round 1 (2026-11-28): the page's whole height in three rows of cards (Common and
  Output, Pitch bender and Category, a card per soft knob), fields 64 px and menus 20 px high, every label above
  its control; a menu's stepper keys (DSP_Menu_Inc / _Dec) follow it when a patch moved the menu (join_menu_keys,
  tested); the surround slider's ends named Main and Second. The Snow's main out parameter has its own name
  ("pr Output Select Control2/3"): patched and labelled too (it stayed behind on the first render).
- Common: round 1 shown. Utility round 1 (2026-11-28): a patch may address an element by where it stands in the
  layout (from_x / from_y, tested; the Config page's info texts have no parameter or bitmap). Config: an Audio
  card (both menus 240 x 20 under their names) and the Info card right below it (was at the page's bottom); the
  lower part of the page stays empty - the page has no more settings. REMOTE: three cards (templates, the picked
  knob's name and MIDI string, the front panel), larger name fields and Load / Save keys.
  Round 2 (user: the panel "needs to be really 1:1", it is the hardware's layout; decided: recolour the user's own
  picture): vtiskin reads BG_Page_Remote.png from the user's Access files when the skin is generated, turns its
  lightness round into the dark palette and paints the panel area (frame 213..879 x 172..463) into the page; the
  knob keys draw only the picked knob's brackets. THE ONE EXCEPTION to "no Access pixel is used" in this skin: the
  generated bitmap stays on the user's machine (plug-in folder), nothing of it is in the repository. Without the
  file: the knob faces and key outlines as before. The Snow has no REMOTE page (its utility view 0 is empty in the
  original too). Round 3 (user: "the dropdown buttons are wrong on usb audio mode"): the taller menu
  repeated its shared 13 px picture (two chevrons); it has a bitmap name of its own now, and a patch that renames
  a tiled bitmap carries its tiling to the new name (tested). Round 4 (Snow, user: "the controls are misaligned"): the
  Snow's surround output is "Global Surround/pr Output Control2/3" (patched and labelled); its down key is 6 px
  wider than its up key in the layout, a joined stepper makes both as wide as the upper one (tested).
- Utility accepted (TI); Snow Config round 4 shown. Diagnostics / "No Virus" round 1 (2026-11-28, user: our own
  screen of the plug-in there, as the original has its own, with a disconnect sign): vtiskin draws a small editor
  (Easy page, greyed) with an unplugged-cable badge in the accent, on every diagnostics page (one background). The
  texts on the right are the layout's own (the original's wording), drawn by the renderer.
  Round 2 (user: "the real easy page rendering of the plugin like the original"): `vtiskin OUT --mini EASY.png`
  embeds vtirender's picture of the Easy page in this skin (our own artwork throughout), scaled to 430 px; two
  runs, see work/skin-baseline/genskin.sh OUT. Without --mini the drawn outline stays. GENERATE THE SKIN WITH
  genskin.sh from now on. Round 3 (user: the sign "more modern and gentle"): a smaller dark badge with a
  fine accent ring and the plug and socket in thin accent lines.
- All pages reviewed once. After the first look in REAPER (user 2026-11-28): knobs the original draws without a
  value ring (KNB_Standard, KNB_Klein, KNB_Semi; ours replacing them: KNB_Easy_Env, KNB_Osc_Small) are plain here
  too - face, pointer, two end marks, no track, no accent arc; the indicator knobs (KNB_Ind_*, the rings) keep it.
  Part rows (TI): a dark name field in every row (accent edge on the selected part), Load / Save as lighter keys
  beside it (they ran together with the field). Pulse width: high part above and low part below a middle line, both
  filled, 50 .. 99 % (the original's range; ours said 100), the value in the corner under the high part.
  Snow part panel: the header's name field and output menu as two fields, Load / Save as key faces, the part's
  on / off key a speaker (lit when sounding), Pan and Volume named at the left, the pan slider bipolar (own
  bitmap FDR_PR_Pan_Bip.png by a patch). The header's fields moved 1.5 px up to the text's middle (user note).
- Resize by the window's handle (user 2026-11-28; plug-in code, both looks): `canResize` true,
  `checkSizeConstraint` and `onSize` use editor/editorsize.h (tests: test_editorsize; 100-300 %, proportions kept,
  the dragged edge leads); the "Size ... %" entries left the right-click menu (MenuAction::Size, kEditorSizes
  gone); ui-zoom is written on close, never by a run with VTI_NATIVE_ZOOM (my first test runs overwrote the
  user's ui-zoom with 3; reset to 1). Tested: vtitests, ctest 10/10, nativehost `--resize W H` under Xvfb
  (new option: asks and tells like a DAW) at four sizes, one screenshot at 150 %. NOT tested: REAPER or any DAW,
  Windows, macOS (VST3 and the AU wrapper), a host that ignores checkSizeConstraint. ON MERGE: README "Editor
  size" paragraph and the site's "Editor sizes from 100 to 200 %" line still describe the menu.
- VECTOR PIPELINE (user 2026-11-29: resized, the skin's PNGs are blurry; decided: the Modern skin is drawn live
  by the plug-in, the original look stays as it is). Design:
  - the skin's drawing code moves from tools/vtiskin.cpp to src/editor/modernskin.inc, compiled twice: by the tool
    with <cairo.h> (PNG output, until retired) and by the plug-in (plugin/source/modernvector.cpp) with a shim
    that provides the used cairo calls on VSTGUI (CGraphicsPath, CDrawContext, internal linkage: no clash with the
    libcairo VSTGUI links on Linux);
  - Skin no longer writes strips itself: `strip()` hands {name, w, h, frames, draw(cr, frame), alpha} to a sink;
    the tool's sink renders PNGs, the plug-in's keeps the recipes;
  - the plug-in's canvas returns a recipe handle from image(name) and draws it in blit() (frame = sy / h, clipped
    to the destination), through the context's transform: sharp at every zoom, no filmstrips;
  - stages: 1 knobs, rings, sliders, keys (not tiled); 2 cards, panels, titles, labels, tiled menus; 3 displays
    and the rest, then the PNG generator goes. Not converted = its PNG as before. The REMOTE panel and the
    diagnostics picture stay pictures.
  Stage 1 DONE 2026-11-29: plugin/source/skincairo.h (the ~30 cairo calls on VSTGUI), modernvector.{h,cpp} (Skin
  with live_only, recipes by bitmap name), VstguiCanvas::image/blit draw a recipe where a strip frame was copied;
  VTI_SKIN_PNG=1 switches the live drawing off (compare), VTI_NATIVE_FAKE_PRESENT=1 shows the pages without a
  Virus (tests of the look while a DAW holds it). The tool's 434 PNGs stayed byte-identical through the refactor.
  Tested: vtitests, ctest without gui_duplicate_editors (REAPER held the Virus), nativehost under Xvfb at 200 %
  with and without VTI_SKIN_PNG (Easy page: rings, knobs, keys sharp, same shapes). NOT tested: other pages by
  eye, REAPER, Windows (Direct2D arcs), macOS; the shim's clip, gradient and picture calls are stand-ins (stage 2).
  Install the .so with cp to a temp name + mv: cp over a loaded library can crash the DAW that has it open.
  First look in REAPER (user): knobs "a little bit jagged", and the editor "hangs" on page clicks until the next
  resize. Fixed: the live drawings set kAntiAliasing | kNonIntegralMode (the context was left without); the
  frame pacer's wait is capped at 250 ms (FramePacer::MAX_WAIT_US, test framepace_back_to_back...: a resize draws
  the editor back to back, the pacer summed that up as one frame and held every repaint back for twice the sum);
  the Modern skin's remaining PNGs are no longer Lanczos-sharpened (every new size filtered every picture of a
  page again). The hang's cause is reasoned from the code and the log's "held back" counts, not reproduced.
  THE HANG'S REAL CAUSE (reproduced 2026-11-29 with clicks sent under Xvfb; the pacer was not it): a slider at
  value 0 draws a rounded bar of width 0 = arcs of radius 0; VSTGUI's cairo path scales by the arc's size, a scale
  of 0 puts the window's cairo surface into its error state and nothing more is drawn until a resize makes a new
  surface. skincairo.h: an arc without size is only its point. Test: gui_pages_after_resize (tests/gui_test.sh
  pages + gui_pages.py: resize to 150 %, click eight tabs, the lit tab must follow; fails without the guard).
  The pacer cap and the sharpening change stay (both right on their own).
  Stage 2 DONE 2026-11-29: containers (except BG_Page_Remote, BG_Diagnostics) and menus in Skin::make's
  live_only branch, their lambdas by value. skincairo.h keeps paths as its own commands (a VSTGUI path belongs to
  one drawing device) and draws fill/stroke/text ops; linear gradients via fillLinearGradient, cairo_paint fills
  the picture. Single pictures (frames == 1) are RECORDED at first use (ops from the origin, alpha 1) and
  replayed through the blit's transform and alpha: a page's label placement is far too much work per repaint.
  Tiled menus are `sized()` drawings: Canvas::draw_sized draws them whole at the control's size instead of
  9-part tiles (no clip seams at fractional zoom; the "Category" word stays centred). decorate() now always takes
  the sub-panel titles of its own background (in the plug-in backgrounds are drawn in any order). The tool's 434
  PNGs stayed byte-identical. Tested: ctest 10/10 without gui_duplicate_editors, nativehost under Xvfb at 150 %
  with and without VTI_SKIN_PNG (Osc, Filter, Matrix, Easy by eye: same shapes, sharp; labels in VSTGUI's text
  rendering, a little wider than cairo's). NOT tested: REAPER, Windows, macOS; repaint cost of a replayed page not
  measured (a few hundred ops per dirty region).
  VSTGUI's cairo backend IGNORES fillLinearGradient's transform argument (cairographicscontext.cpp
  fillLinearGradient): skincairo.h pushes the transform on the context for gradient fills. The page cards only
  looked right because their transform is the identity; the REMOTE panel (translated) showed dark boxes in every
  redraw region. Text in the plug-in is no longer rounded to 1x pixels (text_x): uneven letter spacing at zoom.
  Stage 3 DONE 2026-11-29: live_only now makes every drawing except BG_Page_Remote and BG_Diagnostics (the 6 px
  font, handles, progress, value displays, meters, display fields); all stored lambdas by value. skincairo.h:
  cairo_clip is a rectangle (the clip path's bounds; Clip/Unclip ops, cairo_restore undoes the clips since its
  save), enough for the key follow display. Tool PNGs byte-identical again. Tested: ctest 10/10 (without
  gui_duplicate_editors); nativehost under Xvfb at 150 %: Browser, Filter, LFO, FX 1, FX 2, Common, Utility
  by eye, and those six pages pixel-identical with an EMPTY skin folder (nothing left from PNG there). NOT
  tested: REAPER, the Snow, Windows, macOS, the start-up/sync progress and meters moving.
  User's bugs from REAPER (2026-11-29), fixed: (1) the browser's selected patch showed the Access font (white on
  blue) inside our accent frame - the skin never made SelectedFont bitmaps: now FNT_LCD_5x7_White_Inverse = white
  (on the accent fill or frame), FNT_LCD_5x7_Rot_Browser (REMOTE list) = accent; (2) the classic delay's Mode menu
  cut "Ping Pong 4:3": layout patch 95 -> 106 px; (3) the LFO link key pressed drew a round LED at the wrong size,
  sometimes left on screen: its PressedBack (BTN_Alu_LED_PRS) is shared with other keys - a patch that gives an
  element its own bitmap now also renames its PressedBack to <name>_PRS.png (also BTN_FX_Switch_LED). Seen fixed
  under Xvfb (link key 1 of 5 runs was wrong before), not yet in REAPER.
  Section locks and help mode (user 2026-11-29: "the section lock has bugs and the help overlay is a bit off; it
  should follow our new skin but not destroy the original behaviour"): the lock headers (DblClkButton Locks/...,
  E378) stood at the original's header bars, so a locked section showed a 2 px line at odd places (over Osc 2's
  middle). modernlayout place_headers now moves each onto its card's title (card = most overlap; Card/page_cards
  moved from modernskin.inc to modernlayout.{h,cpp}), ending 3 px before the next control or caption on the
  title row; locked = accent frame round the title + padlock (frame alone where the padlock does not fit:
  Noise, Punch, Slot 1-6, Delay, Reverb). The part rows' lock strip = an accent bar, the padlock beside "?" = a
  padlock (both drew the same 2 px line before). Labels keep clear of the headers' ORIGINAL rectangles
  (attribute WasRect): the reviewed label layout relied on them (without, labels moved onto titles); all page
  backgrounds byte-identical to before. Help mode (viruseditor draw_help/draw_note, HelpLook): Modern = rounded
  accent frames, dark card note with accent edge, the hint as a pill in the bottom bar left of the padlock;
  the original look's blue frames unchanged (seen in nativehost both ways). Lock looks seen in vtirender with
  Locks/... set; NOT tested: a real double-click lock in a DAW.
  Menus (user 2026-11-29: "the context menus look a bit off when resized"): the menu windows kept the monitor's
  scale whatever the editor's size (a deliberate choice from the fixed-size days, comment in popupwindow_win).
  PopupView::open now takes the user's editor size and multiplies it into the menus' screen scale (window size,
  placement and drawing all go through it): a 200 % editor has 200 % menus, 100 % is unchanged. Both looks
  (not a skin matter). Seen at 150 % under Xvfb: sharp, an entry click picks the right one. NOT tested:
  Windows, macOS (scale 1 in points there; the same multiplication), REAPER.
  Back to 100 % (user 2026-11-29): right-click menu entry "Editor Back to 100 % Size" (editormenus.h ResetSize,
  enabled while the size is not 100 %, before Panic; test editormenus_edit_menu_size_reset);
  VirusEditor::reset_zoom sets the zoom, the host gets the size through resizeView, a refusal keeps the old size.
  Seen in nativehost under Xvfb: 1360x769 -> resizeView 907x513, drawn right. NOT tested: REAPER, other hosts.
  Help hint (user 2026-11-29: glitch at the bottom bar): the Modern hint covered the display's controls (and a
  hovered one's frame). Now it sits in the bar's free space between its last control and the padlock, on two
  lines when one does not fit, else above "?" as in the original; notes keep clear of it (help_hint_r_; in the
  original look too, where the note above the display covered the hint). Seen at 150 % in both looks.
- Open: the plug-in does not make the bitmaps itself (vtiskin by hand; cairo is Linux only), Windows/macOS not
  built, some labels shorter than the original's, a few small toggles without a label.
