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
    Round 6f (not committed): Easy - the six lower knobs on one middle line, their names on one line (checked);
    Filter - ANALOG MODE under R1, on KEY FLW's middle line: filter 1's knob and the key stand as a pair centred
    under the ring, between the VEL names (filter 2's knob stays centred alone); LFO - ASSIGN on its amount
    knob's name line: the two upper rows of cards 7 px higher (152), LFO 2's row 7 px lower, LFO 3's row 101 px
    with a 68 px rate ring (was 83, strip KNB_LFO_Rate_Small.png); ENV MODE keys back at round 5's middle. K4
    keys take clicks in 29 x 29 around their middle where no other control stands (HitPad="6,8" from
    modernlayout pad_keys, second pass of EditorRenderer::hit_test; unit tests and a live check per key).
    Round 6g (user's decisions on 6f, not committed): RULE "a card should not align with a different card" -
    alignment rules apply within one card only. So Easy and Filter are back at 6e exactly (the six Easy knobs
    not on one line; ANALOG MODE and filter 1's KEY FLW where they stood, the key stays R1's exception; both
    pages pixel-equal to 6e). LFO: ASSIGN stands 4 px under its own menu (own_line, like MONO; the unnamed
    amount knob sets no name line); in LFO MODULATION 1/2 knob and menu 10 px lower, the name where 6f had it;
    in LFO MODULATION 3 knob, menu and name in the middle of the room under the title. The 152 px cards and the
    68 px LFO 3 ring stay: the name's place needs the 7 px.
    Round 6h (not committed): a knob's name stands 2 px under its knob on every page (KNOB_GAP, was 4), and so
    does every name that shares a knob row's name line (R1); names of controls in no knob row keep 4 px
    (LABEL_GAP: MONO, ASSIGN, lone menus and sliders). With that the LFO cards are back at 145 / 115 px and LFO
    3's ring at 83 px (6f's taller cards undone): in LFO MODULATION 1/2 the ASSIGN knob stands at y 136 / 288
    (2 px above round 6), menu 10 px below, ASSIGN 4 px under the menu, 11 px from the name to the card's end;
    LFO MODULATION 3's row 4 px lower than the original's, in the middle under the title.
    Round 6i: the ASSIGN rows of LFO MODULATION 1/2 2 px lower again (knob y 138 / 290): 10 px under the names
    above, 9 px from ASSIGN to the card's end.
    Round 6j (not committed). RULE 0 (user): "the controls should be reusable controls, so changing one should
    affect all of its kind" - the room from a control to its name is one value per kind, in one place
    (modernskin.inc, beside LABEL_GAP), used by placement and checks alike: NAME_GAP 8 px for knob, value wheel
    and on/off key, counted from the control's VISIBLE edge (knob_inset: a wheel's rim ends 1 px inside its
    element, a knob's body s*0.13 inside - a 43 px knob's name stays 2 px under its element, a wheel's now 7 px);
    LABEL_GAP 4 px for menu, field, slider and word key from the element's edge. 6h's KNOB_GAP is gone.
    RULE "each card lives on its own": no line is shared across cards. Easy: SOFT KNOBS and EFFECTS each centre
    their content under their title (checked), the six names no longer share a baseline; a soft knob's name
    stands LABEL_GAP under its field's box. R1 for on/off keys: a key in a knob row stands so low that its
    name, NAME_GAP under it, is on the row's name line (SYNC, HOLD, LFO 3's MONO: 9 px under the knobs' middle
    line); menus stay on the middle line with their names on the knobs' line. LFO 1/2: MONO's key 4 px higher,
    ENV MODE's 4 px lower (both names where they were). Osc: the lower KEY FLW / VEL knobs 3 px lower, COLOR and
    INTENSITY knobs 2 px higher (their names keep their places).
    Round 6k (not committed): an on/off key stands on its knob row's middle line again (6j's 9 px drop undone)
    and keeps its name NAME_GAP under itself, off the row's name line - the user's explicit exception to "one
    name line per row" (own_line now means every on/off key not named above, and the LFO ASSIGN menu). LFO 1/2:
    MONO back on the middle line, its name 8 px under it; ENV MODE's key 8 px under round 6f's place so that its
    name above keeps clear of MONO's. Easy soft knobs: FIELD_GAP 7 px from the knob's visible edge to the field's
    box and from the box to the name (checked: equal, and the order knob, field, name), content centred.
    ctest 15/15 (-E 'gui_duplicate_editors|gui_wayland_answer|gui_editor_reopen'). Not seen: the plug-in window
    itself, Windows, macOS, a DAW, hardware.
    Card headers (same round, user): every card's title stands HEADER_Y (5 px) under its card's top, HEADER_H
    (20 px) high (modernlayout.h); the Card field that lowered a title (OSC 1/2 and FILTER 1/2 by 17 px, the
    Matrix slots by 9) is gone. A menu beside a title begins at HEADER_TOP (10 px, where the title's bar and
    capitals begin) and hangs down from there at its normal 23 px - OSC 1/2's model menus only; keys beside a
    title stand in the middle of the header line (FILTER 1/2 mode keys, FX 2 on keys; user: "Filter was
    correct"). FX 1's Distortion menu is as before 6k (user: change only what was asked for). check_page checks
    it. (The Matrix slots: round 6l below.) The freed 17 px: OSC 1/2 side knobs 8 px up, ring and
    display 4 px up, the box at the bottom stays (changed again by the Osc centring try below); FILTER 1/2 everything under the header 8 px up as one block (KEY FLW and ANALOG
    MODE keep their arrangement); the Matrix rows stay.
    Easy page (user, first as a try on VOLUME): every card's content, controls to names, stands in the middle of
    the card's whole height, the header counted in, each card on its own (check_layout, all five cards, 1 px
    tolerance). Moved up: VOLUME wheels 9 px, FILTER 1 px, AMP 1 px, SOFT KNOBS 12 px (knob, field, name
    together), EFFECTS 12 px. RESO follows the Filter ring's middle and stands 8 px lower than the VOLUME wheels.
    The rule in its last form (user, same day; check_layout, one check for all of them): a card's content, inner
    panels included, stands in the middle of the card's whole height, but what stands under the title keeps
    TITLE_GAP (5 px, modernskin.inc; the most NOISE and PUNCH have room for in their 77 px) to the title's
    capitals - then the content is pushed down to exactly that, off the middle. It holds for the Easy, Osc and
    Filter pages and LFO MODULATION 3. In the middle: the five Easy cards, AMPLIFIER (4 px up), LFO MODULATION 3
    (ASSIGN knob and menu 11 px up). Pushed down to TITLE_GAP: OSCILLATOR 3, UNISON, NOISE, PUNCH (the first two
    where round 6 had them, NOISE and PUNCH knobs 2 px lower than 6j), MIXER (sliders and lines 2 px up from round
    6), OSCILLATOR COMMON (unchanged), FILTER COMMON (top slider 2 px up), the two envelope cards (3 px up).
    OSC 1/2 and FILTER 1/2 follow another rule (user, same day): the big ring stands in one place and size on
    both pages, per side - frame 274,96 and 714,96, 129 x 129 (page y 51; check_page compares them). y 51 leaves
    the Osc ring 15 px under the model menu and 24 px above the classic box, and the Filter block 21 px under the
    header line and 13 px above the card's end; OSC 2's ring went 2 px right (510, the mirror of side 1). Around
    it: Osc side knobs at page y 39 / 150 (11 px under the header line, 11 px above the box), Filter 1/2 content
    as one block 4 px higher than in round 6 (KEY FLW and ANALOG MODE in their arrangement).
    Amplifier envelope display (Filter page): 238 px wide, 7 px before its card's end like the filter envelopes'
    (check_page compares them), a picture of its own (DSP_Env_Amp.png); its stages spread with the width
    (attribute CurveWidth = 201, the width they were measured for; editorrender env_geom, unit test
    editor_graph_handles_round_trip). The filter envelopes' display and the knob rows are unchanged.
    Filter KEY FLW and ANALOG MODE (user): KEY FLW a third of the card from its left edge in FILTER 1 (page x 72),
    mirrored in FILTER 2 (594), like the original's; ANALOG MODE an on/off key (K4, 17 x 13, HitPad) right of
    KEY FLW on its middle line, its name NAME_GAP under it (bitmap names BTN_Filter_Analog_LED*.png; the lit
    state was inverted twice at first, seen in the render with Filter 1/Mode = 5). check_page checks both.
    LFO page (user): LFO 1 and 2 in the middle of their cards (5 px up, the clock and shape keys got patch rows
    for it), LFO MODULATION 1 and 2 pushed down to TITLE_GAP (2 px up). The rate wheels: LFO 3's 66 px, the largest that stands
    in the middle of its 115 px card with TITLE_GAP under the title (an 84 px try stood pushed down, the controls
    beside it not in the middle; it had 83); LFO 1 and 2 have 96 px (they had 100; "all three one size" was
    tried and taken back). LFO 3's keys and display 6 px up, its knobs and MONO 11 px up. FADE IN in an inner
    card of its own, as the original has it (a card of its own beside LFO 3 was tried and taken back). A chevron
    like the Easy page's between each LFO's card and its modulation card, in a 16 px gap like there: the
    modulation cards begin 8 px further right, the five knobs of MODULATION 1 and 2 respaced in what is left
    (at +8 each the Snow's and DejaVu's names ran out of room). check_page: LFO 1 = LFO 2 wheel, chevrons, gap,
    FADE IN's card; check_layout wants LFO 3 in the middle.
    FX 1 and FX 2 (user): the vertical pattern for every card. Their controls mostly stand where the layout has
    them, in containers per effect type, so modernlayout's lift_cards moves a card's content up as one block
    (px per card; what lies in the header stays). FX 1: Characters 12, Input 2, Env follower 10, Phaser 2, Filter
    bank 9, the three EQ cards 10; Chorus and Distortion stay (Chorus' shape keys stand at the top; the
    distortion's FILTER panel stands TITLE_GAP under the type menu, so the types without the panel are not in
    the middle). FX 2: Delay 6, Reverb 1 down, Vocoder 2. The distortion's type menu is as wide as the FILTER
    panel, edge on edge. The reverb's MODE stands above its menu (named_above), TYPE under its own. EQ LOW: the
    two knobs were one size on one line and in the middle already (8 and 9 px); GAIN looks larger because the
    bipolar knob kind draws an arc around a 2 px smaller body - not changed (a control kind, MID and HI alike).
    Round 6l, Matrix slots (user): the header is the standard one (SLOT n alone); the source menu stands on top
    of the three destination menus, as wide as they (160 px), four rows 26 px apart, the stack TITLE_GAP under
    the title (10 px to the card's end; the middle has no room). SOURCE stands right-aligned where the sliders
    end (a caption with sub = right-aligned); the tree line begins LABEL_GAP before that word, at its middle
    height, and runs to the trunk and down to the three arrows (the line's start follows the word's width, which
    follows the typeface). check_page: menu x and width, pitch, a line from the source's row; the container
    drawing: a line begins at the caption.
    A disabled slider (all of the kind): the track is not drawn under the thumb. The plug-in draws a disabled
    picture shape by shape at 37 %, so the track's line showed through the thumb; vtirender blends the whole
    picture and never showed it. vtirender's check draws the disabled frame with added shapes and compares the
    thumb's middle with the thumb 4 px above it.
    FILTER COMMON's routing panel (user, like the original's): ROUTING above the routing diagram (under the keys),
    SATURATION above its menu (no name under it), KEYBASE above the keyboard - a control's name style (regular,
    caps) at 9 px, 2 px smaller than a name, in the middle of the panel's width, the baseline LABEL_GAP above the control (the container draws
    them from the controls' places; it checks that they stand clear of what is above and inside the panel). The
    room: the diagram 28 px high instead of 42 (its two-row pictures with 12 px boxes), the panel 6 px higher
    (106..262). The Filter page says SATURATION twice now, like the original (vtirender's count check: 2).
    Round 6m (user 2026-12-13). Envelope displays: the stages keep the measured geometry of the original look
    (one after the other: a longer decay moves the sustain marker, the sustain segment's end and the release; a
    long envelope runs out at the right edge as there), env_geom scales it with the display's width (1 at the
    original's 209 px; the Modern displays are 201 and 238 px) instead of the CurveWidth attribute. A build with
    the geometry read from the original's code (sustain point fixed, E657) stood in the tree for an hour and was
    taken out: the user's seven reference pictures show the measured one. E657 is open.
    FX 1: CHARACTERS and FILTER BANK have their knobs on the line of CHORUS' (57.5 px under the card's top,
    17 px under the title, 36 px above / 8 below the content: under the middle on purpose, an exception in the
    centring check); check_layout compares the three cards' knob lines. Osc: SYNC 1>2 and ENV>OSC 2 with
    their middles at one and two thirds of OSCILLATOR COMMON's width (key x 315, knob x 364 in page px).
    FX 2: REVERB's wheel, menus and knobs 7 px up (lift 6): they stood 32 px under the card's top and 18 above its
    bottom while the PREDELAY card stood in the middle and satisfied the centring check alone; check_page now
    measures what stands beside the inner card (DELAY, REVERB) and the one knob line / name line of each card.
    FX 2 VOCODER: SPECTRAL BALANCE stands above its slider (named_above), the slider where the name stood (page
    y 380): source slider, SOURCE BALANCE, SPECTRAL BALANCE, spectral slider, LABEL_GAP each, 11.5 px from each
    name to the pair's middle; check_page compares the two halves. Side effect: the CARRIER / MODULATOR knob
    names no longer share the spectral name's line and stand 2 px higher, at NAME_GAP like other knob names.
    Sliders: no track under the thumb in any slider picture, dimmed or not (it was only the disabled picture:
    a control that cannot be used now - the vocoder's balance sliders while it is off - is its normal picture
    at 37 %, drawn shape by shape in the plug-in, and showed the line through the thumb). vtirender's check draws
    the normal picture with added shapes too; it was red on FDR_113_Bip, FDR_113_Uni, FDR_113_OscVol,
    FDR_Matrix_Bip, FDR_Mixer, FDR_Mixer_OscVol, FDR_Surround_Balance.
    VOCODER A/R (like the original): the name between its two knobs, in the middle of the rows nothing is drawn
    in (10 rows from the upper knob's body to the capitals, 10 from their foot to the lower knob's body; the
    check measures these edges with knob_inset) - the knobs 10 px further apart (page y 308 and 370), the name
    3 px lower than a name under a knob (name_line), the pair's middle within 1 px of where it was. The name no longer
    stands at the top of the card's content, so the card was re-centred: its content 4 px up (lift 6), the
    MODE / CARRIER / MODULATOR panels at 356 (TITLE_GAP under the title), the link lines with them.
    Osc: OSCILLATOR 3's mode menu begins where UNISON's begins (page x 22, was 28), its keys and name with it.
    Common: OUTPUT's slider and menu and CATEGORY's two menus over the card's width (18 px from both edges; they
    ended 33 / 31 px before the right one), SECOND OUT ends at the slider's end, the content 8 px up (27 px above
    and below). SOFT KNOB 1-3 like the original: DESTINATION n, its menu, the name's menu 8 px under it, NAME n
    LABEL_GAP under that (named_above no longer for Soft Knobs/Name n), then the four 7 px down for air under the
    title (34 px above, 21 below; the check wants 6 to 8 px under the middle). check_page
    Common, names: COMMON_LABEL_GAP = 7 (LABEL_GAP + 3) between a name and its menu, field or slider on this page
    only (label_gap(u) in name_line / gap_above; LABEL_GAP itself and every other page unchanged; a menu beside a
    higher field keeps the field's 2 px more = 9). Every card's content 1 px down. OUTPUT: MAIN OUT / SECOND OUT
    7 px under the slider's thumb (were 3), slider 1 px up, menu 1 px down; the card is full now (the end names
    3 px above the menu's own MAIN OUT name). Whether 7 becomes LABEL_GAP: the user's decision.
    Start pages: behind "Starting up" and "Syncing memory" the editor itself, dimmed (BG at 86 %, drawn live with
    cairo_live_editor as the diagnostics page's small picture already is: no picture file, no blur - the plug-in
    replays shapes); TI Revive in the middle of the ring; the sync page: title, "Syncing memory with Virus", the
    bar in the middle of the window (SYNC_X 263, was 480), the editor's two notes under it (viruseditor follows,
    10 px lower). vtirender: VTIRENDER_SYNC_NOTES="first|second" draws those notes.
    Round 6n: the sync page and the diagnostics pages cover the whole window like the start page (modernlayout
    cover_window; the layout has them over the pages' area only, so tab bar, bottom bar and part list stayed
    undimmed), all with the skin's dim_editor. Diagnostics: no small picture and no DIAGNOSTICS title any more,
    the text block in the middle of the window's width (DIAG_X 260) on a card, the unplugged mark above it; the
    editor's own driver lines follow (viruseditor). VOCODER: the balance slider group on the A/R knob pair's
    middle (5 px down), its two names 2 px further from their sliders (label_gap); SOURCE BALANCE keeps its own
    line (own_line). DELAY LFO: the SHAPE title regular and in the middle over its keys (sub_panel plain).
    Its title and key block share the card's height evenly (7 px above, 7 between, 6 below; SHAPE_TITLE_Y 14).
    Round 6o: the Easy page's filter wheel shows the Filter page's display at its size. Face, crosshair and curve
    were one drawing already; what differed were the places and sizes of the response, the type text and the
    value inside the wheel (own numbers per page). Easy's are now the Filter page's times 176/129 (check_page
    compares them); the texts keep the skin's 11 px on both pages.
    Easy's names in the other pages' size (label_steps no longer begins with SIZE_VALUE there). A filter wheel's
    type as a word like the oscillator wheel's CLASSIC: capitals, name style, 11 px, its baseline 38 px under the
    wheel's top as there (value_display for Filter n/Mode; LOW PASS, HIGH PASS, BAND PASS, BAND STOP).
    Round 6p: a filter wheel's display has a scope's grid in place of the two middle lines alone (Filter 1, 2 and
    Easy, one drawing in the page's background picture, so nothing per frame): the middle lines, a vertical line
    0.79 of the window's radius left and right and a horizontal one 0.77 above the middle, as counted on the
    user's pictures of the original (none below the middle there); our LINE colour, 1 px.
    The lines are drawn as chords of the window's circle, without a clip: the plug-in's shape replay clips to a
    path's bounds only (skincairo.h), so with a round clip the lines ran on to the bounds' square in the window
    while vtirender cut them round. Rule for the skin: no non-rectangular cairo_clip.
    Then (the user's drawing): three vertical and three horizontal lines across the disc - vertical at 0 and
    0.6 of the window's radius, horizontal at 0 and 0.4 (at 0.6 they would run through the type's word and the
    value) -, chords to 1 px inside the disc, in SCOPE (0x2d3239, 27 levels over the disc; LINE's 19 did not show
    on the user's screen, 33 and 46 stood out too much).
    The type's word has no ground of its own any more (value_display), so the grid shows behind it.
    The curve stands on the horizontal lines as the original's does (user, same day): level on the middle one,
    peak at full resonance on the upper one, end on the lower one - modernlayout scope_curves gives the response
    elements CurveTop/CurveBase and their height, the renderer's filter_geom reads them (classic skin: unchanged).
    measures these five cards. COMMON PARAMETERS and PITCH BENDER were not asked for and stand as before.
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
- Speed (2026-12-13, E658): the plug-in keeps a drawing without text as a bitmap per frame, editor scale and place
  on the pixel grid (`editor/stripcache.h`, `ModernVector::picture`; an X pixmap on Linux, at most 96 MB, least
  recently used dropped) and copies it from then on; drawings with text stay live (text in a bitmap does not look
  like text in the window); a small repaint copies the editor's static layer instead of drawing the page's
  background; string widths are remembered. `VTI_NATIVE_NO_KEEP=1` draws everything anew (reference for
  comparisons), `VTI_NATIVE_DRAWTIME=1` lists the time per drawing when the editor closes. For a recipe this
  means: whatever a draw function computes runs at every repaint of a text drawing - keep it cheap.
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
