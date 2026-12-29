# Qt GUI parity plan

Tracks progress toward full menu/dialog parity between Windows Astrolog
(`wdriver.cpp`/`wdialog.cpp`) and this fork's Qt Linux GUI backend
(`qtdriver.cpp`/`qtdialog.cpp`/`qtdriver.h`, branch `qt`, built via
`Makefile.qt` with `-DQT`). Read this alongside `QT_MENU_MAPPING.md` (the
extracted Windows menu structure, with command IDs) — together they're the
full picture. This doc exists so a future session (or a fresh agent with
no memory of prior sessions) can pick up exactly where things left off
without re-deriving any of this.

**Before touching anything**, re-verify this doc's "done" claims against
the actual current `qtdriver.cpp`/`qtdialog.cpp` (`grep -n "^static void
Build" qtdriver.cpp` to find each menu-builder function, `grep -n "^void
Show" qtdialog.cpp` for the dialog list) — this snapshot is accurate as of
2026-08-25, but don't trust it blindly if it's been a while.

**Update 2026-08-26 — using it found what testing it had not.** The
port was run against its maintainer's own long-standing `astrolog.as`
rather than the repo's default, and inside an hour that turned up a
startup core dump (item 27), initial focus on the wrong control in seven
dialogs (item 28), and a leak warning on every exit (item 29). Then
saving settings turned out to drop seven switch families silently, and
then the new Object Selections dialog turned out to reject three of the
four ways a user would name a body. All fixed. **Not one was reachable
by the resource audits or the in-process suite**, and none needed a
comparison against Windows — only somebody using it normally.

**Two things follow, and they are the most useful sentences on this
page.** First: drive real charts with real settings, always with
`-i nrvate.as`, rather than adding coverage to what is already measured.
Second: ask the program directly rather than driving its window —
`ProbeQt()` in qttest.cpp answers a question in about 0.2 seconds with no
display at all, and a session was lost to not knowing that (items 34 and
QT_TESTING.md). Item 30 is the one thing that session raised which turned
out to be a setting working correctly, kept because the wrong theory
about it is worth not repeating.

**Where things stand (2026-08-26). Every item on this plan is done**, and
the fork has since gone slightly past parity: see "Features this fork
adds to both builds".
All nine menus are built and all ~28 dialogs exist and have been read
field-by-field against their `Dlg*` in wdialog.cpp and their resource
block in astrolog.rc — the item-8 sweep covered the settings dialogs,
item 14 covered the four outside it. The Qt build now also animates,
prints, pastes, runs all 96 macros, and renders the bundled astrology
fonts. The work log below is the complete record, each item saying what was
found and what was deliberately left.

**So there is no queue to pick up from.** If you are here to do work,
read "What to do next" immediately below and pick something; don't invent
a task by re-reading the item list, and don't assume something is missing
because it isn't mentioned — everything knowingly skipped or deliberately
diverged is in the relevant item or in "Known divergences from Windows"
near the end. Something undocumented is a doc bug worth fixing, not a
decision someone made silently.

## What to do next

Roughly in the order I'd take them.

1. ~~Right-click context menus~~ — **done 2026-08-25, all 42.** Right
   clicking brings up the menu for the current chart, dispatched the way
   Windows' `DoPopup()` is from `WM_RBUTTONDOWN` (wdriver.cpp ~line 938):
   the 20 graphics menus off the canvas, switched on `gi.nMode`, and the
   22 text ones off the text chart window, chosen from the `us.f*` flags
   by an else-if chain whose order matters and is kept as Windows has it.
   - Each menu is a `CTXITEM` table of `{label shown here, label of the
     menu bar item to act through}` with `{NULL, NULL}` for a separator.
     All 42 were generated from astrolog.rc rather than transcribed,
     cross-referencing each `cmd*` against the main menu block in the
     same file. Worth reusing that approach for anything similar.
   - Entries proxy to the menu bar's action rather than reusing it,
     because Windows gives one command different labels per context
     (`cmdChartModify` is "Draw Houses Same Size" on a Western wheel and
     "Toggle North Indian" on an Indian one). The proxy mirrors the real
     action's checkmark and is rebuilt on each right-click, so nothing is
     reimplemented and there's still one piece of state per command.
   - An entry whose target doesn't resolve shows greyed rather than being
     dropped, which caught three real label differences between Windows
     and this port during the work.
   - Text charts show in their own `QTextBrowser` window, so those menus
     replace its default copy/select-all menu via `CustomContextMenu`.

2. ~~Keyboard shortcuts~~ — **done 2026-08-25.** Astrolog's whole
   single-keystroke interface lives in the `accelerator ACCELERATORS`
   table in astrolog.rc (~line 3061) and none of it existed here; the
   only keys that did anything were the menu mnemonics and the 96 macro
   F-keys. All but 23 of the non-macro accelerators are now bound (the
   exact totals drift as entries are added; the 23 are enumerated below).
   - Bound onto the menu bar's existing `QAction`s by label, the same
     technique the context menus use, so nothing is reimplemented. Qt
     then draws the shortcut beside each menu item, which Windows does
     and this port previously didn't — a parity gap closed for free.
   - Generated from the resource, with Windows' `VK_OEM_*` virtual keys
     mapped to their US-layout characters (`OEM_PLUS` is `=`, `OEM_4` is
     `[`, and so on). Three commands needed a hand-mapped label where
     this port's wording differs: Exit/Quit, Save Chart Info, Open
     Documentation.
   - **A fixed set of accelerators is deliberately unbound** (the suite's
     `hotkeys` group asserts the exact set), and all of them belong to
     command groups already listed as out of scope: the Setup submenu,
     Print Setup, and the wallpaper modes — plus the four text-scrolling
     ones, which the text window's own scrollbar handles. (The Window
     Settings submenu was in this list until item 18 bound its three.)
   - **Shortcuts had to be added to the text chart window too.** A Qt
     shortcut fires only for the active window, and text charts live in
     their own window, so without `AddHotkeysToWindowQt()` every hotkey
     went dead the moment text mode opened.
   - Verified: `v` toggles graphics/text both ways and from either
     window, and Alt+Shift+N switches to the transit-and-natal chart.

3. ~~A regression check~~ — **done 2026-08-25.** `make qt-test &&
   ./run-qt-tests.sh`. Runs headless in seconds, no X display and no
   `xdotool`, and exits non-zero on failure. It was 1396 assertions when
   first written and prints its own count now — the only number that
   stays right, after three documents asserted three different wrong
   ones. It has grown to cover menu parity against `astrolog.rc` (258/258), the
   Chart menu's graphics/text handling, bad input, and — since item 141
   — whether the computed positions are actually right.
   - **How it works.** `Makefile.qt.test` builds the same sources plus
     `qttest.cpp` with `-DQTTEST` into `astrolog-qt-test`, in its own
     object directory, so the shipped binary carries no test code.
     `InteractQt()` runs the suite instead of `exec()` when that's
     defined, which means tests see the real app after menus, hotkeys and
     the first chart are all up — not a fixture. Headless comes from
     `QT_QPA_PLATFORM=offscreen`; `QT_QPA_PLATFORMTHEME` must also be
     cleared, since the GTK theme plugin opens a display of its own and
     aborts without one. `run-qt-tests.sh` sets both.
   - **What it checks:** every dialog opens and reports the expected
     window title; every context menu entry resolves to a real menu bar
     item; every hotkey resolves, is a sequence Qt understands, is
     actually attached, and is unique; every chart type renders a
     non-blank image of the right size.
   - **Deliberately says nothing about menu content** — not labels, not
     order, not counts. Edit the context menus freely without touching
     tests; they fail only when an entry points at something that isn't
     there. Dialog window titles *are* asserted.
   - **It found two real bugs on its first run**, both shipped earlier
     the same day: `Shift+V` was bound to a label scraped out of a
     *comment* rather than the menu item, and Nearest Cities crashed the
     process because `FBmpDrawMap2()` had the same missing QT guard
     `FBmpDrawMap()` was fixed for — on Qt `bmp` stayed pointing at the
     never-allocated export buffer.
   - Because rendering goes to `gi.qim`, a QImage in memory, pixel level
     regression tests are possible here with no screenshotting at all.
     The current check is only "did anything draw"; comparing against
     stored baseline hashes is the obvious next step, and would cover the
     kind of rendering question that has previously been argued over from
     screenshots.

4. **~~Pixel-level baselines.~~** — **dropped 2026-08-27, measured
   rather than argued.** The idea was to hash each chart type's `gi.qim`
   and assert against stored baselines. It does not work here, and the
   claim that it would settle this project's rendering arguments does not
   survive checking either.
   - **The renders are not reproducible.** Two consecutive
     `QTGRAPHDIR` runs on one machine differ in **14 of 24** images, and
     not in a header timestamp: the changed region spans 692x473 of
     `wheel`, and most of `globe` and `worldmap`. Those charts are cast
     from the current moment, so planets move, the globe turns and the
     terminator shifts between runs seconds apart. Baselines would need
     the chart time pinned first, and would then still freeze font
     rendering and antialiasing that differ between the two machines this
     fork is worked on.
   - **It would not have caught any of the four rendering incidents that
     prompted it.** The moire arcs and the tick-ring wedges were "what is
     this?", which a baseline cannot answer; the blank Windows captures
     and the black client area were both Windows-side and both settled by
     *measurement* — all-images-identical, and "non-black rows 0..55 of
     1200" — which a Qt baseline never sees.
   - What already covers the catastrophic case is in the suite: 26 chart
     types asserted non-blank and correctly sized, which is what caught
     Aspect List and Arabic Parts drawing nothing. Above that line sits
     subtle rendering drift, which is the expensive, low-yield thing to
     chase. Measure a specific property when a specific question comes
     up, the way the sidebar width and the non-black row count were
     measured. Do not store pictures.
5. **~~Decide about the deliberate divergences.~~** — **resolved
   2026-08-30** (work log item 132), and not the way this item expected.
   Rather than decide whether to keep five divergences, they were
   *tested*, and testing them settled three by itself. Display Settings'
   aspect count turned out to have silently reverted to the Windows bug
   months earlier — fixed in both builds now, so it is no longer a
   divergence at all. Atlas City Coloring turned out to be documented
   upstream (`-XL[1-5]` colours cities "when -XA is on"), so the row
   describing it as a typo was wrong and its proposed fix would have
   been a bug. The rest keep their behaviour and now name the test that
   holds it; only the command line dialog's save/restore is untested,
   and it says so. The standing rule is at the head of that section:
   **a divergence without a test is a divergence waiting to revert.**
   The one a user met on every menu — the accelerator column reading
   `Shift+V` where Windows writes `V` — **is fixed**, see item 44, so this
   item no longer has anything urgent in it.
6. ~~**Unfinished business, low value:**~~ — **closed 2026-09-02 at the
   maintainer's direction**, without work. Wingdings and the plain text
   fonts aren't bundled (see item 15) — a licensing fact rather than a
   task: Wingdings is proprietary and the rest are system fonts, and Qt
   substitutes when absent exactly as Windows does. The seven that can
   ship do.
   **The tick ring wedges are closed**, 2026-08-27, at the maintainer's
   direction rather than by being explained. Item 11 records what was
   ruled out — `iFillMax` for screen as well as print, and any
   fill-algorithm cause at all, since the two builds share no fill
   implementation — and that they could not be reproduced here under any
   fill mode, window size or decan setting, while the Windows build
   measured 34.9% and 26.2% background in the same bands. If they ever
   matter again, that is where to start, and measure the annulus by angle
   rather than cropping.
7. **Use it on real data.** Added 2026-08-26, and on the evidence it
   outranks everything above it. **Second session run 2026-08-30**
   (work log item 114): the maintainer's own 7.40-era config and real
   chart files, driven through the live GUI. It found a shared-core
   crasher (a text-chart buffer overflow on atlas-length location
   names), silent rot in the GUI-automation driver, and a file-dialog
   parity gap — none visible to the 3000+ mechanical assertions.
   **Third session 2026-08-30** (work log item 131): found Display
   Settings' aspect count to be a one-way ratchet — lowerable, never
   raisable — a documented divergence that had silently reverted to the
   Windows bug months earlier. Two ASan sweeps over every real chart
   came back clean, so the yield was again in the GUI rather than the
   calculation core. The
   item stays open on purpose: it is a practice, not a task. Every verification before that date was
   mechanical — does the item fire, does the dialog open, does the layout
   match. One session driving the port from a user's own settings file
   found three bugs (items 27-29) that the 2728 assertions of the day
   and three resource audits had all missed, because each was in behaviour
   nothing measures: process startup, keyboard focus, and exit cleanup.
   Run charts you actually want to read, from a settings file that isn't
   the repo's.
8. **~~The switch families Save Program Settings drops.~~** — all fixed
   2026-08-26; see "Features this fork adds to both builds", which has the
   list and two worked examples. Found the way item 7 recommends, by
   running a real config through the GUI and diffing what came back.
   **The last of it is fixed too**, 2026-08-27: `case 'W':` in
   astrolog.cpp used to be `#if defined(WIN) || defined(QT)`, so the
   console build rejected `-WM` as an unknown switch and stopped reading
   the rest of the file — a settings file saved from Qt or Windows was
   not loadable by it. The case is now unconditional, with a third branch
   for the GUI-less builds that consumes each `-W` switch's arguments and
   ignores it. Saved settings files are portable to every build.
   **"All fixed" was wrong, and stayed wrong for five days.** The whole
   `-b` backend sub-family was still dropped -- `nSwissEph`,
   `fPlacalcPla`, `fMatrixPla`, `fPlacalcAst`, `fMatrixStar` *(the two
   Placalc ones went with the backend on 2026-09-04)*, none of
   them written -- so choosing Moshier or JPL and saving gave Swiss back
   in silence. Fixed 2026-08-31 (work log item 140), found by the numeric
   oracle rather than by looking. Two lessons worth more than the fix:
   `registry_audit.py` cannot see this class, because it checks that
   every spelling the program *writes* resolves to a row, not that every
   setting *gets* written -- the missing audit is the other direction.
   And a struck-through item is a claim like any other; this one had been
   read as settled by everyone who passed it, including C4's survey,
   which documented the five fields' encoding on 2026-08-29 without ever
   asking whether they were persisted.
9. **~~A way to render a chart without the event loop.~~** — **done
   2026-08-26.** It already half existed and the claim that it didn't cost
   real time; see item 34. `TextChartCaptureQt()` in qttest.cpp had always
   rendered text charts to PNG with no display, and now
   `GraphicsChartCaptureQt()` beside it does the other 24 modes:

       QTGRAPHDIR=out/qtg ./run-qt-tests.sh

   Both capture and exit without running the assertion suite. The whole
   graphics set takes about three seconds — every mode draws in 1-60ms
   except Rising at ~490ms and the two transit grids at ~275ms.
   This is what item 4's pixel baselines want.

10. **~~The T2 enforcement campaign.~~** — **finished 2026-08-31.**
   E1-E4 tagged the families that had shipped cross-domain incidents
   (items 125, 127-129), and O1-O3 range-guarded the object core
   (items 135-137) after measuring that a tag would not have caught any
   of the incidents there. REFACTORING.md's "T2 enforcement campaign"
   section carries the whole ledger, both mechanisms, and the four
   verdicts that closed the rest.
   Two things are open there on purpose, and neither is a task:
   **domain tagging the object core** waits on a cross-domain incident
   in that family, of which there has never been one; and the
   **`Mem` storage arrays** are never subscripted, so a guard would
   check nothing. Both say so at the ledger row.

11. ~~**Extend the oracle.**~~ — **closed 2026-09-02** (work log items
   153, 157-158, 171). Added 2026-08-31 (work log item 141). The
   numeric oracle covers planetary longitude and house-cusp ordering, and
   that is all. Aspects, midpoints, progressions, eclipses, returns, the
   atlas and the interpretation text still have no reference outside this
   repo, and REFACTORING.md's T9 makes the argument for why that matters:
   every other net here is differential and can only say "unchanged".
   ~~The cheapest next ones need no external data at all — the
   invariants the program must satisfy whatever the numbers are.~~ —
   **those four are done**, 2026-09-01: legs 6-9 in `TestNumericOracleQt`
   are aspect symmetry, a midpoint lying halfway between its sources, a
   progressed chart at zero elapsed time equalling the natal, and a
   return chart's object actually being at its natal longitude. Leg 4b
   added the house-partition invariant across latitude *and* engine,
   which is what caught the five degenerate systems.

   ~~**What still has no reference outside this repo**: eclipses, the
   atlas, and the interpretation text.~~ — **all three done 2026-09-02,
   work log item 171.** Legs 10-12: 60 solar and 40 lunar eclipses
   against the Swiss library's own eclipse finder plus 55 midpoints where
   there must be none, the atlas's nearest-city search against a
   brute-force scan, and the interpretation tables against the shape they
   promise. The third found a live segfault reachable from the command
   line.

   **This item is closed**, and its own next step was taken too: legs
   13-15 (work log item 177) do the same for the three *search*
   functions — `ChartInDaySearch`, `ChartTransitSearch` in its ordinary
   mode, and `ChartHorizonRising` — each checked against the condition it
   was searching for. Two of the three had no coverage at all before.
   ~~**Both findings below are confirmed, and there are five more**~~ —
   **fixed 2026-09-01, work log items 157-158.** (An intermediate note
   here said they did not reproduce; that was measured at a single date
   and longitude and was wrong. Item 153 carries the retraction.) Seven
   systems degenerated toward the pole; reading them split two classes.
   **Topocentric, Campanus, Regiomontanus, APC and Savard-A** returned
   cusps whose gaps summed to 1080–3960 degrees rather than 360 — those
   fall back to Porphyry now, via a post-condition
   (`FEnsureHousePartition()`) called from **both** engines, since five
   of them fail on the Swiss path the old guard never reached.
   **Sunshine** was fixed too (item 160): its zero-width house turned out
   to be a polar guard the Swiss library's author wrote and commented out
   in both Sunshine solutions, in a file that falls back to Porphyry for
   Placidus, Koch and Regiomontanus. Only **Pullen (S.Delta)** collapses
   on purpose, in Astrolog's own `HousePullenSinusoidalDelta()`, and it
   is the one system leg 4b still expects to.

   One measured finding is parked there rather than fixed, a maintainer
   call because it changes house math in both builds: **Pullen (S.Delta)
   produces zero-width houses** at 70N and above. (Topocentric used to be
   listed beside it — twelve cusps wrapping the circle three times at
   78N — and falls back through `FEnsureHousePartition()` now, as this
   item says above.) Longyearbyen at 78.2N is in the shipped atlas.

12. ~~**Finish T5: the formatting calls that write into a caller's
   buffer.**~~ — **done 2026-08-31** (work log items 143-145). Thirteen
   functions that format into a destination they did not own became one,
   and that one (`WchToUTF8`) is bounded by construction with a comment
   saying so. 1,141 of 1,231 formatting calls are bounded; the 90 left
   are pointer arithmetic, struct members and split lines, none of them a
   caller-owned buffer. The last increment found two live stack smashes
   in shared core, `astrolog -YYt` and `-YXt` with a long argument, both
   fatal in the release build and both in the Windows one too. `sizeof` there is 8, so the mechanical conversion would
   truncate every string to seven characters *while compiling clean* --
   they need a size threaded from their callers, one function at a time,
   which is real work rather than a sweep. They are also the sites most
   likely to overflow, since a function formatting into someone else's
   buffer is exactly the case where nobody owns the bound.
   `tools/chart-matrix.sh` and `tools/switch-matrix.sh` make each one
   provable. The 11 pointer destinations and the 78 using pointer
   arithmetic or struct members are the same job, lower risk. *(Done —
   item 174 read all 90 and closed them.)*
   `wdriver.cpp`/`wdialog.cpp` were left out of the sweep entirely --
   upstream-shaped, and neither matrix can exercise them.

13. ~~**Work the warning ledger down.**~~ — **closed 2026-09-01** (work
    log items 146-151). Nothing in this project had ever read a compiler
    warning; `tools/warning_audit.py` now holds all four builds against
    `tools/warnings.txt` and fails on any addition. **857 warnings in 209
    sites down to 318 in 101 at the campaign's close, and every class
    still in it carries a recorded verdict** — so the next warning to appear here will be a new
    one. *(The ledger is empty since 2026-09-04 and the audit covers all
    five builds plus Qt6; a new warning is now a thing to fix, not to
    record.)* Separately, and this is the number a person actually sees:
    **all four builds now compile silently** (items 151-152). A console
    build was 49 warnings in 722 lines of output and is 0 in 32. The
    audit uses `-Wall` and an ordinary build does not, so the two counts
    answer different questions — everything left in the ledger is
    invisible to `make`.

    What the campaign actually found, in rough order of how much it
    mattered:

    - **`make -f Makefile.win` had not compiled for 62 commits** (item
      146). `-w` was hiding a hard error, and three work log items had
      listed "Windows builds" among their nets meanwhile.
    - **Clear Screen did nothing in text mode** (item 149), found by
      following a `defined but not used` to a window the port stopped
      creating.
    - **A truncated atlas silently re-parsed one line 33,219 times** and
      blamed the time-zone rules (item 149).
    - **A pointer compared to itself**, leaking every `-YIC` string, and
      two provable buffer overflows (item 147).
    - **Thirty dead locals**, every one residue rather than a forgotten
      computation (item 148) — and `tools/graphics-matrix.sh`, built to
      prove it, which is now the only differential over the drawing code.

    And what it deliberately did **not** do: `-Wmaybe-uninitialized` (91)
    got a measurement instead of ninety-one edits — GCC proved zero
    use-before-set in the whole tree, and 23 of the warnings appear at
    one optimization level and not the other, which is an analysis
    artifact rather than a defect. Initializing those to silence them
    would have converted latent bugs into confidently wrong answers.
    Eight of them are a worklist for REFACTORING.md's T7 instead.

    The tail of it is worth repeating because it is a lesson about nets
    rather than about warnings: the campaign spent five increments on a
    ledger built with `-Wall`, and the maintainer's build — which has no
    `-Wall` — barely moved until somebody measured *it* (item 151). A net
    that sees more than the thing you are trying to improve is not
    automatically a net for it.

14. ~~**The build system, and packaging.**~~ — **done 2026-09-01** (work
    log items 167-169), on the maintainer's ask. Six defects, and two of
    them could hand you a binary that did not match its source: header
    dependencies were tracked by hand, so touching `placalc.h` rebuilt
    **zero** objects in every build; the console makefile named no C++
    standard, which is the accident `Makefile.win` had already died of;
    plus a parallel-build race, a `make clean` that cleaned a third of
    the tree, an unused Qt Test module, and the source list written out
    five times. `Makefile.srcs` holds it once now, and the four Linux
    binaries came out byte-identical afterwards, which is what makes that
    provable rather than argued.

    Then `make install`, shaped by the maintainer's answer to where the
    data goes: it stays in the checkout, and what installs is a wrapper
    that runs the in-tree binary, plus a menu entry and icons. On the way
    to the desktop entry: **the Qt window had never had an icon at all**,
    where Windows sets one from `astrlog1.ico`. And `make qt6` /
    `make qt6-test`, so the Qt6 build is a target rather than an artifact
    somebody remembers making.

    **CI is built, and it has its own document.** `QT_CI_PLAN.md` is the
    record of it: `ci.yml` runs the builds, the suite, the audits and the
    differential on every push, and `slow-lane.yml` runs from
    `release.yml`. Before it existed, `Makefile.win` went 62 commits
    without compiling.

**If upstream releases a new Astrolog**, this fork's changes to shared
code come in two kinds and they merge differently.

*Porting* changes are small and confined to `#ifdef QT` branches;
`grep -lnE "ifdef QT|defined\(QT\)" *.cpp *.h` finds all of them (nine
files use the `defined(QT)` form).

*Features added to both builds* are not guarded at all, on purpose —
`calc.cpp` has zero `ifdef QT` in it, and the Object Selections dialog
lives in `astrolog.rc` and `wdialog.cpp` alongside upstream's own. They
are shaped to be offerable upstream rather than to be easy to strip, so
expect real merge work there. See "Features this fork adds to both
builds".

Diff against the upstream tarball rather than assuming. The line-ending
trap that used to sit here is gone: the tree is LF throughout since work
log item 159, pinned by `.gitattributes` and checked by
`tools/line_endings_audit.py`. Upstream's tarball is not, so expect the
diff itself to be noisy.

15. ~~**Sixteen preferences that cannot be saved.**~~ — **closed
    2026-09-07** (work log item 206). The maintainer chose the packed
    field, and `-Y2` carries all sixteen. What follows is why they could
    not be carried any other way.

    A display preference spelt as a **sub-letter of a chart type switch**
    is toggled by the same prefix that selects the chart, so there is no
    spelling that saves the preference alone. Checked rather than assumed:
    each of these fields is assigned at exactly one site in `switch.cpp`,
    and none has an alternative spelling.

    | field | switch | what it also toggles |
    |---|---|---|
    | `us.fWheelReverse` | `-w0` | `us.fWheel` |
    | `us.fGridConfig` | `-g0` | `us.fGrid` |
    | `us.fGridMidpoint` | `-gm` | `us.fGrid` |
    | `us.fAspSummary` | `-a0` | `us.fAspList` |
    | `us.fDistance` | `-ad` / `-gd` | the chart type |
    | `us.fParallel` | `-ap` / `-gp` | the chart type |
    | `us.fMidSummary` | `-m0` | `us.fMidpoint` |
    | `us.fPrimeVert` | `-Z0` | `us.fHorizon` |
    | `us.fLatitudeCross` | `-L0` | `us.fAstroGraph` |
    | `us.fArabicFlip` | `-P0` | `us.fArabic` |
    | `us.fCalendarYear` | `-Ky` | `us.fCalendar` (`SWITCHFLAG.pf2`) |
    | `us.fInfluenceSign` | `-j0` | `us.fInfluence` (same) |
    | `us.fSectorApprox` | `-l0` | `us.fSector` (same) |
    | `us.fMoonChartSep` | `-80` | `us.fMoonChart` (same) |
    | `gs.fSouth` | `-XX0`/`-XG0`/`-XP0` | `gi.nMode` |
    | `gs.fMollweide` | `-XW0` | `gi.nMode` |

    Twelve of them are set by a *settings* dialog, so a user unticked
    "Show aspect summary" in Chart Settings, saved, restarted, and found it
    back on.

    Three ways out were put to the maintainer -- a `-Y` spelling each,
    one packed field, or leaving them -- and the packed field was chosen:
    one new switch and one line in the file, against sixteen registry rows
    and sixteen lines of `-H`.

    What is NOT a way out, and was tried on paper first: writing
    `=g0` and then `_g` to undo the chart type. It works, and it makes
    every settings file turn those chart types off -- which "File / Open"
    of a settings file would then do mid-session, in front of the user.

## How this fork's Qt backend works

- **Multi-backend selection**: `astrolog.h` uses `#ifdef X11` / `WIN` /
  `WCLI` mutual exclusivity (`#error` if more than one defined). `QT` was
  added following the same pattern — pass `-DQT` on the compile command
  line; `#if !defined(QT) #define X11 ... #endif` in astrolog.h means QT
  overrides the default without editing the file. Qt's own headers
  (`QApplication`, `QMainWindow`, etc.) must be `#include`d at the very
  top of astrolog.h, before any Astrolog macro is defined — Astrolog
  defines bare words like `META`/`PS`/`TIME` that collide with identifiers
  Qt's headers use internally.
- **Shared device layer**: `xgeneral.cpp`/`xscreen.cpp`/`xcharts0-2.cpp`/
  `xdevice.cpp`/`xdata.cpp` are NOT X11-exclusive despite the "x" prefix —
  they contain interleaved `#ifdef X11`/`WINANY`/`QT` branches inside
  individual functions, shared across backends. Only `wdialog.cpp`/
  `wdriver.cpp` are truly Windows-only, and only `qtdialog.cpp`/
  `qtdriver.cpp` are Qt-only.
- **`FActionX()`** (xscreen.cpp) is the single shared entry point for
  casting + drawing a graphics chart, used by every backend. It derives
  `gi.fFile` from `gs.ft` (`gi.fFile = (gs.ft != ftNone)`) and takes a
  file-writing path instead of drawing to screen when so — the exact same
  mechanism `-Xb`/`-Xp`/etc command line switches already use. See "Two
  separate rendering paths" below — this is the *graphics* path only.
- **`Action()`** (astrolog.cpp) is the actual single top-level dispatcher
  X11/console command-line mode calls once per chart: casts the chart,
  then `if (us.fGraphics) FActionX(); else PrintChart();`. This is the
  *text* path — see below.
- **Menu-command pattern**: Windows' `NWmCommand()` (giant `switch(wCmd)`)
  sets pending state (`wi.nMode`, flags) → `ProcessState()` applies it
  (recast/redraw/menu-sync) on the next message loop pass. Qt doesn't need
  this indirection (no message queue to defer into) — each `QAction`'s
  lambda applies its effect immediately and redraws itself.
- **Generic helpers** in qtdriver.cpp, used everywhere instead of hand
  rolling each menu item: `AddToggleAction(menu, label, flag *pfield,
  flag fRecast)`, `AddSelectAction(menu, QActionGroup*, label, value, int
  *ptarget, flag fRecast)`, `AddChartModeAction(menu, label, mode)` (chart
  type/mode radios — see below), `AddCategoryRestrictAction(menu, label,
  flag *pfield, lo, hi, except)` ("Include <category>" toggles),
  `AddRelAction`, `AddAnimRateAction`/`AddAnimFactorAction`. Reach for
  these first; only write a bespoke handler when the field isn't a plain
  bool/int (see "inv() on multi-value fields" below) or has a side effect
  beyond "set field, redraw."
  Note `AddCategoryRestrictAction()` takes a trailing `flag fTransit`
  telling `SyncRestrictMenuQt()` whether that category counts the transit
  set (see gotcha #9).
- **Dialog helpers** in qtdialog.cpp, all near the top of the file so they
  precede every caller. Use these rather than reinventing a field:
  - `SzFormatRQt(real, int n)` — format a real the way Windows'
    `SetEditR()` does, via Astrolog's own `FormatR()`. **Never print a
    real with `QString::number()`**; it shows full double precision where
    Windows shows two or three digits. Sign convention is easy to get
    backwards: negative `n` strips trailing zeros ("7", "0"), positive
    `n` keeps at least one fractional digit ("1.0").
  - `NewComboQt(strCur, rgstr)` — an editable combo with dropdown
    suggestions, the counterpart of Windows' `SetEdit()` + `SetCombo()`
    pairs. Its companions `RgstrMonthQt()`/`RgstrDayQt()`/`RgstrYearQt()`/
    `RgstrTimeQt()`/`RgstrDstQt()`/`RgstrZoneQt()`/`RgstrLonQt()`/
    `RgstrLatQt()` hold the chart info suggestion lists.
  - `NewColorComboQt(ki, nExtra)` / `NColorFromComboQt(pcb)` — color
    pickers, sized by `SetEditColor()`'s `nExtra` convention.
  - `BlockComboWheelQt(&dlg)` — call before every `exec()`, see gotcha #10.
  - `ParseCustomDefQt()` — the Object Customization definition-string
    parse, in one place because it's wanted in three.
  - `RESBUT` + `ShowRestrictRangeDialogQt()` — one implementation behind
    all four restriction dialogs, with their quick-button columns
    described as data.
  **QComboBox ordering trap:** every `addItem()` must precede
  `setEditText()`. Adding the first item resets the current index, which
  silently overwrites the edit text — this has caused a real bug twice.
- **Chart type/mode**: `SetChartModeQt(int mode)` (qtdriver.h) is a direct
  port of `ProcessState()`'s chart-type switch — clears every known
  chart-type `us.f*` flag, sets `gi.nMode = mode` **directly** (not via
  `DetectGraphicsChartMode()` re-derivation like Windows does — that
  function has real gaps, see gotcha #4 below), sets the one matching
  `us.f*` flag if any, syncs the shared `QActionGroup`'s checked state, and
  redraws. The Chart menu's 16 items *and* the Graphics menu's 5 view-mode
  items *and* the Setting menu's Planetary Moons chart types all share one
  `QActionGroup` (`s_pgroupChartMode`, file-scope in qtdriver.cpp) because
  Windows treats chart type as one unified radio state regardless of which
  menu changed it. `RecastAndRedrawQt()`/`RedrawQt()` are the two redraw
  entry points (recast = positions may have changed; redraw = only
  appearance changed).
- **Two separate rendering paths** (the single most important gotcha in
  this codebase for anything touching chart display): graphics
  (`FActionX()`/`DrawChartX()`, driven by `gi.qpaint`/`gi.qim`) and text
  (`Action()`/`PrintChart()`, driven by `is.S`/`is.szFileScreen`) are
  **completely separate**, chosen by `us.fGraphics`. `RedrawQt()` branches
  on this: graphics mode does the normal `gi.qim` blit; text mode
  (`us.fGraphics == fFalse`) calls `RedrawTextQt()` (added for Colored
  Text/Show Interpretations — see the commit history), which points
  `is.szFileScreen` at a temp file, forces `us.fTextHTML = fTrue` (so
  color comes from real `<font color>` tags instead of needing an ANSI
  escape parser), calls `Action()`, reads the temp file back, and shows it
  in a persistent `QTextBrowser` window (`s_pdlgText`/`s_ptextBrowser`,
  file-scope in qtdriver.cpp), hidden again once graphics mode returns.
  **Any new feature that sets `us.fGraphics = fFalse` and calls
  `RedrawQt()`/`RecastAndRedrawQt()` gets this text window for free** —
  don't build a separate text display mechanism.
- **Command line escape hatch**: `ShowCommandLineDialogQt()` (Edit menu)
  routes through Astrolog's own `NParseCommandLine()` + `FProcessSwitches()`
  — exposes every switch Astrolog understands, not just what has a
  dedicated menu item. Point users here for anything missing.

## Gotchas worth knowing before you touch related code

1. **`wi`/`WI` struct is Win32-only.** Entirely gated behind `#ifdef
   WIN`/`WCLI` in astrolog.h (two different `WI` struct definitions, one
   per backend, both excluding QT). Grep for `wi.` before assuming a field
   Windows uses is portable — `us`/`gs`/`gi` almost always are, `wi` never
   is. Hit this porting "Show Constellation Lines" (needed a Qt-local
   static flag, `s_fStarLine`, instead of `wi.fStarLine`) and would hit it
   again for anything touching `wi.hdc`/`wi.nTimerDelay`/etc (Graphics
   Settings and File Settings dialogs both have a few such fields — see
   below).
2. **`ResizeWindowToChart()` is `#ifdef WINANY`-only** (GetDC/
   GetDeviceCaps/window-rect Win32 calls) — ports don't apply. Where
   Windows resizes the OS window to match a computed chart size, this
   fork resizes the Qt window itself instead (`gi.qwind->resize(...)`,
   same call the startup code already uses) since the Qt canvas takes
   whatever size the window gives it, not the reverse. Used for Square
   Screen; the same pattern applies to `DlgFile`'s window-size fields if
   ever ported.
3. **`FActionX()` is normally called exactly once per process** (right
   before it exits, for a command-line export) but this fork calls it
   repeatedly within one long GUI session. It only restores
   `gs.xWin`/`yWin`/`nScale` for *some* formats internally (temporarily
   multiplies them by `PSMUL`/`METAMUL`/`SVGMUL`/`WIREMUL` per format and
   divides back — except for `ftBmp`, which just clamps to
   `BITMAPX`/`BITMAPY` and never un-clamps). `FExportChartQt()`
   (qtdialog.cpp) saves and unconditionally restores all three plus
   `us.fGraphics` around every call, rather than trusting `FActionX()`'s
   partial internal restore. Follow this pattern for any new caller of
   `FActionX()`.
4. **`DetectGraphicsChartMode()` (xscreen.cpp) has real gaps** — doesn't
   cover several chart-type flags (`fListing`, `fAspList`, `fArabic` among
   them), and `DrawChartX()` has no fallback if `gi.nMode == 0`. Windows'
   `ProcessState()` zeroes `gi.nMode` and trusts this function to
   re-derive it before the next draw; that produces a blank chart for
   those modes here. `SetChartModeQt()` avoids the whole problem by
   setting `gi.nMode` directly instead of zeroing and re-deriving. If you
   ever add a new chart mode, make sure it goes through `SetChartModeQt()`
   the same way rather than mimicking Windows' zero-and-redetect.
5. **Adding a chart mode is one edit.** *(Revised 2026-08-25, and again
   2026-08-30 when the table moved to the shared core as `rgchartmode[]`
   in xscreen.cpp, item 111 — it now also feeds Windows' ProcessState()
   and DetectGraphicsChartMode().)* Add the pair to that table — above
   the `cchartmodeDetect` boundary, in priority position, if detection
   should find it; below otherwise — and `TestChartModeTableQt()`'s
   expected copy of the mapping, which will name the row until it
   matches. If the mode also wants a menu entry, add it with
   `AddChartModeAction()` as usual.
6. **`inv()` on a non-boolean field is often intentional, not a bug** —
   e.g. `inv(us.nDwad)` (dwad nesting *level*, an int) and `inv(us.nAppSep)`
   (3-way aspect-orb-type enum) both collapse to a 0/1 toggle in Windows
   itself. Verified by reading the actual Windows handler before "fixing"
   anything that looks like this — matching Windows' quirk exactly is
   correct, not a shortcut.
7. **The shared `s_pgroupChartMode` `QActionGroup` must be allocated
   before *any* menu that adds to it is built**, not lazily inside
   whichever menu-builder happens to add the first item. It's allocated
   once in `BuildAstrologMenus()` before any `BuildXxxMenu()` call. Real
   bug hit once already: when `BuildSettingMenu()` (Planetary Moons chart
   types) started adding to this group and runs before `BuildChartMenu()`
   in menu-bar order, code that assumed `s_rgpaChartMode[0]` was always
   "Standard Radix" started checking the wrong item. Fixed by looking up
   the Wheel entry by mode value, and by hoisting the allocation — but the
   general lesson is: don't assume anything about *index* into the shared
   tracking arrays (`s_rgpaChartMode`/`s_rgnChartMode`/`s_cChartMode`),
   only ever look up by mode value.
8. **Compile-time feature macros are effectively always on.** `SWISS`,
   `MATRIX`, `JPLWEB`, `CONSTEL`, `ARABIC`, `BIORHYTHM`, `PS`,
   `META`, `SVG`, `WIRE` are all `#define`d by default in astrolog.h and
   nothing in `Makefile.qt` undefines any of them (`PLACALC` went with
   its backend on 2026-09-04) — so don't assume a
   Windows feature gated behind one of these is unavailable without
   actually checking; it's compiled into the Qt build too.
9. **Menu-checkmark staleness: follow Windows, case by case.** *(Revised
   2026-08-25 — this used to say staleness was an accepted trade-off not
   worth chasing. That was wrong, and the 8.9/8.12 sweeps found four real
   cases.)* The rule is simply what Windows does: wherever a `Dlg*`
   function calls `WiCheckMenu()` before returning, the Qt dialog owes the
   same resync, and where it doesn't, neither do we. Four sync functions
   exist, all declared in qtdriver.h and called at the end of the matching
   dialog:
   - `SyncHelioMenuQt()` — Heliocentric, from Calculation Settings.
   - `SyncRestrictMenuQt()` — the six "Include <category>" entries *and*
     the `us.f*` flags behind them, from all four restriction dialogs.
     Note it derives each category from `ignore || ignore2` except fixed
     stars, which `DlgStar` derives from `ignore` alone.
   - `SyncHouseSetMenuQt()` — House Settings' Solar Chart, 3D Houses,
     Show Dwads, from Calculation Settings.
   - `SyncDisplayMenuQt()` — View's Print Nearest Second and Applying
     Aspects, from Display Settings.
   Genuinely-matching-upstream staleness still exists and is fine: the
   House System submenu doesn't resync when Calculation Settings changes
   `us.nHouseSystem`, because `DlgCalc` doesn't `WiCheckMenu` it either.
   Still don't build a general `RedoMenu()`-style blanket resync — check
   the specific `Dlg*` and mirror it.
   *(Extended 2026-09-06 — work log item 183.)* Four of them do the
   blanket resync on Windows, and mirroring those means doing it here
   too: `DlgCommand`, the macro handler, `DlgGraphics` and
   `cmdWinRedraw` all set `wi.fMenuAll`, which `RedoMenu()` services.
   `RedoMenuQt()` is the equivalent and is called from exactly those
   four and no others. Everywhere else the rule is unchanged, and
   adding a fifth `RedoMenuQt()` call because it looks tidier is the
   thing this item exists to forbid.
   *(Superseded 2026-09-07 by commit e7d0599, "Menu items that change a
   setting another item displays" — the paragraph above was written four
   days before it and no longer describes the code.)* The dialog-level
   calls are still exactly those four, but `ConnectMenuQt()` now calls
   `RedoMenuQt()` after **every** menu action, menu bar and context menu
   alike. It is safe by construction rather than by review: every entry
   in `rgmcheckQt` was registered through `PaRegisterCheckQt()` with a
   predicate that *reads* the setting behind it, so re-deriving can only
   ever agree with the program's own state, and the re-derivation is a
   pure read that deliberately excludes the chart-type radio. The
   per-dialog rules above are now the fallback for anything that changes
   a setting *without* going through a menu action — a dialog's OK
   button, an AstroExpression, a switch — where `SyncXxxMenuQt()` is
   still the only resync that happens.
10. **Wheel events edit combo boxes in the scrolling dialogs.** Qt
   delivers a wheel event to whatever widget is under the pointer, so
   scrolling a tall dialog silently changed any combo that slid past the
   cursor. `BlockComboWheelQt()` (qtdialog.cpp) fixes this and is called
   before every `exec()` — **keep calling it in any new dialog**. Beyond
   the fix, the debugging lesson: a value read off a screenshot taken
   after scrolling is not trustworthy. Confirm against `astrolog.as` or
   the `GS`/`US` initializers before concluding a dialog is buggy.

## Status by menu

Legend matches `QT_MENU_MAPPING.md`: `[D]` dialog, `[T]` toggle, `[S]`
select-one, `[A]` one-shot action, `[P]` submenu.

### File — COMPLETE except the wallpaper modes
Done: Open Chart..., Save Chart Info..., Save Chart Positions..., Save Program
Settings..., Other Formats submenu (Save Chart Exchange/AAF, Save Chart
Quick*Chart, Save Chart iCalendar — done 2026-08-24, see
`ShowSaveAAFDialogQt()` etc. in qtdialog.cpp), Export Chart Text
Output..., Export Chart Bitmap..., Export Vector Format submenu (Metafile/
PostScript/SVG/Wireframe), Open Bitmap submenu (Open Chart Background,
Open World Map — also done 2026-08-24), File Settings... (done
2026-08-24, `ShowFileSettingsDialogQt()` — the portable subset of
`DlgFile`; skipped `wi.fBmpWindow`/`wi.nAntialias`/`wi.fNoPopup` as
Win32-only — "Use Real System Fonts" was skipped alongside them and is
now in, see item 15), Exit.
Open Chart #2 and Other Formats' Open Charts in Folder.../Save Chart
List... are done too — see Info below, since they belong to the chart
list. Print... is done; see item 11.

Not done, and both deliberate:
- Export as Wallpaper `[P]` (5 variants) — sets desktop wallpaper, a
  concept that doesn't map cleanly to modern Linux desktop environments
  (no single portable "set wallpaper" API the way Win32 has one). Skipped;
  five of the twelve items the parity test skips on purpose. If it's ever
  wanted, export the bitmap and leave setting the wallpaper to the desktop.
- Print Setup... `[D]` — a native Windows print dialog. Not applicable;
  `QPrintDialog` already carries the setup UI Windows splits out.

### Edit — COMPLETE
Done: Enter Command Line... (the escape hatch — see above), Paste (item
9), all 96 macro slots (item 10), Copy Chart
Text Output, Copy Chart Bitmap, Copy Vector Format submenu (Metafile/
PostScript/SVG/Wireframe) — done 2026-08-24, see `CopyChartTextQt()`/
`CopyChartBitmapQt()`/`CopyChartVectorQt()`. Copy Bitmap is trivial
(`gi.qim` is already a `QImage`). Copy Vector Format reuses
`FExportChartQt()` to a scratch temp file instead of one the user keeps;
text formats (PS/SVG/Wireframe) go on the clipboard as plain text (SVG
also gets `image/svg+xml` set alongside), Metafile (binary) gets
`image/x-wmf` only.

**Real crash found and fixed here, worth knowing about**: `Action()`
branches on `us.fGraphics` ("if (us.fGraphics) FActionX(); else
PrintChart();"). `CaptureTextChartQt()` (the shared text-capture helper
`RedrawTextQt()` already used) didn't force `us.fGraphics` false itself —
it relied on every *caller* doing that first, which was true for
`RedrawTextQt()`'s existing callers (they all go through `RedrawQt()`'s
own text-mode branch, which already guarantees it) but not for
`CopyChartTextQt()`, a new caller that invoked it directly. With
`us.fGraphics` still true, `Action()` took the graphics path, which for
QT calls `InteractQt()` again — a second, nested Qt event loop
("QCoreApplication::exec: The event loop is already running"), silently
producing empty output. **Lesson: push invariants like this into the
shared helper itself, not onto every caller to remember** — fixed by
having `CaptureTextChartQt()` save/force/restore `us.fGraphics` around
its own `Action()` call, so no future caller can hit this. Root-caused
with the gdb debug-build workflow (see below) after black-box testing
didn't converge — `pgrep astrolog-qt-debug` (no `-f`) gave false
"not running" reads because Linux's `/proc/pid/comm` truncates at 15
characters; use `pgrep -f` (matches full cmdline) when a binary's name is
long, or `pgrep` will lie to you.

### View — COMPLETE except Buffer Redraws
Done: Show Graphics, Colored Text, Redraw Screen, Set Colors..., Show
Interpretations, Print Nearest Second, Parallel Aspects, Applying
Aspects, and the Window Settings `[P]` submenu (item 18 — this section
used to say the whole submenu was skipped as Win32-only, which is no
longer true).

**Interface Theme** (System / Light / Dark, under Window Settings) is this
port's own since 2026-09-03, stored in `astrolog.as` as `-WI` like every
other setting -- it was in a `QSettings` file of its own for two days, and
the maintainer had it merged back on 2026-09-06 so the program has one
configuration file on every platform. Windows has no counterpart, the way
the Setting section flags Object Selections.

**Buffer Redraws** is the one item still absent, deliberately: it toggles
whether Win32 draws through an off-screen bitmap, and Qt composites every
widget off-screen regardless, so there is nothing for it to switch. An
item that silently does nothing would be worse than not offering it.

### Info — COMPLETE
Done: Set Chart Info..., Chart for Now, Default Chart Info..., all 8
relationship chart type radios, Set Chart #2 Info..., Charts #3 Through
#6... (`ShowChartsAllDialogQt()`), and the Chart List submenu (Chart
List... dialog, Previous/Next/First/Last Chart, Swap Chart #1 and #2).

The six **chart slots**: `rgpci`/`rgpcp` (extern.h, `cRing = 6`) are the
per-ring chart info/positions, slot 1 the main chart and 2-6 the extra
rings a bi/tri/.../hexa wheel draws. `ShowChartInfoForQt(CI *, title)`
edits any slot; `FOpenChartIntoQt(iChart, file)` loads a file into one.

The **chart list** (`is.rgci` / `is.cci` / `is.iciCur`):
`ShowChartListDialogQt()` ports `DlgList`. Note `is.iciCur` starts at
**-1**, not 0, which matters for the navigation clamping.
`FSortCIList`/`FAppendCIList`/`FilterCIList`/`FEqSzSubI` all live in
general.cpp and are fully portable. The list is populated by
`FInputData()` itself, which calls `FAppendCIList()` when reading a multi
chart file (AAF, Quick*Chart, Astrodatabank, Solar Fire text) — an
earlier claim here that nothing populated it was wrong. Open Charts in
Folder is written on QDir rather than ported, because the shared
`OpenDir()` in io.cpp has its entire body inside `#ifdef PC`.

All of this is verified live, including Open Charts in Folder (a folder
of three .as files loads with correct weekdays and degree signs) and Save
Chart List (writes a correct `@AL` header and one `-qcl` line per chart).
Code review of those two beforehand also turned up and fixed a real NULL
deref crash — see the commit "Fix NULL deref saving a chart list with an
unnamed chart".

**Note for testing anything in this port:** the release binary always
enters the Qt event loop, so command line style checks
(`./astrolog-qt -i foo.as -o bar.as`) sit in a window rather than running
and exiting. Ask questions through the test binary's probe and capture
modes instead (`ASTROLOG_QT_PROBE`, `QTTEXTDIR`, `QTGRAPHDIR`, `QTSHOTDIR`
— QT_TESTING.md), or through the console build for shared code.

### Setting — COMPLETE, plus one item Windows didn't have
All items done: Sidereal Zodiac, Heliocentric, House System (22-item
submenu), House Settings submenu (Solar Chart, 3D Houses, Decans, Dwads,
Flip Signs, Geodetic, Indian Wheel Order, Navamsas), Aspect Settings...,
Object Settings..., More Object Settings..., Restrictions...,
Star Restrictions..., Transit Restrictions..., Planetary Moons submenu
(Moons/Exoplanets chart types, Moon Restrictions..., Moon Object
Settings..., Object Customization..., Star Customization...), 7 Include-
category toggles (Minors/Cusps/Uranians/Dwarfs/Fixed Stars/Moons/COB —
note Include Moons/COB are flattened to top-level here rather than nested
under Planetary Moons like Windows; a deliberate simplification, not a
gap), Calculation Settings..., Display Settings....

Also **Object Selections...** (Ctrl+T), which this fork adds to *both*
builds rather than only this one — see "Features this fork adds to both
builds" near the end. It sits after More Object Settings, matching the
resource, so menu parity counts it on both sides rather than needing an
exemption. Its accelerator is in the resource's own table for the same
reason. No plain Alt+letter was available: the menu mnemonics take
F E V I S C G A H and the accelerator table takes the rest, and the
whole Alt+Shift range is in use.

### Chart — COMPLETE
All 16 chart-type radios, Transits..., Progressions..., Chart Settings....

### Graphics — COMPLETE
Done: 5 sphere/globe/map view types, Reverse Background, Monochrome,
Square Screen, Character Scale submenu, Chart Effects submenu, Map
Effects submenu (including Show Constellations/Constellation Lines/
Detailed World Map), Map Orientation submenu (rotate/tilt/zoom), Indian
Style Charts submenu, Modify Display, Modify Chart, Scribble Color
submenu (16 colors), Graphics Settings... (done 2026-08-24,
`ShowGraphicsSettingsDialogQt()`).

Notes on the Graphics Settings port:
- Several fields intentionally overlap menu items already built
  (Character Scale, Map Orientation, Modify Chart). That matches Windows:
  the menus step values coarsely, the dialog is for typing an exact
  value. No attempt is made to resync those menus' checkmarks afterward
  if a typed value doesn't match a preset (see gotcha #9).
- Skipped as Win32-only (`WI` struct): "Don't Automatically Redraw
  Screen" (`wi.fNoUpdate`). The animation update delay was skipped for
  the same reason and is now **in** — item 12 gave the Qt build a real
  animation loop, so `qi.nTimerDelay` stands in for `wi.nTimerDelay`.
- The six font selection combos (`gs.nFontTxt`/`Sig`/`Hou`/`Obj`/`Asp`/
  `Nak`) were once skipped as unportable Windows GDI face names. That was
  only half true — the fonts ship *with Astrolog*, in `font/`. Item 15
  bundles them and gives `DrawGlyph()`/`DrawSzFont()` their Qt branches.
- **Deliberate deviation from Windows**: `DlgGraphics`' "Atlas City
  Coloring" combo writes `gs.fLabelAsp`, but that field is `-XA` (draw
  aspect glyphs on lines — the Chart Effects toggle) and is unrelated to
  cities; the `-XL` switch that owns `gs.nLabelCity` toggles
  `gs.fLabelCity` (xscreen.cpp). Reproducing it faithfully would make the
  combo silently toggle aspect glyphs, so this port once
  wrote `gs.fLabelCity`. That was wrong: Atlas City Coloring writes
  `gs.fLabelAsp`, matching Windows (`qtdialog.cpp`) — see Known
  divergences, item 132.
- The wheel-corner/fill/city label tables live in `wdialog.cpp` (not
  compiled into the QT build), so qtdialog.cpp has its own copies,
  including Windows' non-array display order for corner types. Keep in
  sync if upstream adds a mode.

### Animate — COMPLETE
Do Animation, Jump Rate submenu (Update to Now + 9 rate values + 3
fractional-second values), Jump Factor submenu (9 unit values), Reverse
Direction, Pause Animation, Timed Exposure, Step Forward/Backward, Store/
Recall Chart Info.

Also **Generate Animation...**, which Windows does not have: it writes the
chart stepping between two dates as an animated GIF (2026-09-13). Unlike
Object Selections it is not in the resource, so `menu-extra` counts it
through `rgqtonlyQt[]` -- see "Animated GIFs" under "Features this fork
adds to both builds".

### Help — COMPLETE except Setup (not applicable)
Done: Open Documentation..., Open Changes, Open License, Open Default
Settings, Open Orbital Elements, Open Star List, Open Atlas, Open Time
Zone Changes, Open Exoplanet List, Open Website, Open Website Mirror,
About Astrolog..., and **all 11 List Signs/Objects/Aspects/
Constellations/Planet Info/Rays/General Meanings/Switches/Obscure
Switches/Keystrokes/Credits actions** (done 2026-08-24 — see
`AddChartModeTextAction()` in qtdriver.cpp, which also now backs the
Exoplanets Chart action; joins `s_pgroupChartMode` exactly like every
other chart mode, confirmed correct via `astrolog.cpp`'s own
`Assert(rgcmdMode[gSign] == cmdHelpSign)`-style self-checks). Fixed along
the way: `AddChartModeTextAction()` keeps the View menu's "Show Graphics"
checkbox in sync (`s_paGraphics`, file-scope) the same way Colored Text/
Show Interpretations already did — a real gap since forcing text mode via
the new helper wasn't updating it before. **Naming trap worth
remembering**: `us.fConstel` (List Constellations) is a *different field*
from `gs.fConstel` (Graphics > Map Effects > Show Constellations, a
separate already-implemented toggle) — easy to transpose since they read
almost identically.

Open Website/Website Mirror (done 2026-08-24) needed a different
mechanism from the plain doc/data openers: `astrolog.url`/`astrlog2.url`
are Windows `.url` shortcut files (simple INI format) whose *content* is
the URL to open. Read via `QSettings(path, QSettings::IniFormat)` and the
key `"InternetShortcut/URL"` instead of opening the file itself, since
`.url` files happen to already be valid INI — no manual parsing needed.

Missing: Setup `[P]` submenu — Windows installer only, not applicable,
skip.

## Work log

Kept because each entry records what was actually found, which is more
useful than the fact that it's finished. Several were not what their
original description said they were.

The early items were the parity build-out: 1-15 are completed pieces of
work, 16-34 are findings — how a thing turned out to work, or a class of
bug worth not repeating — and are the more useful half to read before
starting something new. The later items keep the same shape: each feature
or fix says what was found on the way, not only what shipped.

1. ~~Help's 11 list actions~~ — **done 2026-08-24**, see Help section
   above.
2. ~~File's remaining standalone export/save variants~~ — **done
   2026-08-24**, see File section above.
3. ~~Help's remaining doc/data file openers~~ — **done 2026-08-24**, see
   Help section above. Help menu is now fully complete.
4. ~~Edit menu Copy Bitmap/Text/Vector Format~~ — **done 2026-08-24**, see
   Edit section above.
5. ~~File Settings dialog~~ — **done 2026-08-24**, see File section above.
6. ~~Graphics Settings dialog~~ — **done 2026-08-24**, see Graphics
   section above. The font pickers were left out here and added by item 15.
7. ~~Info's multi-chart feature~~ — **done 2026-08-25** (chart slots and
   chart list both); see Info section above, including the two paths that
   were verified live afterwards. With this the **menu structure is
   complete**: every top-level menu and dialog Windows has is present
   apart from the deliberate Win32-only omissions.
8. ~~**UI parity sweep, one dialog at a time.**~~ — **all sub-items done
   2026-08-25.** Every dialog below was
   functionally correct but presentationally diverged from Windows.
   Requested after the chart info dialog was caught showing `21.9` where
   Windows shows `9:57pm`. Each sub-item is independently doable and
   committable — take them one per iteration, with a screenshot check
   against the matching `Dlg*` in wdialog.cpp and resource block in
   astrolog.rc. **The fix pattern for all the formatting ones is already
   written**: see `ShowChartInfoForQt()` — `szMonth[]` for months,
   `SzTim()`/`SzZone()`/`SzLocation()` (the last with `us.fAnsiChar`
   forced off, split at `is.ichLocSplit`). Display-only: Astrolog's
   `NParseSz`/`RParseSz` already accept these forms on the way back in.

   8.1 ~~Chart Info (`DlgInfo`)~~ — **done 2026-08-24**, and is the
       reference implementation for the rest.
   8.2 ~~Default Chart Info~~ — **done 2026-08-25**: zone/longitude/
       latitude now show as `8W` / `122:19W` / `47:36N`, daylight saving
       as No/Yes/Autodetect, labels and field order per the `.rc`.
       Verified live including an OK round trip.
   8.3 ~~Transits~~ — **done 2026-08-25**: formatting fixed, and the
       Times and Graph Cover range, six Transit Time Restrictions, four
       display toggles, Searching Divisions and the Now button all added.
       Verified live. Note the cover range is derived from
       `us.fInDayMonth`/`us.fInDayYear`/`us.nEphemYears` rather than
       stored as an index — that asymmetric logic is ported as-is.
   8.4 ~~Progressions~~ — **done 2026-08-25**: formatting fixed, the
       progression type radios relabelled to Windows' wording, rate and
       cusp ratio turned into editable combos carrying Windows' presets,
       the `X` reciprocal-rate prefix supported, and a Now button added.
       Verified live. **Gotcha found here, applies to any editable
       QComboBox in this port**: all `addItem()` calls must precede
       `setEditText()`, since adding the first item sets current index 0
       and overwrites the line edit — otherwise any value that doesn't
       match a preset displays as the first preset.
   8.5 ~~Colors~~ — **done 2026-08-25**: full 16 slot palette (via
       `ikPalette[]`, whose guard was widened to QT), elements, seven
       rays, scribble pen and wheel corners, all as colour name combos.
       Verified live. **Fixed a bug that predated it**: `InitColors()`
       (astrolog.cpp) derives the `kObjA[]` table the drawing actually
       reads from `kElemA`/`kRayA`, and `RedrawQt()` never called it, so
       element and ray colours could be saved but never took effect. Now
       called at the top of `RedrawQt()`, matching `Action()`. Note
       `InitColorsX()` (xscreen.cpp) is a *different* function — backend
       palette setup — and is still needed separately.
   8.6 ~~Chart Settings~~ — **done 2026-08-25**: astrocartography step/
       crossings/distance, the two sort order radio groups, aspect sort
       order and the wheel subdivision type all added, and the checkbox
       wording now follows the `.rc`. Verified live. Note the sort orders
       are stored as switch letters not indexes, and the subdivision type
       splits across `us.fListDecan` + `us.nDecanType`.
   8.7 ~~Object / More Object / Moon Object Settings~~ — **done 2026-08-25**
       (`DlgObject`, `DlgObject2`, `DlgObjectM`): all three grids now
       format through the new `SzFormatRQt()` helper (a thin wrapper on
       `FormatR()`, which is what Windows' `SetEditR()` calls) using the
       same precisions Windows does — `-2` max orb, `-1` orb addition,
       `-2` influence. The main Objects dialog was also missing its
       Influence column (`rObjInf`) entirely; added. Color columns went
       from free-text `QLineEdit` to the `NewColorComboQt()` drop-down,
       sized with `SetEditColor()`'s `nExtra` convention: 1 for objects,
       `1 + (i == starLo)` in the More Object grid (Windows widens the
       list by one on the collective stars row), 3 for the moons.
   8.8 ~~Aspect Settings~~ — **done 2026-08-25** (`ShowAspectDialogQt` /
       `DlgAspect`): `-6` orb, `-6` angle, `2` influence, color drop-down
       with `nExtra` 0. Note `FormatR()`'s sign convention — negative n
       strips trailing zeros ("7", "0"), positive n keeps at least one
       fractional digit ("1.0"), which is why influence reads 2 and not
       -2. Dialog widened 500 → 620; the extra "Show" checkbox column was
       pushing Color off the right edge.
   8.9 ~~Restrictions / Star / Transit Restrictions~~ — **done 2026-08-25**
       (`DlgRestrict`, `DlgStar`). This turned out to be much more than
       the missing buttons the item originally described:
       - **Range was wrong.** Both dialogs showed objects `0..oCore`
         (oCore is 21). Windows shows `0..dwarfHi` — the ~30 cusps,
         Uranians, and dwarfs were entirely unreachable from the Qt GUI.
       - **Checkbox polarity was inverted.** Qt labelled them
         "Show <name>" with checked = visible; Windows uses the bare
         object name with checked = *restricted*. Flipped to match
         Windows. This one is worth remembering: it's the difference that
         silently produces the opposite chart for someone acting on
         muscle memory.
       - **Titles** now match: "Object Restrictions", "Transit Object
         Restrictions", "Fixed Star Restrictions".
       - **Quick-button column** added, driven by a `RESBUT` table
         (resSet/resClear/resToggle/resCopy) so all four restriction
         dialogs share one implementation, the way Windows shares one
         `DlgRestrict` between two of them.
       - **Menu checkmarks now re-sync.** Windows re-derives
         `us.fCusp`/`fUranian`/`fDwarf`/`fStar`/`fMoons`/`fCOB` and their
         menu checkmarks when these dialogs OK; Qt didn't. Added
         `SyncRestrictMenuQt()` in qtdriver.cpp, registered from
         `AddCategoryRestrictAction()`. Faithfulness detail: every
         category tests `ignore || ignore2` *except* fixed stars, which
         Windows' `DlgStar` derives from `ignore` alone — hence the
         `fTransit` field on `CATRES`.
   8.10 ~~Moon Restrictions~~ — **done 2026-08-25**
       (`ShowMoonRestrictDialogQt` / `DlgMoons`): all 9 buttons, using
       Windows' own labels including its "Tog. &Neptune" abbreviation.
       Windows writes the group toggles as offsets from the dialog's
       first checkbox (0-1 Mars, 2-5 Jupiter, 6-13 Saturn, 14-18 Uranus,
       19-21 Neptune, 22-26 Pluto, 27-31 COB); they're stored as absolute
       object indexes here, offset from `moonsLo`.
   8.11 ~~Object & Star Customization~~ — **done 2026-08-25** (`DlgCustom`,
       `DlgCustomS`). "Lookup Names" added to both: it fills in every
       display name still blank or `???` by resolving that row's
       definition, and leaves already-named rows alone. Objects go
       through `SwissGetObjName`/`szObjName`/`ObjMoons`/`ai[]` by
       definition type; stars go through `SwissTestStar()`, which
       rewrites its argument in place with the catalog's own spelling and
       returns false for anything the catalog doesn't have (→ `???`).
       Title also corrected to "Fixed Star Customization".
       - **Note:** definition type 4 (`j<n>`, JPL Horizons) fetches over
         the network synchronously while the modal dialog sits there,
         with no progress feedback. That's what Windows does too, so it
         was left as-is, but it's the obvious thing to make async if it
         ever proves annoying.
       - **Bug found and fixed while here.** The point/flag suffix parse
         (the `n`/`s`/`p`/`a`/`HSBNTV` letters after a space) was missing
         Windows' guard for an all-alphabetic definition, so a type-2
         object name read its own letters as flags: `Mar` → apsis,
         `Ven`/`Sun`/`Moon` → node, `Nep` → perihelion, `Vest` → south
         node. Only names with no such letter after position 0 (`Plu`)
         escaped. The parse is now in one place, `ParseCustomDefQt()`,
         instead of the two inline copies it had (Windows open-codes it
         twice as well).
   8.12 ~~Calculation Settings and Display Settings~~ — **done 2026-08-25**
       (`DlgCalc`, `DlgDisplay`). No fields were missing; the gaps were in
       formatting, parsing, wording, and menu sync.
       *Calculation Settings:*
       - **"D<n>" divisional-chart syntax didn't work.** Windows reads
         this field as `ChCap(sz[0])=='D' ? rDegMax/RFromSz(sz+1) : ...`,
         so "D9" means the navamsa (360/9 = 40). Qt used `toDouble()`,
         which returns 0 for "D9", so the dialog rejected it as an
         invalid harmonic factor. Now supported.
       - Zodiac Offset was a bare `QLineEdit`; Windows offers the ten
         named ayanamsas as "<offset> <name>" dropdown entries and reads
         the field with `atof()`, which stops at the space. Now an
         editable combo doing the same. House System combo made editable
         too (Windows' is `CBS_DROPDOWN`).
       - Reals now read through `RFromSz()`, what Windows uses, instead
         of `toDouble()` — same parse, and it also takes a leading `~`
         AstroExpression where that's compiled in.
       - Precision: `-6` harmonic, `6` zodiac offset (was full double).
       - Wording: "3D House Projection" → "3D Houses Plane", "Object on
         Angle" → "Solar Chart Setting", "Object:" → "Use This Planet:".
         "Use Start of Planet's Sign" moved inside the Solar Chart group
         where Windows has it, and the checkbox order now follows
         Windows' reading order.
       - **Menu sync missing**: `DlgCalc` re-checks House Settings' Solar
         Chart, 3D Houses, and Show Dwads. Added `SyncHouseSetMenuQt()`.
       *Display Settings:*
       - **"Applying Aspects" checkmark condition was wrong.** It was
         built with `AddToggleAction`, which checks `!= 0`, but `nAppSep`
         has three values and Windows checks `== 1` everywhere — so
         Waxing/Waning (2) showed as checked. Now has its own action.
         (The toggle itself stays `inv()`, which is what Windows does.)
       - **Menu sync missing**: `DlgDisplay` re-checks the View menu's
         "Print Nearest Second" and "Applying Aspects". Added
         `SyncDisplayMenuQt()`.
       - Display Format radios were in value order; Windows shows them
         27 Nakshatras (3) *above* 360 Degrees (2). Reordered for display
         while keeping the button ids equal to the values.
       - Precision `-6` on stationary velocity; "Antivertex" → "Antivert".
       - Both dialogs widened 450 → 530; the longest labels were clipped.
       - **Deliberate divergence, left as-is:** Windows' `nAsp` handler
         assigns `us.nAsp = na` *before* the loop `for (i = us.nAsp + 1;
         i <= na; i++) ignorea[i] = fFalse;`, so that loop can never run
         and raising the aspect count doesn't actually un-restrict the
         newly included aspects. Qt runs both loops before the
         assignment, so it works. Keeping the working version rather
         than reproducing the bug — flagged here so it reads as a
         choice, not an oversight.
         **This note was false for months** (work log item 131): the
         un-restrict loop was deleted by the transcription pass in
         commit `bf92b9e`, and the port silently reproduced the Windows
         bug — the count could be lowered and never raised. Restored
         2026-08-30, and `TestAspectCountQt()` now drives the dialog
         both directions so the claim above is checked rather than
         asserted. A divergence documented but not tested is a
         divergence waiting to revert.
   8.13 ~~File Settings and Graphics Settings~~ — **done 2026-08-25**
       (`DlgFile`, `DlgGraphics`). Wording and field lists were already
       right; the gaps were dropdowns, precision, and one grouping.
       - **Character Scale / Text Scale** were plain edit boxes. Windows
         offers both as editable dropdowns stepping 100..MAXSCALE by 50,
         except character scale, which lists only whole multiples of 100
         — matching `FValidScale` vs `FValidScaleText`. Both now do.
       - **Background Transparency Percent** likewise: Windows offers
         25/50/75/100 in an editable combo (`dcFi_XI1`).
       - Precision: `-3` background transparency, `-6` telescope/orbit
         zoom, `-3` map rotation and globe tilt. Reals read via
         `RFromSz()` as Windows does.
       - File Settings field order: Windows puts "Don't Show Background
         Bitmap" at the head of its right-hand column, directly above the
         transparency it governs, not in the left column's checkbox run.
       - "Animate Map Instead of Time" now sits in an **Animation** group
         box as Windows has it (its other two members are Win32-only).
       - The deliberate omissions stand and are still correct: the
         Win32-only `wi.*` fields, and the six font combos (they pick
         from a hardcoded list of Windows GDI face names; porting them
         means building a real Qt font picker, not translating a list).
       - **Cross-cutting bug found and fixed here.** Qt delivers wheel
         events to the widget under the pointer, so scrolling any of the
         tall settings dialogs silently changed whatever combo slid past
         the cursor — Wheel Fill, Character Scale, a color picker. This
         cost real debugging time: a screenshot taken after scrolling
         showed Wheel Fill as "7 Rays House" when `astrolog.as` plainly
         says `:Xv 1`, and it read exactly like a dialog bug. Windows'
         dialogs are fixed size with nothing to scroll, so the hazard is
         specific to this port. `BlockComboWheelQt()` (qtdialog.cpp) now
         swallows the wheel on any unfocused combo and forwards it to the
         enclosing scroll area, so the dialog scrolls and values hold
         still; it is called before every `exec()`. Click a combo first
         and the wheel adjusts it as normal.
       - **Note for whoever verifies these dialogs by automation:** don't
         wheel-scroll to reach a control and then trust what you read.
         Drag the scrollbar. The above is fixed now, but the general
         lesson stands — confirm a suspicious value against `astrolog.as`
         or the `GS` initializer in xdata.cpp before calling it a bug.

9. ~~Edit menu Paste~~ — **done 2026-08-25.** `PasteChartQt()` in
   qtdriver.cpp mirrors Windows' `FFilePaste()`: check the clipboard for
   an image first and text second, dump it to a temp file, and hand that
   to the same loaders the File menu already uses — `FLoadBmp()` into
   `gi.bmpBack` for an image, `FInputData()` for text. Warns with
   Windows' own wording when the clipboard holds neither.
   - One difference: Windows writes a raw `CF_DIB`, which has no
     `BITMAPFILEHEADER`, hence its `FLoadBmp(..., fTrue)`. `QImage::save()`
     writes a complete `.bmp`, so this passes `fFalse` and takes the same
     path File / Open Bitmap uses.
   - Verified both formats: a chart info file on the clipboard loads the
     chart (name, date, zone, location all correct), and an image loads
     as the background.
   - Observed while testing and since fixed: background bitmaps were
     never drawn at all in the Qt GUI. `FBmpDrawBack()` (xdevice.cpp) had
     a file-export path and a `#ifdef WINANY` path and nothing else, so
     interactively it drew nothing while still returning `fTrue` — which
     made callers believe a background was present and skip their own
     erase (the `dtErase` test at xcharts0.cpp:2590), blanking the chart
     backdrop instead. A `#ifdef QT` branch now blits the blended cache
     onto `gi.qim`. Note `FBmpDrawMap()`, immediately below it, already
     had a QT bail-out — the background case had just been missed.
10. ~~Edit menu's 96 macro slots~~ — **done 2026-08-25.** Eight submenus
    of twelve under Edit, split into two groups of four as Windows has
    them, each slot bound to F1-F12 under a different modifier
    combination via `QAction::setShortcut()` (Windows uses an accelerator
    table). `RunMacroQt()` calls `FProcessCommandLine(is.rgszMacro[i])`
    then recasts, which is what Windows' `cmdMacro01..96` handler does,
    including its two defaults for undefined slots: F1 opens
    astrolog.htm and Alt+F4 quits. Anything else undefined warns with
    Windows' exact wording.
    - Macros are *defined* the way they are on Windows — `-M0 <n>
      "<switches>"`, or in astrolog.as — not from the GUI. This menu only
      runs them, same as Windows'.
    - Windows can rename a macro's menu entry with `-WM`, which it does
      via `ModifyMenu` on Win32-only `wi.hmenu`. *(Corrected 2026-08-26 —
      this used to say "not ported". It is: `NProcessSwitchesQt()`'s `M`
      case clones the name into `rgszMacroQt[]`/`rgszMSubQt[]`, and
      `BuildMacroMenusQt()` reads them, so a settings file's `-WM` lines
      do rename the entries. See item 29 for the leak that came with it.)*
    - Verified: F5 with nothing defined gives "Macro number 5 is not
      defined."; a macro defined through the command line dialog runs and
      recasts when its key is pressed.

11. ~~File > Print...~~ — **done 2026-08-25.** `PrintChartQt()` in
    qtdriver.cpp, wired to File / Print. `QPrintDialog` + `QPrinter`, then
    the two things Windows' `DlgPrint()` does: scale the chart up before
    rendering, and force a white background when "Export Text and Print
    in Intuitive Manner" (`us.fSmartSave`) is on. Text charts go through
    `QTextDocument::print()` on the same HTML listing the text window
    shows, so Qt paginates them. Needed `Qt5PrintSupport` added to
    Makefile.qt. Verified by printing to PDF.
    - Windows draws straight onto the printer DC and scales by `METAMUL`
      (12), which is free for a vector DC. That isn't available here:
      `DrawFill()` (xgeneral.cpp) reads and writes `gi.qim` pixels
      directly, so `gi.qim` and `gi.qpaint` have to describe the same
      surface, meaning the chart must be rendered into a real QImage
      first. At METAMUL that would be a ~250MB image, so `PRINTMUL` is 4.
    - **A note on the black wedges in the tick ring.** These were once
      recorded here as a print-scaling artifact, caused by `DrawFill()`'s
      255-point queue (`iFillMax`) overflowing at PRINTMUL. That was
      wrong on both counts, and the correction is kept here so nobody
      re-derives it. The wedges appear identically in the on-screen chart
      at the default window size and predate any print work, and raising
      `iFillMax` to 4096 or 16384 leaves the printed output unchanged —
      measured, two prints differing only by the clock. The test that
      seemed to confirm the fill theory, setting Wheel Fill to None and
      watching them vanish, proved nothing: with no fill the whole
      backdrop is black, so an unfilled wedge can't be seen against it.
      Whatever they are, they are upstream rendering behaviour, not
      print-specific. Don't change `iFillMax` over them.
    - **Looked at again 2026-08-27. Two more theories ruled out, and the
      wedges could not be reproduced at all.**
      - `iFillMax` is now ruled out for the *screen* as well, not just
        print: rebuilt at 65536 against the stock 255 and measured the
        black pixels in the sign ring annulus of the same pinned chart --
        16844 against 16900, which is noise. The earlier note only tested
        printed output.
      - **The two builds do not share a fill implementation**, so no
        fill-algorithm artifact can explain a shape both produce. Qt runs
        its own breadth-first flood fill over the QImage
        (xgeneral.cpp ~1278); Windows calls Win32 `ExtFloodFill` with
        `FLOODFILLSURFACE` (~1308). Whatever this is, it is above the
        fill.
      - **And at 900x900 with `-Xv 1` there were no wedges to find.**
        Sampling the sign ring annulus by angle at several radii came back
        **0% background** on both an unpinned chart and one pinned with
        `-qb 11 19 1971 ...`. So the artifact is not universal; it needs
        conditions not captured here, and the ones tried are not them.
      - **A caution about how it gets identified.** During this pass a
        crop of the ring was read as showing wedges at the sector
        boundaries, and the same reading was applied to a Wine capture of
        the Windows build -- before measurement showed the Qt ring was
        completely filled. The black band inside the coloured ring is the
        tick ring, which is *meant* to be black, and background outside
        the outer circle reads as a wedge at the right crop. **Measure the
        annulus by angle before believing an eye.** Next attempt: vary
        `gs.nDecaFill` (`-Xv 2`/`3`), window size, and `us.fListDecan`,
        measuring rather than cropping, and only then compare builds.

12. ~~The Qt build has no animation loop.~~ — **done 2026-08-25.** The
    Animate menu used to set `gs.nAnim`, `gi.nDir`, and the jump rate and
    factor exactly as Windows does, while nothing consumed any of it:
    `Animate()` ran only from the two Step items, and there was no
    `QTimer`, `startTimer`, or `timerEvent` anywhere in the Qt sources.
    A `QTimer` created in `BeginQt()` now runs for the whole session and
    checks the same guard Windows' `WM_TIMER` does
    (`gs.nAnim < 1 || gi.fPause`), then calls `Animate()` +
    `RecastAndRedrawQt()` — the same pair the Step items already used.
    - The interval lives in `s_nTimerDelay` (qtdriver.cpp), the Qt build's
      stand-in for Win32-only `wi.nTimerDelay`, default 100ms like
      Windows. That makes Graphics Settings' **"Update Delay in
      Milliseconds"** portable, so it is no longer skipped; `NAnimDelayQt()`
      and `SetAnimDelayQt()` are the accessors, and the setter retimes the
      running timer immediately.
    - Verified: with Jump Rate = Days the chart date advanced Sep 9 →
      Oct 12 2026 over three seconds (one day per tick), and Pause
      Animation held it at zero pixels changed.
    - **Worth knowing, and not a bug:** "Do Animation" does nothing from a
      cold start. It is `neg(gs.nAnim)`, and `gs.nAnim` defaults to 0, so
      negating it is a no-op — animation only arms once a Jump Rate has
      been picked (which assigns a positive value directly). Windows'
      `cmdAnimateNo` is the identical `neg(gs.nAnim)` with the identical
      default, so this matches upstream exactly. Don't "fix" it without
      deciding to diverge on purpose.

13. ~~Chart-type switches do nothing from the command line or a macro.~~
    — **done 2026-08-25.** `-Z` typed into the Command Line dialog, or run
    from a macro, set `us.fHorizon` but the chart kept drawing as a wheel.
    Command switches don't go through `SetChartModeQt()`, so nothing
    updated `gi.nMode` or the Chart menu.
    - **This is an improvement on Windows, not a parity fix.** Windows
      zeroes `gi.nMode` only in its pending-menu-mode path
      (wdriver.cpp:1148, inside `if (wi.nMode)`), and `FActionX()`
      re-derives it only when it is zero — so after a command switch
      Windows' chart doesn't change type either. Worse, its `RedoMenu()`
      *does* re-derive the menu radio, so its menu and its chart end up
      disagreeing. Deliberately not reproduced.
    - Fixed by snapshotting the chart-type flags before running the
      switches and routing whichever one they newly turned on through
      `SetChartModeQt()`, so flags, `gi.nMode` and the menu all agree.
      Snapshot-and-compare rather than deriving the mode from the flags
      afterwards, because a switch sets its own flag without clearing the
      previous mode's — after `-Z` from a wheel chart both `fListing` and
      `fHorizon` are true, and choosing between them by priority is
      guesswork. Which one is *newly* set isn't.
      `SnapChartModeQt()` / `SyncChartModeFromFlagsQt()` / `CChartModeQt()`
      in qtdriver.h; called from `ShowCommandLineDialogQt()` and
      `RunMacroQt()`.
    - **Gotcha #5 is now obsolete** — it warned that adding a chart mode
      needed two edits to `SetChartModeQt()` that could drift apart. The
      clear-list and the switch are now one `rgchartmodeQt[]` table of
      mode/flag pairs, so a new mode is one line in one place.
    - Verified all three paths: `-Z` from the command line switches to
      Local Horizon *and* moves the menu radio; a macro running `-L`
      switches to astrocartography; and picking Aspect Midpoint Grid from
      the menu still works after the refactor.

14. ~~The four dialogs outside the item-8 sweep~~ — **audited
    2026-08-25.** Chart List and Charts #3 through #6 turned out complete:
    every button, radio and field in `dlgList` and `dlgInfoAll` was
    already present, including Chart List's five sort options and its
    name/location filter, and the multi-chart dialog's four Progress
    checkboxes. Two real gaps in the other two:
    - **About was missing its entire credits and license block.** It
      showed a version line and a release date; Windows' `dlgAbout`
      carries authorship, both websites, the Swiss Ephemeris and Placalc
      attributions *(the Placalc line went with the backend, 2026-09-04)*, the Neely/Erlewine formula credit, GeoNames, the TZ
      database, the PostScript credit, and the GPL notice — which says in
      terms that these notices "must not be changed or removed by any
      user or editor of the program". Restored verbatim, with URLs
      selectable and clickable. Also fixed the title of Charts #3
      through #6, which was just "Charts".
    - **The command line dialog was missing "Enable AstroExpression
      hooks"** (`dxCo_e`), Windows' checkbox for `us.fExpOff`, applied
      before the switches run so a line can be tried with expressions
      off. Added, and its prompt now uses Windows' wording ("Enter
      command switches below:") rather than this port's own.

15. ~~Graphics Settings' six font pickers~~ — **done 2026-08-25.**
    Previously left out on the grounds that they pick from a list of
    Windows GDI face names with no Linux equivalent. That was only half
    true: the fonts ship *with Astrolog*, in `font/`, and their internal
    family names match `rgszFontName[]` (xdata.cpp) exactly.
    - `LoadBundledFontsQt()` (qtdriver.cpp) registers the seven bundled
      `.ttf` files with `QFontDatabase::addApplicationFont()` at startup,
      looking beside the binary and then in the working directory, so
      they resolve without being installed system wide.
    - The pickers alone would have been decorative. Astrolog dispatches
      every sign, planet, aspect, house and Nakshatra glyph through
      `DrawGlyph()` (xgeneral.cpp) and text through `DrawSzFont()`, and
      both had PS, SVG and WINANY branches but no Qt one. Selecting a
      font therefore did nothing — worse than nothing, since `DrawSign()`
      and its siblings have already swapped the glyph for a character
      code meant for the chosen font, so the vector fallback drew that
      raw character. Both now have a `#ifdef QT` branch, and the five
      `DrawGlyph()` call sites were widened from `#ifdef WINANY` to
      `#if defined(WINANY) || defined(QT)`.
    - The six combos in Graphics Settings are filtered per category by
      `rgszFontAllow[]`, as Windows filters them — not every font carries
      glyphs for every category. File Settings' "Use Real System Fonts"
      master switch is in too, with the same `gs.nFontAll`/`gi.nFontPrev`
      packing Windows uses.
    - Verified: setting Signs to Enigma visibly changes the sign glyphs
      on the wheel. Both builds compile.

16. **Menu parity is measured, not asserted.** The test suite parses
    Windows' main menu resource (the `menu MENU` block in astrolog.rc)
    and checks every item against the live Qt menu bar: **258 of 258
    present**, plus 12 deliberately skipped (Setup submenu, Print Setup,
    wallpaper modes, Buffer Redraws) and the 96
    macro slots, which the hotkey test covers instead.
    - It matches ignoring `&` placement, since the two builds don't
      always put the mnemonic on the same letter and that isn't worth
      failing over. It *does* check each item sits under the same
      top-level menu, because putting one in the wrong menu is a real
      parity bug and has happened here before.
    - Rerun it after any menu change. The table is generated from
      astrolog.rc — regenerate rather than hand-editing if upstream's
      menu changes.
    - This replaced grepping qtdriver.cpp for label strings, which
      counted text inside comments and missed anything built at runtime.
      That method claimed "123 missing" where the truth was 4.
    - The four it found were all wording: this port had "Save Chart...",
      "Quit" and "Open Documentation..." where Windows has "Save Chart
      Info...", "Exit" and "Open Documentation". Now matched. **"Quit" to
      "Exit" is the one worth a second opinion** — Quit is the Linux
      convention, and parity was chosen over it deliberately.

17. **The mouse does things no menu item covers.** Windows' chart window
    handles the mouse in `NWndProc()` (wdriver.cpp:820-960), and none of it
    is reachable from a menu, so menu parity counting is blind to it. Now
    ported in `ChartCanvas`:
    - **Right button drag rotates and tilts** globes, spheres, polar and
      world maps, astro-cartography, local horizon, telescope and midpoint
      charts. Previously the only way to rotate was nudging via menu items.
    - **Alt+click on a world map relocates the chart** to that spot.
      Deliberately disabled on constellation and Mollweide maps, as on
      Windows -- their projections aren't a plain lat/long grid.
    - **Freehand scribbling**: click sets a pixel, Shift+click draws a line
      from the last point, Ctrl+click a rectangle, Ctrl+Shift+click an
      ellipse. A plain drag is treated as repeated Shift+clicks so it draws
      a continuous line; a deliberate Shift+click leaves the anchor put so
      several lines can fan out from one point.
    - Note this made the already-ported **Scribble Color** menu item
      reachable: it set a pen there was no way to draw with.
    - The context menu had to move with it. Windows pops it on button *down*
      for most charts but on button *up* for the rotatable ones, skipping it
      if the drag rotated anything. Qt's automatic ContextMenu event can't
      express that (X11 fires it on press, Windows on release), so the
      canvas sets `Qt::PreventContextMenu` and drives the menu from the
      mouse handlers. Change one of these and check the other.

18. **The window sizing model is no longer hardwired.** The canvas used to
    set `gs.xWin/yWin` from its own size on every paint, which is Windows'
    *default* (`wi.fWindowChart` on, `wi.fChartWindow` off) but was the only
    behavior available. The View / Window Settings submenu now exists, with
    both toggles and all five sizing commands.
    - The canvas lives in a `QScrollArea`. With "Window Resizes Chart" on it
      tracks the viewport, exactly as before. With it off the canvas is
      sized to the chart and real scrollbars appear when the chart is
      larger than the window.
    - Text charts size the canvas to the TEXT rather than to the window,
      for the same reason and by the same mechanism; see work log item 246.
    - That is why none of Windows' `wi.xScroll` / `gi.xOffset` panning
      arithmetic (xscreen.cpp:396) is ported: Qt scrolls the viewport
      itself, and gets mouse wheel and keyboard scrolling for free. The
      four Scroll commands just drive the scrollbars.
    - **"Buffer Redraws" is deliberately still absent.** It toggles whether
      Win32 draws through an off screen bitmap; Qt composites every widget
      off screen no matter what, so there is nothing for it to switch. An
      item that silently does nothing would be worse than not offering it.
      It is the only Window Settings item left unported.
    - Full Screen is Qt's `showFullScreen()`. Windows saves and restores the
      window rectangle by hand there and can fail outright, warning the user
      about permissions; that whole failure mode doesn't exist here.
    - Watch the accelerator case convention when adding hotkeys: in
      astrolog.rc a **lowercase** letter is the plain key and an
      **uppercase** letter means Shift. `b` is Show Border, `B` is Size
      Chart to Window (so, `Shift+B` in Qt). Getting this wrong produced a
      duplicate binding the hotkey test caught.

19. **Check for missing backend branches before blaming rendering.**
    `xgeneral.cpp`'s drawing primitives are written as a chain of
    `#ifdef X11 / #ifdef WINANY` alternatives. Two of them, **`DrawArc()`
    and `DrawEllipse2()`, had no Qt branch at all** and so silently drew
    *nothing* on screen -- no compiler warning, no crash, just no curves.
    - Every circle in every chart was missing. Worse, `DrawFill()` floods
      up against those circles, so with the boundary gone a single sign
      sector fill escaped and swallowed the whole chart in one flat color.
      That one omission was most of "the wheel looks terrible".
    - `DrawArc()` on Qt now draws the arc as the same series of line
      segments the bitmap file path uses, rather than getting a
      `QPainter::drawArc()` of its own. Two reasons: the curve then
      rasterizes identically on screen and in an exported chart, and it
      comes out *closed*, which a flood fill depends on.
    - A grep worth repeating after any upstream merge:

          for each Draw* in xgeneral.cpp, does it have #ifdef X11 or
          #ifdef WINANY but no #ifdef QT?

      Still outstanding by that test: **`DrawStar()`** (WINANY only).
      `DrawColor()` and `DrawClearScreen()` also lack one but are fine --
      their generic code already does the work for Qt.
    - Watch `QPainter` state. The first cut of the `DrawEllipse2()` branch
      left `Qt::NoPen` set, which made everything drawn afterwards vanish.
      Save and restore pen and brush.

20. **The wheel is an ellipse when the window isn't chart-square.** This is
    correct, and matches Windows: `gs.xWin` is the *whole* client width and
    the wheel code subtracts the sidebar from it (xcharts1.cpp:79), so a
    circular wheel needs a window `SIDESIZE` wider than it is tall.
    `SquareX()` adds that automatically, which is why the app opens at
    760x600 -- a 600x600 wheel plus a 160 sidebar. Don't "fix" an oval seen
    in a forced-square test window; check the natural startup size instead.

21. **The dialogs are transcribed from astrolog.rc, not rebuilt.**
    `tools/rc2qt.py` turns each `dlg*` block into a control table
    (`qtrcdlg.h`), and `RcBuildDialogQt()` lays it out through Windows' own
    unit conversion. **23 of the 24 dialogs** go through it, including
    Object Selections, which this fork added to `astrolog.rc` rather than
    hand building in Qt precisely so it would.
    - Regenerate with `python3 tools/rc2qt.py astrolog.rc > qtrcdlg.h`
      after any upstream resource change, then rebuild -- the makefiles
      list the header as a dependency now, which they didn't at first, and
      a stale object file makes a regeneration look like it did nothing.
    - `tools/rc_audit.py` reports any control a dialog builds that nothing
      wires up. It has caught real ones: Calculation Settings' "3D Houses"
      box, and Graphics Settings' "Don't Automatically Redraw Screen".
      Run it after adding a dialog.
    - **dlgAbort is the one not transcribed.** It is a modeless "printing,
      Cancel" window that exists to service GDI's abort procedure while
      spooling. Qt prints synchronously through QPrinter with no abort
      hook, so the dialog would appear and vanish with nothing to cancel.
    - Things the resource hides, all of which cost a debugging cycle:
      `CONTROL` puts its style flags before the geometry while `EDITTEXT`
      and `COMBOBOX` put them after; a control can span two lines with the
      geometry on the second; a `COMBOBOX`'s height is its dropped-down
      extent, not the closed control; and `CONTROL` is a checkbox or a
      radio button depending on its style.
    - Numbering is not uniform. Colour lists start at `dck00` while the
      edit fields beside them start at `deo01`; pairing them by the same
      index puts every colour one row below its object.
    - Which checkbox drives which setting is extracted from the
      `SetCheck`/`GetCheck` pairs in Windows' own dialog handlers rather
      than worked out here, so the two builds can't drift apart on it --
      including the boxes that show the *inverse* of their flag.

22. **The interface font is bundled.** Astrolog's dialogs are laid out in
    units of the dialog font's average character width, against MS Shell
    Dlg, so a font whose strings run wider per unit of average width won't
    fit the resource's boxes. Measured across all 630 pieces of text:
    DejaVu Sans overflows 168, DejaVu Sans **Condensed** 177 (narrower is
    not better proportioned), Liberation Sans 8. Liberation is bundled
    under the SIL OFL in `font/`, and only the *family* is set -- the point
    size stays the desktop's, so its scaling still applies.
    - Do not widen the base unit to make text fit. "Atlas City Coloring:"
      sits in a 35 unit box and would demand a base of 19 against a natural
      9, very nearly doubling every dialog. Shrinking the whole dialog font
      does nothing either, since the base unit derives from that same font.
      The control that overflows shrinks its own text, and a label that
      still doesn't fit wraps, which is what Windows' static text does.

23. **Menu mnemonics come from the `.rc`, not from the obvious letter.**
    Where the `&` sits in `astrolog.rc` decides which Alt-key reaches an
    item, and upstream frequently does not put it first: `Standard
    Radi&x`, `Ga&uquelin Sectors`, `Inf&luence`, `Ara&bic Parts`,
    `Nea&rest Cities`. This port had picked the obvious letter, so Alt+C
    then `x` — which a Windows user has in muscle memory — did nothing.
    155 label sites were rewritten to the `.rc` spelling.
    - It is not enough to fix the menu bar. The context menu tables and
      the hotkey table both *name menu items by label*, so all three have
      to agree; changing only the menu bar broke 37 previously passing
      assertions until the other two were rewritten to match.
    - `tools/rc_mnemonic_audit.py` checks all 850 label sites and is
      clean. It compares labels with the `&` and the `\t` accelerator
      stripped, so it only ever flags a mnemonic that *moved*, never a
      wording difference — which keeps it useful as labels evolve.
    - `Carter& P.Equat.` really does put its `&` before a space in the
      resource, so Windows shows no underline on that item. Transcribed
      as-is; it looks like a typo and is faithful.

24. **Two chart types render nothing with graphics on.** `gAspect`
    (Aspect List) and `gArabic` (Arabic Parts) have no `case` in
    `DrawChartX()`, so selecting either while `us.fGraphics` was set drew
    an empty window — the blank screen reported after Alt+L. Windows sets
    `us.fGraphics = fFalse` for exactly those two chart types and no
    others (`wdriver.cpp`, `cmdChartAspect` and `cmdChartArabic`); both
    now go through `AddChartModeTextAction()` to do the same.
    - The existing render test missed it because it drove
      `SetChartModeQt()` directly, which leaves `us.fGraphics` alone — so
      it only ever exercised whichever mode the suite happened to be in.
      It now also fires all 16 Chart menu actions with graphics
      deliberately on. **A pixel-blankness assertion did not catch this**
      (something still paints offscreen); asserting the actual invariant —
      that each item leaves `us.fGraphics` where Windows leaves it — does,
      and reads better besides.
    - The other half of the same report was the F1 macro crash:
      `PrintError()` ended in `Terminate()` on every non-Windows build, so
      a macro naming a file that lives on another machine took the session
      down instead of complaining. `TestBadInputQt()` covers it;
      reinstating the `Terminate()` makes the suite die mid-run and exit 1.

25. **Text chart layout was verified against Wine, not assumed.** All
    eight text chart types (radix, house wheel, aspect grid, calendar,
    influence, ephemeris, aspect list, midpoint list) were captured from
    the mingw build under Wine and rendered again in Qt with the same
    chart data. Layout is character-for-character identical: same column
    positions, same header, same values. The IBM box-drawing path that
    `=k` enables maps correctly too.
    - Both apparent differences turned out to be data, not rendering. The
      header wraps to a second line whenever a chart *name* is set
      (`charts1.cpp:91` emits the newline), and cusp values differed
      because that Wine instance had 3D houses on. Worth checking before
      concluding the renderer diverges.

26. **A modal warning can block the Windows build before it draws
    anything.** `SwissEnsurePath()` (calc.cpp) concatenates the
    executable's directory, the working directory, several environment
    variables and a compile-time directory into one `char[AS_MAXCH]` —
    256 bytes. From a long enough working directory that overflows, and
    Astrolog calls `PrintWarning()`, which on Windows is a **modal**
    `MessageBox` raised before the first chart is drawn. The app sits on
    it: menu bar painted, client area blank, keystrokes going to the
    dialog. Launch the Windows build with `-Wt` (`wi.fNoPopup`) for any
    automated run. Threshold observed: a 50-character working directory
    was fine, 70 was not.
    - Worth knowing generally — **any** `PrintWarning`/`PrintError` in the
      Windows build is modal and will hang an unattended run. The Qt port
      routes both through `PrintWarningQt()`, which honours `FNoPopupQt()`,
      so it has the same hazard. *(Corrected 2026-08-26 — this used to say
      "and the same escape". It doesn't: `-Wt` sets Win32-only
      `wi.fNoPopup`, and nothing on the Qt command line reaches
      `SetNoPopupQt()`, which only the test suite and File Settings' own
      checkbox call. An unattended Qt run has no way to turn the boxes off
      from outside. Worth adding if anyone needs it.)*
    - **The debugging lesson is the expensive part: look at the whole
      frame.** The dialog was in every capture from the first run. It went
      unseen through several wrong theories — a bad clone, path length in
      a file-open buffer, filesystem speed, focus, startup timing — purely
      because every crop was of the top-left corner where the chart text
      belongs, and a `MessageBox` is centred. Open the full image before
      theorising about why something rendered blank.
    - Two other wrong turns worth not repeating: three different md5s from
      the same source were read as evidence the binary differed, when the
      mingw build is simply nondeterministic; and "all eight captures are
      distinct" was accepted as "all eight captures are good", when
      distinctness says nothing about content.

27. **A warning raised before the window exists took the process down.**
    `astrolog-qt -i <file that can't be opened>` core dumped with
    `QWidget: Must construct a QApplication before a QWidget`, as did any
    switch given too few parameters. Backtrace: `main` →
    `FProcessSwitches` → `FInputData` → `FileOpen` → `PrintError` →
    `PrintWarningQt` → `QMessageBox` → `qFatal`.
    - **The ordering is the whole bug.** `main()` (astrolog.cpp) parses
      astrolog.as and then the command line well before `Action()` reaches
      `InteractQt()`, and `BeginQt()` — which constructs the QApplication —
      runs inside that. So the entire startup parse happens with no
      application object, and Qt refuses to build a widget there. Windows
      has no equivalent problem: `MessageBox(NULL, ...)` needs neither a
      window nor an app object, which is why this is Qt-only and why
      reading `wdialog.cpp` would never have suggested it.
    - Fixed in `PrintWarningQt()`: with `QApplication::instance() == NULL`
      it writes to stderr in the two formats the console builds use
      (general.cpp's `PrintWarning`/`PrintError`) and returns.
    - **`TestBadInputQt()` could not have caught this**, and its "survived
      missing files" line reads as though it should. It runs *inside* the
      program from `InteractQt()`, i.e. after the QApplication exists, so
      it exercises the opposite path. The check has to be a separate
      process, and now is: `run-qt-tests.sh` grew a **Startup
      diagnostics** section that runs the binary with a missing `-i` file
      and with a `-t` missing its parameters, and fails on a signal death
      or on that qFatal message. Confirmed to fail with the guard removed.
    - General lesson worth keeping: an in-process test suite cannot test
      its own process's startup. Anything before the event loop needs a
      subprocess check.

28. **Seven dialogs opened with focus on the wrong control.** Windows sets
    initial focus explicitly from `WM_INITDIALOG` — `SetFocus(GetDlgItem(
    hdlg, ...))` in `DlgCommand` (`deCo`), `DlgInfo` (`dcInMon`),
    `DlgDefault` (`dcDeDst`), `DlgTransit` (`dcTrMon`), `DlgProgress`
    (`dcPrMon`), `DlgList` (`dbLi_sl`) and `DlgGraphics` (`deGr_Xw_x`) —
    because the dialog manager would otherwise leave it on the first tab
    stop, which in every one of them is the OK button. Qt's default is the
    same, so it needed the same override; without it Enter opened the
    command line box and you had to Tab into the field before typing.
    - `FocusDialogQt()` (qtdialog.cpp) does it, called after
      `PrepareDialogQt()` in each of the seven.
    - Windows does *not* select the field's existing text when it does
      this — its handlers return `fFalse`, so no `EM_SETSEL` follows — and
      neither does this. The caret lands at the head, where
      `PrepareDialogQt()` already puts it.
    - Reported by the user, not by any test: nothing asserts focus. Worth
      knowing that the resource-driven audits can't see this either, since
      focus isn't in the `.rc` — it's in the dialog handlers.

29. **`-WM` leaked one allocation per renamed macro.** A settings file with
    thirteen `-WM` lines ended every session with upstream's own leak
    check firing: *"Number of memory allocations not freed before exiting:
    13"*. `NProcessSwitchesQt()`'s `M` case clones each name into
    `rgszMacroQt[]`/`rgszMSubQt[]` and nothing freed them.
    - Fixed with `FinalizeQt()` (qtdriver.cpp), called from a new `#ifdef
      QT` branch in `FinalizeProgram()` (astrolog.cpp) beside the existing
      `#ifdef X11` and `#ifdef WINANY` cleanup. That function is where a
      backend frees what it allocated through `PAllocate()`; the Qt build
      simply never had its branch. **Check it if you ever add a
      `PAllocate()` to the Qt sources** — there are none besides this one,
      which is why it went unnoticed.
    - The count matching the number of `-WM` lines exactly is what
      identified it. Upstream's check is a release-build feature, not a
      DEBUG one (only the companion "bytes not freed" line is `#ifdef
      DEBUG`), so users see it.
    - **Diagnosis note:** the first comparison run was wrong because it
      launched with no `-i` at all, and came back clean. The user's own
      repro — `-i <settings file>`, quit immediately — was the thing that
      reproduced. Take the reporter's exact invocation rather than an
      approximation of it.

30. **The arcs outside the wheel are a wheel-corner decoration, and are
    working correctly.** Large arcs sweeping through all four corners of
    the chart window, outside the wheel, turned out to be `-YXv 1 55` in
    the user's settings: decoration type 1, "Spider Web", at 55% size,
    drawn by `xcharts0.cpp:280-286` as a fan of straight lines from each
    corner. It reads as curves and as a moiré because of the fan, but
    type **2** is the actual "Moire Pattern" (`rgszWheelCorner[]`,
    wdialog.cpp:2732, mirrored in qtdialog.cpp). Shared upstream drawing
    code, identical on both backends. Nothing to fix.
    - Recorded because the wrong theory is instructive. The guess was that
      wheel fill being off (`-Xv 0`, also in that file) had stopped
      painting over them — the inverse of item 11's trap. That was
      plausible, tidy, connected to a real documented hazard, and wrong.
      The answer came from the user recognising their own setting, and
      then from grepping the settings file for what it actually enables.
      **Read the config before theorising about what a config produces.**
    - Real limitation found while trying to A/B it: **the Qt build cannot
      render a chart from the command line.** `-Xb` and the rest enter
      `InteractQt()` like everything else, so a chart only comes out
      through the GUI. The plan used to say such invocations "just hang";
      since item 27 they no longer crash, but there is still no headless
      export, which is what an image A/B or a pixel baseline would want.
      Carried up to "What to do next" as item 8.

31. **A resource change that doesn't rebuild the resource.** Adding the
    Object Selections dialog meant renumbering its control ids in
    `resource.h`. The Windows build came up with every value in the wrong
    column — Body showing the next row's object, names bleeding into the
    midpoint fields — which reads exactly like broken layout code, and
    was not: `Makefile.win` built `obj-win/astrolog.res` from
    `astrolog.rc` alone, with **no dependency on `resource.h`**. The
    compiled dialog template and the C++ that addressed it had been built
    against different id assignments. `resource.h` is a dependency now.
    - The same shape as the stale `qtrcdlg.h` warning in item 21, in a
      different makefile. If a dialog looks scrambled rather than wrong,
      suspect the build before the code.
    - Worth knowing that this failure is invisible to every audit here.
      `rc_audit.py` and `rc2qt.py` read the `.rc` and the header as text;
      neither can see what got linked.

32. **"It hangs" was three different things, and none of them was a bug.**
    Recorded because the wrong conclusion was stated confidently and had
    to be retracted.
    - `astrolog -i <saved settings> ` appeared to hang, and was reported
      as the console build failing to reload a file the GUIs read fine.
      It was not the file: **`astrolog -X` alone does the same**, because
      the console build *is* the X11 build, `=X` means graphics, and it
      opens a chart window and enters its event loop. That is the program
      working. With `DISPLAY` unset it says "Can't open display" and exits
      1; the window had been opening on a real desktop and sitting there.
      Force `_X` and the same file prints a chart and exits 0.
    - The user's own `astrolog.as` did not hang either. It exited 1 with
      **`Unknown switch '-WM'`**: `case 'W':` (astrolog.cpp) was guarded
      by `#if defined(WIN) || defined(QT)`, so the console build rejected
      the whole family, and per the comment there an unknown switch stops
      it reading the rest of the file. It never reached the graphics
      switch. Since fixed — see item 8 — so this particular reproduction
      no longer reproduces.
    - **The lesson is narrow and worth keeping: an exit code of 124 from
      `timeout` says a process was still running, not that it was stuck.**
      Check what it is doing before calling it a hang. Two runs — one with
      `DISPLAY` unset, one with `_X` — would have settled it immediately.

33. **Driving a dialog by clicking needs the right origin.** Two OK clicks
    in a row missed, and the second one mattered: the chart compared
    identical before and after, which looked like a clean pass and was
    actually nothing having happened, because the dialog was still open.
    `xdotool getwindowgeometry` reported a position that was not the
    client origin; `xwininfo -id <id>` gave the true one and the click
    landed. **Always confirm the dialog actually closed before believing
    a before/after comparison**, and prefer `xwininfo` for absolute
    coordinates. This is the same family as the traps already listed under
    "Working pattern" and cost the same kind of time.

34. **The headless renderer already existed, and not knowing that cost
    an hour.** Item 9 of "What to do next" claimed the Qt build had no way
    to render a chart without the event loop. It does:
    `TextChartCaptureQt()` in qttest.cpp writes `gi.qim` to PNG with no
    display, and `QTTEXTDIR=out/qt ./run-qt-tests.sh` is how the Windows
    text chart comparison of item 25 was produced — in this same session,
    before the claim was written.
    - The cost was not the wrong sentence, it was what followed from it.
      Needing to compare two settings files semantically, and believing
      there was no headless render, the work went to the console build
      instead: which is the X11 build, so `=X` in a settings file opens a
      window (item 32), and which rejects `-WM` outright, so the config
      under test could not be loaded at all. Two dead ends, both avoidable.
    - Since fixed: `GraphicsChartCaptureQt()` does the other 24 modes, and
      `ProbeQt()` generalises the whole idea -- an empty function you
      rewrite to ask the program anything, ~0.2s a round trip. That, not a
      window driver, is how this program should be interrogated.
    - **The deeper miss was the axis, not the fact.** A window driver was
      built for questions that have nothing to do with windows. Every
      problem it then hit -- focus, coordinates, timing, modal dialogs,
      clicks that missed -- does not exist in a probe, because there is no
      window and no input. Check what the repo already does, and prefer
      asking the program directly over pretending to be a user.
    - The general lesson, and it is the same one as item 30: check what
      the repo already does before concluding it cannot do it. `grep -rn
      QTTEXTDIR` would have settled this in seconds.

35. **A directory of 887,000 files is indistinguishable from a hang.**
    The Windows build given `nrvate.as` painted its menu bar, left the
    client area black and ignored every keystroke -- which is exactly the
    signature of the modal `PrintWarning()` dialog of item 25, except
    `-Wt` was already set and there was no dialog. The cause is
    `-Yi "/swe"`: the ephemeris collection is ~887,000 `.se1` files, which
    native Linux walks without complaint and Wine's path translation does
    not.
    - The tell that separates it from the dialog is a screenshot of the
      **centre** of the frame, because a message box is centred and chart
      content is not. Item 25 was missed for exactly the opposite reason,
      and this was nearly missed the same way -- every crop taken here was
      the top-left corner too, until the plan's own lesson was re-read.
      Better than looking: measure. "non-black rows 0..55 of 1200" states
      the symptom without anyone squinting at an image.
    - `tools/win-tests.sh` runs the real config with `/swe` swapped for
      the bundled `ephem/`. Everything that makes the config worth testing
      against survives -- restrictions, orbs, aspect set, macros, window
      size, graphics mode -- and only the file count goes. The Qt suite
      still runs the true path, where it costs nothing.
    - **Two confident wrong theories came first, both from changing two
      things at once.** That XTEST accelerators cannot reach Wine: they
      can, and `win-dialogs.txt` now drives three dialogs with `ctrl+t`,
      `shift+alt+a` and `alt+j`. And that graphics mode does not render
      under Wine: it does -- every prior capture used `_X` for reasons
      unrelated to rendering, so it had simply never been tried. Each was
      "confirmed" by a run that also differed in the config. One variable.
    - A retry loop was added to `windrive.sh` on the strength of the first
      theory. It stayed, because a mnemonic sent into a menu that never
      opened is silent either way, but its comment was rewritten: a
      comment that explains a symptom by a cause that turned out to be
      false is worse than no comment.

36. **Two long-standing shared-code bugs, both in upstream, both fixed
    2026-08-27.** Neither is a porting artifact; both are in files that
    have no `#ifdef QT` in them at all, so both builds had them.
    - **`:Xw` shrank the window by a sidebar on every save and reload.**
      `gs.xWin` includes the sidebar everywhere in this program: the code
      that wants the chart alone subtracts it and adds it back, and
      `FOutputSettings()` writes `:Xw` *without* it and says so in the
      comment beside the value. `NProcessSwitchesX()` (xscreen.cpp) read
      it back without adding it on again, so save, reload, save, reload
      walked a 1500 wide window down 1500, 1260, 1020, 780 -- 240 pixels
      a cycle, slow enough to read as imagination rather than a bug.
    - **`-Fm` between two restricted objects produced confident garbage.**
      A forced midpoint is computed in `CastChart()` from `planet[]` of
      its two sources, but `ComputeEphem()` skips any restricted object
      above the Moon, so the midpoint was built from whatever those slots
      last held -- a previous chart's values, or zero. `-Fm Kro Sun Moo`
      with Kronos' sources restricted read 0.0000 and looked like a real
      position. `FObjMidSource()` (calc.cpp) now reports whether any
      forced midpoint reads a given object, and both `ComputeEphem()` and
      the `AdjustRestrictions()` macro consult it: sources are computed,
      and stay hidden, because `ignore[]` still governs what is drawn.
      Restricting an object should hide it, not corrupt what depends on
      it.
    - Both were verified the way this file keeps recommending and the
      negative case caught a mistake: the first attempt at proving the
      midpoint fix replaced `!FObjMidSource(i)` with `fFalse`, which
      disables the skip rather than restoring the bug, so the test passed
      either way. `fTrue` is the restore. A test that passes with and
      without the fix is worthless, and it is easy to write one by
      accident.

37. **A once-only crash, chased with AddressSanitizer instead of
    guesswork.** The user hit a fault in the Object Selections dialog once
    and could not reproduce it. **Closed 2026-08-27 without a confirmed
    reproduction**, the maintainer's call, on the grounds that the
    stack-corruption fixed below is the likeliest cause and the dialog
    itself validates everything it is given. To be reopened if it recurs;
    what follows is what the hunt actually found, which was elsewhere. Reading the dialog code found nothing: the
    OK path validates both midpoint operands with `FItem()` before
    encoding them, `-Fm` validates the same way in astrolog.cpp, and
    `NObjSelMid()` returns -1 or a valid index and nothing else. So the
    crash was probably never in that code.
    - Building the suite under ASan settled it in one run. It is a good
      host: it already renders 26 chart types and fires all 338 menu
      items, so it exercises far more of the program in a minute than a
      person clicking could in an hour.
    - **`Makefile.qt.asan` already existed**, from item 24's three
      out-of-bounds fixes two days earlier, and this session rebuilt the
      whole setup by hand with variable overrides before noticing — then
      wrote it up that way, telling the next person no Makefile was
      needed. Item 34's lesson exactly, missed again. The sweep that
      should have caught it enumerated every `getenv()` knob and every
      `tools/` script against the docs and **never looked at Makefiles**;
      ASan appeared in no `.md` file at all, which is why grepping the
      docs could not find it. `QT_TESTING.md` documents it now, pointing
      at the Makefile.
    - **What it found was in intrpret.cpp, in upstream shared code, and
      had nothing to do with the dialog.** `ComputeInfluence()` guards its
      esoteric and hierarchical ruler lookups with `if (k)` in four
      places, where the block twenty lines above it correctly writes
      `if (k > 0 && i != k)`. `rgSignEso2[]` and `rgSignHie2[]` are almost
      entirely -1 -- only Leo has an esoteric co-ruler -- so `if (k)`
      passes -1 straight through and `power1[-1] +=` writes below a
      `real[objMax]` on the stack. It fires on any Esoteric chart with
      those rulerships on, which is to say routinely, and in a normal
      build it silently corrupts whatever local sits below the array.
    - **A second instance sits in `ChartInfluence()`, the `-j0` sign
      listing, and it is worse.** That loop iterates *objects*, but
      `rgSignEso1[]`/`rgSignHie1[]` are indexed by *sign* and hold 13
      entries, so any object above Pisces reads off the end of the table
      and then uses the result as an index. Confirmed with ASan through
      `ProbeQt()` rather than assumed from reading. The index and the
      value are both guarded now, which ends the undefined behaviour --
      **and the arithmetic is fixed too** -- see item 38, which turned
      out to need no new data at all.
    - **ASan stops at the first error, so a fix reveals the next one
      behind it.** Line 1342 hid line 1456 completely. Re-run after every
      fix until it is silent; one clean report is not evidence when the
      first error aborted the run.
    - **It also exposed a hang in the suite's own scaffolding.** The
      menu-firing loop closed modal dialogs with a single
      `QTimer::singleShot(120, ...)` and, unlike `StrOpenDialogQt()`, had
      no safety net behind it. Under ASan everything runs about ten times
      slower, the dialog appears after its own timer has already fired,
      and `trigger()` then waits forever for a click nobody is there to
      give -- twenty minutes of "it must be a slow build" before the
      symptom was recognised as the modal-dialog trap this file already
      documents. The timers now scale off `__SANITIZE_ADDRESS__`, which
      the compiler defines on its own, and the missing safety net is in.
      Diagnosed from outside exactly as the doc says to: `do_poll`, no
      sockets, 39 seconds of CPU against 19 minutes of wall clock.

38. **The table the `-j0` loop needed already existed.** Item 37 stopped
    `ChartInfluence()` corrupting the stack but left its arithmetic wrong,
    on the reasoning that computing what upstream meant would need an
    inverse of the sign keyed esoteric tables that nobody had written.
    Somebody had. `rgObjEso1[]`, `rgObjEso2[]`, `rgObjHie1[]` and
    `rgObjHie2[]` are in data.cpp and declared in extern.h, indexed by
    object and holding a sign, exactly as `ruler1[]`/`ruler2[]` are the
    object keyed counterpart of `rules[]`/`rules2[]`. The fix is to use
    them: the block becomes a copy of the traditional one directly above
    it, and reads correctly for every object rather than only for the
    twelve whose index happens to fall inside a sign table.
    - **That also explains where the bug came from.** The two directions
      spell "none" differently -- `0` in the object keyed tables, `-1` in
      the sign keyed ones -- so `if (ruler2[i])` is a correct test and
      `if (rgSignEso2[j])` is not. The esoteric block was written by
      copying the traditional one and swapping the table names for the
      only esoteric tables whose names were remembered.
    - The second block's `ignore7[rrEso]` is now `rrHie`. Hierarchical
      rulers had been applied whenever esoteric ones were enabled, and
      never on their own; the two flags are independent again.
    - **Third time in one session that something was rebuilt which the
      repo already had** -- after `Makefile.qt.asan` (item 37) and the
      headless renderer (item 34). Here the inverse tables were derived
      from scratch, generated into a fresh `data.cpp` block, and only
      then found to be duplicates, because the search was for a *concept*
      rather than a name. `grep -n "oNorm+1" data.cpp` lists every object
      keyed table in the program on one screen. When about to add data,
      look at what is already indexed the same way.
    - **The generated version was not wasted.** It agreed with the
      committed tables on all twelve rulers of both schemes and on three
      of the four "veiling" entries, which is a real cross-check of data
      nothing else here verifies -- and it disagreed on the fourth, which
      is now a question for the maintainer rather than an assumption:
      `rgObjEso2[oVul] = sVir` says Vulcan is veiled in Virgo, and
      `rgSignEso2[sVir]` is -1 and says nothing is. **Astrolog's own two
      tables contradict each other**, so the influence calculation credits
      Vulcan with Virgo while the interpretation text does not mention it.
      The object keyed entry is the one consistent with the source: Virgo's
      esoteric ruler is the Moon, and Bailey's recurring teaching, as
      transcribed in the astromcp repo's `esoteric.py`, is that "the moon
      is spoken of in the ancient teaching as veiling either Vulcan or
      Uranus". Not changed here, because it moves both a number and an
      interpretation, and because that repo carries the general teaching
      rather than a per sign table that would settle it outright.
    - **Cross-checked against an authoritative transcription.**
      `/shares/astromcp`'s `esoteric.py` carries the same three schemes
      read from Bailey's Tabulation VI and corroborated against
      Tabulations IV/V/VII and Oken's Tabulation 4. Astrolog's esoteric
      and hierarchical rulers match it **12/12 each**, and Astrolog keeps
      Vulcan and Vulkanus as separate objects, which is the confusion that
      repo carries a standing warning about. The data was never the
      problem; only the code reading it was.

39. **The Windows-versus-Qt audit: one real astrological gap, and it was
    a silent data loss.** The question asked was whether this port fails
    to implement anything Windows does that is not window specific. The
    way to answer it is not to read menus -- the suite already asserts
    258/258 of those -- but to look at shared code that branches on `WIN`
    with no `QT` branch, because that is where a feature can simply not
    exist here. `grep -nE "^#(if|ifdef).*\bWIN\b" *.cpp *.h` on
    everything except the two backends finds about 105 sites; discarding
    those with a `QT` branch within a dozen lines leaves roughly 40 to
    read.
    - **charts2.cpp had a matched pair, and this build had neither half.**
      `CastRelation()` cleared `us.nRel` after casting under `#ifndef WIN`,
      and restored `ciCore` from `ciSave` under `#ifdef WIN`. Both make
      sense: a console build casts once and exits, a GUI recasts the same
      chart over and over. This port is a GUI taking the console path.
    - **What that did to a user.** Time Space Midpoint is a composite
      chart, and `SetRelQt()` -- a faithful port of Windows' `SetRel()` --
      stashes the loaded chart in `ciSave` on entering that mode and puts
      it back on leaving. The restore is gated on `us.nRel` still reading
      `rcMidpoint`, which `CastRelation()` had just zeroed. So viewing a
      composite chart **replaced the loaded chart permanently**: enter the
      mode on a 2026 chart against a 2016 twin and it becomes 2021, leave
      the mode and it stays 2021. The chart the user opened is gone, and
      nothing says so.
    - **Fixing only the obvious half would have made it worse.** With
      `us.nRel` kept but the `ciSave` restore still Windows-only, every
      recast takes the midpoint *of the previous midpoint*: measured at
      2021, 2019, 2017, 2016, converging on the twin. A window resize
      would move the chart. Both guards are load-bearing and each was
      verified by disabling it alone.
    - `TestRelationshipModeQt()` covers all three properties -- the mode
      survives its cast, the chart does not drift across redraws, and
      leaving the mode restores what was loaded. Each assertion was made
      to fail on purpose, and the drift one needed the *persistence* fix
      left in to bite at all, since with the mode cleared there is no
      recast to drift.
    - **Everything else found was cosmetic or console flow**, and is
      listed under "Known divergences" rather than fixed silently. The
      only one with any user-visible edge is the text font family:
      charts1.cpp and general.cpp turn off IBM line drawing characters and
      change the degree glyph when `gs.nFontTxt > 0`, under `#ifdef WIN`.
      This port does implement font selection, so a text grid shown in a
      non-default font keeps line characters Windows would have dropped.
      Not changed, because whether it actually looks wrong is a question
      for a human at a screen, not for a code reading.
    - **AstroExpressions are the other asymmetry, and it is real but
      narrow.** express.cpp defines twelve functions under `#ifdef WIN`
      (`cfunW 12`): `Dlg`, `Mouse`, and ten readbacks of `-W` switch
      settings. Ten of those settings *do* exist in this build, so a
      script that reads `_WN` works on Windows and fails here as an
      unknown function. There is also `funWin` and `funX11` but no `funQt`,
      so an expression can identify every backend except this one.

40. **The pre-commit command was running the suite without the config.**
    Chasing why two builds of the same suite reported different assertion
    totals -- 2785 against 2847 -- turned up something worse than the
    discrepancy. `run-qt-tests.sh` passes `"$@"` through, so the bare
    `./run-qt-tests.sh` that CLAUDE.md gives as the check to run before
    every commit ran **without `-i nrvate.as`**, in the same file whose
    hard rules say always to pass it.
    - The cost was invisible by design. `TestObjSelTableQt()` skips any
      body whose name comes back `???`, on the reasoning that a missing
      ephemeris is not a wrong name -- and without the config
      `SwissEnsurePath()` never sees `/swe`, so **20 of 39 bodies resolved
      to nothing and 20 assertions skipped rather than failed**. A green
      run said 2781 and meant "half the esoteric bodies were not checked".
    - The runner now defaults to `-i nrvate.as` when given no arguments,
      and any argument still overrides it. 39 of 39 bodies resolve.
    - **A suite that only prints a grand total cannot answer "where?".**
      Two totals differing by 20 gave nothing to go on until per group
      counts were added, which named the group on the first run. Under
      `ASTROLOG_QT_TEST_VERBOSE` each group now reports its own count.
    - **The dialog counter in the menu test was measuring nothing.** It
      reported 143 dialogs in one build and 125 in another, and both were
      wrong: a queued close armed by one item fires a fixed delay later,
      lands inside a *different* item, and was recorded against that one.
      Text mode items that open no dialog at all -- Arabic Parts, the List
      tables, macros -- were being counted as opening one. Most dialogs
      here open asynchronously and appear after the trigger returns, so
      per item attribution is not available without restructuring, and the
      total is not stable run to run either (112-115, 126 under a
      sanitizer). The count is gone rather than dressed up; what the group
      actually proves -- every item fires, nothing hangs, the chart still
      draws -- is asserted, not counted. A number nobody can defend is
      worse than no number, because it gets quoted.
    - Fixing the counter did surface one real thing: the Arabic Parts menu
      item raises an **"Astrolog Warning"** dialog, which is now visible in
      verbose output rather than lost among 143 phantoms.

41. **Second Windows-versus-Qt pass, by a different question.** The first
    pass asked which shared code branches on `WIN` with no `QT` branch.
    Repeating that finds the same things, so this one asked instead: which
    *settings* do the Windows dialogs touch that the Qt dialogs never do?
    `grep -o "us\.[a-zA-Z_]*" wdialog.cpp | sort -u` against the same of
    qtdialog.cpp, minus anything the driver handles, leaves five.
    - **The ephemeris list offered what the user had switched off.**
      Windows builds that dropdown in a fixed order and omits entries the
      restrictions forbid: no JPL Web under `-0n`, no Placalc or Matrix
      under `-0p` *(the switch is `-0b`, and since 2026-09-04 Placalc is
      not in the list on either build)*. The Qt build ran the `cm*` constants in numeric order
      and added all seven unconditionally -- so with `nrvate.as`, which
      sets **both** restrictions, the list offered "JPL Horizons Web
      Query" to a user who had disabled web queries. It also listed JPL
      Web last where Windows lists it fourth. Both fixed; the selection is
      read back by name rather than index, so a shorter list needed
      nothing else.
    - **File restrictions were not honoured before the file picker.**
      `us.fNoRead`/`us.fNoWrite` appear nowhere in the Qt backend, while
      Windows tests them first and says "File input is disabled." The
      shared write path in io.cpp does honour `fNoWrite`, so nothing was
      actually written -- but only after the user picked a filename and
      was told nothing at all, which reads as a silent failure. Thirteen
      file dialogs now refuse up front, with Windows' wording.
    - **Writing the test for it exposed two leaks in the suite itself,
      and they were the reason it appeared not to work.** Every dialog
      check armed `QTimer::singleShot` closers that cannot be cancelled,
      so `TestDialogsQt()` left 25 pending and the menu loop left hundreds
      more -- and those went on to close the first modal window a *later*
      test opened. The new test saw no dialog at all and reported an empty
      list, which is worse than a failure: an empty string satisfies every
      "does not contain" assertion, so two of its four checks passed
      vacuously. Both sites now use timers scoped to the work that needs
      them -- stoppable ones in `StrOpenDialogQt()`, a single repeating
      closer for the menu loop -- and stop them before returning.
    - Diagnosing that took bisecting the test's position in the run: it
      passed first, failed after the dialog group, and the failure count
      changed depending on where it sat. **A test whose result depends on
      what ran before it is reporting on the suite, not the program.**
    - The lesson for writing these: assert that the thing being examined
      was found *before* asserting anything about its contents. The "found
      at all" check is what turned an empty capture into a visible failure
      rather than a green run.

42. **Third pass: the chart list ignored its AstroExpression filter.**
    The first two passes asked which shared code branches on `WIN`, and
    which settings the Windows dialogs touch that the Qt ones do not. This
    one asked which *shared functions* wdialog.cpp calls that qtdialog.cpp
    never does. Most of the 126 differences are Win32 helpers, and one
    cluster was not: `NParseExpression`, `ExpSetN`, and `us.szExpListF`,
    which had also turned up unexplained in the pass 2 list.
    - `DlgList` narrows the chart list three ways: by name substring, by
      location substring, and by AstroExpression. `RcFillChartListQt()`
      had the first two, faithfully, and silently lacked the third -- so
      an expression that narrowed the list on Windows did nothing here.
      Ported as written, including casting each candidate chart so the
      expression can see its positions and putting the real one back
      afterwards.
    - Verified both directions before writing a test, which mattered: an
      expression of `"0"` leaves "(No charts in list)" and one of `"1"`
      keeps all three, so the filter is being evaluated rather than always
      failing shut. `TestChartListFilterQt()` asserts both, and removing
      the ported block again fails the second.
    - **An angle that finds nothing is worth recording too.** The same
      pass compared settings *assigned* by wdriver.cpp against qtdriver.cpp
      and produced 42 apparent gaps, every one a false positive: the Qt
      build assigns those chart type flags through a table of pointers
      (`{gCalendar, &us.fCalendar}` and so on), which a search for
      `us.fCalendar =` cannot see. Check how a thing is written before
      concluding it is not.

43. **AstroExpression coverage, audited hook by hook.** Asked whether
    AstroExpressions are fully implemented here, the answer needed the
    list rather than an impression. There are **54 `szExp*` hooks**.
    Fifty-one fire from shared code and so behave identically in both
    builds. The other three each needed checking:
    - **`szExpListF`** (chart list filter) -- was Windows-only, ported in
      item 42.
    - **`szExpDisp3`** (notify after a redraw) -- Windows fires it at the
      end of its redraw; xscreen.cpp fires it too but from inside
      `#if !defined(WIN) && !defined(QT)`, so this build reached neither.
      Now fired at the end of `RedrawQt()`. `TestExpressionHooksQt()`
      asserts it fires and that `-~0` still suppresses it.
    - **`szExpKey`** (adjust a key press) -- fires only from that same
      X11-only block, so **Windows does not fire it either**. Not a parity
      gap, and not something to "fix" without deciding it is wanted.
    - **`szExpMenu`** (adjust a menu command before it runs) -- **done
      2026-08-27**, see item 45. It did need the label-to-command map and
      the dispatch reroute this entry called a design change; that turned
      out to be about forty lines and one scripted substitution.
    - Separately, **twelve expression *functions*** were `#ifdef WIN`
      (`cfunW`), and a `funQt` was missing beside `funWin`/`funX11`.
      **Both done 2026-08-27**, see item 46.

44. **~~The menu accelerator column~~** -- **fixed 2026-08-27**, and it
    was the only divergence a user met on every menu. Qt draws that column
    from the `QKeySequence`, spelling every modifier out, while
    astrolog.rc writes the string Windows draws verbatim after a `\t` and
    capitalises a letter to mean Shift. So this port read `Shift+V`,
    `Alt+Shift+V`, `Alt+L` where Windows reads `V`, `Alt+V`, `Alt+l`.
    - **A tab in a QAction's text is what Qt's menu painter checks first**,
      ahead of the shortcut, so carrying the resource's own string across
      replaces the rendering without touching what the key does. No
      override of Qt's shortcut handling was needed after all, which is
      what the old entry assumed would be required.
    - `tools/rc_accel.py` generates `qtrcaccel.h` from the menu bar block
      of astrolog.rc -- 269 items, the 96 macros excluded because they are
      renamed at runtime by `-WM` and their column is a plain function key
      Qt already spells Windows' way. Regenerating and diffing is a
      pre-commit check now, beside the other three.
    - The label stays the item's identity. Everything here finds an action
      by label, so both lookups compare only up to the tab, and so does
      the suite -- missing that turned `&Clear Screen` into
      `&Clear Screen\tDel` and four chart-rendering assertions failed
      before the cause was obvious.
    - **The apply pass had to match loosely.** A few dozen items carry the
      mnemonic on a different letter here than in the resource, on
      purpose, and they still want Windows' text.
    - Verified by opening the Chart menu on a private display and reading
      the column off the screenshot: `V`, `Alt+V`, `A`, `Alt+l`, `J`,
      `Alt+L`. Menus are one of the few things worth driving a real window
      for, and this is one of them.
    - **`qtdriver.o` had no dependency on the generated header**, so the
      first regeneration looked inert and the suite reported a count from
      a stale object file. Exactly item 31's trap in a new place; all
      three makefiles now declare it.

45. **`szExpMenu`: giving the port a command id to hand over.** Windows
    routes every menu choice through one `WM_COMMAND` switch and applies
    the `-~WQ` expression to the id *before* the switch, so a script can
    veto a command or swap it for another. This port binds each action to
    its own handler by label and had no id at dispatch, which is why the
    hook was unimplemented and why item 43 called fixing it a design
    change rather than a port.
    - It is a design change, but a small one. `tools/rc_cmd.py` generates
      the label-to-id map from the menu bar block of astrolog.rc and
      resource.h (366 items, every one resolving to a number), and
      `ConnectMenuQt()` replaces the bare `QObject::connect(pa,
      &QAction::triggered, ...)` at all 114 call sites -- a scripted
      substitution, since every site had the same shape. It looks the id
      up from the action's *own label*, so no call site needed a command
      constant, and it records each handler against its id so a
      substituted command can be dispatched to the right place.
    - Verified all three ways Windows behaves: an expression returning 0
      vetoes (mode stayed `gWheel`), returning another id runs that
      command instead (`40057` on the Grid item gave `gHouse`), and with
      no expression the item runs as itself (`gGrid`).
    - Actions whose label is not in the resource -- the runtime-renamed
      macros, the website links -- get a plain connection and simply do
      not take part, which is the same set the accelerator table skips.

46. **The twelve Windows-only expression functions, and a `funQt`.**
    `express.cpp` guarded `Dlg`, `Mouse` and ten readbacks of `-W`
    settings with `#ifdef WIN`, so a script reading `_WN` worked on
    Windows and failed here as an unknown function -- and `funWin` and
    `funX11` existed with nothing to identify this build.
    - Six of the ten settings map straight onto accessors this port
      already had (`NAnimDelayQt`, `FNoUpdateQt`, `FNoPopupQt`,
      `FBmpWindowQt`, `NAntialiasQt`, `FHourglassQt`). **Autosave and the
      screen saver report off**, because neither exists in this build; a
      readback that invented a value would be worse than one that says no.
    - `Dlg` and `Mouse` needed real work rather than a readback:
      `KvDialogQt()` puts up a `QColorDialog` and returns the chosen
      colour the way Windows' `KvDialog()` does, and `MousePosQt()` maps
      the cursor into canvas coordinates as Windows maps it into client
      ones.
    - Declared in extern.h rather than qtdriver.h, because that header
      pulls in Qt itself and express.cpp has no business including it.
    - The test reads settings back *after changing them* rather than
      asserting a constant: `_WN` follows `SetAnimDelayQt()` from 137 to
      42, `_Wt` follows `SetNoPopupQt()` both ways. An accessor wired to
      the wrong variable would pass a fixed-value check.
    - `cfunA` goes 484 to 485 for the new `QT` function, which is a shared
      count every build sees.

47. **Fourth parity pass: are controls wired to the *same* setting?**
    `tools/rc_audit.py` finds controls nothing wires up. It cannot see the
    quieter fault -- a control wired to the *wrong* variable -- which is
    what Windows' Graphics Settings does with Atlas City Coloring
    (`gs.fLabelAsp`, the aspect glyph setting), found by reading rather
    than by any tool. So: extract control-to-field from both backends and
    diff.
    - **65 controls checked, 0 mismatched.** The dialog wiring is right
      everywhere the two builds both bind one. `tools/rc_field_audit.py`
      keeps it that way and is a pre-commit check now; reversing one
      binding by hand makes it fail, which is how it was verified.
    - **The first version of it reported four mismatches, and all four
      were the script.** Both backends name controls the same way but
      reach them differently, and the index forms are the trap: a table
      row `{"dxSe_sr", 0, &us.fEquator2}` is control `dxSe_sr0` and the
      `-sr0` switch, `{"dxSe_sr", -1, ...}` is the bare name, and
      `PwRcFindIdxQt(rgbuilt, "dxMo_", 80)` is `dxMo_80`. Read as separate
      things they produce four confident false positives -- three of them
      pointing at the *adjacent* table row, which reads exactly like an
      off-by-one bug in the port. Every one was checked against the source
      before being believed, which is the only reason this entry says zero
      rather than four.
    - The five controls left unmatched are radio groups (`dr01`-`dr09`),
      which both builds handle by a different mechanism.

48. **Object Selections looked completely broken, and one line explained
    all of it.** Reported as: choosing an object does not set it, and
    Lookup Names does nothing with a number. Both builds, and both true
    from where the user sat.
    - **The slot was being set.** Driving the dialog from `ProbeQt()` and
      measuring rather than clicking: pick Chiron and `rgObjSwiss` goes
      7066 to 2060; type `52872` and it goes to 52872, with `planet[]`
      moving 352.0017 to 39.3855. The calculation had been right the whole
      time.
    - **The name never followed.** `szObjDisp[]` still read "Nessus", so
      every label in the chart named the old body at the new body's
      position. Nothing on screen changed except the numbers, which is
      indistinguishable from "it does not work" -- and worse than not
      working, because the chart was quietly mislabelled.
    - Now an untouched name follows the definition, and a name the user
      typed is kept. Telling them apart needs what the field held when the
      dialog opened, which both builds now remember.
    - **Lookup Names skipped any row that already had a name**, copied
      from `DlgCustom` where the name column is the user's own label. Here
      the button exists to turn a definition into a name, so it now
      resolves every row: type `52872`, press it, get "Okyrhoe".
    - Fixed in `wdialog.cpp` too, where the same two faults sat.
      `TestObjSelDialogQt()` drives the real dialog for all three cases and
      each assertion fails with its fault put back.
    - **Put through its paces afterwards rather than declared fixed**,
      since the first fix came from one reported symptom on one row. Six
      cases now drive the real dialog: picking from the list, a raw
      number plus Lookup Names, a hand-typed name that must survive, a row
      other than the first, a midpoint, Cancel, and an unparseable entry.
      - **Row 5 was the one worth checking.** An off-by-one in the row
        mapping would set the wrong slot, and every test above it used
        row 0, where an off-by-one is invisible. It is correct: row 5
        changes, its neighbours do not, and the Show box drives
        `ignore[]`.
      - **A midpoint had the same fault as the body selection**, found by
        this sweep rather than reported: typing "Sun/Moo" stored the force
        correctly and left the slot named "Hades", so it sat at the
        midpoint under the name of the body it used to be. Fixed the same
        way in both builds.
      - Cancel discards, and an unparseable definition applies nothing.
        Only the behaviour is asserted for the latter, not that a warning
        widget appeared -- see item 49, which is where the reason for that
        turned out not to be the reason first written down here.
    - **The lesson is about where the bug was looked for.** The feature
      was verified when built by checking that the settings it wrote were
      correct, and they were. Nobody checked what the dialog *showed
      afterwards*. A test that reads back the same variable the code just
      wrote proves the write, not the feature.

49. **"It sounds like the harness is broken" -- half right, and the half
    that was right mattered.** A test had been left asserting only
    behaviour, with a note saying a queued check "does not reliably run
    from inside the suite". That is the kind of claim worth testing rather
    than writing down.
    - **Queued timers were fine.** `TestTimerSanityQt()` arms a shot
      before a modal, and another inside that one during a second modal
      opened from it, and both fire. It stays in the suite, because every
      dialog test depends on that and nothing else checks it.
    - **What was actually broken was ordering**, and the proof was
      accidental: adding that two-assertion diagnostic *before* the Object
      Selections group made three of its assertions fail. The diagnostic's
      own `QTimer::singleShot` closers were still pending when the next
      dialog opened, and shut it.
    - Item 41 fixed exactly this in `StrOpenDialogQt()` and the menu loop,
      and then three test helpers written afterwards reintroduced it. The
      fix is now one place: `DriveModalQt()` waits for a dialog, runs a
      lambda against it, and stops both its timers before returning, so
      nothing it arms can reach a later test. **The suite has no
      uncancellable timer left in it.**
    - **Order-independence is now checked rather than assumed**: moving
      the four dialog groups to the front of the run gives the same 2847
      assertions and no failures. A suite that passes only in one order is
      reporting on itself.
    - The lesson is narrow and worth keeping: a note explaining why an
      assertion was weakened is a claim about the system, and this one was
      wrong. The user reading it as "the harness is broken" was a fairer
      reading than what it actually said.

50. **The dialogs ignored the desktop's dark mode, and Qt5 gives you
    nothing to fix it with.** Reported as "the dialogs are light on this
    machine, almost blinding", on Mint 22 / Cinnamon sitting on
    `Mint-L-Dark`. Two things had to be ruled out before anything was
    written, and both mattered.
    - **It is not `AstroStyleQt`.** `QApplication::setStyle()` is called
      at the top of `BeginQt()`, and Qt's docs are widely read as saying
      that resets the palette. Measured, in ten lines standing outside
      this program: the palette is byte-identical before and after the
      call. The custom style was innocent.
    - **It is not a missing package.** `qt5-gtk-platformtheme` was
      installed, and `QT_DEBUG_PLUGINS=1` shows `libqgtk3.so` being found
      and loaded. It loads and then supplies no palette at all — the app
      stays on Qt's default light `#efefef` while the desktop is dark.
      The **gtk2** plugin on the same machine reads the real theme
      (`#383838`). So whether a Qt5 app looks right on a GTK desktop comes
      down to whether `qt5-style-plugins` happens to be installed, which
      is not something to ask a user to know.
    - **Qt has the API, in Qt 6.5.** `QStyleHints::colorScheme()` is
      exactly the universal answer, and what it does internally is read
      the XDG desktop portal. That is out of reach here twice over: this
      builds against Qt 5.15, and the Qt6 packaged on the target LTS
      releases is 6.4, which is *below* 6.5. Requiring Qt6 would not have
      fixed the machine that reported it.
    - **So read the portal ourselves**, which is the same source of truth,
      then fall back per desktop: `org.freedesktop.appearance`
      `color-scheme` via the portal, then GNOME's `color-scheme` and the
      Cinnamon/GNOME/MATE theme name via `gsettings`, then XFCE's
      `xfconf-query`, then `kdeglobals`, then `gtk-3.0/settings.ini`, then
      `GTK_THEME`. The last three need no helper program, so detection
      still works on a machine with no glib tools at all. A
      `#if QT_VERSION >= 6.5` branch defers to Qt itself and compiles to
      nothing on Qt5. `ASTROLOG_QT_THEME=dark|light` overrides everything.
    - **Only synthesise a palette when nothing else has.** If a platform
      theme already produced a dark one it knows the real desktop colours,
      which beat anything invented here, so KDE and the gtk2 plugin are
      left alone. When we do paint, the style is pinned to Fusion, because
      it is the one bundled style that draws entirely from the palette —
      the GTK styles paint their own colours and would ignore all of it.
    - **`QSettings` cannot read `kdeglobals`, and that is not a typo.**
      The section is `[Colors:Window]`, and QSettings will not return a
      key out of a section whose name contains a colon: `allKeys()` lists
      `"Colors:Window/BackgroundNormal"` and handing that exact string
      back to `value()` yields an empty variant. `beginGroup()` and a
      percent-encoded key fail identically. Written with QSettings this
      compiles, runs, and silently reports every KDE desktop as light.
      Both file routes are hand-parsed now.
    - **The suite then caught a second QSettings trap**, which is the
      better argument for having written the test: it caches parsed files
      by timestamp and size, so rewriting `...prefer-dark-theme=1` to `=0`
      inside the same second reads back stale. Only reachable under test
      today, but it would be a live bug the moment anything re-reads.
    - Verified twelve ways, each route with the routes above it removed
      (`PATH=/nonexistent`, a scratch `HOME`): portal, gsettings, both
      file routes, both overrides, and the "nothing said" case. 26 new
      assertions; reintroducing the QSettings read fails two of them.

51. **Transit mode was a one-way door, and one shared `case` was why.**
    Reported from memory of the Windows build: Alt+Shift+N for a transit
    chart, then `c` to come back to a single chart -- and here `c` never
    came back.
    - **Windows runs two menu commands through one toggle.**
      `wdriver.cpp:1571` is `case cmdRelNo: case cmdRelComparison:
      SetRel(us.nRel ? rcNone : rcDual);`. Either item turns off a
      relationship chart of *any* kind, and turns comparison on when there
      isn't one. That is why astrolog.rc gives both items the same
      accelerator text `c` (lines 309-310) while the ACCELERATORS table
      binds `c` to `cmdRelComparison` alone.
    - **The port wired each item to its own fixed mode**, which reads
      correctly and is not. From `rcTransit`, `c` set `rcDual`; pressing it
      again set `rcDual` again. There is no other key for `rcNone`, so a
      user who pressed Alt+Shift+N could not get back to a single chart at
      all without the menu.
    - **Confirmed against the real Windows build under Wine**, since the
      claim was about remembered behaviour. Four screenshots through
      `tools/windrive.sh`: initial, Alt+Shift+N, `c`, `c`. The third is
      **pixel-identical to the first** (same MD5) and the fourth differs
      from both -- single chart, transit, single chart, comparison. The
      settings file records no `nRel`, so the chart itself is the only
      observable, and a single wheel against a bi-wheel is unambiguous.
    - **Asked whether this was a whole class of mis-wired toggles**, and
      it is not, but the checking is the point. Two sweeps: every
      `case cmd*` body in wdriver.cpp that branches on current state (22
      of 188 groups) read against its Qt counterpart -- Heliocentric,
      Solar Chart, Monochrome, Modify Chart, the six Include-category
      restrictions and the animation rate/factor sign handling are all
      faithful; and every `MENUITEM` accelerator in astrolog.rc grouped by
      key, looking for one key shown on two distinct commands, which is
      the signature of a shared toggle. **`c` is the only one in the whole
      resource.** A single bug, but now known to be single.
    - **A second, quieter gap in the same function.** `SetRelQt()` matched
      `rc` exactly to find the menu item to bullet, while Windows'
      `CmdFromRc()` (wdriver.cpp:251) bullets Comparison for *every*
      multi-wheel mode. `qtdialog.cpp:2126` reaches `rcTriWheel` through
      `rcHexaWheel` from the Charts #3 Through #6 dialog, and for those
      the loop found nothing and left the bullet wherever it was.
    - 13 new assertions. Each fix was reverted alone and fails exactly
      four of them, so neither is riding on the other.

52. **"Minors doesn't work properly with the toggles" was one line in a
    lookup helper, and it had mis-wired three dialogs.** Reported against
    the Object Restrictions dialog.
    - **What rc2qt.py does, and why it matters here.** It splits a trailing
      run of digits off a resource symbol into a separate index, so
      astrolog.rc's `dbRe_R0`, `dbRe_R1` and `dbRe_R` -- Restrict All,
      Unrestrict All, Toggle Minors -- all reach `qtrcdlg.h` as szId
      `"dbRe_R"` with nIdx 0, 1 and -1. A lookup by bare name means the
      one whose symbol carried no digits.
    - **`PwRcFindQt()` matched szId alone**, ignoring nIdx, so a bare
      lookup returned whichever the generated table listed first. For
      `dbRe_R` that is the nIdx=0 entry: **Toggle Minors was wired to
      nothing, and Restrict All got the minors toggle connected to it as a
      second slot.** Measured through the real dialog: Toggle Minors moved
      0 objects, and after Restrict All the minors read 0 restricted / 11
      not, because the button restricted everything and then toggled the
      minors straight back off. Cusps, Uranians and Dwarfs were fine --
      their symbols end in letters, so nothing collides.
    - **Asked whether it was a class, and this time it was.** Cross-
      referencing every bare lookup in qtdialog.cpp against qtrcdlg.h
      found seven symbols where a bare name sits beside indexed controls.
      Four happened to list the -1 entry first and were right by accident.
      **Three were wrong**: `dbRe_R` (Toggle Minors), `dbAs_RA` ("Toggle
      &Majors" in Aspect Settings, same shape, also dead), and `dxSe_sr`
      -- two checkboxes, where `us.fEquator` bound to the **"&Equatorial
      Latitudes"** box and "E&quatorial Longitudes" drove nothing at all.
    - **Fixed at the root**: a bare lookup now matches nIdx -1 too. Checked
      first that this breaks nothing -- all 146 bare lookups have a -1
      entry, so a strict match still resolves every one, corrects the
      three and leaves the four accidental passes alone.
    - **`rc_field_audit.py` could not have caught this, and uses `dxSe_sr`
      as its own worked example.** It compares the *tables* against
      wdialog.cpp, and the table was right: `{"dxSe_sr", -1, &us.fEquator}`
      is exactly what Windows does. The fault was one layer below, in what
      the lookup resolved that row to. Same shape as item 31: a check that
      reads source as text cannot see what got bound. `rc_lookup_audit.py`
      covers that layer now -- it fails if a bare lookup can find no
      control at all, and lists the 13 symbols where a bare name sits
      beside indexed ones. Confirmed non-vacuous by pointing a bare lookup
      at an indexed-only symbol and watching it exit 1.
    - 9 new assertions driving the three real dialogs. Reverting the one
      line fails four of them.

53. **Following item 52 up, and finding the audit was the thing that
    needed fixing.** Asked to fix the four symbols that item 52 had left
    "right by accident", and to take whatever else fell out.
    - **The four needed no fix, and saying so was the first job.** Once a
      bare lookup matches nIdx, `deCh_L`, `dxDi_Yu`, `dxGr_XQ` and
      `dxSe_Yn` resolve by construction, not by table order, and a
      reordered resource can no longer change the answer. The remark that
      closed item 52 -- that they were "one resource reordering away from
      mattering" -- was already false when written.
    - **What did need fixing was the new audit's scope.** It asked whether
      a bare-looked-up symbol had an nIdx -1 entry *anywhere in
      qtrcdlg.h*. That file holds all 24 dialogs concatenated and the
      symbols recur across them -- `dx01` and `deo01` belong to several --
      so the check passed on nearly anything. Rewritten to resolve each
      lookup against the controls of the dialog whose array the calling
      function actually builds: 208 lookups rather than 144, and it fails
      on a lookup matching zero controls *or more than one*. Confirmed non
      vacuous by injecting both a bad index and a bare lookup for an
      indexed-only symbol, and watching it name the function and exit 1.
    - **The scare was cross-dialog too.** A first pass counted 296
      duplicate (szId, nIdx) pairs and 283 of them looked up, which reads
      like a disaster. It is an artefact of the same mistake: within a
      single dialog there are **zero** duplicate pairs, so both lookups
      are unambiguous. The per-dialog list of symbols where a bare name
      sits beside an indexed one is seven, not the thirteen the table-wide
      pass reported.
    - **The four are now covered, and what that coverage is worth is
      worth being exact about.** Reverting the lookup fix does *not* fail
      them -- their tables happen to list the bare entry first, which is
      what made them accidental passes to begin with. Swapping two wiring
      rows does fail four of them. So they are field-wiring assertions,
      pinning which box drives which setting in four dialogs nothing else
      opened, and not a second regression test for item 52's bug. Calling
      them one would misrepresent what they check.

54. **Animation started itself, and the cause was a number in a struct
    initialiser.** Reported as: pressing a jump-rate key like `#` (Hours)
    starts the animation on its own, which Windows does not do.
    - **`gs.nAnim`'s sign is the on/off switch and its magnitude the
      rate.** So the rate items multiply by the sign to preserve it:
      `gs.nAnim = (gs.nAnim < 0 ? -1 : 1) * rate` (wdriver.cpp:2302), and
      the port copies that exactly. It only works if the value starts
      negative -- and `xdata.cpp` initialised it `-10` under `WIN` and `0`
      everywhere else. This port is neither, so it started at 0, every
      `(0 < 0 ? -1 : 1)` came out `+1`, and the first rate picked turned
      animation on. `neg(0)` is also 0, so `N` (Do Animation) did nothing
      from a standing start either. One `#ifdef WIN` with no `QT` branch,
      exactly the class item 39 swept for, in the one shape that sweep did
      not look at: a plain value in an initialiser rather than a code
      branch.
    - **Two Wine runs were worthless before one was worth anything.** The
      first pressed `#` and watched the chart: no movement, which looked
      like proof. It was not -- ASCII accelerators (`#`, `!`, and the rest
      of that row) never reach the Windows build through xdotool at all,
      as `numbersign` and `shift+3` both showed, while `shift+n` landed
      fine. Checking the Jump Rate bullet before and after found it
      **byte-identical**: the key had simply not arrived, and the test had
      measured nothing. Driving `cmdAnimateNo3` through the menu instead
      moved the bullet *and* left the chart still for eight seconds, which
      is the actual evidence. **Confirm the input landed before believing
      a before/after comparison** -- the same lesson as item 33, in a new
      place.
    - **The arithmetic is what caught the lie.** With `nAnim` at 0, `N`
      does `neg(0)` and cannot start anything, yet the first Wine run had
      shown it starting. Two observations that cannot both be true meant a
      premise was wrong, and the premise was the assumed default. That is
      what sent the search to the initialiser.
    - **Then two follow-up reports, and neither was a bug.** With the fix
      in, `p` appeared to do nothing and `r` started the animation. Both
      are Windows' own behaviour, measured from a standing start on Wine:
      Pause toggles `gi.fPause`, which is invisible while nothing is
      running, and Reverse Direction turns animation on when it was off
      (`if (gs.nAnim < 0) neg(gs.nAnim)`, wdriver.cpp:2323). The master
      on/off is **Shift+N**, not `p`. Left alone; parity is the spec, and
      a divergence here is the user's call rather than a fix.
    - 16 new assertions walking the whole sequence, including one on the
      startup value captured before any group can move it. Reverting the
      initialiser fails it.

55. **Four animation complaints, one bad encoding, and the first refactor
    that stopped being a port.** Item 54 fixed the startup default and the
    user came back with: `p` still does nothing, `r` starts the animation,
    and "how am I supposed to start/stop animation?" -- then, fairly,
    "there was no change in behavior from your last change", which was
    true: that commit was tests and documentation only.
    - **The answer to the question was Shift+N**, and having to answer it
      at all was the bug. `gs.nAnim` holds the rate in its magnitude and
      the running state in its sign; `gi.fPause` is a *second*,
      independent stop. So there were two ways to be stopped, two menu
      items that each moved only one of them, a rate control that started
      the chart as a side effect of arithmetic, and a direction control
      that started it on purpose.
    - **Six call sites open-coded the encoding** -- `(gs.nAnim < 0 ? -1 :
      1) * x` and `neg(gs.nAnim)` -- and getting the sign wrong in any one
      of them is invisible until something moves that shouldn't. Three of
      this port's animation bugs were exactly that. The encoding cannot be
      replaced (the `-Xn` switch and saved settings both read it), but it
      does not have to be repeated: it is now stated once behind
      `FAnimRunningQt()`, `SetAnimRunningQt()`, `SetAnimRateQt()` and
      `NAnimRateQt()`, and no other line in qtdriver.cpp reasons about a
      sign.
    - **The user's own framing settled the design**: "why do we need a
      toggle? its not a rocket we dont have to fucking arm it." One state,
      one control. `p` starts and stops. Rate selection picks a rate.
      Reverse reverses. Do Animation is the same switch under the Windows
      name the menu audit requires.
    - **This is the first deliberate behavioural divergence in the port
      that is not a limitation** -- everything under "Known divergences"
      before it was something Windows does that this build cannot or
      should not. Recorded there in full, on the user's explicit call that
      parity is not worth this.
    - 10 of the group's assertions fail if the old two-flag design comes
      back, which is a stronger regression net than the count suggests:
      they cover the states, not the keystrokes.

56. **Dialog mnemonics needed Alt here and not on Windows.** Reported
    against the restriction dialogs: "S=Sun, y=Mercury" used to work by
    themselves, and this port wanted Alt held.
    - A Win32 dialog acts on a mnemonic letter pressed alone; Qt only
      binds `Alt`+letter. Both builds take the mnemonics from the same `&`
      in astrolog.rc -- `rc_mnemonic_audit.py` already checks all 850 of
      them -- so nothing was missing, only the routing. On a grid of 52
      checkboxes that is the difference between the dialog being usable
      from the keyboard and not.
    - `MnemonicKeysQt` is an event filter on the dialog itself, so it sees
      the key only after the focused widget has declined it. A control
      that takes typing therefore keeps its letters: a `QLineEdit`,
      spin box, text edit or editable combo is checked for first, or
      typing a chart name into Set Chart Info would tick boxes across the
      dialog. Duplicated mnemonics cycle rather than always firing the
      first, which is what Windows does.
    - **It went in the wrong place first.** `PrepareDialogQt()` looked
      like the shared hook -- 21 dialogs call it -- but the restriction
      dialogs are not among them, and they were the ones reported. Moved
      to `RcBuildDialogQt()`, which every dialog built from the resource
      goes through. The probe said "NO EFFECT" eight times before the
      move, which is the only reason it was caught rather than shipped.
    - **The other half of the report took asking to pin down**, and was
      real. Tab order is exactly the resource order and is fine; the fault
      was the *arrow* keys. Qt moves focus on an arrow by walking the tab
      chain, Object Restrictions lists OK and Cancel before all 52
      checkboxes, and focus starts on OK -- so Up wrapped to the end of
      the chain and landed on "Recall" in the opposite corner, with Cancel
      sitting directly above. The first measurement missed it by starting
      from a checkbox in the middle of a column, where walking the chain
      and following the layout happen to agree. **Starting a measurement
      from the case the user actually described would have found it
      immediately.**
    - Arrows now pick the nearest focusable control in the direction
      pressed, scored as distance ahead plus four times the sideways
      drift. Down and Up walk a column, Left and Right cross between
      them, and Up from OK reaches Cancel. Controls that need the arrows
      themselves -- combos, lists, text fields -- keep them.
    - 33 new assertions: nine fail without the mnemonic filter, eleven
      without the arrow navigation.

57. **Lookup Names left half the row behind, and the test kept measuring
    the leftovers.** Reported: the button fills the Name box but the body
    field still reads a bare catalogue number.
    - The fix itself is small -- write `10199 Chariklo` into the body
      field too -- but the parse had to accept it first. A trailing run of
      letters after a space was always taken for point/flag letters, so
      `Chariklo` set the apsis marker off its own `a`. Measured as
      `pnt=4` by reverting the guard afterwards, not assumed.
      `FObjSelFlagRun()` requires every letter in the run to be a suffix
      letter, so `10199 nH` still reads its flags and `10199 Chariklo nH`
      reads both.
    - **The interesting part was the test, which failed three times for
      three different reasons, none of them the change.** It renders the
      wheel twice with different names and asks whether the picture moved.
      First `gs.fLabel` was off, so `DrawObject()` returned before drawing
      and every hash matched. Then `us.nRel` was `rcProgress`, where the
      wheel draws two charts and the forced slot is not the one labelled.
      Fixing those one at a time was the mistake: **the third attempt
      dumped 27 globals in a solo run and in a full run and diffed them**,
      which showed the real scale of it -- heliocentric, sidereal,
      equatorial, 3D houses, an Indian wheel, house system 22, monochrome
      and double scale, all inherited.
    - **`TestAllMenuActionsQt()` is why.** It fires all 338 menu items to
      prove none of them crashes, which is worth doing and leaves the
      program wherever that lands. Nothing after it can assume a setting.
      The test now copies `us` and `gs`, sets the baseline it needs on
      top, and puts both back at the end.
    - **The lesson is about method, not about the flags.** Guessing one
      variable per rebuild took three rounds and would have taken more;
      diffing the whole state against a known-good run took one and
      answered it completely. When a test passes alone and fails in the
      suite, dump state and diff rather than reasoning about which single
      thing it might be.
    - 13 new assertions. Each of the three changes was reverted alone:
      the glyph fix fails one, the parse guard two, the body-field write
      one.

58. **The definition parse existed four times, and only one copy had the
    guard.** The string cleanup's first real cut, after `FObjDefParse()`
    was split out of `FObjSelParse()`: `ParseCustomDefQt()` in
    qtdialog.cpp was a full copy, and Windows' `DlgCustom` open-coded it
    **twice more** -- once in its Lookup Names handler, once in its OK
    apply. All three retired against the one shared function.
    - **The drift was live in both builds.** Only the shared copy had the
      `FObjSelFlagRun()` guard from item 57, so a definition carrying a
      name beside its number -- `10199 Chariklo`, the very pair Lookup
      Names writes into Object Selections -- read the name's `a` as the
      apsis marker in the Custom Objects dialog and stored `nPnt=4`.
      Confirmed by reverting the Qt wiring alone: the new test then fails
      with exactly `nPnt 4`.
    - An empty definition field used to fall through the parse as "object
      zero"; it now reads as an invalid object, so the dialogs' own
      validation message fires instead of quietly storing Earth.
    - **The test-finding trap:** dlgCustom lays its 50 rows in two banks,
      so the edits sit in four x-columns (40/85/170/215). "Rightmost
      column, top row" picked row 25 of the wrong bank, and the store
      assertion caught the edit landing nowhere. Row zero's definition is
      the *second* column's top. The whole diagnose-fix-verify loop was
      four sub-second `ASTROLOG_QT_TESTS=custom-parse` runs.
    - Three things were left open in this family and **all three closed
      later** (verified 2026-08-31, or this would still read as pending
      work): the open-coded definition *formatter* became
      `SzObjDefFormat()` (item 59), the lookup's type-to-name switch
      became `SzObjSelName()` with the JPL Horizons web case folded in,
      and the glyph rule moved into `ObjDefSet()`, which the Custom
      Objects dialogs now store through — so a redefined slot drops the
      old body's glyph there too.

59. **The formatter followed the parser into one function, and ASan then
    caught the suite's real intermittent crasher.** `SzObjDefFormat()` is
    the inverse of `FObjDefParse()` and existed three times -- inside
    `SzObjSelDef()`, and open coded in both Custom Objects dialogs'
    field pre-fills. One copy now, plus `ObjDefGet()` -- the read half of
    the planned Stage 2 accessor, arriving because all three sites began
    by gathering the four arrays. Ten round-trip assertions pin
    format-then-parse as the identity across every definition type, with
    and without suffixes.
    - **The full run then segfaulted, and the crash point was a lie
      twice over.** The output named a wireframe save; stdout was block
      buffered into the log, so the crash ate every group header and the
      last visible line was noise. Under gdb it passed outright. One
      ASan run replaced all of that guessing with line numbers.
    - **Three heap bugs in the suite itself, none from this session's
      code.** `TestChartListFilterQt()` sprintf'd twenty bytes through
      `ciCore.nam` -- a *pointer* into the one-byte "" cloned from
      nrvate.as, not a buffer -- smashing the neighbouring allocation on
      every full run since it was written. The text-capture path wrote
      NULs through the same shared clones. And `TestObjSelDialogQt()`
      saved `szObjDisp[iobj]` as a pointer and planted it back after the
      dialog's apply had freed it, leaving the global aimed at freed
      memory for the rest of the run and freed a second time at exit --
      **the suite's long-standing intermittent exit crash**. The glyph
      test's identical bug, fixed earlier the same day, had been a second
      independent copy; fixing it "resolved" the symptom only until the
      heap re-shuffled.
    - The lesson consolidates item 37's: an intermittent crash whose
      backtrace moves between runs is heap corruption, and the move is
      one ASan run, not another timing experiment. And `CI.nam` is a
      pointer that usually aims at a shared clone -- never write through
      it; point it at your own buffer.
    - The suite is now clean under ASan end to end, which it has never
      been before.

60. **The name lookup joined the parse and the formatter, and Custom
    Objects stopped hoarding stale glyphs.** Two loose ends from items
    58-59, closed together.
    - `SzObjSelName()` now knows definition type 4 -- a JPL Horizons
      body, named by asking JPL over the network, the way Windows'
      DlgCustom always had privately. Before, type 4 fell into the
      object-index branch, so a Lookup Names on `j2` in Object Selections
      answered **"Moon"**. Both Custom Objects lookup switches collapsed
      into the one function, which also means every name a lookup shows
      is now remembered and accepted back (`ObjSelRemember()`), which the
      open-coded switches never did. The type 4 path stays deliberately
      untested: JPLWEB is compiled in, and a suite must not do
      synchronous network I/O.
    - Both Custom Objects dialogs now drop a redefined slot's glyph via
      `SetObjGlyphNoneCore()`, the rule `-Ye` and Object Selections
      already follow; they were the last path that could leave Vulcan's
      glyph on a point everything else calls by its new name. Proven on
      row 1 (row 0 is already redefined by nrvate.as, so its glyph is the
      sentinel before the test starts and proves nothing): without the
      fix the assertion catches the slot still holding Cupido's raw
      turtle string.
    - `DlgCustom` is down to two locals under SWISS from six; the
      duplicated parse, formatter, and name switch were their only users.

61. **force[]'s three-states-in-one-real encoding is stated once, and the
    proof of it exposed a makefile hole.** Stage 1 of the object plan:
    FForceNone/FForcePos/FForceMid, ForcePos/RForcePos, ForceMid and
    ObjForceMid1/2 in extern.h beside the array, value-based so they
    serve both `force[]` and the dialogs' local `rgforce[]` copies.
    Fourteen open-coded pack/unpack sites, five rDegMax bias sites and
    the tag tests across seven files now read in words; `fun_F` alone
    still hands the raw encoded value to AstroExpressions, on purpose.
    Edge assertions pin the format: the largest legal midpoint pair
    unpacks to itself, and 0 Aries is a forced position rather than "no
    force".
    - **The load-bearing check then passed against a deliberately broken
      helper, and that was the real find.** No Qt makefile listed
      extern.h (or astrolog.h, outside two generated-table rules) as a
      dependency of anything -- so editing only a header rebuilt nothing,
      and the check ran the stale binary. Same failure shape as item
      31's astrolog.res, in the header dimension. All four makefiles now
      make every object depend on astrolog.h and extern.h (resource.h
      too for Windows), and the rerun failed the three assertions it
      should: break the bias, lose the round trip and the 0-Aries edge.
    - Every earlier header edit in this branch happened alongside .cpp
      edits, which is the only reason none of them shipped stale.
    - Also relearned: grep full build logs for `: error`, not ` error` --
      atlas.cpp legitimately prints "Zone rule error:" inside warning
      context, six times.

62. **Stages 2 and 3: one way to set a definition, one way to set a
    name.** The write half of the slot accessor and the display-name
    convention, together because their call sites interleave.
    - `ObjDefSet()` replaces the five separate array-store sites (`-Ye`
      and both dialogs in both builds), carrying the glyph rule inside:
      identity is type, body and **point** -- a north node is not the
      planet -- while calculation flags are not. Two deliberate changes:
      `-Ye` re-asserting a slot's existing definition keeps its glyph
      (the old code dropped it unconditionally), and a point-only change
      through a dialog now drops it (the dialogs compared only
      type/body). `-Ye` also gathers its whole definition, trailing
      flags included, into one OBJDEF before a single store, instead of
      storing four arrays at three separate moments.
    - `FObjIsCOBOf()` replaces the five open-coded "is the Vulcan slot
      redefined as planet N's center of body" predicates -- four wheels
      in xcharts1.cpp with the moon number as a literal, and RObjDiam()
      with it computed -- which the plan (Stage 2) flagged as the
      most-duplicated predicate in the core.
    - `SetObjDisp()` and `FObjDispCustom()` own the display-name
      convention: customised means the pointer differs from the
      `szObjName[]` constant. Nine guarded-clone sites and thirteen
      identity tests (ten of them in intrpret.cpp, which the plan
      missed) now go through them. One real fix rides along: restoring
      a slot's stock name used to *clone* it, so the slot read as
      renamed forever after and earned a spurious `-YD` line in every
      saved settings file; the setter repoints at the constant instead,
      and an assertion pins the round trip.
    - Single-field reads like `rgTypSwiss[..] == 4` stay direct on
      purpose: pulling a whole OBJDEF to test one field is noise, not
      clarity. The multi-field gathers (FSwissPlanet, both dialogs'
      pre-fills, SzObjSelDef) all go through ObjDefGet now.

63. **Stage 4: the per-object settings are one struct, and the flat
    arrays' own initializer proved the point on the way out.** The first
    storage change of the plan, taken on the maintainer's explicit and
    repeated decision that upstream merges are worth spending. `OBJSET
    rgobjset[oNorm1+1]` holds max orb, orb addition, influence, transit
    influence and color -- one named row a slot, each row commented with
    its object -- replacing rObjOrb/rObjAdd/rObjInf/rTransitInf/kObjU.
    The five rulership bonus weights that rode past the end of rObjInf[]
    are `rgrBonusInf[]` now, with `funObjInf` still answering the old
    indexes so scripts keep working.
    - **The flat initializer was broken in exactly the way the structure
      exists to prevent.** rObjOrb[]'s 85-slot initializer had 84
      anonymous values: one entry missing at Lilith, so she wore
      Fortune's 360-degree orb, every later slot shifted onto its
      neighbor's value, and the fixed-star row read zero. Found because
      the generator counted; located by machine-diffing against
      upstream's own astrolog.as, where a single insertion realigns
      every mismatch. A row-per-slot initializer with the object's name
      on each row cannot fail this way, which is the whole argument the
      maintainer had been making.
    - The struct rows were generated from the flat lists and verified
      statically against them (and astrolog.as) before the flats were
      deleted, orb column corrected. Three switch parsers that selected
      a target array by pointer across two index domains (-YA, -Yj,
      -Yk) were split by hand; everything else was mechanical, with the
      compiler flushing what the regexes missed.
    - **What the net caught during the change:** io.cpp's bonus writers
      spelled the index "oNorm1 + 1" with spaces and dodged the bonus
      regex, becoming an out-of-bounds struct read that one ASan run
      named; and the console build's Makefile had neither header
      dependencies nor a post-conversion rebuild, so its stale objects
      "found" phantom leftovers -- the plain Makefile now carries the
      same header-deps rule as the other four, placed *after* the link
      target, since a dependency line placed first becomes the default
      goal and quietly stops the build at the objects.
    - `tools/settings-round-trip.sh` is the end-to-end proof and now a
      standing check: one save/load/save through the console build
      reaches a byte-identical fixed point.
    - **The upstream-merge bridge is burned here**, deliberately:
      upstream addresses these five arrays ~130 times. The Windows build
      is unaffected and remains the oracle.

64. **The rulership cross-table invariant is asserted** -- the one piece
    of the declined "Stage 5" reference-data struct worth having, added
    2026-08-29. The `rulership` suite group pins, for each of the
    traditional, esoteric and hierarchical systems: the two "none"
    encodings (-1 sign-keyed, where 0 is the Earth; 0 object-keyed --
    the exact difference item 38's bug was made of), that every table
    entry indexes in range, and that every ruler or co-ruler a sign
    names lists that sign back in the object-keyed direction. Verified
    to fail on all three corruption classes before shipping.
    - **Only that direction is asserted, on purpose.** The reverse is
      legitimately looser: `ruler1[]` gives minor objects sign
      affinities `rules[]` never records (Ceres "rules" Virgo without
      being Virgo's ruler), and `rgObjEso2[oVul]` claims Virgo while
      `rgSignEso2[sVir]` stays empty -- upstream data, kept.
    - **The invariant is about the shipped defaults, not a runtime
      guarantee.** `-YJ` maintains the mirror through
      `AdjustRulership()`, but that function is deliberately lossy:
      a sign whose planet moves away keeps its stale primary ruler when
      there is no co-ruler to promote. astrolog.as's own `-YJ` block
      restates the defaults exactly, so loading it changes nothing and
      the group may run at any point in the suite.

65. **The defaults audit, and what its first run caught.**
    `tools/defaults_audit.py` (REFACTORING.md increment 1) machine-diffs
    data.cpp's compiled defaults against astrolog.as two ways: every
    initializer must hold exactly its declared count, and every value the
    .as restates must match, behind an allowlist of 27 verified upstream
    preferences (each checked against CruiserOne master before being
    excused). Six falsification classes confirmed caught before shipping.
    - **First run found `ruler2[]` one value short** -- 83 values in 84
      slots, the minors row missing an entry, upstream's bug too. Benign
      today only because everything past the gap is zero, so the fix
      (one added `0`) is behavior-identical; the next co-ruler added
      near the end would have landed one slot off.
    - **astrolog.as still carried the stale output of the -YR/-YRT
      writer bug.** The io.cpp writer was fixed earlier to emit `-YRT`
      for transit rows 52-133, but the shipped file was never
      regenerated, so its transit section restated the natal
      restrictions a second time. Corrected in place; behavior-neutral
      because ignore2[52..133] defaults are all restricted anyway.
    - With a file argument the audit runs its count leg against any .as
      (nrvate.as is clean).

66. **The settings round trip grew teeth, and five bugs came out.**
    `tools/settings-round-trip.sh` (REFACTORING.md increment 2) now has
    three legs: the maintainer's settings fixed point (as before); every
    boolean flag flipped at once, required to persist and to reach its
    own fixed point; and `tools/settings-fixture.as`, 31 value switches
    set to sentinels with per-line `; EXPECT <regex>` checks against the
    resulting save. Flag families that cannot flip are exempted with
    reasons in the script (the one-way `-0` lockdown family, `-v3`
    carrying its boolean in the value, bare `X` forced by the script).
    What the two new legs caught, all fixed and all shared-core:
    - **A buffer-overflow crash**: `SzLocation()`'s `static char
      szLoc[25]` needs 29 bytes when `=b1` (zodiac milliseconds) is on
      -- glibc fortify aborts the console build on any location print.
      Buffer sized to the worst format. Upstream's bug.
    - **A second overflow in `SzZodiac()`**: the AstroExpression degree
      hook's `"%15.15f"` writes 17-19 bytes into `szZod[16]` for every
      value, before its fixed-offset truncation runs. Buffer enlarged
      and the expression result bounded with `Mod()`.
    - **`-Yu` never reached a fixed point**: the writer packs
      `fEclipseAny` into the "0" suffix, but loading suffix-less
      `_Yu`/`=Yu` left the flag stale, so alternate saves wrote `_Yu`,
      `_Yu0`, `_Yu`... The parser now decodes both bits when the prefix
      is explicit; a bare toggling `-Yu` is unchanged.
    - **`:YXp0` multiplied by 2.54 per metric save/load cycle**: the
      switch parser read "21.59cm" with bare `RFromSz()` as 21.59
      inches, while both GUIs' dialogs already parse the same field
      with `RParseSz(pmLength)`. The switch now does too.
    - **`-YD` renames of standard objects were never saved**: the
      writer emitted `-YD` only inside the custom-slot and star loops,
      so a renamed planet or cusp lost its name on the next save. The
      object-customization section now writes them.

67. **A nested include no longer severs the switch-file payload
    channel.** Switches like -YY read in-band data from the file being
    parsed through `is.fileIn`, and all six file parsers cleared that
    global on exit instead of restoring it -- so a file included with
    -i from inside another file left the outer file's channel NULL.
    The live repro showed the blast radius was bigger than the survey
    predicted: the outer file's next payload switch errored "Switch
    only allowed in file context", which aborted not just the rest of
    that file but the rest of the *command line* after the -i. All six
    parsers now save and restore the previous channel.
    - Suite group `nested-include` pins it: an outer file with an
      include, then a one-city -YY payload, then one more switch, must
      load to the end with all three applied (and the test resets the
      atlas to lazy-load afterward, since its payload replaces the real
      city list). Falsified: reintroducing the clear fails 3 of its 4
      checks, the third reporting the inner file's value -- the outer
      aborted exactly where predicted.
    - Two suite-craft lessons paid for themselves: `FileOpen()` is
      read-only and *prompts interactively* for a missing file (the
      test's fixtures are written with plain fopen), and a test whose
      failure path raises PrintError must SetNoPopupQt(fTrue) or its
      failure mode is a hang on a message box, not a FAIL.
    - This is the interim fix; T3's parse context (REFACTORING.md)
      retires the global channel entirely.

68. **The switch registry exists, and fifteen switches live in it.**
    T3's M1 (REFACTORING.md): a compiled-in registry consulted by
    `FProcessSwitches()` by exact full spelling before its big switch,
    covering command line, settings files, and macros in every build.
    A ranged-setter descriptor table (`rgswranged[]` -- index domain,
    bounds, target slot and stride) absorbs -YAo/-YAa/-YAm/-YAd/-Yj/
    -YjT/-YjC/-YjA as *data*; handlers carry -Yj0/-Yj7/-YAD and the
    four rulership spellings. Cases 'A', 'j' and 'J' are deleted from
    `NProcessSwitchesRare()` (~140 lines of hand-rolled parsing).
    - **Proof of preservation**: a 26-invocation behavior matrix
      (valid, edge, names-as-indexes, and every error shape) run
      through the pre-M1 binary built from HEAD in a scratch worktree
      and the new one -- byte-identical output, plus the standing nets
      (suite, three round-trip legs whose fixture covers every migrated
      family, defaults audit which loads astrolog.as through the new
      driver, ASan, Wine scenarios).
    - **One deliberate strictness divergence from upstream**: the
      retired cases accepted garbage suffixes as accidental aliases
      (-YJq acted as -YJ7, -YAz as -YAa, bare -YA as -YAa). Only the
      spellings -HY documents exist in the registry; the rest now fail
      as any unknown switch would.
    - **The differential method found a crash of its own**: the pre-M1
      binary, living in a deep scratch directory, aborted at startup --
      `sprintf2`/`S()`/`SO()` were only bounded `#ifdef PC`, so every
      "bounded" formatted write in the program was plain sprintf on
      non-Windows builds, and FileOpen()'s path probing overflowed on
      a long executable path. The snprintf definitions are now
      unconditional, and FileOpen's two remaining unbounded probes use
      them. A deep install directory now degrades gracefully (a
      truncation warning) instead of aborting before main output.

69. **M2: the restriction, Ray and color families join the registry --
    39 switches migrated, six parser cases gone.** The ranged
    descriptor grew what the new families actually need: a value kind
    (real, boolean-into-byte, checked int, checked color -- each
    reproducing its retired case's own validation and error-parameter
    convention) and a post-store hook (`RedoRestrictions()` after
    -YR/-YRT). -YR/-YRT/-Y7O/-Y7C/-YkO/-YkA/-Yk0/-Yk7/-Yk became table
    rows; fifteen sub-switches (-YR0/1/2/p/Z/7/d/h/o/i/U/U0,
    -YkU/E/C) became handlers, quirks preserved (the -YR pairs parse
    their booleans through pmObject exactly as before). Cases 'R', '7'
    and 'k' are deleted from NProcessSwitchesRare().
    - Proven by the M1 differential method, extended: 61 invocations,
      1,193 lines of captured stderr and saved-settings output,
      byte-identical between the pre-M2 binary and this one. The
      harness now normalizes its temp paths and captures every
      migrated family's save lines -- and its first run caught its own
      append-after-rmdir bug, both binaries failing identically.
    - Same strictness note as item 68: accidental garbage-suffix
      aliases of these families (-YRx as -YR, -Ykx as -Yk) now error.

70. **M3: the parse context arrives, and is.fileIn is gone.**
    `FProcessSwitches()` takes a `PARSECTX *` (NULL from the command
    line, macros, and dialogs; the file parser passes one holding its
    own FILE* and name), so the -YY payload family reads the file being
    parsed through an argument on the stack instead of a global -- the
    channel whose clobbering item 67 patched is now structurally
    impossible, and the `is.fileIn` field, its six set/restore dances,
    and the B3 interim fix are all deleted. Registered this increment:
    -YD, -YS, -YU/-YUb/-YUb0/-YUx, -YF, -YE, the six -YI spellings over
    one phrase-table core, -YYt/-YYT, and -YY/-YY1/-YY2/-YY3 over one
    payload core. -Ye is the registry's first *prefix row*: its type,
    point, and flag letters ride in the switch spelling itself
    (-YemnHS...), so the handler receives the spelling and scans it
    exactly as the retired case scanned argv[0]. Eight more parser
    cases deleted; the registry holds ~60 switches.
    - Differential: 96 invocations, 1,891 captured lines,
      byte-identical -- including -zL/-zN, which pull the atlas and
      timezone payloads through the new context end to end.
    - Two strictness divergences of the established class, recorded:
      -YY with a garbage suffix acted as zone-links (-YYx, and -YYI,
      whose intended branch has sat dead behind a misspelled `#ifdef
      INTRPRET` upstream); -YI with an unknown suffix acted as -YIa.
      Both now error as unknown switches. Theoretical third: a -YY
      *payload* switch inside a macro string ran off the enclosing
      file's channel through the old global; macros now have no file
      context (text -YYt/-YYT are unaffected).

71. **M4: NProcessSwitchesRare() is deleted.** The rare parser's last
    ~30 cases moved to the registry and the function, its case in
    FProcessSwitches(), and its extern are gone. A fourth row shape
    arrived for the ~20 pure toggles -- `{"Yd", &us.fEuroDate}` flag
    rows, with the =/_/-/: prefix semantics applied by the dispatch --
    plus a dozen small handlers carrying their quirks intact (`_Yz0`
    restoring automatic Delta-T with no argument, -Y1/-Y10's `!fAnd`,
    -Ys's optional peeked offset, the -Yu fixed-point semantics), four
    more prefix rows for the digit-suffix families (-Ya, -Yq, -Yi,
    -Y5), and a -YX prefix bridge that forwards to the graphics rare
    parser until that family migrates. Differential: 156 invocations,
    3,236 captured lines, byte-identical against the pre-M4 binary.
    - **The suite failure that verification hit was a pre-existing
      flake, not M4** -- proven by the same minimal group combination
      (menu-actions, chart-list, midpoint-glyph) failing on the pre-M4
      build too. TestChartListFilterQt() leaves ciCore on a synthetic
      chart whose date is fixed but whose *time* is "now", so the
      midpoint-glyph render drifted with the clock, and at the double
      scale menu-actions leaves behind, the forced slot's label sat on
      or off the canvas depending on the minute. The test now pins
      ciCore (to ciTwin's fixed data) beside its existing us/gs pin --
      item 4's pin-the-time lesson, applied where it was missed.

72. **M5: NProcessSwitchesRareX() is deleted -- the second of the four
    parsers gone.** The whole -YX graphics family moved into the
    registry (all inside `#ifdef GRAPH`, with SWISS/PS/CONSTEL guards
    riding on their rows and handlers exactly as the retired cases
    carried them): exact rows for the two-dozen plain spellings, prefix
    rows for -YXG and -YXf whose sub-letter rides in the spelling, a
    flag row for -YXe, and shared cores for the -YXD and -YXA variant
    pairs. The M4 bridge, the function, its banner, and its extern are
    gone. Differential: 192 invocations, 4,883 captured lines,
    byte-identical against the pre-M5 binary.
    - One deliberate divergence that is a fix, not a transliteration:
      the retired -YXW case read argv[1] with no arity check at all --
      undefined behavior on a bare "-YXW", not preservable behavior --
      so the registry handler checks like every other switch.

73. **M6: NProcessSwitchesX() is deleted -- three of the four parsers
    gone.** The whole -X graphics family is registry-resident. The row
    tables gained a `grf` bits field, and its first bit does what the
    retired main-parser case 'X' did around its entire sub-parser:
    every row marked `grfSwGraphics` is refused when -0X has locked
    graphics away, and turns graphics mode on when it succeeds --
    family-wide behavior declared once on the rows instead of coded
    around a call site. Seventeen -X toggles became flag rows, the
    chart modes (-XX/-XW/-XG/-XP/-XZ) share their optional
    rotation/tilt shape across suffix spellings mapped to one handler
    each, and -Xb/-XM/-XE/-XU/-XL are prefix rows. The main parser's
    case 'X' and the 480-line function are deleted.
    - Differential: 259 invocations, 6,791 captured lines,
      byte-identical -- after it caught a real mistake in review: -XE
      was first registered as an exact row and "-XE1" fell through to
      "Unknown switch". The harness exists precisely for that.
    - The -0X lockdown corner narrowed: a garbage -X spelling under
      -0X used to say graphics were not allowed and now says unknown
      switch, since the registry checks the lockdown only for
      spellings that exist. Same strictness class as items 68-72.

74. **M7: the restriction and aspect cluster leaves the main parser.**
    Cases 'R', 'C', 'u', 'U' and 'A' are deleted from
    FProcessSwitches(). -R is a prefix row whose handler carries the
    whole family -- category presets by suffix, the -RT second-level
    prefix, and the variadic object list, counting its consumption by
    argc delta. Quirks preserved exactly, including the stale second
    letter ("-RTu0" reads ch2 from where "-Ru0" keeps it, so it acts
    as "-RTu", as it always has). -C and the -u categories share one
    toggle-and-sync core; -U covers the star sorts and exo-transit
    spellings; -A covers its five shapes (count, three flags, and the
    four single-slot orb/angle setters). Differential: 314
    invocations, 8,361 captured lines, byte-identical.
    - Strictness divergences of the established class: suffix garbage
      that used to alias a defined spelling ("-C5" as -C, "-uz" as -u,
      "-Az"... actually -A<unknown> remains the aspect-count branch,
      transliterated) now errors where the registry has no row.

75. **M8: the chart-computation letters leave the main parser.**
    Fifteen cases deleted -- the -b ephemeris-selection soup (digit
    suffixes stand alone, every other spelling also enables ephemeris
    files, exactly as the case fell through), -c house systems with a
    new `nSwitchStop` dispatch sentinel reproducing the WIN
    screensaver's stop-parsing-and-succeed quirk, the -s zodiac and
    degree-form family with its optional peeked offset, -h centering,
    the whole -p progression family (six sub-shapes), -x harmonics,
    -1/-10/-2/-20 solar charts with their fAnd quirks over one core,
    -4 dwad, -F/-Fm forced positions, and flag rows for
    -3/-9/-f/-G/-J. Differential: 377 invocations, 10,175 captured
    lines, byte-identical.
    - The one candidate diff the matrix surfaced was its own stale
      line: a -Yj run passing one value too many, whose leftover "43"
      token used to error as "Unknown subswitch '-43'" via case '4'
      and now errors as an unknown switch -- the established
      strictness class, this time only rewording an error that was
      always an error. The FErrorSubswitch message wording for retired
      digit cases goes with them.

76. **M9: the chart-type letters leave the main parser.** Twenty-four
    cases deleted -- every text chart selector (-v/-w/-g/-a/-m/-Z/-S/
    -l/-j/-7/-L/-K/-d/-D/-E/-8/-e/-t/-T/-B/-V/-P/-N/-I). Nearly all
    are prefix rows, which for these are *exactly* equivalent to the
    retired cases for every token (a prefix row and a case letter see
    the same spellings); the handlers that used to walk argv[0] with
    ich -- the transit and progression suffix machinery of -t/-T/-B/
    -V/-dp -- walk szSwitch with a local cursor. -S/-D/-7 became flag
    rows and -e (the everything-toggle) an exact row. The X11
    -geometry and -display long spellings ride the -g and -d prefix
    rows just as they rode the cases.
    - One transliteration bug caught by re-derivation before the
      differential ran: -dp's cursor got a spurious initial increment.
      The 460-invocation matrix (12,582 captured lines, byte-identical)
      then covered every cursor-walking spelling.

77. **M10: the main parser's switch statement is deleted.**
    FProcessSwitches() is 44 lines -- the prefix prologue, the registry
    consult, and an unknown-switch error. It measured 1,774 lines when
    REFACTORING.md's survey ran. The last twenty-two cases moved: help,
    macros (-M runs and defines through the registry now, so macro
    strings recurse through the same dispatch), chart-info entry (-n/
    -q/-z with a shared slot-store helper), -i with its success-and-
    stop lockdown semantics preserved via nSwitchStop, -o's trailing
    comment-list scan, day arithmetic (bare "-", "=", "+", and the
    "--t" spellings, with the empty-name row distinguishing a bare
    prefix char from an empty token by pointer position), relationship
    charts, the chart list, -k colors, the per-build -W dispatch, the
    -0 lockdown walk, -;/-@/-. (the -@ row is a prefix row because .as
    file headers like "@AD800" parse as switches), and the entire ~
    AstroExpression hook table, its sixty-odd spellings transliterated
    verbatim.
    - Final differential: 529 invocations, 14,378 captured lines,
      byte-identical. The migration ran M1-M10 in one day: about 250
      spellings, four parsers dissolved (NProcessSwitchesRare, RareX,
      X, and the main switch), every step proven against the previous
      binary.

78. **The registry is self-checking, and -YYI works for the first time
    in its existence.** Two nets for the new architecture: suite group
    `registry` enumerates all 260 rows through a new
    FSwitchRegistryRow() accessor and pins the structural invariants
    (unique spellings; no prefix row shadowing a row scanned after it
    -- the -XE mistake class, now structural; exactly one empty
    spelling), falsified with a planted duplicate and a hoisted prefix
    row. And `tools/registry_audit.py` extracts every spelling the -H
    help text documents and FOutputSettings() writes -- 449 of them --
    and resolves each against the registry with the dispatch's own
    exact-then-prefix rule.
    - The audit's first run found -HY documenting `-YYI <text>`, a
      switch that had never worked: its implementation sat behind
      upstream's misspelled `#ifdef INTRPRET`, so the spelling fell
      through to the atlas payload branch (any file using it would
      have eaten the rest of the file as zone links). The registry row
      now does what the help always said, under the correctly spelled
      guard, and the audit holds the manual and the program to each
      other from here on.

79. **D2: the influence stanzas ride the rulership family table.**
    ComputeInfluence() and ChartInfluence()'s sign section walk a
    three-row RULERSYS table (system gate, sign-keyed pair, object-
    keyed pair -- the same pairs item 64's suite group cross-checks)
    instead of nine hand-copied stanzas: the clone-and-swap shape that
    bred items 37 and 38. The two deliberate non-uniformities survive
    with their reasons attached: the house-cusp loop's traditional
    line counts only the primary ruler, unguarded, as it always has;
    and the object-keyed direction's "if nonzero" secondary test
    stays distinct from the sign-keyed "> 0". Proof: influence and
    esoteric charts for a fixed date under six rulership-restriction
    states, 3,426 output lines, byte-identical against the pre-D2
    binary.
    - The battery caught the midpoint-glyph flake AGAIN, and this time
      the root: item 71's pin was "ciCore = ciTwin", but ciTwin is
      mutated by the relationship groups to charts of "now" -- the pin
      only held while the clock cooperated, and failed deterministically
      by evening. The test now pins ciCore to literal constants. Two
      clean full-suite runs at the failing clock time.

80. **The migration day's harnesses are committed, and the
    continuation state is written down.** `tools/switch-matrix.sh`
    (the 529-invocation behavior matrix that proved M1-M10) and
    `tools/influence-matrix.sh` (D2's computation matrix) moved from
    session scratch into the repo, each headed with the worktree
    baseline method. REFACTORING.md gained "The registry as built" --
    the architecture map, enforced invariants, verification method,
    strictness policy, harvest constraints, and the specified next
    increments (C3, the D1 pair merge, F1, E1) -- written so a session
    with no memory of the migration can continue it correctly.

81. **C3: ComputeEphem()'s skip predicate is now FSkipEphem().** The
    six OR'd clauses deciding "compute this object or not" (calc.cpp)
    became five named sequential ifs, each comment stating its
    verified reason -- the JPL-Earth clause's first-draft comment
    guessed wrong and was corrected against rgObjJPL[] (Earth has no
    entry; it is the query center). Proven with an 11-case -v position
    differential old-vs-new (restriction, node, heliocentric, Placalc,
    -ba, Moshier, restricted-midpoint cases), byte-identical; suite
    3036/0; Windows cross-build clean. Process note: the first
    differential attempt ran the console binary without env -u DISPLAY
    and _X, popping chart windows on the real desktop -- nrvate.as
    turns graphics on. The ad-hoc-differential discipline is now in
    REFACTORING.md's verification recipe.

82. **D1 first pair: the aspect lists share one core.** ChartAspect()
    and ChartAspectRelation() (~70% identical clones, the pattern that
    produced item 38) are now wrappers over a static
    ChartAspectCore(flag fRel) in charts1.cpp; the charts2.cpp copy is
    deleted. fRel picks the grid orientation, position source, sort
    keys, AstroExpression letters, interpret routine, and line tail;
    the search scaffold, ordering logic, and summary exist once.
    Proven byte-identical over a 32-case differential -- both lists x
    nine sort keys x parallel/distance/applying/exact, summary,
    interpret. The differential's first version was green over nothing
    twice: -a on the command line silently toggled the aspect list OFF
    (nrvate.as line 281 already sets -ao; the = force-on prefix is
    required), and grep without -a printed nothing on chart output
    (binary detection). Both are in REFACTORING.md's recipe now, with
    the rule: prove the cases differ from each other before trusting
    a green diff.

83. **D1 second pair: the midpoint lists share one core.**
    ChartMidpoint() and ChartMidpointRelation() are wrappers over
    static ChartMidpointCore(flag fRel) in charts1.cpp; the charts2
    copy is deleted. The pair differed only in iteration domain, grid
    cell, position source, 'm'/'M', one space, and the
    PrintAspectsToPoint arguments; fRel carries all six. Proven over a
    16-case differential (list, summary, midpoint aspects, interpret,
    3D house, -RO required-object, parallel), byte-identical, suite
    3036/0, Windows cross-build clean. Coverage notes: nrvate.as
    already sets -ma and the summary, so those cases equal =m by
    construction; fParallel needed "=ap _a" to force (it belongs to
    the -g/-a families; -Yp is something else entirely).

84. **D1 survey closed: the other "clone pairs" mostly aren't.** Read
    closely before merging, the Listing and Grid twins are different
    layouts (multi-chart columns + delta vs. houses and rulerships;
    axis-labeled matrix vs. diagonal square), and the Interpret trio
    differ in actual prose -- InterpretAspectRelation names person 2
    where InterpretAspect says "their", has a conjunction-only
    fallback sentence, and InterpretMidpointRelation drops the
    life-area tail. Merging any of these trades duplication for
    conditional-text soup, so they stay as they are, on purpose.
    ChartAstroGraph/ChartAstroGraphRelation is the one true clone
    left (~400 lines each, every array doubled to [2][objMax]) --
    a dedicated-session merge with a -L differential if ever.
    Verdicts recorded in REFACTORING.md's D1 finding.

85. **F1: the projection chains exist once.** The eighteen
    (Loc|Equ|Ecl|Pri|Ear)To{Horizon,HorizonSky,Telescope} helpers in
    xcharts1.cpp were three near-identical chain sets differing in
    their terminal plot transform plus two real deltas (the sky
    chart's Loc skips the azimuth flip because PlotHorizonSky orients
    azimuth itself; the telescope's Ear mirrors latitude). The chain
    logic now lives once in static *ToProj() functions over a PROJ
    context; all eighteen names remain as three-line adapters, so no
    call site or extern.h signature changed. Proven byte-identical
    over a 12-bitmap -Xb differential: -Z, -Z0, -XZ each rendered at
    default, =YXe (ecliptic), =Yf (refraction), and both -- with a
    distinctness pass showing every variant changed the bitmap, so
    both branches of every chain ran. Suite 3036/0, Windows
    cross-build clean. The -Xb headless bitmap render is a new net:
    pinned-date graphics differentials without a display, window
    manager, or the Qt harness.

86. **E1 closed: the primitives are already normalized.** A shape
    audit of all 28 xgeneral.cpp drawing primitives (tag-mapping each
    function's #ifdef/format-branch order) found the
    one-block-per-target shape E1 asked for already holds everywhere
    it can: the QT porting pass touched every primitive and left them
    normalized. The apparent exceptions are deliberate -- DrawFill
    has no X11 screen branch because X11 offers no flood fill (and
    PS/SVG/wireframe are commented not-implemented); DrawEllipse2
    just orders its QT block before X11; DrawSz is dense because a
    per-character loop must dispatch across seven text targets, and
    restructuring it risks rendering for no behavioral gain. Verdict
    recorded in REFACTORING.md; no code change, on purpose.

87. **Two closes and a small split.** (a) The T3 harvest idea of
    deriving FOutputSettings() flag values from registry rows was
    measured and closed: of 42 simple flag emissions only 9 spellings
    are exact registry flag rows; the rest are suffix-parsed inside
    prefix handlers, out of reach of any row lookup. The audits and
    round-trip sentinels already cover the drift classes. (b) F3:
    DrawPrint()'s three calling conventions became three functions --
    DrawPrintTo(x, y) and DrawPrintShift(dx) own the cursor,
    DrawPrint() only draws. The "many call sites" was two; every
    other caller already used the text convention. Proven with a
    4-bitmap sidebar differential (wheel, relationship wheel,
    exoplanet chart, sidebar off), byte-identical; suite 3036/0;
    Windows cross-build clean.

88. **The generated-help idea is closed, and with it all of T3.** The
    -H text is pedagogical prose with many-to-one structure (one line
    documents nine sort-key rows; section headers interleave; ifdef'd
    composites are sprintf-built), so a generated version would
    degenerate into an ordered (guard, string) list -- which is what
    the PrintS sequence already is -- while registry_audit.py already
    parses those lines and cross-checks every documented spelling
    against the registry. No drift protection would be added. T3 now
    stands fully closed: M1-M10 migration, registry hardening, and
    both harvest ideas measured and closed by the same standard.
    Remaining plan items are the documentation themes (T1, T8, A4,
    C4) and the optional AstroGraph clone merge.

89. **C4: the backend selector's state space is written down.** The
    five fields that jointly choose the ephemeris backend now carry a
    state table at their declarations (astrolog.h): the six reachable
    backends, the inert corners (fPlacalcPla wins over nSwissEph) *(both
    Placalc fields removed 2026-09-04; the table is smaller now)*,
    and the trap that every -b backend suffix falls through to also
    toggle fEphemFiles -- benign in practice because the settings
    writer emits forced prefixes and the dialogs assign fields
    directly. Found while writing it: the derived reading layer C4
    wanted already exists as the FCm*() macros in extern.h, and the
    dialogs already collapse the choice to a six-value list, so the
    "collapse to an enum" step is deferred indefinitely as
    relocation, not creation.

90. **A4: the lifecycle contract is written, and the probe corrected
    a doc.** REFACTORING.md now records what runs once
    (InitProgram/FinalizeProgram), what is re-entrant (CastChart,
    with the relationship-mode fix as the known exception), the
    first-use caches, and the ordering constraints. Writing it
    surfaced a mechanism error in QT_TESTING.md: the claim was that
    SwissEnsurePath() latches the path so a late -Yi does nothing --
    in fact -Yi has cleared the latch since upstream 7.00 and the
    path re-applies; the probe showed Cupido still reads 0 after a
    late -Yi1 because the Swiss library caches its orbital-elements
    state internally on the first failed load. The rule stands, the
    reason is now the true one, and the probe (0.2s) settled in one
    run what code reading got wrong.

91. **T8: CONVENTIONS.md exists.** The conventions that lived in
    folklore and incident reports are one verified document at the
    repo root: the Hungarian dialect, the two spellings of "none"
    (object-keyed 0 vs sign-keyed -1, item 38's root cause), the
    SwitchF/ChDashF prefix machinery, the chart-info alias macros,
    the bare feature-word collision rule (Qt headers before
    astrolog.h; new macros take prefixes), buffer bounds and
    sprintf2, the PrintS/FieldWord static-state output machinery,
    handler return codes, the goto LDone idiom, the four event loops
    and the full checklist for adding a command, the
    label-is-an-identifier invariant, the object taxonomy predicates,
    and pointers to the registry and lifecycle documents. CLAUDE.md's
    orientation list now includes it.

92. **T1 move (1): the state classification is on the structs.** The
    four global structs in astrolog.h now carry their contracts: US/GS
    are user intent (serialized where persistent, mutations owned by
    switches and dialogs), IS/GI are derived and scratch (never
    serialized), shadowed names like fProgress mark the boundary --
    us.fProgress is the request, is.fProgress is what the current
    cast actually did -- and computation may only *borrow* a settings
    field via the save/restore idiom, every borrow restoring. Writing
    it sharpened the T1 finding: the interleaving problem was never
    misfiled fields, it is the ~60-site *Sav dance, which is exactly
    what T1's move (2) (a push/pop home for borrows) addresses next.

93. **The forced-slot name rule needed the rename in its trigger.**
    Reported by the maintainer the first evening the rule shipped:
    the Part of Fortune drew as "For" instead of its glyph. Their own
    config does "-Fm 19 1 2  ; POF = Sun/Moon midpoint" -- a forced
    slot that KEEPS its name is that body computed by another
    formula, not a different body wearing a stale glyph, so the
    draw-the-name rule now requires forced AND renamed. The condition
    is a predicate (FDrawObjectAsName) so the suite pins all three
    corners; the test was falsified against the reverted condition
    (and the first falsification run was void -- a const error left a
    stale binary passing, caught by the build-gating habit). The same
    evening's second report, house systems resizing signs, measured
    as NOT a regression: pre-last-night and current binaries produce
    pixel-identical change profiles across Plac/Koch/Equal/Whole (the
    lone differing pixels are Fortune's glyph); the described
    behavior is the House Wheel (-w) working as designed.

94. **T1 move (2): borrows have one home.** The Borrow scope guard
    (astrolog.h, C++ only, all builds are C++) saves at construction
    and restores at the closing brace on every exit; CONVENTIONS.md
    carries the rule. Exemplars: the settings writer's two scoped
    borrows (byte-identical written file, round trip green) and the
    print path (gotcha 3's site), where two hand-written five-field
    restore blocks became one closing brace and the out-of-memory
    warning now fires after the restore, so the repaint behind the
    modal cannot happen at print scale. The console Makefile links
    with g++ now -- the guard's destructor is the first thing in the
    core needing the C++ EH runtime. Conversion of the other ~60 *Sav
    sites is opportunistic by policy.

95. **Phase 2 planned: polish the registry's rough edges.** The
    registry retrospective (asked for by the maintainer) conceded
    four things honestly -- not less code, suffix soup bottled rather
    than drained, a 5,294-line astrolog.cpp god-file, and a
    7-parameter handler signature -- and the maintainer asked for a
    plan to do the hard cleanup. REFACTORING.md gained "Phase 2 --
    the polish plan": tranche 1 finishes what the registry started
    (P1 extract switch.cpp, P2 pack the handler arguments, P3
    declared arity closes A2, P4 de-soup by measure), tranche 2 is
    the deferred heavy items (P5 AstroGraph merge, P6 the Borrow
    campaign, P7 prefix the colliding feature macros), tranche 3 is
    survey-gated (P8-P10). Same rules as phase 1: nets on every
    increment, measured closes allowed, docs in the same commit.

96. **P1: the command surface has its own file.** switch.cpp (4,453
    lines) now holds the registry tables, ~99 handlers, the dispatch,
    and FProcessSwitches(); astrolog.cpp is back to being the 896-line
    program shell. The cut was verified clean beforehand (no static
    references cross the boundary in either direction) and surfaced
    exactly one hidden dependency: AdjustRulership() was non-static
    but never declared in extern.h. All five makefiles gained the
    object. The switch-matrix gate came back byte-identical over
    14,378 lines -- after the first run violated the harness's own
    documented rule (both binaries at equally short paths; the deep
    scratchpad baseline emitted the Swiss path-truncation warning on
    every invocation, exactly as the header warns).

97. **P2: handlers take one argument pack.** PARSEIN (astrolog.h)
    carries argc/argv, the decoded =/_/- prefix flags, and the parse
    context; FProcessSwitches() builds it once per switch, and all
    187 handler signatures plus the wdriver/qtdriver -W passthroughs
    collapsed to (szSwitch, PARSEIN *pin) / (pos, PARSEIN *pin). The
    interesting discovery: the 7-parameter threading was never
    laziness -- the FSwitchF()/FSwitchF2() macros scope-capture
    fOr/fAnd/fNot, so every function touching a flag needed the
    names in scope. The macros now read through pin, making the
    contract explicit ("any function using them takes a PARSEIN
    *pin", stated at the typedef). NSwR keeps local walking copies of
    argc/argv on purpose (it consumes arguments in a loop and returns
    argcIn - argc; writing through pin would corrupt the caller).
    Two helper functions (NSwCategory, NSwoCore) joined the
    convention when the compiler flagged their macro use. Matrix
    byte-identical over 14,378 lines; full battery green including
    win-tests, since wdriver.cpp changed.

98. **P3: rows declare their arity.** SWITCHDEF gained carg (trailing
    field; unconverted rows stay valid unchanged) and the dispatch
    makes the same FErrorArgc call the handler used to, with the
    row's spelling as the label. 41 handlers qualified under the
    strict rule -- the check is literally the first statement, the
    error label equals the row spelling, and the handler serves
    exactly one exact row. The skip list is as informative as the
    conversions: sixteen rows error under a different label than
    their spelling (Yj0 errors as "Yj" -- upstream's message
    choices), and prefix rows have per-suffix arity, so all of those
    keep hand-rolled checks with the reason stated at the carg field.
    Nets: a 41-spelling missing-argument stderr byte-diff and the
    529-invocation matrix, both identical; suite 3039/0; win build
    clean.

99. **P4 first cut: the AstroExpression hooks are a table.** The
    biggest soup pot -- NSwTilde's 87-comparison if-chain mapping ~54
    spellings to us.szExp* slots -- is now rgswtilde[], a fourth
    registry table of exact (spelling, slot) rows scanned between the
    ranged and handler tables; the residual handler keeps only the
    imperative forms (~0 ~M ~1 ~2 ~3, bare ~) and the unknown-suffix
    error. Former garbage-suffix aliases (-~gz acted as -~g) now
    error, per the standing strictness policy. Transcription was
    proven mechanically: a script simulated the OLD if-chain from git
    for each spelling and compared the landing slot against the new
    table -- all 54 match, including the three-level ~v/~v3/~v30
    ternary. Nets: 108-case store/arity differential byte-identical;
    matrix identical; both audits clean. Two process catches: the
    settings writer never persists expression hooks, so the first
    store-leg proved nothing until replaced by the chain simulation;
    and registry_audit.py had been reading astrolog.cpp since P1
    moved the tables -- the phase-2 batteries had dropped the audits,
    which is how it stayed unnoticed. The audits are back in the
    battery, and the audit reads switch.cpp's four tables now.

100. **P4 closed: de-souped by measure, verdicts written down.** The
    second cut promoted the two-flag chart families -- -l/-l0, -j/-j0,
    -K/-Ky, -Q/-Q0, -8/-80 -- onto flag rows via a new optional pf2
    field (the "suffix also enables the base chart" shape), and -v0
    onto a plain flag row; five handlers deleted. Proven by a 39-case
    output differential (13 spellings x 3 prefixes, byte-identical,
    cross-family distinctness verified), the matrix, both audits, and
    the suite. Everything still a prefix handler now has its reason
    in a verdict comment at the handler table: -m's suffixes combine
    (-ma0 means summary+aspects+midpoints -- a meaningful spelling no
    row can carry), -b shares the fEphemFiles fall-through, the chart
    info parsers choose argument shapes by suffix, and the list
    walkers take variable arguments. Registry: 318 rows; prefix
    handler rows 61 -> 56 across P4 (the count includes non-def
    prefix uses; grfSwPrefix mentions total 43 in the def table).
    Suite 3039/0. Tranche 1 of phase 2 is complete.

101. **P5: the astrocartography twins share one core.** ChartAstroGraph()
    and ChartAstroGraphRelation() -- the one true structural clone left
    from D1's survey (~385 vs. ~430 lines, every array doubled to
    [2][objMax]) -- are now wrappers over static
    ChartAstroGraphCore(flag fRel) in charts1.cpp; the charts2.cpp copy
    is deleted. The core was *derived, never retyped*: the relation
    function's exact text, extracted with CRLF intact, transformed by
    seventeen counted exact-string replacements (chart count, position
    sources cp0/planet[] vs. rgpcp[1..2], line prefixes via an empty
    sz2[0], ring indexes i3/i4 through the crossing search, and the two
    pairing conditions single mode adds: k != l against MC/IC, ordered
    pairs minus the Node axis against Asc/Des), then the diff reviewed
    hunk by hunk against the plan before splicing. One asymmetry kept
    on purpose, commented at the site: -c3 3D houses zero the altitude
    in single charts only, as the twins always did. The gate the D1
    verdict specified: a 27-case -L differential
    (single/synastry/dual/transit/progress x seconds off/on/1K x step
    x 3D x -R/-RT restrictions x -YRZ angle restrictions x interpret x
    -~L crossing filter x crossings off), every case proven pairwise
    distinct and the battery proven deterministic *before* being
    trusted -- the first run was green over nothing twice (the qt
    binary never prints console charts, use ./astrolog; =b0 force-on
    was a no-op because nrvate.as already has seconds on, _b0 is the
    off case). Byte-identical old vs. new on the first post-merge run.
    Suite 3039/0, six audits, round trip, ASan suite, win-tests.

102. **P6 opens: the gi.nScale family borrows (5 sites).** The Borrow
    campaign's first family: every `nSav = gi.nScale; gi.nScale =
    gi.nScaleTextT; ... gi.nScale = nSav;` dance in xcharts1.cpp --
    two in XChartOrbit (sign boundaries, aspect lines), three in
    XChartSphere (sign labels, house labels, aspect lines) -- is now
    a braced `Borrow bScale(gi.nScale, gi.nScaleTextT)`, scoped to
    restore at exactly the statement the hand-written restore sat at
    (the sphere aspect site needed its own brace: DrawObjects reads
    gi.nScale right after the old restore). Both nSav locals deleted.
    Gate: 8-case -Xb bitmap differential (orbit/sphere x base, -Xs
    300 -XS 100 scale contrast so a broken restore is visible, =Xe
    =XA aspect lines, =XC and =J block-skipped variants), pairwise
    distinct, deterministic, byte-identical after conversion. Suite
    3039/0, audits clean.

103. **P6 family 2: the tight scopes borrow (4 sites).**
    XChartTelescope's fEclipseAny wrap around one NCheckEclipse call
    and its fSeconds+nDegForm pair around the axis-label formatting;
    XChartSphere's two cp0 dances (install *pcp for FCreateGrid, and
    for the EnumMoonsRing init call). The FCreateGrid site's old code
    returned with cp0 still holding *pcp on the allocation-failure
    path -- the guard restores on that exit too, the exact leak class
    Borrow exists for (unreachable in the differential; noted, not
    proven). Three unused Sav locals deleted. The gate grew teeth
    this family: sabotage runs proved the eclipse case (a real
    solar-eclipse date, 1999-08-11 London), and exposed that both
    sphere cp0 sites are self-assignments in a single chart (pcp ==
    &cp0) -- only a relation sphere exercises them, and moons need
    =X8 _R8 -- so the battery gained sphere-moons-rel, and every one
    of the four sites now has a case a sabotaged conversion visibly
    breaks (value sabotage for the borrow values; a forced
    wrong-restore for the degform pair, caught by the =YXe case's
    next loop iteration). 14 cases, pairwise distinct, deterministic,
    byte-identical old vs. new. Suite 3039/0, audits clean.

104. **P6 closed: the campaign converts what is scope-shaped and
    writes verdicts for what is not.** Family 3: XChartTelescope's
    whole-span fRefract override is a braced function-level Borrow
    (no early exits in the 205-line span; `git diff -w` shows the
    edit is five lines, matching the campaign's no-reindent brace
    style), and XChartMoons' aspect-label nScale dance -- hidden from
    the Sav grep behind the name `k`, its span containing a
    FCreateGrid early return that leaked the scale -- borrows too,
    with a new moons-labels case (=8 =XL =XA _R8) sabotage-proven to
    see it. The fRefract case (=Yf, distinct output) cannot see a
    value sabotage inside its span on any case tried -- the span's
    projection path never visibly consults it here -- recorded as
    proven-by-construction (one-line value, brace-only diff) rather
    than by net. Campaign ledger for xcharts1.cpp, 11 sites
    converted, the rest stay with reasons: XChartSphere's fRefract
    restores *inside* the per-ring loop while saving outside it (an
    ordering no scope guard can express); the three ignoreSav arrays
    don't assign (and XChartSector restores at two points, XChartMoons
    pairs its restore with AdjustRestrictions and a recast -- compound
    cleanup, not field borrowing); DrawCalendar's Mon/MonT/cp shuffle
    is chart-swapping, not borrowing; XChartMoons' objCenterSav is a
    data source read long after its restore. One observed defect
    recorded for a deliberate fix: XChartMoons' FCreateGrid
    early return skips the entire cleanup block (ignore restore,
    fMoonMove restore, the recast) -- upstream shape, needs a real
    fix, not a conversion (fixed in item 106). 16-case -Xb battery, pairwise distinct,
    byte-identical throughout. Suite 3039/0, audits clean.

105. **P7: the colliding feature macros carry real names.** `PS` is
    `PSCRIPT`, `META` is `METAFILE`, `TIME` is `TIMEFUNC` -- 104
    preprocessor-line renames across 13 files, swept by a script that
    touched only lines starting with `#`, leaving the string "PS" in
    the atlas country table and every prose comment alone (a residue
    grep proves it). The proof a rename like this deserves: object
    code cannot change, and it didn't -- console, Qt, and test
    binaries byte-identical, and all 33 Windows objects too (the
    .exe embeds link timestamps, so objects are the comparable
    artifact; also learned: `make -f Makefile.win` objects are
    deterministic, the exe never is). The include-order rule -- Qt
    headers before astrolog.h, gotcha of this port since day one --
    is deleted from CONVENTIONS.md, and the deletion is proven both
    ways: a scratch TU including astrolog.h first compiles against
    the new header and dies on Qt::META against the old one. The
    three include-site comments (astrolog.h's Qt block, qtdriver,
    qtdialog) now say the order is a convenience, not a requirement.
    Suite 3039/0, audits clean. Names checked against mingw and Qt5
    headers for collisions before choosing.

106. **The XChartMoons cleanup leak is fixed, and proven live.** The
    early return item 104 recorded (bottom-charts FCreateGrid failure)
    now lands on an LDone: label before the cleanup block -- the
    goto-to-cleanup idiom xcharts2.cpp already uses -- so the moons
    chart's restriction overrides, us.fMoonMove, and the recast happen
    on every exit. Shared-core fix, no QT guard; both builds get it.
    Proven the way the working method demands: a scratch probe (state
    snapshot, SetChartModeQt(gMoons) with FCreateGrid forced to fail
    by a scratch env hook, compare) prints CLEAN with the fix and LEAK
    without it -- fMoonMove flipped and 27 ignore[] entries corrupted
    into the session. Both scratch edits reverted before commit.
    Valid paths proven untouched by the 16-case -Xb battery against
    the HEAD baseline, byte-identical. Suite 3039/0, audits clean.
    (The docs for this item shipped one commit late: the doc script's
    assertion failed and the commit ran anyway -- rule 4's exact
    half-commit shape, repeated because the statements were sequential
    instead of chained.)

107. **P10 opens tranche 3: the custom-object Swiss mapping exists
    once.** The C5 survey found its cache half already closed (A4's
    lifecycle contract, item 90) and measured its mapping half: five
    copies of the standard-object-to-SE-index motif in calc.cpp. Two
    were line-identical eight-way chains -- the nested type-2 custom
    maps in FSwissPlanet()'s direct and central-object translations,
    the same clone shape that bred item 38 -- and are now one static
    FSwissFromObj(); the central path also reads its custom
    definition through ObjDefGet() instead of the raw rgObjSwiss/
    rgTypSwiss arrays (same store, one accessor). The three remaining
    prefix copies (FSwissPlanet direct, central, FSwissPlanetData)
    share only a four-branch prefix and differ in coverage on purpose
    -- collapsing them would change which objects map at which sites
    -- so they stay, with the measured reason recorded in the C5
    finding. Nets: a 14-case -v positions differential (one case per
    cloned-map branch, geocentric and central via -h with slots
    referenced by number because nrvate.as renames the display names,
    plus asteroid/fictitious/moon/COB/part central types), pairwise
    distinct, deterministic, byte-identical; and the item-99
    old-chain simulation over the whole object domain, zero
    mismatches. Suite 3039/0, audits clean.

108. **P10/G1: the atlas lookups deliver rows through one sink.** The
    size_t that was an HWND on Windows and a boolean on Qt is a flag
    now, and all three atlas display functions hand result rows to
    the pfnAtlasRow sink (the Qt port's own mechanism, renamed from
    pfnAtlasRowQt) -- wdialog.cpp implements the Windows end over a
    port-owned handle, and atlas.cpp's #ifdef WIN clusters are gone.
    The survey first found a real port bug: the TimezoneChanges sink
    calls were nested inside #ifdef WIN -- dead on the Qt build since
    the port's first day (items 39/54's exact shape) -- so the Set
    Chart Info dialog's Time Changes list was always empty, its rows
    leaking to stdout; the dead branches also carried two latent flow
    bugs (a continue past each zone's rows after its header, and a
    continue where Windows does goto LSkip, skipping the Prev-state
    update), both superseded by the unified code. Probe first
    measured lookup rows=1, tzchanges rows=0; after, rows=174. New
    suite group atlas-sink (7 assertions), proven to fail with the
    bug reintroduced. Nets: 9-case console -N differential
    (byte-identical; two first-draft cases were degenerate -- a
    single-match city makes the count moot, and Nearby reads
    coordinates, not the location string); Wine-driven Set Chart
    Info screenshots for all three buttons, pixel-identical old vs.
    new, pinned date because the shot embeds the whole chart. One
    probe lesson for QT_TESTING.md-style work: printf argument order
    read the row counter before the call under test ran -- sequence
    the call, then print. Suite 3046/0, audits clean.

109. **P9/G4: the port's window state lives in one struct.** The ~40
    mutable file-scope statics qtdriver.cpp had grown -- tracking
    arrays, text window, sync'd menu actions, animation timer,
    resize flags, the network manager -- are a single QTUI struct
    (instance `qi`) at the top of the file, the port's analogue of
    Windows' Win32-only WI. Fields keep their site comments; CONST
    tables stay beside their code; gotcha 7's by-value lookup rule
    is written on the struct holding the arrays it protects. 219
    renamed sites, file-local by construction (statics). Nets: suite
    3046/0, text captures byte-identical, pinned-date 24-chart
    graphics captures byte-identical old vs. new, live windowed
    scenario. Capture lesson recorded: unpinned QTGRAPHDIR renders
    charts of *now* -- two runs of the same binary differ in 23 of
    24 charts, so a graphics differential must pin -qb on the test
    binary's command line.

110. **P8 closes tranche 3: D3 documented, D4 measured.** The print
    pipeline's modal contract is in CONVENTIONS.md "Output machinery"
    now -- is.S ownership, the is.nHTML 0/1/2/3 states, AnsiColor's
    off/ANSI/HTML tri-state -- each state read from the code before
    being written down (the 3 state exists solely so the first
    AnsiColor after the HTML header skips its closing </font>). D4's
    shared flag<->mode table idea is measured onto A3 with its
    boundaries: the Qt port's 35-row table plus Windows'
    ProcessState() longhand copy plus DetectGraphicsChartMode()'s 18
    else-ifs would collapse (row order carrying priority, rcBiorhythm
    a special case); PrintChart() stays -- byte-sacred sequential
    order, heterogeneous bodies, the FOutputSettings no-go shape.
    With P8, phase 2's tranche 3 is complete: P5-P10 all carry
    done-notes or measured verdicts.

111. **A3 taken: the flag<->mode mapping exists once.** `rgchartmode[]`
    in xscreen.cpp pairs every chart mode with the us.f* flag that
    selects it -- the 16 detection rows first, in the old else-if
    chain's priority order, `cchartmodeDetect` marking the boundary,
    and the GUI-only modes (gAspect..gCredit, which console builds
    don't define) guarded `WIN || QT`. Three longhand copies collapsed
    onto it: `DetectGraphicsChartMode()` scans it, keeping two specials
    (-HA detects as an aspect grid at -g's priority slot; rcBiorhythm
    is a value test on us.nRel, not a flag); Windows' `ProcessState()`
    looks its flag up in it, keeping the `ClearB` ranges since those
    also clear fAtlasLook/fZoneChange, which no row owns, and falling
    back to `gi.nMode = mode` for the five projection modes that never
    had a flag; and the port's private `rgchartmodeQt[]` is deleted.
    `PrintChart()` untouched, per item 110's verdict.
    - **Verified with pinned-time captures**: a HEAD-worktree build
      and the tree's build produce 24/24 byte-identical PNGs under
      `-qb`. The unpinned-capture trap (item 109 recorded it the day
      before: charts cast *now*, same binary differs 23/24) was re-hit
      and re-derived here because the lesson lived only in that work
      log entry -- it is in QT_TESTING.md's headless-rendering section
      now, which is where a session about to diff captures actually
      looks.
    - `TestChartModeTableQt()` (81 assertions, group `chartmode-table`)
      pins the row order, the mapping, detection priority, the
      specials, and the boundary. **Its expected table is a deliberate
      second copy of the mapping**: the first draft asked the table
      under test what order to expect, and the mandatory
      reintroduce-the-bug run -- two detection rows swapped -- passed
      163/163, the worthless-test trap again. The rewrite fails 3
      assertions on the same swap, and 3 more if the -HA special is
      dropped from detection.
    - One knowing nuance in the port: `SyncChartModeFromFlagsQt()`
      scans in table order, now detection-priority order rather than
      the old menu order. It only matters when a single typed command
      line turns on two chart-type flags at once, and the winner now
      agrees with what detection itself would pick.
    - Verified across builds: Qt suite 3127/0 (was 3046) and clean
      under ASan per QT_TESTING.md's procedure; console build compiles
      and renders a grid chart through detection; Windows build
      compiles and both win-*.txt scenarios pass under Wine.

112. **C2's net: the cast-cooking contracts are pinned.** CastChart()
    cooks the typed chart info in place inside ciCore -- LMT/LAT zones
    resolved from the longitude, auto-DST from is.fDst, the zone folded
    into the time, the latitude clamped off the exact poles -- and
    restores the typed values from a stack copy 350 lines later
    (calc.cpp:1260 -> 1616). REFACTORING.md's C2 wants that derived
    into locals, but net first: `TestCastCookingQt()` (group
    `cast-cooking`, 11 assertions) pins each cooked form against its
    explicitly-typed equivalent -- LMT vs. lon/15, LAT vs. the
    SwissLatLmt() equation-of-time zone, auto-DST against both is.fDst
    states, latitude 90 vs. the rDegQuad-rSmall clamp -- with exact
    equality on planet[oSun] and chouse[1], and asserts ciCore reads
    exactly as typed after every cast. All on a fixed 2020 date, so the
    suite's clock never enters (the item-109 trap).
    - Reintroduce-the-bug runs: deleting the `ciCore = ciSav` restore
      fails 5 assertions; cooking dstAuto to 0 instead of is.fDst
      fails 2. calc.cpp itself ships unchanged in this increment --
      byte-identical, CRLF intact.
    - The casts run under SetNoPopupQt(), because a pole cast may warn
      and a warning is a modal box nothing will click -- the
      TestBadInputQt() hazard, third time it has mattered.
    - Suite 3138/0 (was 3127), clean under ASan. C2's restructure
      remains open and is now unblocked; when it lands, this group is
      the net that has to stay green.

113. **C2 taken, in the shape the code could take.** The full
    derive-into-locals the finding imagined is a measured no-go, with
    the evidence at the finding: cooked TT is read by
    ComputeVariables() and by AstroExpression hooks firing inside the
    cast (funTim/funDst/funZon/funLat read the CI macros), and clamped
    AA is a global input to a dozen matrix house functions. Taken
    instead: the ciSav pair is `Borrow bciCore(ciCore)` (any future
    early return restores -- the finding's recorded hazard), the
    typed/cooked contract is a comment at the cooking site naming
    every cooked-state reader, and one undocumented in-window
    corruption the audit turned up is gone.
    - **HouseTopocentric() smuggled radians through ciCore.** It
      passed its Polich-Page pole latitudes to CuspTopocentric() by
      assigning them to AA -- the user's typed latitude -- five times
      per cast, in radians, in a field whose unit is degrees,
      restoring after. Internally consistent, so no output bug, but
      the maintainer flagged it and it fell squarely under C2:
      CuspTopocentric() takes the pole as a parameter now and AA is
      written by nothing but the documented clamp.
    - **Nets**: byte-identical -v output across all 40 house systems
      (Swiss) plus 7 Matrix-backend runs, old worktree binary vs.
      new, pinned -qb chart. Switch trap recorded: `-bm`'s handler
      tail toggles fEphemFiles back on, so `_b -bm` quietly re-enables
      the ephemeris and diffs Swiss against Swiss; plain `_b` is how
      to reach the Matrix house path.
    - **A standing pin for matrix.cpp**, its first: the topocentric
      cusps at literal constants under the Matrix backend
      (cast-cooking group). It held alone and failed in the full
      suite -- TestAllMenuActionsQt fires all 338 menu items and
      leaves fFlip, fGeodetic, objOnAsc, objRot1/2 and szExpHou
      dirty behind it. Found by bisecting groups, then byte-diffing
      `us` before/after each fired action and mapping offsets to
      fields with `gdb -batch -ex 'ptype /o US'` on the ASan binary
      (it has -g; the test binary doesn't). The pin now borrows
      every cast-relevant knob it depends on, and fExpOff besides,
      which silences the hook class wholesale.
    - Falsified twice: swapping the P1/P2 poles fails the pin (in
      the full suite, where it has to hold); the item-112 sabotages
      still fail their assertions. Suite 3139/0 twice over, clean
      under ASan; win build and scenarios clean. CONVENTIONS'
      one-Borrow-per-deduced-type rule bit once, exactly as written.

114. **The second real-data session: the maintainer's config, the
    maintainer's charts, the live GUI.** Item 7's practice, executed
    with /data/med/astrolog.as (a 7.40-era settings file) and the real
    chart files beside it, driven through qtdrive plus console runs and
    a Wine cross-check. Verified working end to end: startup render
    with that config, chart-mode switching, a live Placidus recast off
    the House System menu, Set Chart Info carrying the loaded chart's
    data, an atlas lookup of "Austin, TX" returning real rows, Open
    Chart #2 through the native file dialog, the comparison wheel with
    both charts' sidebar blocks, Set Chart #2 Info, the Transits
    dialog, a .dat event chart, text and bitmap export to real files,
    and File/Exit returning status 0 four times out of four.
    - **A shared-core crasher, the session's reason to exist.**
      Exporting the text of a saved lunar-eclipse chart aborted the
      process: fortify caught `PrintHeader()` (charts1.cpp) formatting
      the chart's location plus seconds-precision coordinates through
      an 80-byte buffer — the file's atlas-produced location name is
      58 characters by itself ("Washington, Washington West, District
      of Columbia Co., DC"). The same pattern sat in the ciTwin block
      below it and in `PrintWheelCenter()`. All fixed with cchSzLine
      buffers plus `sprintf2` per CONVENTIONS' bounded-formatting
      rule; charts2's relation header was checked and is safe (its
      format string carries a precision). Nets: the console repro now
      completes byte-identical to the intended output, pinned-time
      text and graphics captures are byte-identical old binary vs.
      new, and a shared-core-fixes assertion drives both functions
      with 120-character names and locations. **Falsification took
      two attempts**: reverting only the buffer passed, because
      sprintf2 still bounds it — the fix is two layers and only
      reverting both (buffer and sprintf) reproduces the abort. The
      crash reaches Windows too (same sprintf, no fortify — silent
      stack corruption there), so the fix ships in both builds,
      unguarded.
    - **The GUI-automation driver had rotted silently.** Since the
      accelerator work, a QAction with a shortcut reports its
      accessible name with the shortcut appended ("Open Chart...\t
      Alt+o"), so qtdrive's by-name lookup missed every
      shortcut-bearing menu item — scenarios/objectsel.txt still
      passed only because that one item carries no shortcut. Also any
      label containing '#' ("Open Chart #2...") was misrouted into the
      positional role#n branch. Both fixed in tools/qtdrive.py, which
      also gained `key` and `typeraw` commands — the escape hatch for
      the native GTK file dialogs AT-SPI cannot see into (Ctrl+L, type
      the path, Return).
    - **A parity gap fixed**: both Open Chart dialogs now carry
      Windows' seven-filter list (.as, .aaf, .qck, .xml, .ics, Solar
      Fire .txt, all files) instead of .as-or-everything. The save
      dialogs already matched Windows' two-filter save side.
    - **Recorded, not changed**: the default astrolog.as is searched
      for in the executable's directory before the current directory
      (io.cpp FileOpen, upstream order), so running the repo binary
      from a directory with its own astrolog.as silently loads the
      repo's — reach a personal config with -i. The Chart menu shows
      "Alt+T" for Transits but the .rc accelerator table binds
      Shift+Alt+T there and gives Alt+T to the sidebar toggle — an
      upstream label/accel mismatch this port reproduces exactly
      (proven live in both builds; a windrive alt+t blanked the Wine
      sidebar before the shot, which is also why that screenshot
      confused a whole debugging pass). And the Transits dialog's
      initial fields are ciTran, frozen before command-line switches
      in both builds — with a config loaded via -i its zone shows the
      compiled default, and the dialog's Now button, which reads the
      live ciDefa, is the correct path.
    - The Wine cross-check also confirmed the two builds render the
      same wheel for the same chart and config, sidebar included.

115. **The long-strings battery, and the three star bugs it flushed
    out.** Item 114's crasher class -- a user string through a fixed
    line buffer -- is now pinned across the whole text chart surface:
    the `long-strings` group renders every mode in rgchartmode[] to a
    file with 120-character chart names and locations in place, 1.6s
    for all 35. Falsified by reverting both layers of the PrintHeader
    fix: the battery dies on the first vulnerable mode.
    - **Its first full-suite run found a different bug family.** Alone
      the group passed; after the full suite -- which leaves stars
      unrestricted -- ASan reported a global-buffer-overflow, and then
      two more on successive runs, all upstream-inherited reads of
      object-keyed tables (sized oNorm+1) by star indexes:
      ChartInfluence()'s -j0 stanza crediting `power1[rgObj1[star]]`
      (in upstream's nine copied stanzas too, D2's rework preserved it
      faithfully); InterpretEsoteric() reading rgObjRay[] where its
      neighbor five lines up already carried the i<=oNorm guard; and
      NCheckEclipseSolar()/Lunar() reading rObjDiam[] raw where their
      sibling RObjDiam() has always used FNorm(). Fixes follow the
      guards upstream itself used at Dignify() and charts1.cpp:1785.
    - **The influence one crashed outright**: `=U -j` (stars
      unrestricted, influence chart) bus-errors the pre-fix binary on
      every run and completes with sane 100.0%-total output after.
      Two debugging traps cost real time and are worth knowing: the
      crash is address-layout-sensitive, so it vanished under gdb and
      under -O0 and -g rebuilds -- ASan on the suite was the reliable
      witness -- and one "new binary still crashes" scare was a stale
      root-directory .o; the console build objects live in the repo
      root and do not rebuild just because the Qt objects did.
    - Uncovered on purpose, recorded here: the battery does not vary
      the -I interpretation axis, us.fSeconds beyond on, or
      relationship modes; InterpretLocation()'s rgObjRay[i] read at
      intrpret.cpp:293 is reachable only for objects with szMindPart
      text and stars have none, so it is guarded in practice but not
      in code.
    - Nets: suite 3176/0 (was 3140), clean under ASan; pinned text and
      graphics captures byte-identical for default (star-restricted)
      charts, so nothing changed for anyone not running `=U`; all four
      builds compile; win scenarios pass.

116. **B2 taken: the virtual filenames exist in one table.** The
    plain-copy names FInputData() accepts in place of a real file
    ("set", "__t", "__g", "__d") are one commented rgvirtfile[] table,
    with the three behavioral specials (nul, now, tty) and the
    "__1".."__6" slot pattern documented beside it, and -H's -i entry
    now lists every virtual name -- indented four spaces, past where
    registry_audit reads switch tokens, and verified clean against all
    six audits. Behavior identical by construction; the -i spot checks
    (nul, set, now, __d) and the full suite are the net.

117. **The menu sweep stops leaking the user's macros into the suite.**
    Three groups (custom-parse, objdef-set, objsel-glyph) went red with
    no code change at all: their preconditions say nobody has touched
    custom slot 1, and TestAllMenuActionsQt() fires the user's own macro
    menu items, several of which are `-M0 "-i /data/med/*.dat"` loads
    full of `-Yeb` redefinitions. Whether that dirties the slots
    depended on whether those files exist *outside the repository* --
    they had been missing from the macro paths on this machine, so every
    earlier run's macro loads failed silently and the suite stayed
    green; the moment the user restored them (reorganizing /data/med
    while the suite was running, as it happened) the sweep started
    really redefining slot 1 and the three groups reported on it. The
    sweep now snapshots the custom slots' identity (all four
    `rg*Swiss[]` arrays, both glyph tables, `szObjDisp`) and restores it
    after firing -- text, not pointers, for the strings, since a
    redefinition frees the clone a saved pointer would name, the same
    szObjDisp discipline TestObjSelGlyphQt() already documents.
    Diagnosed by bisecting group subsets down to menu-actions, then a
    temporary per-item probe naming the exact culprit (macro "YEBSet1").
    Two lessons written into QT_TESTING.md: the suite must not depend on
    files outside the repo, and two suites must never run concurrently
    (their shared $TMPDIR fixtures corrupt each other, which spent an
    hour looking like a regression). One loose end, recorded so a
    resurfacing has a starting point: a single full-ASan run in the
    leaking state reported a global-buffer-overflow, with no stack
    captured, that no run since the restore reproduces — if it comes
    back, start from a custom slot redefined by macro to a high
    asteroid number.

118. **B1's net: the import parsers' long-line behavior is pinned, and
    building the net caught five crashers.** REFACTORING.md B1 says the
    six file-format readers drift and to pin their truncation points
    with fixtures before consolidating them. The file-parsers group (11
    assertions) fixture-loads all five import formats through
    `FInputData()` plus a 2000-character switch-file line, and pins
    what each reader does past its own limit: a calendar SUMMARY keeps
    its first 246 characters; a Solar Fire name line past 254 poisons
    the whole file (its tail is eaten as the date line, so range
    validation rejects everything); an AAF line past 1019 splits and
    the tail's missing '#' rejects the file; the switch reader's
    realloc growth delivers long lines whole. None of that was written
    down anywhere before, and the consolidation must not move any of it
    by accident.
    Writing the fixtures crashed the program four ways before pinning
    anything — all upstream-inherited, all reachable from a user's file
    or command line, each found by the probe loop then frozen as a
    regression case:
    - `FProcessAAFFile()` assembled name and location fields into a
      cchSzMax buffer with unbounded sprintf; any AAF field over ~250
      characters smashed the stack. Both assemblies are `sprintf2` now.
    - `FProcessADBFile()` joined city and country, each individually
      capped at cchSzDef, into one cchSzDef buffer. Also `sprintf2`.
    - `NParseSz()` and `RParseSz()` copied their argument into a
      cchSzMax local with an unbounded loop — reachable from every
      switch argument and import field in the program (`-m
      Febr<300 chars>` crashed from the command line). The copies stop
      at the buffer now, so an overlong token parses by its head.
    - `FErrorValR()` formatted the out-of-range value itself through
      `FormatR()` into buffers no big double fits — 1e308 in %f style
      is over 300 characters — so *reporting* a bad value was a second
      crash, surfaced the moment the fixed RParseSz returned an
      astronomical value intact. szVal is cchSzLine and the assembly is
      `sprintf2` now; pinned by a 400-digit `-q` argument in the
      bad-input group.
    Falsified the way the house rule demands: with the io.cpp fixes
    reverted the group dies under the fortify checks before its first
    assertion. Suite 3188/0 (+11 file-parsers, +1 bad-input), clean
    under ASan; the Windows and console builds compile the same fixes,
    and the console binary was crash-tested directly with the long
    arguments. B1's remaining halves — the reader consolidation and the
    SF/calendar 254-vs-1020 mismatch — are still open, now safe to take
    behind these pins.

119. **B1 taken: the import readers exist in two helpers.** The getc
    loop that AAF, Astrodatabank and the JPL Horizons response parser
    each hand-rolled is `FReadSzLineSkip()`; the fgets-and-trim loop
    that Solar Fire, calendar and (minus the trim) Quick*Chart
    hand-rolled is `FReadSzLineTrim()`, both in io.cpp above the switch
    file reader. Each caller passes its own buffer and limit, so the
    per-format truncation points item 118 pinned are unchanged --
    including, for now, Solar Fire and calendar reading cchSzMax
    characters into a cchSzLine buffer, the mismatch the finding led
    with, kept byte-identical here so its fix can be a decided change
    of its own. The switch-file reader stays hand-written on purpose
    (realloc growth is its own policy, documented at the helpers), as
    does FInputData's format-detection peek. Net: an 11-fixture
    differential -- every import format, control and long-line variants
    both, driven through the console binary before and after,
    byte-identical -- plus item 118's pins and the full suite at
    3188/0; the Windows build compiles the same sources. The rebuild's
    -Wformat-overflow noise also put atlas.cpp's zone-error paths on
    the record as the same overflow class (szLine formatted into
    smaller buffers, six sites); recorded at B1, deliberately not taken
    here.

120. **B1 closed: Solar Fire and calendar lines get their whole buffer.**
    Both parsers declare `szLine[cchSzLine]` and read it with
    `fgets(..., cchSzMax, ...)` -- a 1020-byte buffer fed 254 bytes a
    line, the mismatch B1 led with, which silently split every line
    between 255 and 1019 characters. The buffer's declared intent wins:
    both call sites now pass cchSzLine. Concretely, a 400-character
    calendar SUMMARY used to truncate at 246 and now arrives whole, and
    a 300-character Solar Fire name line used to poison its entire file
    (the split tail was consumed as the date line, so range validation
    rejected everything) and now loads. Past the real 1019 limit each
    format's old behavior still holds and stays pinned, by two new
    over-limit cases beside the updated ones. Net: 4 of the pins fail
    with the two-token change reverted; suite 3190/0; the 11-fixture
    console differential changes in exactly the two files it should
    (cal-long, sf-long) and is byte-identical in the other nine; the
    Windows build compiles the same fix. With this, B1 is closed:
    net (118), consolidation (119), and the decided mismatch fix, with
    atlas.cpp's zone-error paths left recorded at the finding as the
    class's known remainder.

121. **The atlas zone-error paths join the bounded-formatting rule.**
    Item 119's rebuild flagged them; this takes them. All 21 sprintf
    sites in the four `-YY` payload loaders' error paths (atlas, zone
    rules, zone changes, zone links -- each formats the offending
    254-char szLine or a name from it into szErr or szAbb) are
    `sprintf2(S())` now, plus the two compositions in
    DisplayTimezoneChanges() the same warning flagged once the rest
    were quiet. Reachable only from an edited timezone/atlas data file,
    so lower stakes than item 118's five, and the net is accordingly
    lighter: -Wformat-overflow count is zero across the console build
    where it flagged all of them, all three builds compile, suite
    3190/0 with the atlas-sink and ephemeris groups exercising the real
    loaders. Deliberately no corrupt-file fixture: the loaders
    deallocate and replace the process's live timezone tables on entry,
    so a bad-data test would destroy suite state for every later group
    -- item 117's leak class by construction. With this, the B1
    overflow class has no known remaining member.

122. **T2 step (1) taken for the esoteric tables, and the survey found
    its crasher.** The rulership group's machine-checked-encoding
    treatment (item 64) now covers what it skipped: exalt[] all signs
    with none spelled 0, rgObjRay[] all rays 1..7 or 0, every
    rgSignRay[] digit-string made of valid digits, and the derived
    rgSignRay2[] rows each totalling 420 -- the proportion base the ray
    charts divide by. Surveying that last encoding found the bug the
    theme predicts: `-Y7C` range-checks the composed number (1..1234567)
    rather than its digits, so `-Y7C 1 1 8 8 -7` handed EnsureRay() a
    list with no valid ray digit, c stayed 0, and the first esoteric
    chart died on 420/0 -- upstream-inherited, both builds, reachable
    from the command line, a settings file, or Windows' own dialog.
    EnsureRay() now leaves such a row zero, meaning no rays apply,
    which the consumers already handle. Falsified: without the guard
    the new group's regression case dumps core. Suite 3195/0 (+5
    esoteric-tables); Windows build compiles the same fix.

123. **C6 closed: the chart position rings' ownership is written down.**
    CONVENTIONS.md gains "Chart position rings (cp0..cp6)", verified in
    code rather than transcribed from memory: cp0 is the working ring
    and is "the chart" (planet/planetalt/ret/chouse and friends are
    macro aliases into it, refilled wholesale by every CastChart());
    CastRelation() is the one systematic writer of cp1..cp6, casting
    each ring from *rgpci[i] plus its szWheel[i] switches and then
    composing cp0 from the rings per us.nRel; the -r switch handler
    additionally seeds cp1/cp2 from cp0 so -o0 position files can be
    relationship halves; and the time searches use cp1/cp2 as scratch
    and restore only cp0, so those rings are not a relationship's after
    a search. The incident that motivated the finding (relationship
    charts losing their mode on recast, fork-fixed and pinned by
    TestRelationshipModeQt) anchors the section. Documentation only; no
    code change.

124. **T2 step (2): the index domains have names a signature can say.**
    `SIGN`, `OBJ`, `HOUSE`, `ASPECT`, `RAY` are documentation typedefs
    for int in astrolog.h beside the domain constants -- the compiler
    enforces nothing, which is the step the theme chose: the enforced
    version is step (3), explicitly the maintainer's call. Introduced
    the Borrow way: one home, the rule in CONVENTIONS.md ("new and
    touched signatures use them; convert opportunistically, never as a
    sweep"), and eight exemplar signatures converted across three
    domains -- Dignify(OBJ, SIGN), the SzAspect pair, the
    ObjOrbit/ObjMoons/RObjDiam family (ObjOrbit's *return* is an OBJ
    too), and SetObjGlyphNoneCore/SetObjDisp. One mislabeling trap
    written down where it was nearly stepped in: ComputeHouses(int)
    takes a house *system*, not a house index. Net, P7's own:
    a pure documentation change must not move object code, and all 31
    console objects checksum byte-identical before and after; suite
    3195/0; Windows build compiles.

125. **T2 step (3), phase 1: the incident tables enforce their index
    domain.** SIGT and OBJT (astrolog.h, explicit constructors) tag the
    two domains, and the 16 rulership, exaltation and ray tables became
    checked tables (TBLSIG/TBLOBJ/TBLSIGRAY) whose subscript demands
    the tag: `rules[SIGT(i)]` compiles, while `rules[OBJT(i)]`,
    `rules[i]` and `ruler1[SIGT(i)]` are compile errors -- proven with
    a four-way test compile. Item 38's bug class cannot be written
    silently at these tables again. Scope held deliberately at this
    family: full typing of planet[] and friends (775 references, the
    arithmetic and varargs idioms) stays a separate maintainer
    decision, recorded at the theme.
    The churn, measured: 17 files, +264/-200; 170 tagged subscripts (93
    SIGT, 77 OBJT), each placed after reading its loop's domain; eight
    same-domain-generic consumers converted to typed-table pointers
    (RULERSYS, the suite's rgfam, RgRules() and its four users,
    KvHouse, AdjustRulership, NSwRulershipCore, InitColors); the two
    -Y7 registry rows point at .rgn, the one deliberately unchecked
    boundary, where the registry's own lo/hi validation applies.
    Dividend: three sites turned out to index sign tables with a
    *house* -- the natural-sign identification, previously invisible,
    now spelled SIGT(inhouse[i]) with a comment at each site.
    defaults_audit.py learned the checked declaration shape and was
    re-falsified (a shortened ruler2 still trips both legs). Nets:
    suite 3195/0; console and Windows builds; switch matrix 14,378
    lines byte-identical against a HEAD worktree build -- after two
    environmental normalizations worth remembering: a deep worktree
    path truncates the ephemeris path and *changes lookups*, so the
    baseline must build in a short path, and error text spells the
    invocation path absolute-vs-relative; influence matrix identical;
    all six audits clean.

126. **The T2 enforcement campaign is written down for hand-off.** At
    the maintainer's request (switching to a lighter model for the
    mechanical remainder), REFACTORING.md gained "The T2 enforcement
    campaign (step 3) -- state, recipe, ledger": the seven hard rules
    E1 paid for (tables only, tag-is-a-claim, element-variant naming,
    .rgn boundaries, the audit dims map, per-file line endings, one
    family per commit), the nine-step recipe with the exact
    short-path-worktree matrix procedure, and a ledger with two
    pending increments (E2 test-build range asserts, E3 the aspect
    family, ~131 refs measured), one optional (E4), and four families
    closed by written verdict -- including the planet[] core, which
    stays maintainer-gated. Done-when is explicit. Docs only.

127. **T2 increment E2: the checked tables range check themselves under
    the test build.** The compile-time half (item 125) stops a *sign*
    index reaching an object table; it says nothing about an index that
    is the right domain and still off the end -- item 115's shape, a
    star number arriving where an oNorm table was expected. The three
    checked subscripts now carry `AssertIndex(i.n, cSign/oNorm)` inside
    `operator[]`, so that read aborts wherever the suite reaches it.
    astrolog.h only, 23 lines.

    Three things worth keeping:

    - **The assert has to be the C library's.** The codebase's own
      `Assert()` is `#define Assert(f)` unless `DEBUG` (extern.h:419),
      and `DEBUG` is not set by any makefile here -- writing the
      obvious thing would have compiled clean and checked nothing. So
      `<assert.h>` directly, included under `#ifdef QTTEST` beside the
      other conditional headers, with `AssertIndex` defined empty
      otherwise.
    - **It costs the shipped program nothing, and that is provable
      rather than argued.** Every line is inside `#ifdef QTTEST`, which
      only Makefile.qt.test and Makefile.qt.asan define. Baseline built
      from HEAD in a short-path worktree: all 31 console objects
      byte-identical by md5, and `astrolog` itself `cmp`-identical.
      That subsumes the recipe's switch-matrix differential instead of
      approximating it -- an identical binary cannot behave
      differently -- so step 7 now records the shortcut for any future
      release-invisible increment.
    - **Falsified five ways.** The probe was temporarily rewritten to
      subscript past the end and below zero on each of the three table
      types -- `rules[SIGT(cSign+1)]`, `rules[SIGT(-1)]`,
      `ruler1[OBJT(oNorm+1)]`, `ruler1[OBJT(-1)]`,
      `rgSignRay2[SIGT(cSign+1)][1]` -- and each aborted with SIGABRT
      naming its own struct and line, while the in-range control
      returned a value and printed `survived`. A range check that never
      fires is indistinguishable from one that is compiled out, which
      is exactly the trap the first bullet describes.

    Nets: suite 3195/0 with the asserts live, so nothing the suite
    reaches was already indexing out of range; ASAN suite clean too
    (Makefile.qt.asan defines QTTEST, so it gets the asserts for free);
    console, Qt release and Windows builds clean; six audits clean;
    the three generated tables in sync. `CHECKED_TABLE_DIMS` in
    defaults_audit.py needed no entry -- E2 adds no new checked type,
    only behaviour to the three that exist.

128. **T2 increment E3: the aspect family enforces its index domain.**
    `ASPT` and four checked table types (`TBLASP` int, `TBLASPR` real,
    `TBLASPB` byte, `TBLASPK` KI) put the aspect tables behind the same
    door E1 built for the rulership family: `rAspOrb[ASPT(i)]` compiles,
    while `rAspOrb[SIGT(i)]`, `rules[ASPT(i)]`, `rAspOrb[i]` and even
    `ASPT a = i;` are all compile errors -- proven five ways with a
    scratch TU. Eight tables converted: rAspAngle, rAspAngleDef,
    rAspOrb, rAspInf, ignorea, ignoreaMem, kAspA and kAspB.

    Measured: 24 files, +207/-153, 139 tagged subscripts across 19
    files, each placed after reading its loop. Four boundaries took
    `.rgn` -- three switch-registry rows (-YAo, -YAa, -YjA, -YkA, the
    `&rAspAngle[0]` and bare-`kAspA` spellings both) and
    `InitRestrictions()`'s `CopyRgb` pair.

    Four things worth keeping:

    - **The two accessor macros carry the tag, and that is a decision,
      not a shortcut.** `FIgnoreA(a)` and `AdjustAspectCount()` are
      aspect predicates by contract, so tagging inside them keeps the
      arithmetic idiom at the call sites. The price is that rule 2 has
      to be paid at the callers instead: all eight `FIgnoreA()` sites
      were read, and all eight are aspects. `FValidAspect()` turns out
      to be `FBetween(asp, 0, cAspect)` -- exactly E2's assert range --
      so the AstroExpression entry points are checked twice over.
    - **The ledger's cAspect2 trap is real and sits two lines apart
      from its own counterexample.** In `PrintGridCell()` and
      `ChartAspect()` the *same variable* indexes an aspect table and
      then, after a `+= cAspect` or `+ ...*cAspect2`, the larger
      display tables. Tagging by pattern would have been wrong in one
      direction or the other at four sites; reading the two lines
      settles it every time. `szAspectDisp[]` and kin stay plain
      arrays, per the ledger's verdict.
    - **kAspB was added to E3's scope.** The ledger listed seven
      tables; kAspB is kAspA's display-adjusted twin, same domain, same
      dimension, and 15 more subscripts -- 8 of them
      `kAspB[grid->n[i][j]]`, which is item 38's exact shape. Leaving
      the twin untyped beside the typed original is the arrangement
      that confuses the next reader, so it went in the same commit.
    - **The differential had to be rebuilt before it proved
      anything.** Object code is *not* identical here (splitting the
      shared declarator lines moves symbols), so E2's shortcut does not
      apply and the real matrix was needed: switch matrix 14,378 lines
      and influence matrix 3,426 lines, both byte-identical. Those
      cover the switch surface, not rendering, so an aspect-surface
      chart differential was added on top -- 45 text invocations plus 7
      graphics renders, 23,716 lines and 36MB, byte-identical by `cmp`.
      Its **first version was worthless**: a malformed `-qb` made every
      one of the 45 runs print the same parse error, and it "passed"
      identically on both binaries. Checking that the harness is
      sensitive to what it claims to test -- widening an orb, changing
      an aspect colour, changing the aspect count each move the capture
      -- is what caught that, and `diff` on chart output is no good
      either: the escape sequences make it report "binary files
      differ" and print no `<`/`>` lines, so a naive line count reads
      as zero differences. Use `cmp`.

    Nets: suite 3195/0 and ASAN clean, both with E2's range asserts
    live on the new types, so no tag was refuted at run time; console,
    Qt release, Qt test and Windows builds clean; six audits clean;
    three generated tables in sync. defaults_audit.py learned all four
    new types and was re-falsified against rAspOrb -- both the count
    and value legs trip -- and its type alternation now sorts
    longest-first so `TBLASP` cannot shadow `TBLASPR`.

    One loose end, left open deliberately: a single ASan run reported a
    `global-buffer-overflow` and six further runs of the same binary
    would not repeat it, so no trace was captured. It is not on a
    checked table (E2's asserts are live under ASan and would have
    named it), and the fault's shape points at an intercepted libc
    call over a global rather than a subscript. Recorded in
    QT_TESTING.md's ASan section with what is known; not worth looping
    the suite for.

129. **T2 increment E4 closes the campaign, and its first render found
    a live out-of-bounds read.** `RAYT` and four checked types
    (`TBLRAY` int, `TBLRAYK` KI, `TBLRAYV` KV, `TBLRAYSZ` the string
    variant) cover kRayA, kRayB, rgbbmpRay, szRayName and szRayWill;
    iCnstlZodiac becomes a plain `CONST TBLSIG`, no new type needed.
    44 tagged subscripts, 17 files. Enforcement proven six ways, the
    aspect tag included: `rgbbmpRay[ASPT(i)]` is a compile error now
    that two tags exist to confuse.

    **Two extents share one domain, and that is the point.** The colour
    tables run 0..cRay+1 -- the extra slot is an "all Rays" aggregate
    that `InitColors()` fills and the ray ring draws -- while the name
    tables stop at cRay. Each struct asserts its own extent, so handing
    the aggregate index to szRayName is caught rather than read.

    **The bug.** `rgSignRay[]` packs up to three Rays as decimal digits,
    and `-Y7C` range checks the *composed* number (1..1234567), not its
    digits. `EnsureRay()` already knows this and skips a digit outside
    1..cRay (work log item 122 hardened it after an empty list divided
    by zero). `DrawFillWheel()` did not: `rgbbmpRay[n%10]`,
    `[n/10%10]` and `[n/100]` index a 9-slot table straight from user
    data, and `n/100` is not even a single digit -- for the largest
    accepted value it is 12345. Tagging those three sites made the
    claim explicit, and the very first render tested it:

        astrolog -Y7C 1 1 999 -Xv 6 -Xo out.bmp
        Assertion `(i.n) >= 0 && (i.n) <= (7+1)' failed.

    Confirmed pre-existing and not the conversion's doing: the same
    invocation on a HEAD build under ASan reports
    `global-buffer-overflow ... READ of size 8` at xcharts0.cpp:695,
    through DrawWheel/XChartWheel/DrawChartX. Shipped, upstream's, and
    reachable from two documented switches. Fixed in its own commit
    (item 130) so it can be offered upstream.

    **Two traps cost real time getting there**, both worth knowing.
    Reproducing it needed the *right invocation*, and three separate
    things made a wrong one look like "not reachable": `-Xw` takes
    arguments (`<hor> [<ver>]`), so `-Xw -Xo file` eats the output
    switch and the error names some later switch entirely; a console
    binary built at the scratchpad's deep path truncates the ephemeris
    path and changes lookups; and `_X` -- the flag that keeps a console
    run from opening a window -- also turns off the graphics the render
    needs, so it must be dropped when `-Xo` is writing a file. Second:
    building the scratch ASan binary with `make NAME=... CPPFLAGS=...`
    put sanitized objects in the repo root, because the console
    Makefile has no separate object directory. The next ordinary build
    failed to link. `make clean` first, and expect to clean after.

    **lonCnstlZodiac stays plain, by verdict.** One subscript,
    dimension cSign+2 where the +1 is a real thirteenth boundary, so it
    would need a bespoke type for a single site. Measured and recorded
    rather than converted -- which the ledger allows and which is the
    honest answer here.

    Nets: suite 3195/0 with the asserts live; console, Qt release, Qt
    test and Windows builds clean; switch matrix 14,378 lines and
    influence matrix 3,426 identical; a new ray-surface chart
    differential -- 19 charts, 10,442 lines, 5 renders including all
    four `-Xv` ray fills -- identical by `cmp`, and sensitivity-checked
    against a ray colour and a sign Ray change first. Six audits clean;
    defaults_audit.py learned the four new types and was re-falsified
    on kRayA, both legs. **T2's done-when is met: every table family
    that has ever shipped an incident is behind a tag.**

130. **The Ray wheel fill reads a digit that names no Ray.** The bug
    E4's tag exposed, fixed in its own commit so it can be offered
    upstream -- it is upstream's, in shared core, with no `QT` guard
    anywhere near it.

    `rgSignRay[]` packs a sign's Rays as decimal digits, and `-Y7C`
    range checks the composed number (1..1234567) rather than each
    digit. `EnsureRay()` has known that since item 122 and skips a
    digit outside 1..cRay. `DrawFillWheel()` did not: it indexed the
    nine-slot `rgbbmpRay[]` with `n%10`, `n/10%10` and `n/100` straight
    from that user data -- and the third is not a digit at all, being
    12345 for the largest accepted value. `KvRayDigit()` now applies
    EnsureRay's rule at the read, mapping a digit that names no Ray to
    the zero this code already uses for "absent".

    **What actually changes, measured rather than asserted.** For every
    valid Ray list nothing moves: the switch matrix and the ray-surface
    chart differential are byte-identical across the fix. Only lists
    containing the digit 8 render differently, and that is the point --
    8 is not a Ray, but slot 8 is the "all Rays" aggregate colour, so
    the old code silently painted a sign with it. Now it reads as
    absent, which is what EnsureRay() already believed. The genuinely
    out-of-range lists (999 and kin) happen to render the same as
    before, because whatever followed the array read as zero: **the
    symptom was invisible, which is how this shipped for years. The
    defect was the read.**

    The regression test (`ray-digit-fill`, 7 assertions) renders the
    wheel with an empty list, a valid one, three all-invalid ones and
    the maximum, and pins each against the empty or two-Ray render. Two
    things about it are deliberate. It has a leg asserting that a
    *valid* list renders differently from an empty one -- without that
    the whole test would pass on a build that had stopped filling by
    Ray entirely. And its first version was wrong in a way worth
    keeping: it assumed 1234567 was an all-invalid list, when its low
    digits are Rays 7 and 6, so the test failed and the *code* was
    right. Falsified by reintroducing the bug, which aborts on E2's
    range assert -- a regression here is a SIGABRT, not a FAIL line,
    and the test says so in a comment.

131. **The third real-data session, and the divergence that had
    quietly reverted.** Item 7's practice again, with the maintainer's
    config and chart files. Two ASan sweeps with E2's range asserts
    compiled into a console build came back clean -- 625 text-chart
    runs (25 modes x 25 real charts, 600 producing charts) and 275
    graphics runs, every one writing a bitmap, zero sanitizer or assert
    hits. That included `-Xv 1`..`-Xv 7`, so the Ray wheel fill ran
    against real composed Ray lists: item 130's code on real data.

    **The finding was in the GUI, not the calculation.** Setting /
    Display Settings' "Number of Aspects to Include" could be *lowered
    but never raised* -- a one-way ratchet that silently did nothing.
    `DlgDisplay`'s store kept the loop that restricts aspects above the
    new count but had lost the one that un-restricts below it, so
    `AdjustAspectCount()` recomputed the count straight back down from
    the restrictions. Restored, with the ordering that makes it work
    (both loops before `us.nAsp = na`) spelled out at the site.

    Three things worth keeping:

    - **Not a regression from this week.** `git log -L` on those four
      lines says commit `3c6c55a` added the dialog with the loop
      correct -- it saved the old count in `naOld` -- and `bf92b9e`, a
      transcription pass, deleted `naOld` and the loop together. The E3
      commit touched the surviving line only to add its domain tag.
      Checking that before writing anything is the difference between a
      fix and a fix plus a wrong story.
    - **The plan claimed the opposite, in writing.** Section 8.12
      recorded this as a deliberate divergence where "Qt saves the old
      value first, so it works", flagged so it would read as a choice.
      It had been false since `bf92b9e`. The lesson is narrow and
      general at once: **a divergence documented but not tested is a
      divergence waiting to revert.** The new `aspect-count` group is
      the guard, falsified two ways -- deleting the loop fails all five
      assertions, and reproducing Windows' ordering (`us.nAsp = na`
      before the loop) fails all five as well, which is what proves it
      guards this divergence and not merely "some loop".
    - **The other route was fine, and checking that mattered.** Ticking
      an aspect's box in Aspect Settings does un-restrict, confirmed
      live by reading the count back afterwards. So the defect narrowed
      to one control rather than to aspect restriction generally.

    Method notes, all of which cost time: `qtdrive.sh run` takes
    `--args` exactly as `tree` does, and without it the app comes up on
    the *repo's* astrolog.as, so a real-config test quietly measures
    the wrong program -- the tell was a field reading 5 where the
    config says 9. `expect-value` on a check box returns its label, not
    its state, so a checkbox assertion has to go through an observable
    the program computes; here that was the aspect count itself. Set
    Colors is in the **View** menu, not Setting. And piping a long
    sweep into `head` kills it by SIGPIPE partway: the first graphics
    sweep "passed" over 11 of 25 files that way.

    Nets: suite 3207/0; console, Qt release, Qt test and Windows builds
    clean; six audits clean.

132. **The divergence list gets tests, and two of its five rows turned
    out to be wrong.** Item 131 found a documented divergence that had
    silently reverted; this is the pass that stops the class. The rule
    now at the head of "Known divergences from Windows": every
    behavioural divergence names the test that holds it, falsified
    *against the Windows behaviour specifically*.

    Why the class exists at all is structural and worth stating once.
    The four `rc_*_audit.py` scripts all compare this port **against**
    `astrolog.rc`, so anywhere it intends to differ from Windows is
    outside what they can see by construction. Divergences were the one
    body of behavioural claims with no mechanical check of any kind.

    Testing the five table rows resolved three without a decision being
    needed:

    - **Display Settings' aspect count** had reverted (item 131). Now
      fixed in *both* builds -- `wdialog.cpp` too, at the maintainer's
      direction, so upstream can take it -- which means it stopped being
      a divergence and moved to "Features this fork adds to both
      builds".
    - **Atlas City Coloring** claimed the port writes `gs.fLabelCity`
      where Windows writes `gs.fLabelAsp`, calling that an upstream
      typo. The note was wrong, not the code: `-H` documents
      `-XL[1-5]` as setting "how to color cities (when -XA is on)", and
      `xcharts0.cpp:2088` and `xcharts1.cpp:174` both read `fLabelAsp`
      for exactly that; `-XL` is whether cities appear at all. Taking
      the row's advice fails two assertions of the new group. Row
      deleted with the measurement.
    - **The restriction checkbox sense** matches Windows and always
      did since 8.9, so it is a historical note about older Qt builds
      rather than a live divergence, and `dialog-buttons` already pins
      the sense.

    Two rows keep their behaviour and gained guards -- Daylight
    Autodetect surviving the chart info dialog, and the IBM
    line-drawing adjustment not being copied. One, the command line
    dialog's `us.fLoop`/`is.fMult` save-restore, is recorded as
    **untested**, because its only observable is a typed line that
    starts a multi-chart run and the in-process suite cannot drive
    that. Saying so beats letting it look covered.

    **The line-drawing test took three drafts, and each failure was the
    same shape.** It first counted CP437 rule bytes in a rendered aspect
    grid. That passed alone and failed in the full run, because
    `TestAllMenuActionsQt()` fires 338 items and leaves `us.fAnsiChar`,
    the unrestricted object set and `us.nCharset` wherever they land --
    and the grid's size is the object count while `-Ya` encodes the same
    rules as one byte or three. Pinning the charset to `ccIBM` then made
    it fail *alone* as well. The third draft stopped hunting for
    characters and rendered the same grid twice, with `gs.nFontTxt` off
    and on, demanding the bytes match: that is the actual claim, and it
    is immune to every one of those inherited settings. Widening the
    `#ifdef WIN` to QT makes 3,930 bytes differ.

    Also: the first version of this group ran the grid render inside the
    dialog tests and aborted the suite several groups later with
    "invalid stdio handle" -- calling `Action()` needs
    `TestLongStringsQt()`'s whole prologue (no-popup, `Borrow` on
    graphics/progress/relationship) and its epilogue (chart state put
    back, `CastChart(1)`). It is its own group beside that test for the
    same reason.

    Nets: suite 3213/0; console, Qt release, Qt test and Windows builds
    clean; six audits clean. One run in the middle of this work aborted
    with glibc's "buffer overflow detected" and then passed twice --
    the same intermittent fault ASan reported during item 129, now
    seen by a second detector, which narrows it to a formatting or copy
    overrun rather than a subscript. Still open, recorded in
    QT_TESTING.md's ASan section; not chased, at the maintainer's
    direction.

133. **Hunting the intermittent found two other bugs, deterministically.**
    Asked to try for the intermittent overflow again, the useful move was
    not more suite runs -- 17 under gdb found nothing -- but pointing a
    sanitizer at a harness that is already exhaustive. **`tools/switch-matrix.sh`
    under a console ASan build reported two, on its first run:**

        make clean
        make NAME=/tmp/ha CPPFLAGS="-DQTTEST -fsanitize=address -g -O0 \
          -Wno-write-strings -Wno-narrowing -Wno-comment" \
          LIBS="-fsanitize=address -lm -lX11 -ldl" -j4
        make clean && make -j4          # the objects are shared; see the traps
        ASAN_OPTIONS=detect_leaks=0 tools/switch-matrix.sh /tmp/ha

    Both are upstream's, and both are now fixed:

    - **`ChartSector()` read one past `rgc[]` and `pluszone[]`**
      (charts1.cpp). `GFromO(o)` is `(rDegMax - o)/10`, so a position of
      exactly 0 gives 36.0 and `sec = 37` -- one past tables that hold
      `cSector+1` entries indexed 0..36. The graphics twin already knew:
      `xcharts0.cpp`'s gSector branch carries the same arithmetic with a
      wrap and a comment explaining it. The text path never got it, so
      it also printed sector 37, and 19 and 13 in the 18- and 12-sector
      columns, where all three should read 1. Reached by any object
      still sitting at 0.0, not only one truly at 0 Aries.
    - **`-YXDD` freed or overwrote a compiled-in glyph** (switch.cpp).
      It copied through `FCloneSz()`, which is `fDestConst = fFalse` --
      "the destination is heap owned", so reuse its buffer if the source
      fits and free it otherwise. A glyph still at its default is
      neither. The sibling branch handling `-YXD`/`-YXD1` has always
      passed the guard; this one never did, going back to the original
      `xscreen.cpp` case the M4/M5 migration moved verbatim.
      **`astrolog -YXDD 5 6` segfaulted the release build** -- the plain
      switch matrix prints "Segmentation fault (core dumped)" at HEAD
      and a settings dump after, which is the whole behavioural diff for
      this increment.

    **No unit test for the glyph one, deliberately.** A first attempt
    passed with the bug reintroduced, and an indiscriminate test is
    worse than none, so it was deleted rather than committed. The
    standing net is the matrix itself: the invocation is already in it,
    and at HEAD it crashes. The ASan recipe above belongs in the
    pre-release checks, not the pre-commit ones -- one run, two real
    bugs, in a harness that had been run dozens of times without one.

    Not the intermittent, though: that one ASan called a *global*
    buffer overflow and this pair are stack and heap. Still open.

    Two method notes. The matrix pipes each run's stderr through
    `head -2`, so an ASan report arrives decapitated -- it names the
    invocation and nothing else, and the trace has to be got by
    re-running that one invocation directly. And running the Qt suite
    4-way parallel to hunt faster does not work: `long-strings` and the
    new `line-drawing` both write a fixed filename under `TMPDIR`, so
    concurrent runs clobber each other and fail 3-9 assertions that have
    nothing wrong with them.

    Nets: suite 3213/0; console, Qt release, Qt test and Windows builds
    clean; six audits clean; the matrix ASan-clean where it reported two
    findings before, and its only behavioural diff the crash that stopped
    happening.

134. **The graphics surface under ASan: 254 renders, five more
    out-of-bounds bugs.** Item 133 sanitized the *switch* matrix, which
    drives the -X family but sends stdout to /dev/null -- so it covers
    the parse and almost none of the drawing. This sweep renders: every
    graphics chart mode bare, every graphics option on a wheel and on a
    globe and a world map, and each of the other output writers, all to
    a file under a console ASan build. 254 invocations, 12 reports,
    five distinct defects, all upstream's and all fixed. It went from
    12 hits to 0 in four rounds, each round's fix uncovering the next.

    **Three are one mistake made three times: a bounds guard that is
    present but sequenced after the access it guards.**

    - `FProper()` (xcharts2.cpp:81), `EnumMoonsRing()` twice (302, 323):
      each wrote `ignore[objP] || !FHasMoon(objP)`. `ObjOrbit()` answers
      **-1** for a body that orbits nothing and `FHasMoon()` *is* the
      `>= 0` test -- so putting it second reads `ignore[-1]`, one byte
      below the array, which ASan names exactly. Reordering is the whole
      fix. `-X8` on a wheel was enough to reach all three.
    - `WriteXBitmap()` (xdevice.cpp): `BmGetXY(x+i, y)` was fetched
      before the `(x + i < gs.xWin)` test in the same expression -- `^`
      binds tighter than `&&`, so the pixel was read and only then
      discarded, running off the end of the final column group of every
      row. Heap overread on every XBM write.

    These three are the shape T2's theme predicted and item 37 first
    recorded: a "none" value of -1 used as a subscript. They are outside
    T2's enforcement surface because `ignore[]` is the object-domain
    core, the row that stays maintainer-gated.

    **The fifth is a long string into a fixed buffer**, item 114's class
    again: `WriteXBitmap()` did `sprintf(szT, "%s", szName)` with
    `szT[cchSzDef]` and `szName` the whole output path -- a 95-byte write
    into 80. It now finds the path's last component in `szName` itself
    and copies only that, bounded. **This crashes the release build**:
    `-Xbn`, `-Xbc` and `-Xbv` abort outright for any output path over
    about 79 characters, which a deep directory reaches easily.

    Behaviour is unchanged everywhere it did not previously crash. All
    three `ignore[-1]` sites already continued past the object either
    way -- only the read was illegal -- and the `BmGetXY` reorder yields
    the identical bit, since out of bounds scored 0 before and after. A
    12-case render differential against HEAD is byte-identical on the
    seven cases HEAD survives, and the switch matrix is identical.

    **Not the intermittent.** That one ASan called a *global* buffer
    overflow; of these five, three are global but need `-X8`, which the
    suite does not set, and nothing in qttest.cpp reaches
    `WriteXBitmap()` at all. Checked rather than assumed, because a
    fortify abort on a long path was a tempting match for the observed
    symptom.

    Nets: suite 3213/0; console, Qt release, Qt test and Windows builds
    clean; six audits clean; graphics sweep 254/0 where it reported 12.

135. **The object core gets a range guard, and the gated question
    turns out to have been the wrong one.** Taken at the maintainer's
    direction on the one row T2 left for their decision. Measuring it
    first changed what the increment should be.

    **A domain tag would not have caught the incidents that motivated
    this.** All three of item 134's bugs were `ignore[-1]`, and
    `ignore[OBJT(-1)]` compiles perfectly well: a tag is a claim about
    which *domain* an index came from, and says nothing about its
    *range*. What catches -1 is the range assert -- and that turns out
    to be **separable from tagging**, which is the whole finding here.

    `GRDOBJB` takes a plain `int`, asserts `0..cObj` under `QTTEST`,
    and is otherwise an array. So converting `ignore` and `ignore2`
    changed **none of their 338 subscript sites** -- the entire cost was
    41 raw-storage boundaries taking `.rgn` (CopyRgb/sizeof pairs, two
    registry rows, the restriction dialogs' by-pointer array selection).
    Compare E1: 170 subscripts by hand for the tagged equivalent.

    **Proven by falsification, and the proof is the point.** Reverting
    item 134's `FProper()` fix makes a plain `-DQTTEST` build abort on
    `-X8` with `GRDOBJB::operator[]: Assertion (i) >= 0 && (i) <=
    (cObj) failed` -- no sanitizer, no ASan sweep, no luck required.
    That is the mechanism that would have caught all three of item
    134's bugs the moment any test reached `-X8`.

    Nets: suite 3213/0; console, Qt release, Qt test and Windows builds
    clean; switch and influence matrices identical; a 10-case render
    differential identical; six audits clean after defaults_audit.py
    learned the `GRD*` declaration shape, re-falsified on a shortened
    `ignore`.

    **What this leaves.** O2 -- planet[]/chouse[] and the rest of the
    objMax family -- is the same mechanism applied mechanically, and is
    now a small job rather than the multi-session one item 125 measured,
    because the 1,000-odd subscripts do not move. The only real work is
    that `planet`/`chouse` are `cp0.obj`/`cp0.cusp`, members of `CP`, so
    the guard lives in the struct and the 16 `cp*.obj`-as-pointer sites
    take `.rgn`. **Domain tagging the object core is no longer the
    gated question**: it is closed pending evidence, and the evidence it
    waits for is a *cross-domain* incident here, of which there has
    never been one -- every incident in this family has been a bad
    value, not a wrong domain.

136. **O2: the object core's guard reaches the whole chart, and found
    a bug on its first run.** `GRDOBJR`, `GRDOBJI` and `GRDSIGR` over
    `CP`'s ten arrays -- obj, alt, dir, diralt, dirlen, dist, cusp,
    cusp3, house -- plus `force` and `kObjA`. That is roughly a thousand
    subscripts, `planet[]`/`chouse[]`/`ret[]` and the rest of the
    aliases included, and **not one of them changed.**

    The entire cost was eleven boundary sites and three signatures. The
    signatures are the interesting part: `GetAspect()`, `GetParallel()`
    and `GetDistance()` took `CONST real *`, so every caller decayed a
    guarded table into a bare pointer. Taking `CONST GRDOBJR &` instead
    means no call site changes *and* the guard follows into the callee
    -- E1's rule 1 exemplar, applied where it saves work rather than
    costs it. `DrawSymbolRing()` likewise.

    `cusp`/`cusp3` are the sign domain inside an object-domain struct
    and needed their own bound, which is the one thing here that reading
    the struct rather than the aliases makes obvious.

    **It caught a real bug immediately.** The first suite run after the
    conversion aborted:

        astrolog-qt-test: astrolog.h:1706:
          real& GRDOBJR::operator[](int):
          Assertion `(i) >= 0 && (i) <= (cObj)' failed.    // i = 134

    `XChartAstroGraph()` (xcharts1.cpp) walks `for (i = 0; i <=
    is.nObj*2+1; i++)` with `j = i >> 1` as the actual object -- the
    loop is doubled because each object gets two labels. Two lines used
    `ret[i]` where every other object read in the loop, including the
    `DrawColor()` immediately above each, uses `ret[j]`. So it read past
    `cp0.dir` whenever `is.nObj*2+1` exceeded cObj, and used the wrong
    object's direction for the dash pattern even when it didn't.
    Upstream's, and on a path the suite has been firing every run.

    No render moves: a 12-case differential including `-L` and `-L0` is
    byte-identical, and the switch matrix is identical. Pure UB removal.

    **A candidate for the intermittent, stated as a candidate.** `ret`
    is `cp0.dir` and `cp0` is a global, so an overread there is a
    *global* buffer overflow, which is what ASan called the intermittent
    (item 129) -- and it is intermittent for the right reason, since
    whether `is.nObj*2+1` passes cObj depends on which objects the 338
    menu items left unrestricted. What does not fit is the glibc
    "buffer overflow detected" sighting (item 132), which only
    instruments the `__*_chk` family and so cannot be a plain array
    read. Two overlapping faults would explain both. Not claimed
    closed.

    Nets: suite 3213/0; console, Qt release, Qt test and Windows builds
    clean; switch matrix and a 12-case render differential identical;
    six audits clean.

137. **O3 closes the object core's range guard.** `rgobjset`,
    `szObjDisp`, `kObjB`, `rgobjList` and `rgobjList2` -- about 490 more
    subscripts, and again not one of them changed. Three new element
    variants (`GRDOBJK` for KI, `GRDOBJSZ` for the display names,
    `GRDOBJSET` for the settings rows) and four boundary fixes.

    `GRDOBJSET` is the one worth knowing about: the per-object settings
    table stops at `oNorm1`, the collective fixed-star row, where every
    other object array runs to `cObj`. Reading it with a plain object
    number past that is exactly work log item 115's bug, which is why
    `RObjInf()`/`RTransitInf()` clamp with `Min(i, oNorm1)`. The guard
    now carries that smaller extent in the type, so a site that forgets
    the macro is caught rather than reading a neighbouring global.

    Its initializer needed one extra brace level, unlike every earlier
    conversion: brace elision covers a flat list of scalars but not a
    list of braced structs.

    **ignoreMem and ignore2Mem stay plain, by verdict.** They are never
    subscripted anywhere -- only `CopyRgb`'d wholesale -- so a guard
    would add `.rgn` at every use and check nothing.

    Nothing new found this time: suite 3213/0 first run. The dividend
    was O2's.

    defaults_audit.py learned all seven `GRD*` shapes plus the guarded
    `rgobjset` (which it locates differently, having no bracketed
    dimension to read). Falsifying the count leg exposed a weakness in
    the audit itself, now fixed: a short `rgobjset` reported the row
    count and *then* crashed the value leg on the short list, burying
    its own finding under a traceback. It now reports both and stops.

    Nets: suite 3213/0; console, Qt release, Qt test and Windows builds
    clean; switch and influence matrices identical; a 10-case render
    differential identical; six audits clean, re-falsified both legs.

138. **The sanitizer sweeps become a tool.** Items 133 and 134 found
    seven out-of-bounds bugs between them -- one crashing the release
    build -- using scratch scripts that were then deleted, leaving a
    paragraph in QT_TESTING.md describing what to rebuild. That is
    exactly the failure the divergence list had (item 132): **prose
    describing a check is not a check.** `tools/asan-sweep.sh` is both
    halves, `switches` or `graphics` or neither for both, exiting
    non-zero on anything reported.

    It builds its own console binary with `-fsanitize=address` and
    `-DQTTEST`, so the checked tables' range guards are live alongside
    ASan -- which matters, since the guards catch the `-1` subscripts
    ASan sees only as a one-byte underread.

    Four arrangements in it are load-bearing and the header says so:
    `make clean` on both sides of the overridden build, because the
    plain Makefile shares the repo's object directory; a **short** path
    for the binary, because a deep one truncates the ephemeris path and
    changes lookups; a deliberately **long** path for the output file,
    because an 80-byte buffer took the whole output path in
    `WriteXBitmap()` and a short scratch directory would have hidden it;
    and re-running any invocation the switch matrix reports, because
    that harness pipes each run's stderr through `head -2` and a
    sanitizer report arrives decapitated.

    **Falsified in both halves and in both directions.** Reverting
    item 134's `FProper()` fix makes the graphics half report `-X8`,
    `-XG -X8` and `-XW -X8` and exit 1; reverting item 133's `-YXDD`
    fix makes the switch half name `-YXDD 5 6`, recovered from the
    decapitated report. Restoring each returns exit 0.

    Writing the falsification found a defect in the tool itself: the
    switch half appended its hit list to a file it never truncated, so
    a **clean tree reported the previous run's hits**. A check tool that
    cries wolf is worse than none, and it was only visible by running
    clean *after* dirty rather than the other way round -- worth
    remembering as the order to falsify a stateful check in.

139. **The switch matrix was comparing 19% of what it selected.**
    `tools/switch-matrix.sh` is the gate every parser increment in this
    project was proven against -- M1-M10, P1-P4, all "byte-identical
    over 14,378 lines". It prints each run's stderr plus the settings
    the run saves, filtered by a long grep, and capped the filtered set
    at `head -30`. **That filter selects 159 lines out of a settings
    dump, and dumps for the macro-defining invocations run past 200.**
    So the gate had been diffing the first thirtieth of the surface it
    had already chosen, and any behaviour past that line was invisible
    to it -- across 529 invocations, for the whole T3 and phase-2
    campaigns.

    Found by accident, and only because the change that found it *added*
    output: five new settings lines pushed five others off the bottom of
    the window, and the diff showed five plausible-looking deletions
    that were nothing of the kind. A fixed window in a harness whose
    whole contract is "empty diff = proven" is a way to be told a
    change is safe by a check that never looked at it.

    The cap is 1000 now, above any dump (a whole settings file is ~330
    lines). The artifact grows from 14,407 lines to 75,471, which is the
    real size of the surface it was always supposed to cover.

140. **`-bm` and `-bp` cast a chart of nothing, and said nothing.**

        $ ./astrolog -bm -qa 6 15 1990 12:00 0 122W19 47N36 -v
        Sun :  0Ari00   + 0:00'   [11th house]  +0.000
        Moon:  0Ari00   + 0:00'   [11th house]  +12.20
        ...                       every body, no error

    `NSwb()` (switch.cpp) ends every backend suffix with an
    unconditional `SwitchF(us.fEphemFiles)`. Two suffixes sit behind
    `-0` guards -- `'p'`/`'m'` behind `us.fNoPlacalc`, `'J'` behind
    `us.fNoNetwork` -- and when a guard refused, the assignment was
    skipped but the toggle at the bottom still ran. The shipped
    `astrolog.as` sets `=0b`, so asking for the Matrix or Placalc engine
    turned the *working* engine off and put nothing in its place:
    `FCmMatrix()` is `(!us.fEphemFiles && us.fMatrixPla)` and neither
    half held. Every position stayed at the zeroed `cp0`.

    Upstream's, in shared core, no `QT` anywhere near it -- the Windows
    build does the same. Reachable from the command line with the
    shipped settings file, and from any settings file carrying `=bm`.

    **Fixed by refusing the switch** the way `us.fNoGraphics` and
    `us.fNoRead` already do in the same file -- `ErrorArgv("bm")` and
    `tcError`. Narrowly: only a request to turn the backend *on* is
    refused, because the settings writer now emits `_bp`/`_bm` into
    every saved file and those have to stay loadable under `=0b`. *(Placalc
    removed 2026-09-04: `-bp` is a retired spelling, `fNoPlacalc` is
    `fNoOldCalc`, and only `_bm` is written.)*
    `tools/settings-round-trip.sh` leg 2 caught that within a minute of
    the first attempt, which is what that leg is for; `bp`/`bm`/`bJ`
    join its exempt list for the same reason `0b`/`0n` are already on
    it -- they are gated *by* the one-way family.

    **And the settings writer dropped the whole backend.**
    `FOutputSettings()` wrote none of `nSwissEph`, `fPlacalcPla`,
    `fMatrixPla`, `fPlacalcAst`, `fMatrixStar` -- grep io.cpp for any of
    the five and it was empty. Choosing Moshier or JPL in Calculation
    Settings, saving, and reloading gave you Swiss back, silently. This
    is the class plan item 8 declared closed on 2026-08-26; the `-b`
    sub-family was missed, and `registry_audit.py` cannot see it because
    it checks that every *written* spelling resolves to a row, not that
    every setting gets written. Five lines now, placed ahead of the
    `=b` line (which must settle `fEphemFiles` last, since every suffix
    toggles it) and ahead of `=0b`/`=0n` (so a saved file applies its
    backend before locking the old engines out). One forced line carries
    `nSwissEph`, because its four spellings are mutually exclusive
    toggles that each clear the field.

    C4 surveyed this encoding on 2026-08-29 and documented the state
    table at the field declarations. Nobody checked whether it was
    *persisted*. The comment it left behind -- "the settings writer
    emits forced =/_ prefixes" -- was not true when it was written.

    **Net:** the 529-invocation matrix, at its new full window, diffs to
    exactly two things and nothing else -- the five added lines in every
    dump, and the two invocations (`=bp`, `=bm`) that now refuse and
    write no dump at all. Suite 3520/0, six audits clean, all three
    generated tables in sync, round trip clean on all three legs, and
    the console, Qt release, Qt test and Windows builds all compile.

141. **The numeric oracle: the suite gets its first opinion about
    whether the numbers are right.** Asked what would move the codebase
    forward, and the answer was in what every net here has in common.
    `tools/switch-matrix.sh` byte-diffs the tree against an older build
    of *itself*; `tools/win-tests.sh` and the text-chart diff compare
    two builds that share this core; `tools/asan-sweep.sh` proves no bad
    memory access. All of them can prove **unchanged**. None can prove
    **correct** -- and a differential actively locks a wrong answer in,
    since fixing a defect that shipped in 1993 reads as a regression.
    Before this, 3213 assertions across 44 groups contained **two**
    about a computed number, both house cusps on the Matrix path.

    That is a strange gap for a program whose entire purpose is
    producing those numbers, with **four** planetary engines and **40**
    house systems reading them.

    `TestNumericOracleQt()` asks the ephemeris library the same question
    Astrolog asks it and requires the same answer. The
    Astrolog-object-to-Swiss-body mapping is written out in qttest.cpp
    rather than read from calc.cpp, so it is an independent
    transcription. Four legs, 307 assertions, 37ms:

    - **Swiss glue.** 15 bodies x 7 epochs 1900-2080 against
      `swe_calc_ut()`. Measured agreement is **exact** -- 0.000000
      arcsec, every body, every epoch. The 1e-9 tolerance is slack
      against compiler reassociation, not a fudge factor.
    - **Sidereal.** `is.rSid` is added in `ProcessPlanet()` while
      `SEFLG_SIDEREAL` subtracts the ayanamsa inside the library, which
      reads like a double application. It measured exact. Pinned.
    - **Matrix cross-check.** The same charts on Astrolog's own
      formulas, per-body tolerances at about 2x the measured worst case
      (Sun-Mars 0.010 deg, Jupiter-Neptune 0.255, Pluto 0.867,
      Chiron/Ceres/Pallas 2.33, Juno 8.17, Vesta 11.01). Two independent
      implementations of the solar system, checked against each other.
    - **House partition.** All 40 systems: twelve positive gaps summing
      to 360. This is the `SwissHouse()` surface whose own comment says
      "largely copied from swe_houses()".

    **Falsified in all four legs**, which is the only reason to believe
    any of it. Perturbing `ComputeEphem`'s `planet[i]` by 1e-6 degrees
    -- 0.0036 arcsec -- fails 120 assertions. Forcing `FCmMatrix()`
    false, which reproduces item 140's failure exactly, fails 104.
    Swapping two cusps in `SwissHouse()` fails 20. (A first attempt
    perturbed `ProcessPlanet()` and changed nothing, because the Swiss
    path sets `planet[i]` directly and never calls it -- a reminder that
    a falsification can fail by aiming at the wrong line.)

    **It found item 140 within twenty minutes**, before a line of it was
    written, by the simple act of asking two engines the same question.

    **The group passed alone and failed 222 assertions in the full run**
    -- the inherited-state trap this file's own header warns about.
    `CastChart()` rewrites every position *again* after `ComputeEphem()`:
    harmonic, decan, dwad and navamsa each map `planet[]` through a
    function of itself, and `TestAllMenuActionsQt()` leaves all four set.
    Diagnosed by dumping globals solo and in the full run and diffing
    them (work log item 57's method) rather than guessing one variable
    per rebuild: 25 borrowed settings were identical and `us.fStar`
    plus `is.nObj` were not, which was a red herring; instrumenting
    `ComputeEphem` showed it producing the *correct* Sun and something
    later overwriting it.

    Two harness fixes travel with it. `Check()` formatted its own
    message with unbounded `vsprintf` into a fixed buffer -- the same
    class this project keeps finding, in the check harness itself; it is
    `vsnprintf` now. And the offscreen QPA plugin's
    "does not support propagateSizeHints()" warning, which has no
    logging category and so cannot be filtered by `QT_LOGGING_RULES`,
    is dropped by a `qInstallMessageHandler` under `QTTEST` that passes
    every other Qt warning through.

    **Suite: 3520 passed, 0 failed.**

    Two things this measured and did *not* fix, both recorded rather
    than acted on. **Topocentric houses degenerate beyond the polar
    circle**: at 78N the twelve cusps run backwards and wrap the circle
    three times, so house assignment is meaningless. Astrolog guards
    Placidus and Koch at extreme latitude (`ComputeHouses()`,
    calc.cpp:508, falls back to Porphyry with a warning) and Swiss
    substitutes Porphyry for its own Placidus/Koch -- but nothing covers
    Topocentric, which is the same pole construction, and Longyearbyen
    at 78.2N is in the shipped atlas. Pullen (S.Delta) produces
    zero-width houses at 70N and above. Both are shared core and affect
    the Windows build; changing house math is a maintainer decision, so
    the oracle asserts the partition invariant at mid latitude only and
    this note carries the measurement. **And an unexplained intermittent
    in `long-strings`**: two failures in about sixteen runs on
    2026-08-31 ("mode 27", then "mode 11", both "0 bytes"), then zero in
    thirty-two consecutive runs after, with and without these changes.
    Not reproduced, not diagnosed, not claimed fixed.

142. **The intermittent, caught: `acos` out of domain for two objects at
    the same place.** Items 133 and 3a6dd79 hunted this twice -- 17 runs
    under gdb, an ASan sweep of the whole switch matrix -- and left it
    open, described as "a *global* buffer overflow" that would not
    reproduce. It reproduces about one full suite run in six, and the
    reason it kept escaping is that **the sanitizer build cannot see it**:
    `Makefile.qt.asan` compiles at `-O0`, where `_FORTIFY_SOURCE` is
    inactive, and this is a fortify detection. It has to be hunted in an
    optimized build with `-g`, which is a one-line change to
    `Makefile.qt.test`.

        #13 ___sprintf_chk (s=<SzDegree(double)::szPos> "-2147483648:-21",
                            slen=15, format="%3d%c%02d'")
        #15 SzDegree (deg=nan(0x8000000000000)) at general.cpp:1870
        #16 PrintMidpointSummary (count=5995, rSpanSum=nan) charts1.cpp:1239
        #17 ChartMidpointCore (fRel=0) at charts1.cpp:1353

    **Root cause, `SphDistance()` (general.cpp:574).** It hands `acos`
    the spherical law of cosines,
    `sin(lat1)sin(lat2) + cos(lat1)cos(lat2)cos(dLon)`. For two points at
    the *same* position that expression is `sin^2 + cos^2`: exactly 1.0 in
    arithmetic, and **above** 1.0 in double precision for 3.75% of
    latitudes -- 9,636 of 256,858 in a sweep, worst excess 2.22e-16.
    `acos` of anything past 1.0 is NaN. Two objects sharing a position is
    not exotic: a tight conjunction does it, and so do two slots both
    still sitting at 0.0.

    The NaN then propagates. `ChartMidpoint()` adds it into `rSpanSum`,
    `PrintMidpointSummary()` divides and calls `SzDegree()`, `(int)NaN` is
    `INT_MIN` on x86, and `"%3d"` -- a *minimum* width, not a maximum --
    writes `-2147483648:-2147483648'` into `static char szPos[15]`.
    Fortify kills the process. Intermittent because whether any pair
    coincides depends on the chart, and the group that tripped it
    (`long-strings`) casts from the current moment.

    **The codebase already knew.** `xdevice.cpp:829` guards its own two
    `RAcosD` arguments with exactly this clamp and the comment "Roundoff
    may put it slightly outside Acos range." `SphDistance()` never got
    it. Fixed the same way, plus both `SzDegree()` buffers moved to the
    bounded `sprintf2(S(...))`/`SO(...)` idiom this codebase already
    has -- theme T5 -- so no input can overflow them again regardless.

    **Falsified deterministically**, which an intermittent otherwise
    resists: the oracle's leg 5 sweeps 256,858 latitudes and asserts no
    NaN; reverting the clamp fails it with exactly 9,636, matching the
    standalone measurement. Twelve consecutive full-suite runs clean
    after the fix, against roughly one abort in six before.

    Two notes. The residual distance for coincident points is ~1.7e-06
    degrees rather than 0, which is the law of cosines' precision floor
    (`acos(1-eps) ~ sqrt(2*eps)`) and not a defect; haversine would fix
    it and change every distance the program prints, so it is not on the
    table, and the test's bound says so. And `RAcos` sites at
    calc.cpp:336 (semi-diurnal arc, `-tan(lat)tan(decl)` exceeds 1 in the
    circumpolar case) and matrix.cpp:358 have the same shape and no
    guard; neither has produced an incident, and neither was touched.

    Both fixes are shared core with no `QT` anywhere near them, so the
    Windows build gets them too.

143. **T5 retired where it can be: 1,055 unbounded `sprintf` calls become
    bounded, and the gate that could not see them gets written.** Item 142
    was this theme drawing blood -- an intermittent that killed the process
    and survived two hunts, and the mechanism was `sprintf` into a 15-byte
    buffer. Fixing that one buffer by hand left the class untouched:
    **1,171 raw `sprintf` in this fork's own files and zero `snprintf`.**

    The bounded idiom already existed and was used 48 times:
    `sprintf2(S(sz), ...)` is `snprintf(sz, sizeof(sz), ...)` (astrolog.h:413),
    with `SO(pch, sz)` for writing at an offset. So this is a sweep onto
    something the codebase already had, not a new convention.

    **The one way it could do harm, and how that is excluded.** `sizeof` is
    only the array's size where the array's declaration is in scope. If the
    destination is a *parameter* -- `char *sz`, or `char sz[]`, which decays
    -- then `sizeof(sz)` is 8, and `sprintf2(S(sz), ...)` truncates every
    string to seven characters **while compiling without a warning**. So the
    transformer resolves each destination against the declarations of its
    enclosing function and of file scope, and converts only what it can prove
    is an array. Every site is classified, none guessed:

        array          1046   converted
        offset            9   converted, via SO()
        pointer-skip     11   destination is a char *
        PARAM-skip       27   destination is a parameter -- the dangerous set
        (never reached)  78   pointer arithmetic, struct members, split lines

    1,055 converted, **116 left for judgment**, and the parser reports zero
    unknowns. Writing it exposed a bug in the first version worth keeping in
    mind: it read only the first declarator of a statement, so
    `char szCity[cchSzMax], sz[cchSzMax], *pch;` hid `sz` and 77 sites came
    back "unknown". A declaration list is not a declaration.

    **`tools/chart-matrix.sh` is new, and this increment is why.**
    `tools/switch-matrix.sh` prints each run's stderr and the settings file
    it saves -- **it never renders a chart.** The whole of charts0-3.cpp,
    intrpret.cpp and the x*.cpp text paths sit outside it, which is exactly
    where these conversions land (charts1 204, io 200, intrpret 146, general
    82, charts0 75). The switch matrix came back byte-identical over 75,471
    lines while saying nothing whatever about them. The new harness runs
    every text chart the console build can draw over a pinned date -- single
    charts, seconds/sidereal/3D variants, relationship charts, and the
    interpretation text -- so two binaries can be byte-diffed.

    **Falsified**: shrinking one converted site's bound to 7 bytes moves the
    chart matrix off zero. It has teeth.

    Writing it also cost three lessons worth keeping. Its first version left
    15 of 70 invocations erroring on switches given the wrong arity (`-T`
    wants three arguments, relationship charts want two chart *files*, not
    two `-q` blocks) -- they byte-diffed identically, so the proof held while
    a fifth of the coverage was doing nothing. Its second version normalized
    the `mktemp -d` path in each run's output but not in the `== ` header
    line it echoes, so 48 lines of pure temp-directory noise looked exactly
    like a real behavioural diff. And restoring a sabotaged file with
    `git checkout` silently reverted that file's whole share of the sweep --
    204 conversions in charts1.cpp, found only because the totals stopped
    reconciling. Reverse-patch the sabotage instead.

    **Nets**: chart matrix 0 of 6,936 lines over 71 invocations, none of them
    erroring; switch matrix 0 of 75,471;
    suite 3524/0; settings round trip all three legs; six audits clean;
    three generated tables in sync; console, Qt, Qt-test and Windows builds
    all compile; `tools/asan-sweep.sh` 758 invocations, 0 reported.
    Behaviour is identical by construction wherever output
    already fit, which is everywhere these two matrices reach; where it did
    not fit, undefined behaviour became truncation.

    **What is left, and it is the sharper half.** The 27 PARAM sites are
    genuinely unbounded and cannot be fixed this way -- a function handed a
    `char *` cannot know the buffer's size, so those need a size parameter
    threaded from their callers, one at a time. That is where the remaining
    risk in T5 actually lives now. **Done in items 144-145 the same day** --
    this paragraph is left as written because the estimate was right about
    where the risk was: two of those sites turned out to be live stack
    smashes. `wdriver.cpp`/`wdialog.cpp` were left out of the sweep
    entirely: they are upstream-shaped Windows files and neither matrix can
    exercise them, so converting them would be unproven -- still true.

144. **T5's sharper half, first pass: eight functions stop formatting into
    a buffer whose size they do not know.** Item 143 bounded 1,055 sites
    mechanically and stopped exactly where `sizeof` stops being the
    answer: a destination that arrives as a `char *` parameter has
    `sizeof` 8, so the sweep would have truncated to seven characters
    while compiling clean. Those were left, counted, and are the work
    here. **Thirteen functions, 29 sites, down to five and eight.**

    **The convention, and it is not new.** The size follows the pointer,
    so a caller passes both with the macro the codebase already has:

        void SzObjSelName(char *sz, int cchMax, int nTyp, int nObj);
        ...
        SzObjSelName(S(sz), od.nTyp, od.nObj);

    `S(sz)` expands to `(sz), (int)sizeof(sz)`, which is exactly two
    arguments. Nothing had to be invented; the same macro that bounds a
    local `sprintf2` bounds a call.

    Converted: the object-name family (`SzObjSelName`, `SzObjDefFormat`,
    `SzObjSelDef`, `SwissGetObjName` -- four functions that nest, so the
    size threads through), `GetSzConstel`, `FJPLCacheGet`, and
    `FormatGridCell` with its ten sites. That is 14 call sites across
    calc.cpp, charts0.cpp, io.cpp, xcharts1/2.cpp, switch.cpp,
    qtdialog.cpp, qttest.cpp and **wdialog.cpp** -- these are this fork's
    own functions, so the Windows build takes the change too and compiles.

    **The size parameter is not decoration.** Callers of the object-name
    family pass `cchSzMax` twelve times and `cchSzDef` twice; a function
    assuming either would be wrong for the other.

    **One conversion needed no signature at all.**
    `SwissComputeStar()` writes into `pes->sz`, and `ES::sz` is
    `char sz[cchSzDef]` -- a sized array reached through a pointer, which
    `sizeof` sees straight through. `sprintf2(S(pes->sz), ...)` just
    works.

    **One is deliberately left unbounded, and says so at the function.**
    `WchToUTF8()` writes at most three bytes plus a terminator on every
    branch, and `wchar` cannot reach the four-byte range, so the bound is
    a property of the code rather than of the caller. A size parameter
    there would be noise across four call sites. The contract is now a
    comment instead.

    **This refactor has a net the sweep did not: the compiler.** Changing
    a prototype makes every missed caller a build error, where item 143's
    mechanical rewrite would have compiled silently and truncated. All
    four builds compiling *is* the coverage proof.

    **Nets**: suite 3524/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,471; console, Qt, Qt-test and Windows builds all compile.

    **Still open, and they are coupled.** `FormatR` (23 callers) and
    `PchFormatExpression`/`PchFormatString` cannot be done separately:
    `FormatR`'s one non-array caller sits *inside* `PchFormatExpression`,
    which is itself handed a pointer walking through a caller's buffer.
    Worse, the three loops that call the `PchFormat` pair
    (`PrintSzFormat` and its two siblings) copy into that buffer
    unbounded on their own account -- `*pch2 = *pch` with no end check --
    so bounding the callee without bounding the loop would fix nothing.
    That is one increment, not three. `FileOpen()` (27 references, writes
    a path into `szPath`) is the other, and it is the one with an
    incident already: work log item 68, a deep install directory
    overflowing the ephemeris path at startup.

145. **T5's parameter half is finished, and two of the last three
    conversions were live stack smashes.** Item 144 took thirteen
    functions that format into a caller's buffer down to five. This takes
    them to **one**, and that one is the deliberate exception
    (`WchToUTF8`, whose bound is a property of the code and is now a
    comment at the function). **1,141 of the 1,231 formatting calls in
    this fork's own files are bounded**; the 90 left are pointer
    arithmetic, struct members and split lines, none of them a
    caller-owned destination.

    `FileOpen()` was the easy one: 20 call sites, fifteen passing `NULL`
    for the path and five a real `cchSzMax` buffer, so
    `FileOpen(szFile, 2, S(szPath))` and `FileOpen(szFile, 0, NULL, 0)`.
    It had an incident on record already -- item 68, a deep install
    directory overflowing the ephemeris path at startup.

    **The `FormatR` / `PchFormat` cluster is where the bodies were.** It
    had to be done as one increment because the coupling is total:
    `FormatR`'s single non-array caller is *inside*
    `PchFormatExpression`, which is handed a pointer walking through
    someone else's buffer, and the three loops that call that pair copy
    into that buffer **with no end check of their own** --
    `*pch2 = *pch`, forever. Bounding the callee alone would have fixed
    nothing.

    Two of those three loops are reachable from documented switches, and
    both killed the release build at HEAD:

        $ astrolog -YYt <3000 characters>
        *** stack smashing detected ***: terminated
        Aborted (core dumped)

        $ astrolog -YXt <3000 characters> -Xv 6 -Xo out.bmp
        *** stack smashing detected ***: terminated
        Aborted (core dumped)

    `-YYt` prints formatted text through `PrintSzFormat()` into
    `szFormat[cchSzLine]` (1020 bytes); `-YXt` sets the graphics sidebar,
    which a second loop copies through a local `sz[cchSzDef]` (80). Both
    are upstream's, in shared core, so the Windows build had them too.
    Both now exit 0 and truncate.

    The third, `FormatSz()`, takes its destination as a parameter, so
    `SO()` cannot help it -- the remaining space is
    `cchMax - (pch2 - szFormat)`, computed by hand.

    **Each of the three has its own falsified net, and they had to be
    three different kinds.** `FormatSz` has an inspectable destination, so
    it takes an in-suite assertion: a 3,000-character format into a
    100-byte buffer, asserting the result stays inside it. The sidebar
    needs a render, so it is an in-suite one too, driving `SetChartModeQt`
    with `gs.szSidebar` 3,000 characters long. `-YYt` can be neither: it
    ends in `PrintSz()`, which writes to `is.S`, a `FILE *` that only
    `Action()` opens -- so it is an invocation in
    `tools/switch-matrix.sh`, where its crash at HEAD is the whole
    behavioural diff for this increment. Reverting any of the three
    bounds makes its net abort with *stack smashing detected*, which for
    an overflow is the test working.

    **Three method notes, all of them mistakes made here first.**

    *A regression test can be the regression.* Calling `PrintSzFormat()`
    from inside the suite put characters into a stream nothing had
    opened, and glibc freed a backup buffer it never allocated -- so the
    suite began aborting **six runs in twelve**, and an hour went into
    bisecting a heap corruption that was the test. ASan named it in one
    run (`qttest.cpp:3071`) after gdb had only shown where it surfaced.

    *Check for the compiler's failure, not for a word.* The build check
    was matching `" error "`, which does not match `Error 1` -- so
    `placalc.cpp` failed to compile for a stretch (three `FileOpen`
    callers in a file excluded from the caller scan) while every check
    reported "ok" **against the stale binary left behind**. The compiler
    had been naming the exact missed callers the whole time. Match
    `: error:` and `^make.*\*\*\*`.

    *Do not put a check where it cannot fail.* `-YXt` was added to the
    switch matrix beside `-YYt` and produced no diff at all, because that
    harness never renders and the switch only stores a string. Measured
    rather than assumed, and removed.

    **Nets**: suite 3526/0, and 0 aborts in 12 consecutive runs against
    6 in 12 while the bad test was in; chart matrix 0 of 6,936; switch
    matrix diffs to exactly the crash that stopped happening -- two lines
    of *stack smashing detected* at HEAD replaced by the 164-line settings
    dump that invocation now produces; settings round trip all three legs;
    six audits clean; console, Qt, Qt-test, Windows and ASan builds all
    compile *(wrong about Windows -- it had not compiled since
    2026-08-29; see item 146)*. Every makefile carries `$(OBJS): astrolog.h extern.h`, so a
    prototype change really does rebuild everything -- worth checking,
    because 20 signatures moved.

146. **Nothing here had ever read a compiler warning, and under that
    cover the Windows build had been broken for three days.** The
    maintainer asked why `make` prints so many warnings. Counting them
    produced two findings, and the second is the serious one.

    **First, what the warnings are, because the obvious reading is
    wrong.** A clean console build prints **66** at the makefile's own
    flags and **220** with `-Wall`. Nearly every visible one sits on a
    `sprintf2(S(...))` call -- work log item 143's sweep -- which reads
    like the sweep introduced them. Measured against the pre-sweep
    commit (`012303b`), it did not:

        pre-sweep 012303b     HEAD before this item
        24 -Wformat-overflow=  2 -Wformat-overflow=
        21 -Wformat-truncation= 43 -Wformat-truncation=
        18 -Wunused-result     18 -Wunused-result
         3 -Wformat=            3 -Wformat=
        -- 66 --               -- 66 --

    Twenty-two sites moved class, one for one, and the total did not
    move at all. `-Wformat-truncation` exists only for the `snprintf`
    family -- it needs a bound to compare against -- so before the sweep
    those same lines were bare `sprintf` with no bound, and GCC had
    nothing to say. The sweep turned twenty-two *provable overflows*
    into bounded truncations and left the compiler naming exactly which
    buffers are still too small for their worst case. Item 143 said
    "where it did not fit, undefined behaviour became truncation" in one
    clause; this is the list it was talking about, and nobody had read
    it.

    Which is the real finding underneath: **GCC had been naming 24
    provable buffer overflows in this tree all along.** The build checks
    match `: error:` and `^make.*\*\*\*` deliberately, for the reason
    CLAUDE.md gives. Warnings fell straight through that gap, and no
    harness here has ever looked at one.

    **`tools/warning_audit.py` closes the gap.** It compiles all four
    builds clean with `-Wall`, normalizes every warning to (build, file,
    function, flag, message with numbers masked), counts duplicates, and
    diffs the result against `tools/warnings.txt`. The masking is not
    cosmetic: numbers move when a buffer is resized and line numbers
    move on every insertion above a site, so neither can anchor a
    ledger; the function name survives both. Builds that agree collapse
    into one row -- a shared-core warning is one fact, not three -- and a
    count that differs between builds splits back out, which is the case
    worth seeing because it means the warning depends on `-DQT` or
    `-DQTTEST`. It fails on a **removed** line as well as an added one,
    so the ledger cannot quietly overstate what is left.

    **Falsified in both directions on its first real use**, which is the
    only reason to believe it: it reported exactly the twelve sites item
    147 fixed as GONE, and the two that changed class as NEW.

    **Then the second finding.** Turning warnings on means taking `-w`
    out of `Makefile.win`. Doing that, the build stopped compiling:

        calc.cpp:1270:10: error: missing template arguments before 'bciCore'

    That is not a warning `-w` was hiding. `make -f Makefile.win` at
    HEAD, unmodified, **fails and produces no `astrolog.exe` at all**.
    mingw g++ 10 defaults to `gnu++14`, where `Borrow bciCore(ciCore);`
    -- class template argument deduction, which g++ 11 hands the Linux
    builds for free -- is an error. `-fpermissive` downgraded it to a
    diagnostic and `-w` then swallowed the message.

    **It has been broken since `9822152` (T1 move 2, 2026-08-29) -- 62
    commits and three days** -- the commit that introduced the `Borrow`
    template and its first three uses in io.cpp. Work log items 143, 144
    and 145 each list "Windows builds" among their nets. **All three
    were wrong.** The behavioural oracle, the thing Windows parity is
    measured against, was dead the whole time, and the check that should
    have caught it is the one item 145 wrote its own lesson about:
    *check for the compiler's failure, not for a word*. The lesson was
    right and got applied to the Linux builds only.

    Fixed with `-std=gnu++17` in `Makefile.win`, plus the three
    `-Wno-write-strings`/`-narrowing`/`-comment` flags that are all `-w`
    was ever doing. With those the Windows build reports **zero**
    warnings at default level, compiles, runs under Wine, and
    `tools/win-tests.sh` passes both scenarios again.

    **One thing that build cannot do, measured rather than assumed.**
    mingw redirects `snprintf` to `__mingw_snprintf`, which GCC does not
    recognize as the builtin, so its format analysis is silently absent
    there: the same tree reports 45 format-truncation warnings under
    g++ 11 and 0 under mingw g++ 10. Turning warnings on there is still
    worth it -- it is the only diagnostic wdriver.cpp and wdialog.cpp
    have ever had, and it found two real ones (item 147) -- but it is
    not the net for that class.

    **Where the ledger stands after item 147: 819 warnings in 198
    sites** -- console 210, qt 220, qt-test 225, win 164. Six classes
    are now empty. What is left is `-Wmaybe-uninitialized` 91,
    `-Wparentheses` 55, `-Wformat-truncation=` 45, the unused-* family
    50, `-Wunused-result` 18 and `-Wsign-compare` 15: four separate
    campaigns, none of them a sweep. See "What to do next".

147. **The twelve warnings the compiler was right about.** Item 146's
    first pass took the classes where a diagnostic is nearly always a
    defect rather than a style note. Twelve sites, six classes, all but
    two in shared core, so the Windows build takes them too.

    **A memory leak nobody could see, because the test was against
    itself.** `FinalizeProgram()`, astrolog.cpp:698:

        if (szLifeArea[i] != szLifeArea[i])      // -Wtautological-compare
          DeallocateP((char *)szLifeArea[i]);

    The two lines above it read `szDesc[i] != szDescDef[i]` and
    `szDesire[i] != szDesireDef[i]`. This one compares a pointer to
    itself, is always false, and so never frees a life-area string that
    `-YIC` replaced. **The switch matrix proved it:** across 75,635
    lines the entire behavioural diff for this whole increment is one
    line disappearing, under the invocation `-YIC 7 partnerships` --

        - Number of memory allocations not freed before exiting: 1

    **Two provable overflows, both bounded now.** `GetJPLHorizons()`
    formatted up to 1,019 bytes of `szLine` into the 870-887 bytes left
    in `szUrl[cchSzLine]`; `PrintHorizonLine()` built its format string
    into `szFormat[cchSzDef]` unbounded. Both are item 143's "split
    lines" bucket -- multi-line string literals its parser never
    reached. `-Wformat-overflow=` is now **0** across all four builds.

    **Six varargs type mismatches.** `SzColor`, `SzColor2` and
    `SzColorHTML` passed a `dword` (`unsigned long`, 8 bytes on LP64) to
    `%x`, which reads 4. `FRedraw()` in wdriver.cpp passed `long` to
    `%d` twice, and `GetURL()` passed an `HRESULT`. Fixed with casts
    rather than length modifiers on purpose: `dword` is 8 bytes on Linux
    and 4 on Windows, so `%lx` would be wrong on one of them. The two in
    wdriver.cpp are the first diagnostics that file has ever received.
    `-Wformat=` is now **0**.

    **A draw that only looked guarded.** xcharts2.cpp:638, in
    `XChartWheelMulti()`:

        if (fHexa)
          rT -= off;
          DrawCircle(cx, cy, ...);      // runs either way

    With `fHexa` clear this redrew the circle from two lines above at an
    unchanged `rT` -- pixel-identical, which is why it never showed. The
    braces make it say what it does. **Netted with a bitmap
    differential** over `-r3` through `-r6`, proven pairwise distinct
    first (four different md5s) and then sabotage-proven: changing
    `rT -= off` to `off*2` inside the block moves `-r6` and nothing
    else. All four byte-identical before and after the fix.

    **And three the compiler was right about in the weaker sense** --
    correct code that reads wrong. `NParseSz()`'s hex-colour loop had
    its byte-swap indented as though inside the loop; `XChartIndian()`
    had `!FBetween(...) == us.fIndian` with the precedence it wanted but
    not the parentheses; `FCreateGrid()` and `FCreateGridRelation()` had
    an unbraced `if` wrapping an if/else chain. All three are
    behaviour-preserving by inspection and by the matrices.

    **Nets**: suite 3526/0; chart matrix **0 of 6,936**; switch matrix
    **2 of 75,635**, being exactly the leak that stopped happening;
    multi-wheel bitmap differential identical over four modes, sabotage
    proven; settings round trip all three legs; six audits and three
    generated tables clean; `tools/win-tests.sh` 2 scenarios; console,
    Qt, Qt-test and Windows builds all compile -- and this time that
    claim was checked rather than assumed (item 146).

148. **The unused-* campaign, first pass: 30 dead locals deleted, and a
    graphics differential built to prove it.** Item 13's first tranche.
    GCC named 50 `-Wunused-*` sites; this takes the family from 50 to 20,
    and the interesting part is what the reading turned up rather than
    the deletions.

    **Every one was residue, not a forgotten computation.** The campaign
    note predicted an assigned-but-never-read variable would sometimes be
    a computation somebody dropped. Read one at a time, all thirty were
    the other thing:

    - `FProcessSwitches()` still declared `j`, `k`, `rT`, `ch2`, `pch`,
      `ci` and `ppch` -- the locals of the four parsers phase 2's
      migration dissolved (M4-M6). Seven names, one of them still being
      assigned every iteration.
    - `temp = grid->n[x][y]` in `ChartGrid()` and `ChartGridRelation()`
      went dead when cell formatting moved into `PrintGridCell()`, which
      reads the grid itself.
    - `helioz[]` in `ComputePlanets()`: a full array of heliocentric z
      coordinates, computed and never read, because the retrograde test
      it feeds is a 2D cross product in the ecliptic plane.
    - `rRatio4` in `HousePullenSinusoidalRatio()` belongs to the `#else`
      branch's empirical solver; the analytic branch that is actually
      compiled solves the quartic in closed form and never needs it.
      Moved to the branch that uses it.
    - `TELE te` in `XChartLocal()` -- a projection context filled in with
      four fields and never projected through, copied from
      `XChartTelescope()`.
    - `radiM` in `XChartTelescope()`: the umbra and penumbra cones need
      the Sun and Earth radii and the two distances; the Moon's own
      radius never enters the maths.
    - and `xs`/`ys`, `zGlyph2`/`zGlyphS`, `xpEar`/`ypEar`, `unit`,
      `fNext`, `ch1Prev`, `szPath`, `cColon`, `isz`, `k`, `buttonx`/
      `buttony`, `pch`.

    One is not a deletion. `xLast`/`yLast` in `FBmpDrawBack()` cache the
    background bitmap's size, and only the Windows path reads them back;
    elsewhere they were written and dropped. Both the declaration and the
    reset are `#ifdef WINANY` now, which is why that row said
    `console+qt+qt-test` and not `win`.

    **`tools/graphics-matrix.sh` is new, and this increment needed it.**
    Eleven of these sites are in `xcharts0-1.cpp`, `xdevice.cpp` and
    `xscreen.cpp` -- drawing code. The switch matrix never renders and
    the chart matrix renders only *text*, so between them the whole
    graphics surface had no differential at all; phase 2's P6 built one
    by hand for a single switch family (items 102-104) and it was not
    kept. This is that idea, kept: 224 renders over every chart mode,
    every option on three chart types that draw differently, and every
    output writer, printed one checksum per render. Ten seconds a run.

    Three things it cost to get right, all of them the traps this project
    already has written down:

    - **A shell variable collision made 15 renders re-run the previous
      output file name as an argument.** They errored, produced no file,
      and would have compared equal forever. Hence the `MISSING` marker
      and the "N produced no file" tail -- a harness whose invocations
      all fail diffs to zero and reads exactly like a proof.
    - **Six renders differed between two runs of the same binary.** The
      PostScript writer puts its output path in a `%%Title` comment, and
      `mktemp -d` made that path new each time. Fixed paths now. Verify
      determinism before trusting a clean diff; that check is in the
      header.
    - **Three invocations inherited from `tools/asan-sweep.sh` were out
      of range** (`-Xw 200 150`, `-XI0 100 2`, and the `-XM1/3/6` prefix
      forms). That sweep only asks whether memory was corrupted, so an
      erroring invocation costs it nothing; here it is dead coverage.

    **Falsified**: perturbing `nScl` in `DrawMap()` moves 55 of the 224
    renders; reversing it returns an exact zero.

    **Nets**: suite 3526/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,635; graphics matrix **0 of 224 renders**; all four builds
    compile. Warning ledger 819 -> 707, sites 198 -> 168.

    **Two left standing on purpose, with their verdicts.**

    `CommandLineX()` (xscreen.cpp) sets a local `fPause` on a switch
    error and on a multi-chart run, and then returns without reading it.
    The intent is legible -- pause so the user can read the error before
    the graphics screen comes back -- and supplying it would change what
    the X11 build does. That is a behaviour decision, not a warning
    cleanup, so the variable stays and this note is the record.

    `SwissHouse()` discards the return of `swe_calc_ut()` when computing
    the Sun's declination for Sunshine houses, and `xp[6]` is
    uninitialized above it -- so a failed call feeds a garbage
    declination into the cusps. That is the same class as the eighteen
    unchecked `fgets` calls item 13 parks separately, and it belongs with
    them rather than here.

    **And one found by reading rather than by the compiler.**
    `RedrawTextQt()` in qtdriver.cpp is defined and never called: the
    port used to show text charts in their own `QTextBrowser` window, and
    `RedrawQt()` now draws them into the canvas the way Windows does.
    The function, the `qi.pdlgText`/`qi.ptextBrowser` fields and two
    no-op guards are all orphans of that change -- and three comments in
    qtdriver.cpp plus two passages in this file and REFACTORING.md still
    describe the old design as live. The right-click path is fine
    (`ShowContextMenu()` chooses `PmenuContextForTextQt()` off
    `us.fGraphics`), so nothing is broken; it is dead code plus stale
    documentation, and it gets its own increment.

149. **Four classes closed at once, and the reading found a Qt command
    that had silently done nothing for months.** Item 13's remaining
    cheap tranches taken together: `-Wsign-compare`, `-Wparentheses`,
    `-Wunused-result`, and the tail of `-Wunused-*`. Ledger 707 -> 462,
    sites 168 -> 131.

    **Clear Screen was dead in text mode, and the compiler only pointed
    at the door.** `RedrawTextQt()` showed as `defined but not used`.
    Following it: the port used to draw text charts into their own
    `QTextBrowser` window, and `RedrawQt()` has since drawn them into the
    canvas the way Windows draws into its client area. The function, the
    `qi.pdlgText`/`qi.ptextBrowser` fields, `AddHotkeysToWindowQt()` and
    a `hide()` guard are all orphans of that change -- and so was
    `ClearTextWindowQt()`, which `ClearScreenQt()` still called for text
    mode. It cleared a window that is never created, so **Clear Screen
    did nothing at all in text mode**, while Windows' `TextClearScreen()`
    clears its client area. One path serves both now, because both draw
    into the same buffer; `gi.kiOff` is `kMainA[fInverse]`
    (xscreen.cpp:162), exactly the colour Windows passes to
    `WinClearScreen()`.
    Three comments in qtdriver.cpp still described the retired design as
    live; they are corrected.

    The new `clear-screen` group is 8 assertions, and **reverting the fix
    fails its text half**. Getting it right took two attempts, both
    instructive:
    - The first version rendered a chart and asserted something had been
      drawn. It passed alone and failed in the full run, because the
      chart inherits whatever restrictions and flags earlier groups left
      set -- this file's own header trap, and item 141's diagnosis.
    - The second version still called `RedrawQt()` in *text* mode, which
      runs `Action()` with `is.S` pointed at stdout. That made the
      `long-strings` group fail **two runs in three** with the same "0
      bytes" signature as the intermittent item 141 recorded and could
      not reproduce. Painting the dirt directly and never redrawing fixed
      it: four consecutive clean full runs. The lesson is item 145's,
      again -- a regression test can be the regression.

    **`-Wunused-result`: the reads whose failure nobody noticed.** Each
    of the six atlas loops reads exactly as many records as a count
    earlier in the same file claims. When the file is short, `fgets`
    fails, `szLine` still holds the *previous* record, and the loop
    parses it again -- once per missing row. Measured on an atlas
    truncated to 500 lines:

        HEAD: Astrolog: Zone rule error: Day operator not >= or <= in
              entry 5 of rule 11: ''
        now:  Astrolog: Atlas error: File ended after 483 of 33702 cities.

    The old build re-parsed one line 33,219 times and then blamed the
    *time zone rules*, a different subsystem entirely. Same treatment for
    `FReadSzLineTrim()` (a read error that was not EOF fell through with
    the previous line), the old-style `-o` chart info and `-o0` position
    readers, and the exoplanet list. Two are left on purpose: the
    exoplanet line-counting loop, where `i` is load bearing (`cexod =
    i-2`) and moving where it stops would change how many planets the
    list holds, and placalc.cpp, which is third-party *(removed
    2026-09-04; the ledger is empty)*.

    **`-Wsign-compare` was a type that had been wrong all along.**
    `GetXY()` is declared `KI` but returns `_GetXY()` -- a packed 24 bit
    value -- in bitmap mode, and the flood fill compared it against a
    `KV`. The values were right, both being non-negative; the types were
    not. `GetXY()`/`SetXY()` carry a `KV` now, which is what they always
    carried. The other half was `rgod[].kv == ~0`: a KV tested against a
    signed int at thirteen sites, with no name for the sentinel. It has
    one now -- `kvNone` in astrolog.h -- which is theme T2's "none is
    spelled three ways" closed in miniature.

    **`-Wparentheses`, all 24, were correct code that reads wrong.**
    Twelve `if (x = f())` assignments-as-conditions, `(x)&1^1` and
    `(x)*3 + 3 & ~3` in the bitmap macros, `rgx[i+1 & 3]`,
    `(sign-1 & 3)^...`, and two `==` chains of exactly the shape item
    147's `XChartIndian` find had: `(j < 1 == us.fArabicFlip)` and
    `(a >= q) == (b >= q) == fFlip`. Every one means what it already
    did; the parentheses only make GCC agree. placalc.cpp's is left,
    third-party.

    **Nets**: suite 3534/0 across four consecutive runs; chart matrix 0
    of 6,936; switch matrix 0 of 75,635; graphics matrix 0 of 224;
    settings round trip; six audits and three generated tables;
    `tools/win-tests.sh` 2 scenarios; all four builds compile.

    **What the ledger still holds, with verdicts.**
    `-Wmaybe-uninitialized` (91) and `-Wformat-truncation=` (45) are the
    two real campaigns left and neither is a sweep.
    `-Wunused-function` (9) is qtdialog.cpp's documented dialog helper
    toolkit -- `NewComboQt`, `PlaceRowQt`, `HeadersQt` and the rest,
    which QT_GUI_PLAN.md tells the next session to use rather than
    reinvent; they are a library with no current caller, not dead weight,
    and deleting them would contradict that advice.
    `-Wunused-value` (4) is `FreeProcInstance()` in wdialog.cpp, a Win16
    relic that expands to its own argument on Win32.
    `-Wunused-result` (4), `-Wsign-compare` (2) and `-Wparentheses` (1)
    are third-party (placalc.cpp, sweph.cpp) plus the exoplanet counting
    loop.
    `-Wunused-variable` (1) and `-Wunused-but-set-variable` (1) are the
    two item 148 left standing with their reasons: `SwissHouse()`'s
    discarded `swe_calc_ut()` return and `CommandLineX()`'s `fPause`.

150. **The last two classes get verdicts rather than edits, and the
    evidence took one measurement instead of ninety-one readings.**
    Item 13's remaining campaigns were `-Wmaybe-uninitialized` (91) and
    `-Wformat-truncation=` (45). Neither produced a code change, and
    that is the finding, not a shortfall: item 13 predicted the first
    would be mostly analysis artifacts and warned that initializing a
    variable to silence one **converts a real bug into a confidently
    wrong answer**. It was right, and here is what says so.

    **`-Wmaybe-uninitialized`: GCC never proved one, and the set moves
    with `-O`.** Compiling the whole shared core three ways:

        -Wuninitialized  (GCC *proved* a use before set)      0
        -Wmaybe-uninitialized at -O                          65
        -Wmaybe-uninitialized at -O2                         58

    Not one definite case in the tree. And the two "maybe" sets are not
    the same set: **15 warnings appear only at `-O` and 8 only at `-O2`**
    -- `dRing`, `nObj`, `rSav`, the `xd2`/`yT3` line-drawing pairs on one
    side, `fSav`, `nSav`, `rT` on the other. A defect does not appear and
    disappear with an optimization flag; a path analysis that cannot
    correlate two conditions does. (`-O0` reports zero, but that proves
    nothing -- GCC documents that this warning needs optimization to
    exist at all. The evidence is the *proved* count being zero and the
    set being unstable, not the `-O0` figure.)

    Three read by hand, each a false positive for a different reason, and
    each worth knowing because the shapes recur:

    - `FReadSzLineSkip()` (io.cpp): `ch` is only read after a loop that
      exits either on EOF -- which returns first -- or on having assigned
      it. Two conditions GCC cannot correlate.
    - `InterpretEsoteric()` (intrpret.cpp): the `switch (bod)` has cases
      0-4 and `bod` runs `cRayArea-1` down to 0, with `cRayArea` 5. An
      exhaustive switch that GCC does not know is exhaustive.
    - `FSortCIList()` (general.cpp): `nMethod` is 0-5 from the switch
      surface and `GetRadio(hdlg, dr01, dr05)` on Windows, and the switch
      covers exactly that. Exhaustive over the reachable domain -- though
      this one is *fragile* rather than wrong: a sixth sort method added
      without a case would read `fCompare` uninitialized.

    **The largest sub-family is a worklist for a theme that already
    exists.** Eight of the sites are `nSav`/`kSav`/`rSav`/`fSav` --
    a value stashed under one condition and restored under another,
    which is REFACTORING.md's T7 and exactly what phase 2's P6 converted
    to the `Borrow` template (work log items 102-104). GCC's list is an
    independent census of the hand-rolled save/restore pairs P6 left
    behind, and the right time to act on these is when T7 is worked, not
    as a warning sweep. Cross-referenced at T7.

    **`-Wformat-truncation=`: every one is bounded on purpose, and the
    interesting ones are pinned by a test already.** Item 143 turned
    1,055 unbounded `sprintf` calls into bounded ones; this is GCC
    naming the buffers whose theoretical worst case still does not fit.
    Read, the 44 sites fall into three groups and none is a defect:

    - **Error messages that quote the offending input** (11 in atlas.cpp,
      plus `general.cpp`'s `FErrorValR`): "Zone rule error: ... '%s'"
      with a whole 254-byte line going into what is left of a 255-byte
      buffer. Truncating the quoted line in a diagnostic is the intent.
    - **Truncation points that are asserted** (io.cpp 542/544/570/572 and
      942, the AAF and ADB import joins): the `file-parsers` group
      already pins them -- "AAF 400-char name and location truncate to
      %d", "ADB 79-char city and country join truncates to %d" -- from
      work log items 118-120. These are the sites that used to *overflow*
      and crash a user's chart. They now truncate, at a tested point.
    - **Worst cases the values cannot reach**: `%d` of an hour, `%03d` of
      a millisecond, the sidebar and credits lines. GCC assumes `%d` of
      an `int` can be 11 characters; the value is a clamped 0-59.
      Where truncation *is* reachable it fails visibly rather than
      silently -- the ephemeris path prints "longer than %d characters,
      so truncated" two lines later (calc.cpp), a truncated `-id`
      filename fails to open, a truncated JPL URL fails to fetch.

    So the ledger keeps all 45, and REFACTORING.md's T5 says why.

    **Where this leaves the ledger: 462 warnings in 131 sites, and every
    class in it now carries a recorded verdict** -- these two, plus item
    149's (qtdialog's documented helper toolkit, `FreeProcInstance()`'s
    Win16 no-op, the third-party files, the exoplanet counting loop) and
    item 148's two (`SwissHouse()`'s discarded return,
    `CommandLineX()`'s `fPause`). Started at 857 in 209 sites four
    increments ago. `tools/warning_audit.py` fails on any addition, so
    the next warning to appear in this tree will be a new one.

151. **What the maintainer's build actually prints, which the campaign
    had not been measuring.** Items 146-150 worked the `-Wall` ledger and
    got it from 857 to 462. The maintainer's response was "still getting
    tons of warnings on build", and they were right: an ordinary
    `make` does not use `-Wall`, so what reaches the terminal is the
    *default* set -- which was dominated by the one class item 150 had
    given a verdict to instead of a fix.

    The measurement nobody had taken: **a clean `make` printed 49
    warnings in 722 lines of output**. The count understates it badly,
    because every `-Wformat-truncation` drags five lines of glibc
    `stdio2.h` `note:` behind it. Roughly 270 of those 722 lines were one
    warning class.

    **It is now 12 warnings in 182 lines**, and no behaviour moved.

    **The fix was sizing, and the shape recurs everywhere.** Almost every
    site was a buffer declared the same width as the field it holds, and
    then written with a label in front:

        char sz[cchSzDef], szT[cchSzDef];
        ...
        sprintf2(S(sz), "Special: Delta-T = %s", szT);

    That can never provably fit, whatever the values are. Twenty
    destinations got room for what their own format can emit -- the
    `sz`-with-a-label family in charts0/charts1/charts3/xcharts0/io, the
    three zone loaders' `szErr`, `FLoadAtlas`'s own error buffer (which
    it was building inside the line it quotes from), `FErrorValR`'s, and
    six formatted-field statics in general.cpp that were sized for the
    values the program produces rather than for what `%d` of an `int` can
    emit. Nothing here changes a single character the program prints:
    these formats already fit for every value it produces.

    **Two enlargements had to be reverted, and both are worth knowing.**
    Growing `GetJPLHorizons()`'s `szUrl` only moved the warning to
    `FJPLCachePut()`, which copies it into a `cchSzLine` struct field
    behind a length guard GCC cannot see -- one warning either way, so it
    stays on the site that actually truncates. And in
    `DisplayTimezoneChanges()`, `sz` and `sz1` hand their contents to
    each other with a prefix added *each way*, so whichever one is made
    larger makes the other unable to fit. That pair cannot be sized
    apart; it is left as it was.

    **The twelve that remain, each with a reason.** Five are the AAF and
    ADB import joins whose truncation points the `file-parsers` group
    *asserts* (work log items 118-120) -- enlarging those buffers would
    change what the importer keeps, which is a behaviour decision, not a
    warning fix. One is the JPL URL above. One is the `sz`/`sz1` pair.
    One is the ephemeris path, which already prints "longer than %d
    characters, so truncated" two lines later, so the truncation is
    reported rather than silent. The last four are `-Wunused-result`:
    three in placalc.cpp, which is third-party, and the exoplanet
    line-counting loop whose loop variable is load bearing (item 149).

    **The lesson is about where a net points.** `tools/warning_audit.py`
    deliberately compiles with `-Wall` so it sees more than an ordinary
    build ever will -- which is right for catching regressions, and
    exactly wrong for knowing what the person running `make` has to read.
    The audit's own count went 462 to 354; the number that mattered went
    49 to 12, and it was not in the ledger at all. It is now: the header
    of `tools/warnings.txt` records both.

    **Nets**: suite 3534/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,635; graphics matrix 0 of 224; settings round trip; six audits;
    `tools/win-tests.sh` 2 scenarios; all four builds compile.

152. **All four builds compile silently.** Item 151 got an ordinary `make`
    from 49 warnings to 12 and stopped at the ones with reasons. The
    maintainer's answer was to keep going until it is clean, so the
    remaining twelve were taken one at a time rather than dismissed.
    **`make`, `make -f Makefile.qt`, `make -f Makefile.qt.test` and
    `make -f Makefile.win` now each print zero warnings**; a console
    build is 32 lines of output where it was 722.

    Five of the twelve were the same defect, and it was worth the trip.
    **The AAF and ADB importers assembled two fields into a buffer no
    wider than one of them.** `FProcessADBFile()` joined a city and a
    country -- `cchSzDef` each -- into a `cchSzDef` buffer, so a long
    city name **discarded the country outright**; `FProcessAAFFile()` did
    the same with name and location into a `cchSzMax` buffer. Both fields
    are slices of one `cchSzLine` input line, so the buffers are
    `cchSzLine*2` and `cchSzMax` now and a pair that fits on an input
    line survives whole. This is the same code the long-line net first
    reached in work log item 118, where the bug was that the two
    assembly `sprintf`s were *unbounded*: bounding them stopped the
    crash and pinned the truncation, and this finishes the job by
    removing the truncation.

    **The `file-parsers` assertions moved with it, deliberately.** They
    read "AAF 400-char name and location truncate to 254" and "ADB
    79-char city and country join truncates to 79"; they now read
    "survive whole (406, 416)" and "keeps both (160)", with the
    arithmetic spelled out at each. This is the one behaviour change in
    the batch and it is the point of it. Falsified: putting the ADB
    buffer back to `cchSzDef` fails the new assertion with 79.

    The other seven:

    - **`DisplayTimezoneChanges()`** builds `sz` from `sz1` in one block
      and `sz1` from `sz` in another, so neither could be widened without
      breaking the other. The two dialog rows that close the cycle got a
      buffer of their own.
    - **`SwissEnsurePath()`**'s `szPath` is `AS_MAXCH` because
      `swe_set_ephe_path()` wants that width, so the destination cannot
      grow; an explicit `%.*s` precision states the truncation snprintf
      was already doing, in a form the compiler can check.
    - **`GetJPLHorizons()`**'s URL and the cache entry it is copied into
      grow together, so the length guard between them stays meaningful.
    - **`ChartExoplanet()`**'s line counter ran one extra iteration -- the
      one whose `fgets` failed -- which is what its `-2` compensated for.
      It counts the lines it actually read now, and `-1`. Proven
      equivalent on the shipped `astexo.csv` (4,545 lines, ends in a
      newline): the `-Ux` listing is byte-identical, 271 lines.
    - **placalc.cpp**'s three `fread` returns are third-party
      (REFACTORING.md non-goals) and stay unreviewed, behind a
      `#pragma GCC diagnostic` with the reason at the site.

    **Nets**: suite 3534/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,635; graphics matrix 0 of 224; the `-Ux` exoplanet listing and the
    `-N`/`-Nl`/`-Nz` atlas listings byte-identical; settings round trip;
    six audits; `tools/win-tests.sh` 2 scenarios; four builds, all
    silent.

    The `-Wall` ledger is 318 warnings in 101 sites, down from 857 --
    every one of them invisible to an ordinary build, and every class
    carrying a verdict (items 148-151). `-Wformat-truncation=` went 45 to
    1 and `-Wunused-result` 18 to 0 on the way here.

153. **The oracle gets three invariants that need no reference, and the
    parked house findings turn out to name the wrong systems.** Item 11's
    cheapest tranche: the properties the program must satisfy whatever
    the numbers are, which is T9's argument in its least expensive form.
    Three legs, seven assertions, all four of them falsified.

    - **An aspect is the same aspect from either side.** `GetAspect(i, j)`
      and `GetAspect(j, i)` ask about one pair of points, and
      `FCreateGrid()` depends on their agreeing -- it fills half the grid
      from `(x,y)` and reads the other half as `(y,x)`. 465 pairs, aspect
      and orb compared both ways. Nothing had ever checked it.
    - **A midpoint is equidistant from both sources and between them.**
      `Midpoint2()` chooses between two candidate points 180 apart, which
      is exactly where a sign error hides. 1,716 pairs swept.
    - **A progressed chart at zero elapsed time is the natal chart.**
      `CastChart()` adds `(JDp - T) / rProgDay` to the chart time, so a
      progression whose target date *is* the natal date must land back on
      the natal sky. Nothing else in the suite exercises the progression
      path at all.

    **Falsified, each against its own defect**: perturbing `GetOrb()`'s
    limit fails aspect symmetry (1 of 465 -- a boundary flip, which is
    the sensitivity you want); perturbing the orb the function *returns*
    fails the orb half (91 of 465); disabling `Midpoint2()`'s
    half-circle correction fails 435 of 1,716; adding a day to the
    progression fails 27 of 31 objects. The orb half needed a second,
    different sabotage -- the first one only moved the acceptance
    boundary and left the returned orb alone, so that assertion was
    passing unproven until it was aimed at properly.

    **And a correction to item 141 -- WHICH WAS ITSELF WRONG. See item
    157.** The paragraph below stands as written because the mistake is
    the point: it swept 40 systems and 8 latitudes but only **one date
    and one longitude**, and on that sample the findings genuinely do not
    appear. With four dates they reproduce on both engines, along with
    four more systems. Item 141 was right.

    That item parked two measured findings: "Topocentric houses run
    backwards beyond the polar circle" and "Pullen (S.Delta) produces
    zero-width houses at 70N and above". Re-measuring the partition over
    all 40 systems at 45N through 88N, on the Swiss house path that
    `nrvate.as` selects, **neither reproduces** -- Topocentric closes the
    circle at every latitude and Pullen S.Delta has no zero-width house.
    What does misbehave is **Sunshine, which has a zero-width house at
    70N and above**, and which item 141 does not mention.

    The likely explanation is that there are two house engines and the
    note does not say which it measured: `SwissHouse()` runs when
    `us.fEphemFiles && !us.fPlacalcPla` *(`FCmSwissAny()` since the Placalc
    removal)* and lets the library substitute
    at extreme latitude, while Astrolog's own `ComputeHouses()`
    (calc.cpp:502) runs otherwise and guards **only** Placidus and Koch
    (calc.cpp:508). So the finding is probably real on the Matrix path
    and was written down without the qualifier. **Not resolved here**:
    the both-engines sweep is a slow measurement and the fix is a
    maintainer decision about house math in both builds. What this item
    contributes is that the record as written is wrong, and that leg 4 of
    the oracle -- which runs at one mid latitude by design -- would have
    caught the discrepancy years earlier if it swept latitude and engine.
    That is the next increment for item 11.

    **Nets**: suite 3541/0 (up 7). Test-only change; the console binary
    does not compile qttest.cpp, so the matrices have nothing to say
    about it and were not run.

154. **T7's blessed capture helper, and the bug it was written to
    prevent was already there.** REFACTORING.md's T7 proposes "one
    blessed capture helper in shared code -- render current chart to this
    file/buffer with these dimensions, touching nothing -- built once
    from the dance `FExportChartQt()` already does correctly, then used
    by every capture site". Read against the code, half of that is wrong
    and the other half found a live defect.

    **The shared-code half does not survive inspection.** Windows does
    not do this dance at all. `DlgSaveChart()` (wdialog.cpp:555) only
    *arms* the state -- `gs.ft = ftBmp; us.fGraphics = wi.fRedraw =
    fTrue;` -- and lets the next redraw perform the export, saying so:
    "Saving actual chart output isn't done until the next redraw."
    `wdriver.cpp`'s autosave is a third shape again, re-running
    `Action()` after the screen draw and restoring by *dividing* what it
    multiplied. The Qt port cannot use the redraw-driven form, which is
    why `FExportChartQt()` is synchronous with an explicit save/restore.
    That is a deliberate divergence, not duplication, and a shared helper
    would have exactly one caller. Recorded rather than done, the way
    items 87 and 88 closed T3's harvest.

    **The Qt half was real, and it was broken.** There are two text
    captures in the port and they are the same dance:
    `CaptureTextChartQt()` in qtdriver.cpp and `ShowExportTextDialogQt()`
    in qtdialog.cpp -- the File menu's **Export Chart Text Output**. The
    first saves and restores three globals; the second saved two.

    The missing one is `is.S`, and the reason is not obvious, which is
    why one copy had a paragraph about it and the other had nothing.
    `Action()` (astrolog.cpp:151) opens `is.S` on `is.szFileScreen` and
    `fclose()`s it at the end (astrolog.cpp:338) **without putting the
    caller's back**. The whole GUI runs inside an `Action()` call already
    (main -> Action -> FActionX -> InteractQt), so an export is a *nested*
    one: afterwards `is.S` points at a closed `FILE`, everything printing
    through it writes to a dead handle, and the outer `Action()`
    `fclose()`s the same handle a second time on the way out, which
    glibc catches as "invalid stdio handle" and aborts on.
    `NPromptSwitches()` (astrolog.cpp:464) saves and restores it around
    its own nested call for exactly this reason.

    **Reproduced before it was fixed**, in the probe: `is.S == stdout` is
    true before Export Chart Text Output's dance and false after.

    `CaptureTextToFileQt()` in qtdriver.cpp is that dance, once, with the
    three globals and the reason for each at the definition. Both callers
    use it. The export dialog passes `us.fTextHTML` through rather than
    forcing it, so the File Settings "Export as HTML" choice still
    decides and nothing else about the export moves.

    New `text-export` group, 4 assertions, and it puts `is.S` back by
    hand after checking it so a regression fails this group instead of
    taking the rest of the suite down. **Falsified**: deleting the
    `is.S` restore fails it.

    **And a correction to yesterday's claim.** Item 152 said all four
    builds compile silently. That was measured with an *incremental*
    `make -f Makefile.qt`, which never recompiled `qtdialog.o` -- the
    exact trap CLAUDE.md names ("if a check claims to have rebuilt
    something, look at the binary's timestamp"). Touching qtdialog.cpp
    here surfaced a format-truncation warning that had been there the
    whole time. Fixed, and all four re-verified with `make clean` first.

    **Nets**: suite 3545/0; four clean builds, zero warnings each; four
    audits and the settings round trip; ledger 318 -> 316. Qt-only
    change, so the console matrices have nothing to say about it.

155. **T6's refactor has nothing left to do, and the audit it prompted
    found a rendering gap instead.** T6 asks to "push the remaining
    in-function `#ifdef`s down into those bottlenecks so each backend is
    one block per primitive, not confetti", citing 52 backend
    conditionals in xgeneral.cpp and 44 in xscreen.cpp.

    **Re-measured, attributing every one to its enclosing function**
    (51 and 44 today, so the metric matches):

        xgeneral.cpp  51  DrawSz 8, DrawDash 5, DrawPoint 4, DrawBlock 4,
                          DrawColor 3, DrawArc 3, DrawEllipse2 3,
                          KiCity 3, DrawThick 2, DrawClearScreen 2,
                          DrawFill 2, file scope 4
        xscreen.cpp   44  InteractX 32, BeginX 4, InitColorsX 2,
                          file scope 6
        xdevice.cpp   23  BeginFileX 5, FBmpDrawBack 4, FBmpAntialias 4,
                          FBmpDrawMap 3, FBmpDrawMap2 3, others 4

    **There is no confetti.** Every branch in xgeneral.cpp is already
    inside a drawing primitive -- which is what E1 closed by shape audit
    on 2026-08-29 (work log item 86) -- and 32 of xscreen.cpp's 44 are in
    `InteractX`, the event loop that E3 says is inherently per-backend
    and stays. There is nothing to push down; the destination is where
    they already are. Closed by measurement, like T3's harvest and T7's
    shared half.

    **But the audit was not wasted.** E1 also claimed "everything above
    them, all of xcharts*, is target-free". That is **not true**: there
    are 11 backend conditionals in the chart layer, and the shape T6
    names as its incident class -- a `WIN`-only branch with no QT twin --
    is exactly what they are. Seven are understood divergences already
    recorded elsewhere (the Windows-only `gTraTraTim`/`gTraNatInf` chart
    modes, `wi.nAntialias`, `DrawTurtle2`, `gs.nDecaType == 6`'s heart
    decoration, the aspect-list scroll offset). **One is a real gap.**

    **`XChartRising()` draws without its altitude gradient on Qt, and a
    backend `#ifdef` is the only reason.** xcharts2.cpp:1682:

        if (!gi.fBmp || !gs.fColor || (gi.fFile && gs.ft > ftBmp)
        #ifndef WINANY
          || !gi.fFile
        #endif
          )
          n = (n << 1) | (alt >= 0.0);          // one bit per object
        else
          n = (n << 8) | (alt >= 0.0 ? 192+... : 64+...);   // a byte each

    The 8-bit branch accumulates one byte per object across up to three
    objects, which is a packed RGB -- which is why Windows hands `n`
    straight to `BmpSetXY()` when `gi.fBmp`. Probed on the Qt screen
    path: `gi.fBmp=1 gs.fColor=1 gi.fFile=0 gs.ft=0`, so **every other
    clause is false and the `#ifndef WINANY` line is the only thing
    forcing the one-bit path**. Qt's on-screen Rising chart is drawn in
    eight flat palette colours where Windows draws a gradient.

    The clause is not arbitrary: the non-Windows draw below it is
    `DrawColor(ki[n])`, and `ki` is `KI ki[8]` -- an eight-entry palette
    that a packed RGB would index far out of bounds. So it is load
    bearing *as written*. But `KvFromKi()` is
    `((ki) >= 0 ? rgbbmp[ki] : -(ki))`: a negative KI already carries a
    packed RGB, so `DrawColor(-(KI)n)` is the gradient path without any
    new machinery, and `gi.bmpRising` is declared and freed
    unconditionally already -- only `BmpCopyToWin()`'s `HDC` is
    Windows-specific.

    **Not fixed here, deliberately.** It is a visible rendering change to
    a chart, it wants a Windows side-by-side to say what the target
    looks like, and it is a port increment rather than the refactor T6
    asked for. Recorded with the mechanism and the one-line shape of the
    fix so the next session starts from the measurement.

    **Nets**: no code change; probe only. The measurement script is in
    the work log rather than a tool, since it answered its question once.

156. **The Rising chart draws its altitude gradient on Qt.** Item 155
    measured the gap and left it; this closes it. Two lines.

    `XChartRising()` packs one value per pixel column, either one bit per
    object -- an index into `KI ki[8]` -- or one byte per object, which
    across up to three objects is a packed RGB. The choice was:

        if (!gi.fBmp || !gs.fColor || (gi.fFile && gs.ft > ftBmp)
        #ifndef WINANY
          || !gi.fFile
        #endif
          )

    That last clause sent every non-Windows **screen** render down the
    one-bit path. Probed on Qt: `gi.fBmp=1 gs.fColor=1 gi.fFile=0
    gs.ft=0`, so it was the only reason. Windows drew a gradient there
    and so did every build's `-Xb` file render; only the Qt and X11
    screens did not.

    The clause was load bearing as written, because the draw it guards is
    `DrawColor(ki[n])` into an eight-entry palette that a packed RGB
    would index far outside. But `KvFromKi()` is
    `((ki) >= 0 ? rgbbmp[ki] : -(ki))` -- **a negative KI already carries
    a packed RGB**, which is how DrawPoint's own PostScript branch passes
    one (`DrawColor(-(int)gi.kvCur)`). So the guard comes off and the
    draw becomes `DrawColor(!gi.fBmp ? ki[n] : -(KI)n)`.

    Qt's `DrawPoint()` paints `gi.kvCur` exactly, so it gets the true
    colour. X11's `DrawColor()` maps a negative KI to the nearest palette
    entry (`ki = KiFromKv(-ki, fTrue)`), so X11 gets an approximation --
    which is what X11 does with every RGB value in this program, not a
    new compromise.

    **Measured, not eyeballed**: the Qt screen render goes from **9
    distinct colours to 80,595**, and its colour profile now matches the
    `-Xb` file render that was already correct -- black, white, the
    191-grey frame, then a long tail of gradient shades.
    **Falsified**: putting the clause back drops it to 16 and fails.

    New `rising-gradient` group. Getting it to survive the full suite took
    three tries and every one was the inherited-state trap this file's
    header warns about: it passed alone and drew **3** colours in the
    full run, then 9 after borrowing `gs.fColor` and clearing
    restrictions, and only passed once `gi.fBmp` was borrowed too. All
    three are genuine preconditions -- without a 24 bit target, eight
    palette colours is the *right* answer -- so the test states them
    rather than assuming them.

    **Nets**: suite 3547/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,635; graphics matrix 0 of 224 -- the last one matters here,
    because it renders to *files*, where the clause never applied: it
    proves the file path did not move while the screen path did.
    `tools/win-tests.sh` 2 scenarios; four builds, zero warnings each.

    One process note. Undoing a bad edit here, I reached for
    `git checkout qttest.cpp`, which CLAUDE.md forbids by name -- it
    reverts the file's whole share of the change, not the one line. It
    cost nothing this time because everything else in that file was
    committed, which is luck rather than method. And the edit that needed
    undoing was `int cColor = 0;` colliding with `#define cColor 16` in
    astrolog.h: the `c` prefix means "count of" and the namespace is
    already occupied, which CONVENTIONS.md says and I did not check.

157. **Item 153's correction was itself wrong, and the real answer is
    seven house systems, not two.** This retracts a claim made and
    committed earlier the same day, which matters more than the finding.

    Item 153 reported that item 141's two parked findings -- Topocentric
    wrapping beyond the polar circle, Pullen (S.Delta) with zero-width
    houses -- **do not reproduce**, and that *Sunshine* misbehaves
    instead. That measurement swept 40 systems and 8 latitudes on the
    Swiss engine at **one date and one longitude**. Item 141 was right
    and item 153 was wrong: with four dates and longitudes the original
    findings reproduce immediately, on both engines.

    The lesson is the project's own rule turned on its author. "Verify a
    diagnosis before acting on it" was followed; the sample was not
    questioned. A single date is not a test of a claim about polar
    behaviour, because several house constructions key off the Sun's
    declination and December is where they break.

    **What the full sweep says** -- 40 systems x 8 latitudes x 4
    date/longitude cases x both engines, 99 bad combinations:

        system            failure       engines
        Pullen (S.Delta)  zero-width    Matrix + Swiss
        Topocentric       cusps wrap    Matrix + Swiss
        Sunshine          zero-width    Swiss
        Campanus          cusps wrap    Matrix + Swiss
        Regiomontanus     cusps wrap    Matrix + Swiss
        APC               cusps wrap    Swiss
        Savard-A          cusps wrap    Swiss

    "Cusps wrap" means the twelve gaps sum to 1080, 1800, 3240 or 3960
    degrees instead of 360 -- the cusps go round the circle three to
    eleven times, so house assignment is meaningless rather than merely
    odd. `ComputeHouses()` (calc.cpp:508) guards **two** systems,
    Placidus and Koch, falling back to Porphyry with a warning; Swiss
    substitutes for its own Placidus and Koch. Nothing covers the other
    seven, and Pullen S.Delta fails at 66N -- *below* the polar circle
    the existing guard keys on (`rDegQuad - is.OB`).

    **Oracle leg 4b** now sweeps the invariant across latitude and
    engine, which is what leg 4 could not see running at one mid latitude
    on whichever engine was configured. It asserts the partition holds
    for every combination outside the seven, and that all seven still
    fail -- so a system that starts degenerating shows up, and one that
    gets fixed shows up too. **Falsified both ways**: dropping
    Pullen S.Delta from the set reports it as a new degeneracy; adding
    Porphyry, which is healthy, fails the "still unfixed" half.

    The set is pinned **without latitude thresholds**, and that is the
    second lesson from the same mistake: a first version stored the
    lowest failing latitude per system, taken from one sample, and the
    oracle's own grid contradicted it within the hour. The latitude moves
    with the date; the set does not.

    **Not fixed, and this one really is a maintainer decision.** Widening
    the guard changes house math for seven systems in both builds, and
    the two engines would need it in different places -- `ComputeHouses()`
    for the Matrix path, and something after `swe_houses_armc_ex2()` for
    the Swiss one, since five of the seven fail there. The evidence is
    above; the shape of the fix is the existing Placidus/Koch guard,
    widened.

    **Nets**: suite 3551/0; oracle 322 assertions, 187ms for the added
    sweep. Test-only change.

158. **Five house systems stop returning cusps that circle the zodiac
    three to eleven times.** Item 157 measured seven systems degenerating
    toward the pole and left the fix as a maintainer decision. Taken.

    **Reading them separated two classes that the measurement had
    lumped together.** Pullen (S.Delta) and Sunshine produce a
    *zero-width house* -- two cusps on the same degree -- but their gaps
    still sum to 360, so the circle is still covered exactly once.

    For Pullen the collapse is demonstrably deliberate:
    `HousePullenSinusoidalDelta()` says
    `chouse[sAqu] = chouse[sPis] = Midpoint(...)` when a quadrant is
    under 30 degrees wide, because three houses will not fit in it. That
    is its author's degenerate case, not a broken partition.

    **For Sunshine that is an assumption, and it is flagged rather than
    claimed.** Sunshine is `ch = 'I'` handed to
    `swe_houses_armc_ex2()` -- the behaviour is inside the Swiss
    Ephemeris library, which this project treats as third-party
    (REFACTORING.md non-goals). All that is established is that its gaps
    sum to 360, which is why the guard leaves it alone; whether the
    zero-width house is intended by the library or is a defect in it is
    **not** established here. Checking that means reading `swehouse.c`
    and is open.

    The other five -- **Topocentric, Campanus, Regiomontanus** on both
    engines, **APC** and **Savard-A** on the Swiss one -- return cusps
    whose gaps sum to **1080, 1800, 3240 or 3960** degrees. Those do not
    partition anything.

    **The fix is a post-condition, not a list.** `FEnsureHousePartition()`
    (calc.cpp) sums the twelve gaps and, if they do not come to 360,
    prints the warning the Placidus/Koch guard already prints and falls
    back to Porphyry. It is called at the end of `ComputeHouses()` and at
    the end of `SwissHouse()`'s own branch, so **one check serves both
    engines** -- which matters because five of the seven fail on the
    Swiss path, where the existing guard does not reach. It also catches
    a system that starts failing without anyone adding it to a list.

    Checking the *sum* and not the minimum gap is what keeps the two
    deliberate collapses working. That distinction is the whole reason to
    read the code rather than act on the measurement.

    **What a user sees.** Longyearbyen (78N13), December, Topocentric:

        before   <9>22Can17  <10>13Can39  <11> 0Can54  <12> 4Tau09
        after    <9> 4Sag24  <10>13Cap39  <11> 4Aqu24  <12>25Aqu09

    Three consecutive cusps inside 22 degrees of Cancer, then a jump to
    Taurus, become three clean ~30-degree steps. The Ascendant
    (`15Pis54`) is identical either way -- it was only the intermediate
    cusps that were meaningless -- which is why this survived so long.

    **Falsified**: removing both calls puts 26 combinations back into
    oracle leg 4b's "NEW polar degeneracy" list and fails it. The leg's
    expected-degenerate set is two now, not seven.

    **Nets**: suite 3551/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,635; graphics matrix 0 of 224 -- all three pinned at Seattle, so
    they prove the change is confined to the latitudes it targets rather
    than proving it works; oracle leg 4b is what proves that. Settings
    round trip; five audits; `tools/win-tests.sh` 2 scenarios; four
    builds, zero warnings each.

    One process note, caught by the project's own rule. The inserted
    block went in with bare `\n` and left 43 LF-only lines in a CRLF
    file. The `CR == LF` assertion is what caught it, exactly as
    CLAUDE.md says it would -- "assert CR == LF after every scripted
    write" is not advice, it is the only thing standing between a
    scripted edit and a file that diffs as entirely rewritten.

159. **The source becomes LF, four categories stay as they ship, and a
    conversion sweep corrupted 28 binaries on the way.** The maintainer
    asked whether anything still needs CRLF in 2026. Measured: no, not in
    the source.

    **The evidence.** Converting every CRLF file and rebuilding left
    **all 64 object files byte-identical** -- 31 from g++ 11 on Linux, 33
    from mingw g++ 10 for Windows -- which is P7's standard for a change
    that must not touch generated code. `windres` produces the same
    `.res` from either input. The tree was a 55/53 split, upstream's
    files CRLF and this fork's own LF, held together by a per-file rule
    that had been broken four times before being caught and twice more
    since (items 145 and 158, the second one this same day).

    **Four categories are deliberately not converted**, each listed in
    `.gitattributes` with its reason:

    - **Binaries** -- `.se1`, `.ttf`, `.pdf`, `.docx`, `.rtf`, images.
    - **Files Windows or VMS tooling owns** -- `.sln`, `.vcproj`,
      `.vcxproj`, `.rc` (Visual Studio's resource editor), `.def` (the
      Windows linker), `.url` (Explorer's Internet Shortcut format),
      `makefile.com` (a VMS DCL procedure).
    - **`font/`**, a third-party distribution, table and OFL FAQ included.
    - **The data files the program parses**, `.as` and `.csv`. **This one
      is not cosmetic.** With `astrolog.as`, `atlas.as`, `timezone.as`
      and `nrvate.as` converted, `tools/switch-matrix.sh` moved six lines:
      `-0q` went from "Assuming first century C.E. is really meant
      instead of 1908 / Couldn't find anything in atlas matching
      location" to "Value 0 out of range from 1 to 12" twice. Something
      in the data parsers reads a CR as content. Not diagnosed here; the
      files stay as they ship and the diff is the evidence.

    **And the sweep corrupted 28 binary files.** The conversion loop
    excluded three extensions -- `.png`, `.ico`, `.bmp` -- so it stripped
    `\r` bytes out of every `.se1` ephemeris, every `.ttf`, the `.pdf`s
    and the `.docx`s. `earth.bmp` survived because it happened to be on
    the list; nothing else did. It was caught by the maintainer reading
    `git status`, and independently by a parallel session running the
    suite against `./ephem` and seeing "Ephemeris file
    ./ephem/sepl_18.se1 is damaged (0)". All 28 were restored from HEAD
    and verified byte-identical.

    Two things follow, and the second is the one that matters.
    An exclusion list written from memory is not an exclusion list.
    And **the guard has to be the thing that cannot be forgotten**:
    `.gitattributes` now marks the whole tree `-text`, so a clone on
    Windows with the default `core.autocrlf=true` cannot rewrite
    anything, and `tools/line_endings_audit.py` is the seventh standing
    audit. Its failure message says to add a file to the skip list rather
    than to strip its CRs, because the message it *used* to print --
    "Strip them: tr -d '\r' < FILE" -- was, for a few minutes, precise
    instructions for repeating the corruption.

    **Nets**: 64 objects byte-identical; four builds clean with zero
    warnings; suite 3551/0; chart matrix 0 of 6,936; switch matrix 0 of
    75,635 *after* the data files were put back, which is how the parser
    sensitivity was found; graphics matrix 0 of 224; seven audits and
    three generated tables; settings round trip; `tools/win-tests.sh`.

    Two generators needed a one-line fix: `rc_accel.py` and `rc_cmd.py`
    split the resource on a literal `'\r\n'`, which found nothing the
    moment anything was LF. They use `splitlines()` now and take either.

160. **Sunshine's zero-width house is a guard the library wrote and then
    commented out.** Item 158 left two systems alone because their gaps
    still sum to 360, and justified it by reading
    `HousePullenSinusoidalDelta()`. That argument covers Pullen
    (S.Delta); item 158's own correction noted it was extended to
    Sunshine by analogy, without evidence. Read properly, the analogy is
    wrong.

    Sunshine is `ch = 'I'` handed to `swe_houses_armc_ex2()`, so the
    behaviour is in `swehouse.cpp`. That file falls back to Porphyry
    inside the polar circle for **Placidus** (line 1831), **Koch** (1251)
    and **Regiomontanus** (1628), each with the same message: "within
    polar circle, switched to Porphyry". Its Sunshine dispatch has that
    fallback ready too, at line 1175 --

        if (retc == ERR) {  // only Makransky version does this
          strcpy(hsp->serr, "within polar circle, switched to Porphyry");

    -- and the check that would return ERR is **commented out in both
    Sunshine solutions**, Makransky at 2919 and Treindl at 3055:

        // if (90 - fabs(lat) <= ecl) {
        //   strcpy(hsp->serr, "Sunshine in polar circle not allowed");
        //   return ERR;
        // }

    Astrolog asks for `'I'`, the Treindl solution. So it receives cusps
    that the library's own author wrote a guard to refuse, in a file that
    refuses them for every comparable system. That is not a deliberate
    degenerate case; it is a disabled one.

    **Fixed at the boundary, not in the library.** Third-party code is
    out of scope (REFACTORING.md non-goals) and editing `swehouse.cpp`
    would be a merge liability; the check Astrolog already performs on
    the result is in scope. `FEnsureHousePartition()` now treats a
    zero-width house as degenerate as well as a non-closing circle, and
    produces exactly the Porphyry fallback that file uses everywhere
    else. The three systems built by `HousePullenSinusoidalDelta()`
    (`hsSineDelta`, `hsSineDeltaEP`, `hsSineDeltaVtx`) are exempt,
    because that collapse **is** deliberate and is Astrolog's own.

    **The two thresholds had to be made to agree, and finding that out
    cost a wrong first attempt.** The guard first tested `rGapMin > 0.0`
    while the oracle's sweep called anything under 0.001 degrees
    degenerate. Sunshine's narrowest house is a rounding error rather
    than an exact zero, so the guard passed the chart and the oracle
    failed it -- the fix appeared not to work. Both use 0.001 now (3.6
    arcseconds), with a comment at the guard saying why, because two
    checks that disagree about what "degenerate" means will disagree
    again.

    Longyearbyen, June, Sunshine: cusps 9/10/11 were `25Tau59`,
    `13Can18`, `22Leo51` -- 48 and 39 degree steps around a collapsed
    pair -- and are now `10Gem34`, `13Can18`, `10Leo34`, with the warning
    printed. **Falsified**: dropping the zero-width half of the condition
    puts Sunshine back in oracle leg 4b's new-degeneracy list at 70N,
    75N and 82N.

    Leg 4b's expected-degenerate set is one system now: Pullen (S.Delta),
    whose collapse its author wrote.

    **Nets**: suite 3551/0; chart, switch and graphics matrices all 0 --
    they are pinned at Seattle, so they prove containment and leg 4b
    proves the fix; settings round trip; audits; `tools/win-tests.sh`;
    four builds, zero warnings each.

161. **A return really returns, and the chart matrix learns about the
    pole.** Item 11's next oracle invariant, plus the coverage gap the
    house work exposed.

    **Leg 9: the return.** Astrolog has no "cast the return chart"
    command -- `-tr` searches a month for the moments a transiting object
    conjoins its own natal position, and `-5` (`us.fListAuto`) appends
    each hit to the chart list. That makes the invariant checkable end to
    end rather than by reimplementing the search: restrict both charts to
    the Sun, run `ChartTransitSearch()` over the month a year after the
    natal one, then cast every moment it reported and require the Sun to
    be back where it started. Nothing else in the suite calls that
    function at all.

    **Falsified** where it counts -- in the search, not in the check.
    Adding `ciEvent.tim += 24.0` before `FAppendCIList()` makes the
    reported moment a day late, and the leg fails with the Sun one degree
    off. A test that only perturbed its own comparison would have proven
    nothing.

    **And the matrices could not have caught any of the house work.** A
    parallel session pointed out that items 157, 158 and 160 changed
    house math across six systems, 205 lines in four files, and moved
    **nothing** in 71 text charts or 224 renders. That is consistent --
    the fixes bite toward the pole and both matrices pin Seattle and
    Chicago -- but it means the differentials were blind to exactly the
    code being changed, and a regression there would have diffed to zero.

    `tools/chart-matrix.sh` now ends with six house systems cast at
    **Longyearbyen, 78N13, in December**: the latitude where the
    constructions degenerate, the month when the sun-declination ones do,
    and a city in the shipped atlas. **Proven to have teeth**: against a
    binary from before the guards it moves 166 lines, and all of them are
    inside the new section -- the 6,936 lines above it are byte-identical,
    so the case adds coverage without disturbing any.

    **Nets**: suite 3553/0; switch and graphics matrices 0 against HEAD;
    chart matrix 0 against HEAD and 166 against the pre-guard binary,
    which is the point; settings round trip; line endings; four builds,
    zero warnings each.

162. **Half of T4's gap closes, and five settings turn out to have been
    untested.** Item 140's bug -- the whole `-b` backend family silently
    dropped by the settings writer for five days -- fell through a hole
    that neither standing check could see. `registry_audit.py` verifies
    every spelling the program *writes* resolves to a row, not that every
    setting *gets* written; and the round trip could not see it because
    the fixture never set those fields.

    A **static** audit in the other direction was measured and rejected
    on 2026-09-01 (recorded at T4): of the 120 settings fields
    `switch.cpp` assigns, 69 are never named in `FOutputSettings()`, but
    most are false positives because the writer packs values -- one
    `:YXG %06d` line carries six `gs.nGlyph*` fields without naming any.
    A script would have to learn the writer's encoding.

    **The behavioural version needs no encoding: put the switch in the
    fixture and let leg 3 prove it round-trips.** So the question is only
    which switches are in it. Measured: of `rgswranged[]`'s 71 rows, 54
    are AstroExpression hooks that `-od` structurally cannot persist
    (QT_TESTING.md says so), leaving 17 -- and **five of those had no
    fixture line**: `-YAa` (aspect angles), `-YjC` (house influences),
    and `-Yk0`, `-Yk7`, `-Yk` (the rainbow, ray and main colour tables).
    Leg 3 was proving nothing about any of them.

    All five now have one, and the fixture is 36 sentinels.
    `tools/fixture_coverage_audit.py` is the eighth standing audit and
    fails if a row loses its line. **Falsified**: deleting the `-Yk0`
    line fails it naming that switch.

    One of the five nearly read as a second item-140. `-YAa` looked
    unsaved -- nothing in io.cpp emits that spelling -- but the writer
    stores aspect angles as `-Aa 5 66.6`, a different spelling, and it
    round-trips correctly. The fixture's EXPECT pattern names the *saved*
    spelling rather than the switch, which is why it can express that at
    all, and the audit's header says so: a missing line is not evidence
    of a missing save.

    **What is still open, measured rather than waved at.**
    `rgswitchdef[]` has 191 rows, 41 declaring `carg>0`, of which 31 are
    absent from the fixture. Most are imperative rather than settings --
    `-x` casts a harmonic chart, `-XI` loads a background bitmap, `-YYt`
    prints formatted text -- so "takes an argument" is not the same
    question as "is a saved setting", and separating them needs a
    judgement per row rather than a filter. That is the next increment,
    and item 140's own `-b` family lives there.

    **Nets**: settings round trip all three legs, 36 sentinels; eight
    audits; suite 3553/0.

163. **The graphics matrix counted its own failures and threw the count
    away.** A parallel session running it in an isolated checkout got
    `rc=0` with 115 of 224 renders missing. The tool is item 148's, and
    its header says, in its own words, that "a render that produces NO
    file prints MISSING and the run's tail counts them" because "a
    harness whose invocations all fail diffs to zero and reads exactly
    like a proof". It counted them. It printed them. Then it ended with

        echo "== $runs renders, $missing produced no file"

    and nothing set an exit status from `$missing`.

    **Reproduced here at full strength**: pointing `GRAPHICS_MATRIX_CFG`
    at a malformed settings file makes **all 224 renders fail**, and the
    old script reported that as success. Two such runs diff to zero
    against each other, which is the exact shape the header warns about,
    written by someone who had just written the warning.

    Fixed: nonzero exit when any render produced no file, with a message
    naming the two causes worth checking first (a config that does not
    resolve the ephemeris, and a binary at a deep path). **Falsified both
    ways**: the malformed config now exits 1 naming 224 of 224, a normal
    run exits 0.

    **One claim from that report did not reproduce and is not written
    down as fact.** The 115 failures were attributed to running against
    the bundled `ephem/` rather than `/swe`. Pointing `-Yi1`, `-Yi2` and
    `-Yi3` at `./ephem` here gives **0 of 224 missing**, so whatever
    caused it is environmental rather than a property of the bundled
    ephemeris, and the header says only that the config must resolve the
    ephemeris. The exit status is what makes the difference visible
    either way, which is the point: the fix does not depend on knowing
    why a render failed.

    **Nets**: the harness against itself, both directions; suite 3553/0;
    unchanged behaviour otherwise -- this is a status line, not a render.

164. **The suite's intermittent was nine hard-coded temp filenames, and
    two sessions running it at once.** Work log item 141 recorded a
    "(0 bytes)" failure in the `long-strings` group -- "two failures in
    about sixteen runs, not reproduced, not diagnosed, not claimed
    fixed". A parallel session hit it hard enough today to reproduce it 7
    times in 8 at `627480a` and 5 in 8 at `28599d4`, so it was neither
    new nor rare; it had simply never been cornered.

    **The clue was that it passes alone.** `long-strings` on its own:
    clean every time, 5 of 5 and later 4 of 4. In the full suite: about
    half. That reads as an inter-test interaction, and two wrong guesses
    followed -- the group's own nested `Action()` calls not restoring
    `is.S` (fixed anyway as hygiene, and measured as making no
    difference: 2 of 5 became 4 of 6), and `menu-actions` leaving state,
    which does reproduce it but only because it makes the run longer.

    **It is not an interaction between tests. It is an interaction
    between PROCESSES.** Every temporary path in qttest.cpp was a fixed
    name -- `/tmp/astrolog-qt-longstrings.txt` and eight siblings -- and
    the loop does `remove(szOut); Action();` per chart mode. Two suites
    running at once share all nine. One process removes the file the
    other is about to measure, and the measurement is exactly the
    assertion's subject: `cb > 0`.

    **Measured, and it is not subtle.** Four solo runs: clean, clean,
    clean, clean. Four *pairs* run concurrently: every one of the eight
    processes failed. Across those eight runs, **70 assertion failures**.
    With the nine names carrying `getpid()`: the same four concurrent
    pairs produce **0**.

    That also explains the history. Item 141's 2-in-16 was a day with one
    session running; today's 5-in-8 and 7-in-8 were measured while two
    sessions were both running suites, and neither of us thought to say
    so. **A rate that depends on who else is on the machine is not a
    rate**, and both of us quoted ours as though it were a property of a
    commit.

    **What is NOT fixed, and is a different bug.** After the temp names
    were made unique, six solo runs gave five clean and one `rc=134`,
    and the concurrent set produced two `rc=134` and one `rc=139`
    alongside its zero assertion failures. Every one of those crashes
    ends on the same line: `free(): invalid pointer` or a segfault
    immediately after `PrintProgress("Writing wireframe to file.")`.
    So the wireframe writer has a memory bug of its own, roughly 1 run in
    6, entirely independent of the temp files. `WriteWire()` walks
    `gi.bm` -- the bitmap allocation reused as wireframe scratch -- from
    its start to `gi.pwWireCur`, and `WireNum()`'s bound check tests the
    offset *before* writing a 2-byte `word`. That is where to start; it
    is not diagnosed here and this item does not claim it is.

    **Nets**: 70 assertion failures across 8 concurrent runs before, 0
    after; solo runs unaffected; suite 3553/0 when it does not hit the
    wireframe crash.

165. **The abort was mine, from six hours earlier, and it is the exact
    incident CLAUDE.md records.** Item 164 fixed the suite's "(0 bytes)"
    failures and left a separate crash: `free(): invalid pointer` or a
    segfault, about one full-suite run in six. It localised that crash to
    the wireframe writer, because every crashing run's last line was
    `Writing wireframe to file.` **That localisation was wrong**, and
    wrong for a reason this same session had already diagnosed and then
    failed to apply: `PrintProgress()` writes to **stderr**, which is
    unbuffered, while the suite's own output is block-buffered when
    redirected. The last line before a crash is the last *unbuffered*
    line, not the last thing that happened.

    One `gdb` run settled it:

        #9  _IO_free_backup_area (fp=0x5555562f7910)
        #10 _IO_new_file_overflow
        #11 __GI__IO_putc
        #12 PrintSz(char const*)
        #13 ChartTransitSearch(int)

    `ChartTransitSearch()` is called from **oracle leg 9**, added the
    same day in work log item 161. It prints its results through
    `PrintSz()`, which writes to `is.S` -- and `is.S` is only ever opened
    by `Action()`. The GUI runs inside one, so `putc()`ing into that
    stream from a test made glibc free a backup area it never allocated.

    CLAUDE.md states this verbatim, under "Working method": *"A
    regression test can be the regression. A new test called a print
    routine outside `Action()`, so it wrote to a `FILE *` nothing had
    opened; glibc freed a buffer it never allocated and the suite began
    aborting six runs in twelve."* That is work log item 145, and leg 9
    reproduced it on a day the same lesson was quoted twice in commit
    messages.

    Fixed by giving the search a stream of its own -- a temp file, with
    `is.S` saved and restored around the call, the pattern
    `CaptureTextToFileQt()` uses. **10 solo runs clean where it was about
    1 in 6, and two concurrent pairs clean.** The `gdb` backtrace is the
    proof of mechanism; the run counts are the proof of fix.

    **Two corrections owed.** The wireframe writer is exonerated: item
    164's "WriteWire walks gi.bm ... that is where to start" sent a
    parallel session to analyse code that was never involved, and it
    produced a careful reading of an unchecked read there that may still
    be worth fixing on its own merits but is not this crash. And item
    164's "roughly 1 run in 6, independent of the temp files" was right
    about the independence and wrong about everything else.

    The general lesson is not "read backtraces" -- it is that **a
    diagnosis from output ordering is worthless when stderr and stdout
    have different buffering**, and this session identified exactly that
    hazard hours before relying on the ordering anyway.

    **Nets**: suite 3553/0; 10 solo runs and 2 concurrent pairs with no
    crash; four builds clean.

166. **Two buffer guards reported the overflow and then performed it.**
    Chasing item 165's crash put two sessions in `xdevice.cpp`'s
    wireframe code, and it turned out not to be the crash at all. Reading
    it anyway found something else -- which is a hazard as much as a
    result, since "we were looking there anyway" is how a coincidence
    gets promoted into a cause. This one stands on the code, not on any
    incident.

    `WireNum()` and `WriteMetaWord()` both do:

        if (offset >= limit) {
          PrintError("... would be more than %ld bytes.");
          Terminate(tcFatal);
        }
        *cursor = value;    // <-- reached anyway
        cursor++;

    **`Terminate()` returns** when `us.fNoQuit` is set -- its first two
    lines are `if (us.fNoQuit) return;` (general.cpp:3377) -- and
    `us.fNoQuit` is `-0q`, a documented switch that
    `tools/switch-matrix.sh` exercises. So under `-0q` each guard prints
    its message and then writes one word past the end of `gi.bm`, and
    keeps doing so for the rest of the drawing. Both fixed with a
    `return`, which is what the message already claims happens.

    **No reproduction, and that is stated rather than glossed.** At the
    default `gi.cbWire` of 8 MB the wireframe cannot get there: `gs.xWin`
    and `gs.yWin` are clamped to `BITMAPX`/`BITMAPY` (xscreen.cpp:1573),
    and pushing the canvas and object count as far as the clamp allows
    plateaus at 8.88 MB of *output text*, roughly 5 MB of buffer. The
    path is reachable when the allocation itself came back smaller --
    `gi.cbWire` starts at MAXMETA and is reduced by MAXMETA/8 per failed
    attempt -- so it wants memory pressure as well as `-0q`. Narrow, but
    the code is wrong regardless of how narrow.

    **Two other findings in the same function are recorded and NOT acted
    on**, both from the parallel session, both correct and neither a
    cause of anything observed:

    - `WireNum()`'s guard tests the offset before writing a 2-byte word,
      so the arithmetic hole is at `offset == cbWire-1`. Unreachable:
      the cursor starts at offset 0 and advances by one word, so every
      offset is even, and `cbWire` is `MAXMETA` decremented by
      `MAXMETA/8`, so it is even too. An even offset never equals an odd
      `cbWire-1`.
    - `WriteWire()`'s loop is `while (pw < gi.pwWireCur)` with no check
      that a whole record remains, and the segment branch reads
      `pw[0]`..`pw[5]`. A short tail would read up to five words past the
      cursor. Not reachable today either, because the writer only ever
      appends complete records -- and the one thing that could have left
      a partial record is the fall-through fixed above.

    That last point is the reason to fix the fall-through even without a
    reproduction: it was the only way to create the partial record the
    over-read needs.

    **Nets**: suite 3553/0; chart, switch and graphics matrices all 0;
    `tools/win-tests.sh`; four builds, zero warnings each. Behaviour is
    unchanged wherever the buffer does not overflow, which is everywhere
    the matrices reach.

167. **The build system, asked what needed work: seven answers, and the
    two that mattered could hand you a binary that did not match its
    source.**

    It started as a smaller question -- "why does `make` not build
    `astrolog-qt` by default?" -- and the honest answer is that `Makefile`
    is upstream's and builds upstream's binary, while this fork's three Qt
    makefiles are its own. Ten scripts here expect a plain `make` to leave
    `./astrolog` behind, so the default target cannot simply move. *(It
    moved on 2026-09-04, item 181, once those scripts named their
    target.)* Named
    targets instead (`make qt`, `make qt-test`, `make qt-asan`, `make win`,
    `make all`), each exactly the command CLAUDE.md already documented.
    That was `87a5390`. Everything below came out of looking properly
    afterwards.

    **A parallel build could compile into a directory that did not exist
    yet.** `make all -j4` failed on a fresh tree with

        Fatal error: can't create obj-qt-test/sweph.o: No such file
        or directory

    reported by the maintainer, not by anything here. All three Qt
    makefiles listed `$(OBJDIR)` among `$(NAME)`'s *ordinary*
    prerequisites, which does not order it before the objects -- under
    `-j` make is free to start a compile before the `mkdir`. `Makefile.win`
    had the order-only form (`| $(ODIR)`) all along; the Qt three now do
    too. The new `all` target did not create this race, it just made the
    tree cold often enough to hit it (`743817c`).

    **`make clean` cleaned a third of the tree.** It is upstream's target,
    and upstream never knew about three Qt binaries and their object
    directories. Now it removes what the tree can build, which is the
    conventional expectation; `clean-console` keeps upstream's narrower
    behaviour because `tools/asan-sweep.sh` needs exactly it, and the
    comment there says why (`47baa42`). **This has a sharp edge worth
    stating:** it deletes all four binaries, so a second session sharing
    the tree loses them mid-run. That happened here within the hour --
    five checks appeared to fail at once, and the cause was the other
    session's `clean`.

    **A header change rebuilt nothing.** All five makefiles tracked
    exactly two headers by hand:

        $(OBJS): astrolog.h extern.h

    That line *was* the dependency graph -- itself a fix, from `01f52b1`,
    for the fork's own two headers. Everything else a source includes was
    invisible. Measured by touching a header and counting what `make -n`
    would then compile:

        placalc.h    0 objects        swephexp.h   0
        sweodef.h    0                (every build, all five makefiles)

    Zero. This is the stale-binary class CLAUDE.md warns about -- "if a
    check claims to have rebuilt something, look at the binary's
    timestamp" -- except that nothing here was even claiming. Editing a
    Swiss Ephemeris header and re-running the suite would have tested the
    *old* objects and reported 3553/0.

    Fixed with `-MMD -MP` plus `-include $(OBJS:.o=.d)` in all five: the
    compiler writes each object's real dependency list as it compiles it,
    and make reads it back next time. The hand-written line is deleted.
    Counted from the generated `.d` files afterwards, in the console
    build: `placalc.h` reaches 2 objects, `swephexp.h` and `sweodef.h` 9
    each, and `astrolog.h` and `extern.h` all 31 -- which is what the
    hand-written line had right, and the whole of what it had right.

    **The console makefile named no C++ standard.** `calc.cpp` uses class
    template argument deduction (`Borrow bciCore(ciCore);`), a C++17
    feature; g++ 11 defaults to `gnu++17`, so it compiled by accident.
    `Makefile.win` relied on the same accident and mingw g++ 10 defaults
    to `gnu++14` -- which is how the Windows build went 62 commits without
    compiling (item 146). Saying it out loud is the fix for the class, not
    just the instance, so `-std=gnu++17` is now explicit in both, with
    that reasoning at the flag (`20ffda7`).

    **`Qt5Test`/`Qt6Test` was linked into two builds and used by neither.**
    Nothing in the tree includes `<QtTest>`; the five "QtTest" hits are
    this project's own `NRunQtTestsQt`/`NRunQtTestTableQt`, which are not
    Qt Test at all. Dropped from `Makefile.qt.test` and `Makefile.qt.asan`.

    **And the source list was written out five times.** Adding one source
    file meant editing five makefiles, in five different notations, with
    nothing in the tree able to notice a missed one except a link error in
    whichever build happened to be compiled last. Item 96 records the day
    that bit: "five makefiles gained the object." `Makefile.srcs` now holds
    it once, in five groups -- core, graphics, Swiss, and one per backend
    -- and each makefile derives its own object paths with `patsubst`.

    **The groups are not decoration: they preserve each build's original
    link order**, which is what makes the change provable. After a full
    clean rebuild, `astrolog`, `astrolog-qt`, `astrolog-qt-test` and
    `astrolog-qt-asan` are **byte-for-byte identical** to the binaries the
    hand-written lists produced, and stayed identical through a second
    rebuild triggered by the header touches above.

    The Windows build is the one exception, said plainly: it had listed
    the same files alphabetically, with `wdialog`/`wdriver` in the middle,
    and no grouping can spell both that order and the Linux one without
    naming every file twice. Its objects are ordered by these groups now.
    Same set, different layout -- 335,919 bytes of `astrolog.exe` move.
    What was checked instead: the same 6,563 defined symbols, the same
    file size to the byte, the eight captured text charts identical
    between an old-order and a new-order link (866 lines,
    `tools/text-chart-capture.sh` run twice), and `tools/win-tests.sh`
    passing both scenarios.

    **A finding worth keeping from that check: `astrolog.exe` *is*
    byte-reproducible.** Two links of identical objects differ in exactly
    five bytes, at offsets 137-138 and 217-219 -- all of them inside the
    PE header, where `objdump -p` reports a different Time/Date. So
    "5 bytes differ" is
    available as a proof for future Windows work, the same way byte
    identity is on Linux, and anything larger than 5 means the code
    actually changed.

    **And when Qt is not installed, the build gave the wrong advice and
    then tried anyway.** Measured rather than assumed, with
    `PKG_CONFIG_LIBDIR` pointed at nothing: pkg-config prints three lines
    of its own per missing module -- "add the directory containing
    `Qt5Widgets.pc' to PKG_CONFIG_PATH", which is the wrong fix on a
    machine that has simply not installed the package -- and then make
    compiles anyway with `QT_CFLAGS` empty, so what actually reaches the
    user is

        qtdriver.cpp:39:10: fatal error: QtCore/qglobal.h: No such file

    twenty lines below the cause, and interleaved with thirty others
    under `-j4`. The three Qt makefiles now stop before anything
    compiles, on one line, naming the modules pkg-config could not find
    and the package that supplies them -- `qtbase5-dev`, or
    `qt6-base-dev` when the Qt6 branch is selected. `clean` alone is
    exempt, because removing object files must not require Qt and the
    top-level `make clean` delegates to all three.

    Falsified four ways, a guard that cannot fire being decoration: with
    no Qt visible at all, each of the three stops with exit 2 and
    compiles nothing; with a pkg-config directory holding 387 `.pc` files
    and only `Qt5Network.pc` withheld, the message names exactly
    `Qt5Network`; `make clean` still succeeds with no Qt, dry-run
    included through the top-level delegation; and forcing `QT_MAJOR=6`
    names the Qt6 modules and `qt6-base-dev`. It changes no build
    command: `CPPFLAGS`, `LIBS` and `OBJS` expand identically to the
    commit before it in all three makefiles.

    **Nets**: full clean `make all` plus the Windows and ASan builds, zero
    warnings from any of them; the expanded object list of every makefile
    compared to its pre-change expansion, set-identical in all five and
    order-identical in four; four Linux binaries byte-identical; Windows
    as above. The Linux suite and the three matrices are not listed
    because they cannot say anything here -- the binaries they would run
    are the same bytes as the ones already tested. The pkg-config guard
    landed after the rest and repeated the clean rebuild, the byte
    comparison and the suite on its own.

168. **`make install`, with the data staying in the checkout.**

    There was no install target in any of the five makefiles -- measured,
    `grep -c '^install' Makefile*` returns zero for all five -- which is
    worth noting mainly because the maintainer's first message of the day
    was about the warnings "on make install".

    The design question was where the data goes: ephemeris files, atlas,
    fonts, `astrolog.as`, help text. The maintainer's answer was to leave
    it in the checkout, and that works cleanly, because of `FileOpen()`
    (io.cpp:73): **the first place Astrolog looks for any data file is
    the directory holding the executable**, taken from `argv[0]`
    (astrolog.cpp:850). So what gets installed is a two-line wrapper that
    runs the in-tree binary by absolute path, and file resolution is then
    exactly what `./astrolog` does.

    Measured from an unrelated working directory rather than assumed:

        <checkout>/astrolog -i nrvate.as        finds it
        a plain copy of the binary elsewhere    "File 'nrvate.as' not found."
        that copy with ASTROLOG=<checkout>      finds it

    So the wrapper needs neither an environment variable nor a recompile.
    The recompile is the part worth stating: the other way to do this is
    `-DDEFAULT_DIR=...`, which astrolog.h:184 exists precisely for, and
    it would make `make install` compile objects with different flags
    from the ones `make` produces, with nothing tracking the difference.
    That is the stale-object class item 167 had just finished closing, so
    it is not the way to install.

    Falsified by diffing the installed command, run from `/tmp` through
    `PATH`, against the in-tree binary: identical over a 116-line chart
    whose settings file is reachable *only* through the executable's
    directory -- `/tmp` has no `nrvate.as`, and a bare copy of the binary
    reports it missing. `DESTDIR` stages correctly, `uninstall` removes
    exactly what was installed, and a second `make install` is
    idempotent.

    A second check was thrown away rather than reported, which is the
    only reason to trust the first: a relative ephemeris path
    (`-Yi1 ephem`) also gave identical output between the two -- and
    identical output against `-Yi1 nosuchdir` as well, so that
    invocation never touched the path and proved nothing about it.

    **The trade, said plainly:** the installed commands depend on this
    checkout staying where it is. Move or delete the tree and they fail
    with "no such file", which is at least legible; re-run `make install`
    after moving it. `PREFIX ?= /usr/local`, so
    `make install PREFIX=$HOME/.local` needs no root, and `CMDS` selects
    which commands go in.

    Not done: a `.desktop` entry for the Qt build. The tree's only icons
    are four Windows `.ico` files, so it needs a converted PNG and a
    decision about where that lands. The command it would point at exists
    now either way.

169. **The Qt window had no icon at all, and now there is a menu entry to
    match.** The desktop entry was the ask; the missing icon was found on
    the way to it and is the more interesting half.

    Windows sets its window class icon from `astrlog1.ico` --
    `wndclass.hIcon = LoadIcon(wi.hinst, MAKEINTRESOURCE(icon))`
    (wdriver.cpp:572), where `icon` is the resource astrolog.rc lists
    first, with the comment that the lowest ID "ensures the application
    icon remains consistent on all systems". **This port called
    `setWindowIcon` nowhere.** It was invisible by inspection because
    qtdialog.cpp already loads `astrlog3.ico` for the dialogs, so the
    artwork looked wired up; and invisible in use because a window whose
    icon failed to load looks exactly like a window that never asked for
    one. Measured on a private display before the fix: no `_NET_WM_ICON`
    property at all.

    `IconAstrologQt()` (qtdriver.cpp) builds the icon from
    `icons/astrolog{16,32,48}.png` beside the executable, falling back to
    `astrlog1.ico`, in the two directories `PixAstrologIconQt()` and the
    bundled fonts already search. It is set on the *application*, not the
    window, so dialogs inherit it the way Windows' window class does.

    The PNGs are the same artwork: the three frames of `astrlog1.ico`
    extracted once, because `.ico` is not a format the icon theme spec
    expects. Worth recording that they are **not** needed for the window
    itself -- hiding `icons/` and leaving only the `.ico` still passes all
    eight assertions, so Qt's ICO reader does expose all three sizes.
    They exist for the desktop entry, which cannot use an `.ico`.

    **The menu entry.** `make install` now also writes
    `share/applications/astrolog.desktop` and the three PNGs into
    `share/icons/hicolor/NxN/apps/astrolog.png`. Two details are the
    whole difficulty: under `DESTDIR` staging the `Exec=` line and the
    icon name must be the **final** paths, not the staged ones (checked --
    a `DESTDIR` install writes `Exec=/usr/local/bin/astrolog-qt` while the
    file itself lands under the staging root); and `Categories` may name
    only one main category, which `desktop-file-validate` said out loud
    -- `Education;Science;` drew "application might appear more than once
    in the application menu", so it is `Science;Astronomy;` and the
    validator is silent.

    `QGuiApplication::setDesktopFileName("astrolog")` ties a running
    instance to that file. Measured, since the alternative was guessing:
    without it the main window's `WM_CLASS` reads `"astrolog-qt",
    "Astrolog-qt"` -- the executable's name, not the desktop file's -- and
    with it, `"astrolog", "astrolog"`.

    **Verified end to end rather than by inspection**, which is the only
    reason to believe any of it: `gtk-launch astrolog` on a private Xvfb
    display with `XDG_DATA_DIRS` pointed at the installed prefix brings up
    a window whose `WM_CLASS` is `astrolog` and whose `_NET_WM_ICON`
    xprop will draw for you. The new `app-icon` group (8 assertions) is
    falsified by hiding both icon sources: 8 of 8 fail, naming
    `pixmap(16) comes back 0x0`.

    *A method note, from a mistake made here.* Cleaning up that display,
    `pkill -f astrolog-qt` killed an unrelated Astrolog the maintainer had
    running. Kill the PID you started -- `xdotool getwindowpid` gives it
    -- and never a pattern; CLAUDE.md says the same thing about
    screenshots for the same reason.

170. **The Qt6 build had never had its warnings read, and the audit built
    to prevent exactly that covered the other four.** The maintainer ran
    `make qt6`, saw two `-Wdeprecated-declarations` lines go past, and
    asked why they had not been caught. Two answers, and the second one
    is worse.

    **The structural answer.** `tools/warning_audit.py` holds four builds
    against `tools/warnings.txt`: console, qt, qt-test, win. The Qt6
    build arrived at commit `ee0623e` and was never added, so from the
    day it existed it compiled outside every net this project has for
    compiler output -- the net whose own charter (item 146) is that
    nothing here had ever read a warning.

    **The behavioural answer.** Both lines appeared in *this session's*
    own build output, twice, hours apart. They were read, classified as
    "pre-existing Qt6-only deprecations, unrelated", and not mentioned.
    That is the same failure as not looking, with an extra step, and it
    is worth writing down because the audit alone would not have stopped
    it: an audit that does not cover a build produces silence, and
    silence is what a clean build looks like.

    **The warnings themselves.** `QMouseEvent::globalPos()` is deprecated
    in Qt6 in favour of `globalPosition()`, which returns a `QPointF` and
    does not exist in Qt5. Two call sites, both handing a screen position
    to `ShowContextMenu()`. `PtGlobalQt()` is the one spelling both
    accept, behind the `QT_VERSION_CHECK(6, 0, 0)` guard the tree already
    uses for `QAction`'s move to QtGui.

    **The ledger.** Qt6 gets its own file, `tools/warnings-qt6.txt`, and
    it is deliberately not folded into the main one: that ledger's first
    column names the set of builds agreeing on a site, so a fifth build
    would rewrite nearly every line -- and rewrite it back on any machine
    without a Qt6, which is most of them. The Qt6 leg is **skipped, not
    failed**, where no Qt6 is installed, so the audit stays a gate
    everywhere.

    It holds only what Qt6 warns about and Qt5 does not. The first
    generation produced 79 warnings in 73 sites, all of them shared-core
    lines already in the main ledger under three other builds; subtracting
    what the Qt5 build says leaves **zero**, which is the right resting
    state and makes any future Qt6-specific warning a single visible line.

    **Falsified**: putting one call site back to `globalPos()` makes
    `tools/warning_audit.py --file qtdriver.cpp` print

        qt6  qtdriver.cpp  mousePressEvent  -Wdeprecated-declarations  1
        'QPoint QMouseEvent::globalPos() const' is deprecated

    attributed to `qt6` alone, and reverse-patching it silences the audit
    again. `--file` covers Qt6 too now, so the seconds-long loop sees what
    the six-minute one does.

    **Nets**: both suites 3561/0 (Qt5 and Qt6); `make qt6` and `make qt`
    compile with zero warnings at their own flags; the four-build ledger
    unchanged at 316 in 100 sites, which is the check that this did not
    disturb it.

171. **The oracle reaches eclipses, the atlas and the interpretation
    tables -- and the last of those was a segfault reachable from the
    command line.** Plan item 11's remaining three surfaces, taken
    together because the third one stopped being a test-coverage job
    halfway through.

    **Leg 10, eclipses, is the strongest kind of check this project can
    make**: two independent implementations of the same astronomy, set
    against each other. Astrolog decides whether an eclipse is happening
    from its own 3D geometry -- `NCheckEclipseSolar()` walks `space[]`
    with real body diameters -- and never asks the Swiss library, which
    has its own eclipse finder. So `swe_sol_eclipse_when_glob()` and
    `swe_lun_eclipse_when()` are an outside answer, not the same code
    consulted twice.

    Three questions per eclipse, and the third is what a detector-only
    check would miss: does Astrolog see one at the moment the library
    names, does it call it the same kind, and does it see **nothing**
    halfway between two consecutive ones. Over five epochs from 1900 to
    2060: 60 solar eclipses, 55 midpoints, 40 lunar. **Every one agrees
    except a single case**, and it is the boundary rather than an error
    -- the total lunar eclipse of 2021-05-26 was total for about fifteen
    minutes at magnitude 1.009, Astrolog measures 98.9% umbral overlap
    and calls it partial. Named by date in the test, because a threshold
    there would hide the next real one.

    **Leg 11, the atlas, caught its own author twice.** The first draft
    probed eight world cities and passed -- while resolving Chicago's
    coordinates to Korla, in Xinjiang. Astrolog's longitude is positive
    *west*, and both sides of the comparison used the same wrong sign, so
    they agreed with each other about the wrong city. Adding "and the
    answer is within a degree of the city those coordinates belong to"
    is what made the convention itself part of the check.

    Then the invariant turned out to be wrong about the code: the search
    truncates each distance to a whole unit before comparing
    (`nDist = (int)rDist`, in miles unless `-Yu`), so Chicago's
    coordinates legitimately return Bridgeport and Sydney's return Surry
    Hills -- ties broken by table order. The assertion that survives is
    the one the code actually implements: no city the search skipped is a
    whole unit closer than the one it chose. Both drafts were caught by
    sabotaging the search, not by reading it.

    **Leg 12 found a live NULL dereference.** The plan expected
    invariants here and got a bug. `szThereforeDef[]` is declared
    `[cAspect+1]` -- 25 entries -- and its initializer listed 19, so
    `szTherefore[19..24]` were **NULL** rather than `""`. The guard
    `FInterpretAsp()` tests `szInteract[]`, which *is* fully initialized,
    and `intrpret.cpp` then reads `szTherefore[asp][0]` at six sites. The
    switch that reaches it is documented and shipping:

        astrolog -A 24 -YIA 19 "is %sopposed to" -I

    Segmentation fault, core dumped, measured at exit 139. `-YIA` sets
    the interaction text for an aspect; setting one above 18 makes
    `FInterpretAsp()` true for a row whose "therefore" half does not
    exist. **Both builds**, since none of this is guarded -- and the same
    class as `ruler2[]` being one short, which is what `defaults_audit`
    was written for and does not cover here because these are text
    tables rather than numeric ones.

    Fixed by completing the initializer. Causation proven both ways:
    shortening it again brings the segfault straight back, and the suite
    names it as "6 were NULL" rather than waiting for a crash.

    The leg asserts what these tables can actually promise, which is
    **not** that every row has text -- they are sparse on purpose,
    Astrolog interpreting ten aspects and four angles. It asserts that no
    row is NULL at any index the switches reach, and that the populated
    shape stays put: eleven aspects with interaction text, twelve signs
    with all three of theirs.

    **Nets**: suite 3802/0, up 241; oracle group 565/0; chart matrix 0 of
    7,072 lines and switch matrix 0 of 75,635 against a baseline built
    from the previous commit, which is what says the data.cpp change is
    inert everywhere except the crash; four builds and both Qt versions
    clean; eight audits.

172. **T4's other half, and the number it was chasing turned out to be the
    wrong question.** The open item read: `rgswitchdef[]` has 41 rows
    declaring `carg>0`, 31 of them absent from the round-trip fixture,
    and separating settings from imperatives "needs a judgement per row".
    Doing that by hand would have been thirty-one judgements and a
    permanently stale list.

    **The writer is the oracle for "is it a setting."** Nothing that
    `FOutputSettings()` does not emit can round-trip, by definition, and
    everything it does emit should. So the check asks the question
    directly, against the real artifact rather than a regex over source:
    take a settings file the program actually saved, and require every
    value switch in it to be named by some `EXPECT` in the fixture. That
    is leg 3b of `tools/settings-round-trip.sh`, and it took the
    per-row judgement out of the loop entirely.

    Measured that way, the gap was **38 value switches saved with nothing
    asserting they came back** -- among them `-z`, `-z0`, `-zl` and `-zf`
    (time zone, daylight, location, temperature: the chart's own data),
    the four `-YR*` restriction families, `-Yj0`/`-Yj7`, `-Yi1`/`-Yi2`/
    `-Yi3` and `-M0`. Item 140's `-b` family lived in exactly this set,
    unnoticed for five days.

    All 38 now have sentinels, and every one round-tripped on the first
    run, so this bought coverage rather than bug fixes -- 35 assertions
    to 73. Two exemptions, each measured and each recorded beside its own
    line rather than in a list somewhere else:

    - **`:Xb`** (bitmap file type): `NSwXb()` returns `tcError` when
      `us.fNoWrite` is set (switch.cpp:1474), and that is precisely the
      state a settings save runs in. The writer emits a value no
      settings file can set.
    - **`:YXf`** (fonts): the writer emits the aggregate
      `":YXf #%06x"` of `gs.nFontAll`, while the switch sets one
      component at a time through a sub-letter (`YXft`, `YXfs`, ...).
      One line saves what no single line can set.

    **One thing worth knowing came out of it.** `-zl`'s saved form
    follows the *zodiac display format*: with `:sd` set, the default
    location serializes as decimal degrees instead of `100W00`. A display
    switch changing how a stored setting is written is not obvious from
    either switch's description, and it broke this fixture's own
    expectation the moment `:sd` was added three lines above it.

    **Falsified twice**, since a coverage check that cannot fail is
    decoration: corrupting the `-Yw` save-twin makes leg 3 name the exact
    sentinel (`leg 3 MISS: ^-Yw 3\\.5`), and deleting one line's `EXPECT`
    makes leg 3b name the switch (`leg 3b UNCOVERED: :d`). Both restored.

    **Nets**: all three round-trip legs plus 3b; suite 3802/0; eight
    audits; four builds.

173. **The data files become LF, the reason they were not did not
    reproduce, and the crash found on the way there was mine.** Three
    findings, and they have to be read in that order because each one
    was mistaken for the next.

    **The claim.** `.gitattributes` held `*.as` and `*.csv` at CRLF with
    a specific measurement: converting them moved `tools/switch-matrix.sh`
    by six lines, and `-0q` "reported a different chart-info parse
    failure", so "something in the data parsers reads a CR as content".
    That was the one exemption in the LF conversion that was not about a
    binary or a Windows tool.

    **It does not reproduce.** With `astrolog.as`, `atlas.as`,
    `timezone.as`, `astexo.csv`, `nrvate.as` and `mazegame.as` all
    converted, measured on six surfaces:

        switch matrix, 529 invocations       0 of 75,635 lines differ
        chart matrix, 71 invocations         0 of 7,072
        eight atlas + timezone lookups       0
        "-0q" itself, the named invocation   identical
        settings round trip, all four legs   pass
        Windows text charts under Wine       identical to a CRLF capture

    The likely explanation for the original six lines is unhappy: the
    sweep that produced that measurement is the same one that corrupted
    28 binaries, **including every `.se1` the charts are computed from**.
    A chart-info parse failure reading differently is exactly what a
    damaged ephemeris looks like. That is inference, not measurement --
    the evidence is gone -- but the conversion itself is measured, and it
    is clean. They are LF now, and `line_endings_audit.py` covers them:
    101 tracked text files to 108.

    **Then the suite started crashing, 3 runs in 10.** Segfault and
    abort, and the last line before it was always `Writing wireframe to
    file`. There is an open finding about exactly that writer (item 166):
    `WriteWire()`'s loop checks that *one* word remains and then reads
    six. So an hour went into it.

    That work was not wasted -- the writer had a second and worse defect
    next to the one already recorded. A color record is two words for a
    palette index and **three** when the index is invalid and an RGB
    triple follows, and the reader advanced by two unconditionally
    whenever `gs.fColor` was clear. A three-word record then left the
    cursor one word short and everything after it was parsed at the wrong
    offset. Both are fixed: the length is read whether or not the color
    is being written, and each branch checks its own record fits before
    reading it. The graphics matrix is 0 across 224 renders, so this
    changes no output that exists today; it closes a hazard.

    **But it was not the crash.** The crash was `TestNumericOracleQt` at
    qttest.cpp:4596 -- **leg 11, from item 171, three hours old.**
    `DisplayAtlasNearby()` prints a city list through `is.S` on its way to
    returning an index; the "just return the index" early exit lives in
    its `fDialog` branch, which this call did not take. So it wrote to a
    `FILE *` nothing had opened. That is work log item 165's hazard,
    reintroduced **one leg after leg 12's own comment quoted it**, in the
    same session.

    Two lessons, both already written down here and both re-learned:

    - **Do not reason from output ordering.** `PrintProgress()` goes to
      unbuffered stderr; this went to a buffered stream. The wireframe
      message was simply the last thing to escape. CLAUDE.md says this
      in as many words, about the last time it happened.
    - **A backtrace costs one build.** `gdb -batch -ex run -ex bt` on an
      optimized `-g` binary named the line on the third loop, after an
      hour of reading code.

    Fixed by giving the leg a stream of its own, the way legs 9 and 12
    already do. **3 crashes in 10 runs became 0 in 10, then 0 in 6 more
    with the data files converted on top.**

    **Nets**: suite 3803/0 and stable across 16 consecutive runs; switch
    and chart matrices 0 against a CRLF baseline; graphics matrix 0
    against a pre-fix baseline; round trip all four legs; eight audits;
    Windows build and its captures identical.

174. **T5's tail, read one call at a time instead of counted.** The open
    item said 90 formatting calls remained unbounded -- "pointer
    arithmetic, struct members and split-line calls, worth doing
    opportunistically, none of them a buffer whose size the code cannot
    know". Reading them rather than counting them, they were three
    different things and only one mattered.

    **Two were live overflow risks.** `FJPLCachePut()` (io.cpp) guards
    the URL it caches -- `if (CchSz(szUrl) >= cchSzLine*2) return;` --
    and then writes the *name* into a fixed member beside it with no
    guard at all. And `SzObjSelName()`'s seen-list (calc.cpp) copies an
    object name into `rgObjSelSeen[].szName` the same way. Both
    destinations are struct members, where `sizeof` works and `S()`
    applies with no change to the idiom; the reason they were passed over
    was the *shape* of the destination, not any real obstacle to bounding
    them.

    **Six more took `S()` or `SO()` for free**: the executable-directory
    concatenation in `FileOpen()`, which builds a path out of `argv[0]`
    and a user-supplied file name; the Swiss error text on both its
    branches; the `-Ye` point-name suffix, which writes at an offset and
    wanted `SO()`; and three display strings.

    **The rest stay bare, by verdict rather than by omission.**
    `xscreen.cpp`'s two write into a buffer `PAllocate`d to exactly the
    length about to be written, so a bound would restate the allocation
    one line above it. `charts2.cpp`'s are precision-limited formats
    (`%7.7s`, `%3d`, `%2d%%`) into `cchSzMax`, where the format itself is
    the bound. And `sweph.cpp` and its siblings are third-party.

    That is the finding worth keeping: **"90 unbounded calls" was
    measuring the spelling, not the risk.** Two of the ninety could
    overflow, six were free to fix, and the others were already safe for
    reasons the count could not see.

    **Nets**: suite 3803/0; switch matrix 0 of 75,635 and chart matrix 0
    of 7,072 against a baseline built from the previous commit; four
    builds with no new warnings.

175. **T7's worklist, and the six lines that were never about line
    endings.** The last open entry in REFACTORING.md's plan was a
    worklist rather than a design: `tools/warning_audit.py` names the
    remaining hand-rolled save/restore pairs for free, because GCC cannot
    correlate the condition that saves with the condition that restores
    and says so as `-Wmaybe-uninitialized`. That is exactly the property
    `Borrow` removes.

    **Seven converted, one refused, one restructured.** The seven are in
    `DrawSidebar`, `DrawSymbolRing`, `DrawObjects` (twice), `DrawWheel`,
    `DisplayAtlasLookup` and `DisplayAtlasNearby`, plus `PrintChart`'s
    Windows path. Two patterns did the work:

    - **Borrow unconditionally, assign conditionally.** Restoring a value
      that never changed is a no-op, and the save and the restore can no
      longer disagree about whether they happened -- which is the only
      thing those pairs could get wrong, and precisely what GCC could not
      prove. `DisplayAtlasNearby` had an early `return` between its save
      and its restore, so the hand-rolled version leaked `us.fAnsiChar`
      and `us.fGraphics` on that path.
    - **Brace the borrow where the old restore was.** `DrawSidebar` and
      `DrawSymbolRing` restore mid-function and then rescale, so the
      borrow ends at a brace and the rescale follows it.

    **The refusal is the more interesting one.** `CastRelation`'s `rSav`
    looks identical and is not: it captures chart 1's MC *after* casting,
    to reinstate once every chart is done. A borrow taken at function
    entry restores the value from *before* the loop, which is a different
    number. It was converted, measured, and put back, with the reason at
    the line. Initializing it to silence GCC would be inventing a value,
    which item 150 already ruled out for this class.

    And one loop was restructured rather than borrowed: the constellation
    search set `kSav` inside its "found a nearer one" branch and repaired
    it afterwards with `if (h >= rDegMax) kSav = sAri;`. Seeding `kSav`
    with that same answer before the loop is identical in result and
    makes the guarantee local enough for the compiler to see.

    Ledger: **316 warnings in 100 sites to 305 in 96.**

    **Then the harness.** Comparing the three matrices against a baseline
    turned up six differing lines in the switch matrix -- and *six lines*
    is the exact number `.gitattributes` had cited for years as proof
    that the data parsers read a CR as content. It is the same six, and
    they have nothing to do with line endings.

    `run -0q` is nondeterministic. `-0q` makes `Terminate()` return
    instead of exiting, so the program carries on past a fatal error and
    formats whatever the abandoned operation left behind. Measured over
    30 runs of one binary: 28 said "Value 0 out of range from 1 to 12",
    one said "Assuming first century C.E. is really meant instead of
    1905" -- and the year differs every time it appears, 1901, 1902, 1905,
    1908 -- and one said `Unknown function: 'Q\357\277\275'`, a garbage
    byte in a string. **That is an uninitialized read**, not merely
    recovery-mode noise.

    So item 173's inference is wrong and is corrected here: the six lines
    were not the corrupted ephemeris. They were this, and any run of the
    switch matrix could produce them at about one chance in fifteen. The
    invocation is out of the harness with that measurement recorded at
    the line, and the matrix now diffs to zero across three consecutive
    runs of the same binary. **A differential harness has to be
    deterministic or it invents evidence**, and this one invented the
    reason for a two-year exemption.

    *Left open, deliberately* — **and taken the same day, work log item
    176.** It was `InputString()` falling through its EOF branch because
    `Terminate()` returns under `-0q`, and the line that does it was also
    reading 255 bytes into three callers' 80-byte buffers, which is a
    stack smash reachable from a documented prompt with no `-0q` at all.

    **Nets**: suite 3803/0; chart matrix 0 of 7,072, graphics matrix 0 of
    449, switch matrix 0 of 75,629 against a baseline built from the
    previous commit, and 0 across three runs of the same binary; five
    builds including Windows and Qt6; warning ledger regenerated.

176. **The `-0q` uninitialized read, and the stack smash sitting next to
    it.** Item 175 left the read open with its measurement. Hunting it
    took one grep once the shape was right, and turned up a worse bug on
    the way that needs no `-0q` at all.

    **The read.** `InputString()` (io.cpp) ends its EOF branch like this:

        if (fgets(sz, cchSzMax, stdin) == NULL)   // Pressing Control+d
          Terminate(tcForce);                     // terminates the program
        cch = CchSz(sz);                          // on some systems.

    `Terminate()`'s first statement is `if (us.fNoQuit) return;`, and
    `-0q` is what sets `us.fNoQuit`. So under that switch the EOF path
    falls straight through to `CchSz(sz)` on a buffer `fgets` never
    wrote. Every symptom follows: the caller's stack usually holds
    something that parses as 0 ("Value 0 out of range from 1 to 12"),
    sometimes a two-digit number that reads as a year ("Assuming first
    century C.E. is really meant instead of 1905"), and once a byte that
    reached the AstroExpression parser as a function name. No sanitizer
    was needed and none would have been convenient: valgrind is not on
    this machine, MSan wants clang and an instrumented libc, and an ASan
    build times out because `-0q` at EOF **also spins** -- `NInputRange`
    loops until the value is in range, and it never will be.

    **The stack smash, which is the more serious half.** That same line
    read a hardcoded `cchSzMax` -- 255 -- into whatever buffer the caller
    passed. Three callers pass `char[cchSzDef]`, which is **80**:
    `NInputRange`, `RInputRange`, and the scroll pause in general.cpp. So:

        astrolog -i tty        then 251 characters at "Enter month"
        *** stack smashing detected ***, exit 134, core dumped

    `-i tty` is the documented way to enter chart information
    interactively. No `-0q`, no unusual state, both builds, and it has
    been there as long as the prompt has. T5's campaign bounded 1,141
    formatting calls and never looked at the one raw `fgets`.

    **Fixed together**, because they are the same line: `InputString()`
    takes its destination's size like everything else in this tree since
    T5, and every caller passes `S(...)`; `NPromptSwitches()` threads one
    through as well. The EOF branch sets `sz[0] = chNull` and returns, so
    nothing downstream parses an unwritten buffer whether `Terminate()`
    came back or not.

    **Falsified both ways.** Restoring the hardcoded size brings the
    abort straight back (exit 134, then gone again on reverse-patch).
    Restoring the fall-through restores the uninitialized read by
    construction -- though not visibly in 25 runs, which the roughly
    one-in-fifteen manifestation rate explains and does not prove; the
    evidence that it is fixed is that 20 runs after are identical where
    30 before produced three different outputs.

    **And the harness gets its coverage back.** `run -0q` was removed
    from `tools/switch-matrix.sh` yesterday for being nondeterministic.
    It is deterministic now, so it is back, and the matrix diffs to zero
    across three consecutive runs of the same binary.

    *Still not fixed, and stated rather than left silent:* `-0q` at EOF
    spins in `NInputRange` forever. That is what the switch asks for --
    do not quit -- and changing it means deciding that EOF is not an
    error a user can correct, which is a maintainer's call rather than a
    bug fix.

    **Nets**: suite 3803/0; chart and graphics matrices 0 against a
    baseline built from the previous commit; switch matrix 0 across three
    runs with the restored invocation; round trip all four legs; five
    builds including Windows and Qt6.

177. **The oracle reaches the searches, and each one is checked against
    the condition it was searching for.** Item 171 closed the position
    surfaces and left a note: the transit and progression *searches* have
    no outside reference either, but they have leg 9's invariant -- a hit,
    re-cast, must satisfy what the search was looking for. Three legs,
    one per search function, and nothing in the suite had exercised two
    of them at all.

    **Leg 13, the in-day search.** Sun and Moon only, conjunction only,
    with sign changes, direction changes and the void-of-course pass
    turned off: every hit is then a new moon. Six months of 2020, and at
    each hit the two are conjunct to better than 0.01 degrees. **The
    second check is not an internal invariant at all** -- consecutive
    hits must be 29.53 days apart, which is the synodic month, a fact
    about the solar system rather than about this program.

    The restrictions are the finding. Without them the search reports six
    other event kinds, and the first draft asserted that every hit was an
    exact aspect: measured, half of them were 128.9165, 101.0042,
    73.0522 degrees -- sign ingresses and void-of-course entries, all
    correct, none an aspect.

    **Leg 14, the transit search**, in its ordinary mode rather than leg
    9's return mode. Transiting Moon to natal Sun, conjunction only, one
    month. **The sense of the two object tables is the opposite of the
    obvious one**: `ChartTransitSearch()` swaps `ignore` and `ignore2`
    around its `CastChart(-1)`, so `ignore2[]` selects the *transiting*
    objects. Written the other way round first, the search found nothing
    at all, which is how the leg earned its comment.

    **Leg 15, the horizon search**, which has a geometric invariant
    rather than an aspect one: the event's own name says what must be
    true. "rises" and "sets" put the object on the horizon, "zeniths" and
    "nadirs" on the meridian. Measured at 41.85N on 2020-03-20 the
    altitudes come back -0.001 and 0.000 and the azimuths 270.005 and
    90.004, so the tolerances are twenty times the observed error rather
    than a guess -- and the azimuth convention (meridian at 270 and 90,
    not the compass 180 and 0) is taken from that measurement rather than
    assumed.

    **This leg also caught the suite's own shared state**, which is the
    part worth keeping. Run alone it passed; run inside the full suite it
    reported **123** events instead of 4, because an earlier group leaves
    `us.fInDayMonth` set and the search then swept the whole month. It
    borrows the flag off now. QT_TESTING.md says to state a test's
    preconditions rather than inherit them, and this is what inheriting
    them looks like.

    **Falsified one at a time**, each by shifting its own search's
    reported time at the point where the hit is appended to the chart
    list: the in-day leg reports six conjunctions off by more than 0.01
    degrees, the transit leg one, the horizon leg four events in the
    wrong place -- and legs 9 and 14 fail together on the transit
    append, which is the right answer since they share it. All restored.

    An earlier falsification attempt is worth recording because it
    proved nothing: moving the conjunction's angle in `rAspAngleDef`
    changed no result, because `nrvate.as` sets the live aspect angles
    and the default table never reaches the search.

    **Nets**: suite 3812/0, up 9, and 0 failures across 5 consecutive
    runs; oracle group 575/0; chart, switch and graphics matrices 0
    against a baseline built from the previous commit.

178. **Qt5 and Qt6 are both supported, from one build, by the
    maintainer's decision — and the readiness that implies was measured
    rather than promised.** Two directions given on 2026-09-02.

    **Wingdings is closed without work.** Plan item 6 had been open since
    2026-08-26 describing a licensing fact rather than a task. Closed at
    the maintainer's direction; the seven fonts that can ship still do,
    and Qt substitutes for the rest exactly as Windows does.

    **Q8 is answered, and not the way the CI plan recommended.** That
    document had settled on "known to work, kept alive by CI" the same
    morning, with Qt5 as *the* supported configuration. The maintainer's
    answer is both, for a reason the section had already argued and then
    under-weighted: Qt5 is past upstream's open-source support, so the
    port has to be ready for the day a distribution drops it — while the
    maintainer's own machine runs Qt5 today and the users on it are the
    point.

    **This asks for almost nothing, because the build already does it.**
    `Makefile.qt`'s `QT_MAJOR` asks pkg-config which Qt is present and
    builds against the better one, so a single `make qt` is correct on a
    Qt5 box and a Qt6 box alike. Measured: both give `PASS: 3812 passed,
    0 failed` from the same sources on the same day. The `qt6` and
    `qt6-test` targets are not a second configuration — they exist only
    because *this* machine's Qt6 is hand-installed off pkg-config's path.

    **What "ready" actually measures.** Compiling against Qt6 with
    `-DQT_DISABLE_DEPRECATED_UP_TO=0x060800` — which does not warn but
    **removes the declarations** — succeeds with zero deprecation
    diagnostics. So the port uses nothing deprecated on the way to Qt 6.8;
    the readiness is a present-tense fact, not a plan. Falsified by
    restoring one `QMouseEvent::globalPos()` call, which then fails to
    compile ("class QMouseEvent has no member named globalPos") rather
    than warning.

    **And it is deliberately not a gate.** Wiring that flag into
    `tools/warning_audit.py`'s Qt6 leg was drafted and then withdrawn on
    the maintainer's correction: a permanent no-deprecated-API rule makes
    a Qt6-shaped future the thing the tree optimizes for, and Qt5 support
    here is a requirement rather than a legacy. The measurement is
    recorded at Q8 so the next person can repeat it in one command
    instead of inheriting a constraint.

    *For the CI author:* what this position wants is a second **lane** —
    the existing checks run against each Qt — rather than one job that
    keeps a spare build warm. Shape is theirs to choose.

    **Nets**: Qt5 suite 3812/0 and Qt6 suite 3812/0, same sources; the
    deprecation compile above, falsified.

179. **A `-Yi` path is an instruction, not a hint — reported from
    Windows, and my own regression.** The user's ephemeris lives on
    `M:\swe`, and the ephemeris path did not contain it. Swiss's "not
    found in PATH" diagnostic listed every directory *except* the one
    `-Yi1` had named.

    The path-list refactor (the `EDL` list that replaced the 256-byte
    concatenated string) filtered every candidate through
    `FDirExists()`. That is right for the directories Astrolog *guesses*
    at — the working directory, the executable's own directory, the
    compile-time `EPHE_DIR` — because the filter exists to stop guesses
    spending a 242-byte budget on directories that can never match. It is
    wrong for the ones the user *named*.

    It surfaces on Windows because that is where `stat()` is fussy:
    it fails on a bare drive letter, and MSVC documents it as failing on
    a trailing backslash for anything but a root. `-Yi1 M:\swe\`
    pointing at a real directory was therefore dropped.

    **Two things made it worse than a wrong answer.** The drop was
    silent — a directory removed by the existence check was never counted
    in `cDropped`, so no warning mentioned it. And because it never
    reached the path, it never reached Swiss's diagnostic either. The one
    message that could have explained the problem was the message that
    hid it. That is the general shape worth remembering: *a filter
    applied before the diagnostic removes the evidence that the filter
    ran.*

    Fixed by giving `AddDirEphemQ()` an `fExplicit` flag. `-Yi` paths and
    the `ASTROLOG` environment variables are kept whatever `stat()`
    thinks; only the three guesses are filtered. Measured under Wine
    against a real `M:` drive, before and after:

    | `-Yi1` value | before | after |
    | --- | --- | --- |
    | `M:\swe` | works | works |
    | `M:\swe\` | works | works |
    | `M:` | dropped silently | `M:\` in the path |
    | `M:\nosuchdir` | dropped silently | named in the diagnostic |

    Wine's `stat()` is more permissive than Windows' own, so the first
    two rows passing here is **not** evidence they passed on the
    reporter's machine. The mechanism is what was removed.

    Regression test in `run-qt-tests.sh`'s startup section rather than
    the in-process suite, because `SwissEnsurePath()` caches on first use
    and an in-process assertion cannot ask the question twice. The probe
    is a directory that does not exist, precisely because that is the
    case the filter used to remove. Falsified: with the fix reverted the
    suite fails that assertion and exits 1.

    *(Superseded by item 180, which changes what reaches Swiss at all.
    The assertion described in the last paragraph asserted the old
    contract and was rewritten there; the bug this item fixed stays
    fixed, by a mechanism that does not depend on `stat()` at all.)*

180. **Astrolog finds the ephemeris; Swiss is handed the answer, not the
    question.** *(2026-09-03)* Reported as "I can't get the Swiss
    ephemeris path to work, it gives me an error about the path, and
    shows a path that doesn't include what the `-Yi1` switch sets."

    The path was every directory an ephemeris *might* be in -- the
    working directory, the program's own, ten `-Yi` paths, three
    environment variables, a compile-time default -- joined into one
    string and handed to `swe_set_ephe_path()`.

    **Swiss keeps that string in a 256-byte buffer, and when what it is
    given does not fit it does not truncate. It discards the whole path
    and substitutes its compile-time default.** It then re-splits and
    stops after 20 pieces, gluing a 21st directory onto the 20th. Five
    ordinary directories under a home directory or a CI checkout exceed
    255 characters easily, and what the user sees is an ephemeris that
    cannot be found and a diagnostic naming a path they never set.

    The first fix attempted was to grow the buffer to 4096. The
    maintainer rejected it -- *"please refactor path handling to make
    this a non-issue"* -- and was right: a bigger buffer is still a
    buffer. The design they asked for instead is the one that dissolves
    it. *"I would like the application to find the ephemeris and hand
    the known good path to swe. Just. One. Path."*

    So each candidate is now **asked** whether it holds a file Swiss will
    open, and only the ones that answer are handed over. The list of
    filenames was measured with `strace` rather than guessed: a run in a
    bare directory asks every path entry for `sepl_18.se1`,
    `semo_18.se1`, `seas_18.se1`, `sefstars.txt`, `sedeltat.txt` and
    `swe_deltat.txt`, in that order. Normally one directory answers. Two
    do when the `.se1` files and Swiss's text data are installed apart,
    which is how this project's own packages are laid out -- so "just one
    path" is one in the common case and never more than a handful, all
    short, and no length or count limit can bind again.

    **The probe builds the same filename `swi_fopen()` will build.** That
    is the property the whole thing rests on, and it is also what turns
    item 179 from an exemption into a fix: `stat()` on a *directory*
    fails on a bare drive letter and, per MSVC, on a trailing backslash,
    which is how `-Yi1 M:\swe` vanished. `stat()` on a file inside it has
    neither quirk. Verified under Wine with an `M:` drive mapped to a
    real ephemeris: both `M:\` and the bare `M:` resolve and Chiron
    computes.

    **And the root cause was in the shipped configuration.**
    `astrolog.as` sent `-Yi1 ephem`, `-Yi2 font` and `-Yi3 source` into
    that 256-byte buffer, and **`source/` exists in no build** -- not in
    the repository, not in any package. `-Yi` is a general file search
    path rather than an ephemeris one, which is why `font` legitimately
    belongs there and now costs nothing. The phantom entry is gone.

    Two smaller things fell out. `"."` and `"./"` went in as two entries,
    because the dedupe compared raw strings while the working directory
    and the program directory arrive in different shapes. And the
    fallback is exactly the old list in the old order, so a probe that
    recognises nothing cannot be worse than not probing.

    **The squeeze taught one more thing.** Preferring the user's
    directories when the fallback runs out of room was done with two
    passes over the list, explicit first -- and that also *emitted* them
    first, which silently changed the documented search order (working
    directory, program's own, `-Yi`, environment, compile-time default).
    Swiss takes the first hit, so a `-Yi` would have quietly overridden
    the working directory. That may be the better rule; it is a separate
    decision, and not one to make as a side effect of deciding what fits
    in a buffer. The two passes now only *mark* what goes in and a third
    loop writes them in the original order. Measured: nine explicit
    directories totalling 567 characters against a 242-character budget
    keep the first three and drop six, with the working directory still
    first.

    Nothing here noticed that reordering. **CI's differential did**, on
    the commit that fixed it -- which moved the path string again and
    carried no `Behaviour-change:` trailer, so the push was refused.
    That gate is the only reason the accidental order was ever written
    down rather than shipped.

    Falsified three ways: a probe that always says yes puts the
    nonexistent directory back; a resolver that drops what the user named
    fails 58 oracle assertions; suppressing the new diagnostic fails the
    third assertion. The differential moved 2 chart lines and 18 switch
    lines, every one of them the path string itself:
    `.;./;./ephem;./font/` became `./ephem;./`.

    Found on the way, and unrelated: **piping the output of a paged run
    overflowed the stack.** `Terminate()` prints through `PrintSz()`,
    `PrintSz()` pages once `-YQ` rows have gone by, paging asks
    `InputString()` for a line, and `InputString()` calls `Terminate()`
    at end of file. About 24,900 frames, then SIGSEGV. It hid because
    this tree's `astrolog.as` ships `-YQ 0`, so no harness here ever had
    the pager on. Two independent guards, measured one at a time.

181. **`make` builds `./astrolog` and `./astrolog-qt` together.** The
    maintainer's rule, 2026-09-04: on Linux, plain `make` always builds
    both. Item 167 had kept the default at upstream's binary because ten
    scripts expected a plain `make` to leave `./astrolog` behind, and that
    held right up until `make clean` started removing every build
    (`47baa42`, 2026-09-01). From then on `make clean && make &&
    ./astrolog-qt` deleted the Qt binary and never rebuilt it -- five such
    rounds in one evening's shell history, and a tree with no
    `astrolog-qt`, no `astrolog-qt-test` and no `obj-qt*` directory at
    all. Before that date the same sequence had been quietly running a
    **stale** Qt binary that survived the narrower clean, which is the
    worse of the two outcomes and the one nothing reported.

    What moved: a `default: $(NAME) qt` rule ahead of `$(NAME)`, so the
    first rule in the file is no longer upstream's. `make all` is still
    the five. Every script and CI step that wants the console binary
    alone names it now (`make astrolog`): both sides of
    `ci-differential.sh`, the restore at the end of `coverage-report.sh`,
    and the audits, differential, oracle and Windows-parity jobs, which
    install no Qt and would otherwise stop on `Makefile.qt`'s
    missing-package guard. `build-in-container.sh` drops its `make qt`
    line, since `make` covers it.

    **Three of them had to name it, and the reason is measured rather
    than assumed.** `asan-sweep.sh`, `ubsan-sweep.sh` and
    `coverage-report.sh` build with `NAME=` and `CPPFLAGS=` on the command
    line, and make forwards command-line variables to every sub-make
    through `MAKEFLAGS`. `make -n NAME=astrolog-asan
    CPPFLAGS=-fsanitize=address` with no target showed the Qt sub-make
    linking `obj-qt/*.o` to `astrolog-asan` right after the console link
    to the same name: two builds writing one file, the second with Qt's
    libraries and the first's flags. With the target named,
    `Makefile.qt` is not invoked at all.

    **Nets**: from `make clean`, one `make -j4` produced both binaries in
    24 s with no warning and no jobserver complaint; `make -n` with the
    target named touches `Makefile.qt` zero times; the suite, 0 failed;
    the four-matrix differential against `HEAD~1` identical on every
    surface, and neither of its build logs mentions `Makefile.qt`;
    `sh -n` on the five scripts, both workflows parsed, the line-endings
    audit clean.

    **And a fourth, found by CI rather than by the search.**
    `warning_audit.py` runs `make -f Makefile -j4 CPPFLAGS=...` for its
    console leg, list-form from Python, and the sweep that found the three
    shell callers looked for a bare `make` in shell text and never matched
    `['make', '-f', makefile, ...]` with the makefile in a variable. The push
    went red in the warnings job with `obj-qt/qtdriver.o` failing to
    compile -- the Qt sub-make under the console's flags, with no Qt
    include path -- which is exactly the failure the audit's own build
    check exists to catch (`^make.*\*\*\*`, not a word). The leg names
    `astrolog` now, and the whole audit run locally afterwards is clean.

182. **Every document read against the tree, 2026-09-05.** "Review and
    update all documentation." Five reviewers, one per document group,
    each given the same ground-truth brief and told to verify before
    citing, with a mechanical cross-check on top: every `tools/` path,
    workflow file, make target and source file a document names must
    exist, and every count CLAUDE.md states was checked against the
    suite's own output. 102 hunks across eleven files. The stale
    classes, roughly in order of how often they appeared: the Placalc
    backend described as present (a dozen sites in five documents); the
    bundled `ephem/` described as resolving 19 of 39 (QT_TESTING.md's
    whole minimal/full section, README.md, `run-qt-tests.sh`'s own
    comment); the warning ledger described as populated (four
    documents); "six makefiles" and "five builds" after
    `Makefile.qt.ubsan` arrived; the Win32 build described as what a
    Windows user runs; and CLAUDE.md's own numbers -- sixteen CI jobs
    (thirteen), twenty release minutes (sixteen, measured), `macos-14`
    (`macos-latest`, macOS 26 at the last run), an oracle of 307
    assertions (575). Two things came from the checks and not from any
    reader: `make clean` had never cleaned the UBSan build, and
    QT_MENU_MAPPING.md counted 22 house systems where the resource has
    23. Work-log entries were annotated, never rewritten.

    One trap for next time. The editors applying the lists were cut off
    by a rate limit part-way through, and one of them had overwritten
    the shared scratch helper first, so two edits reported "ok" that had
    not happened. The diff review caught both, which is the step that
    cannot be skipped -- and a helper in a shared scratch directory
    wants a name nobody else will pick.

183. **`RedoMenuQt()`: the four places Windows resyncs every check mark,
    and this port resynced none of them.** Item 9 above says to mirror
    the specific `Dlg*`, and `DlgCommand` is a specific `Dlg*` -- it ends
    with `wi.fCast = wi.fMenuAll = fTrue`, and `wi.fMenuAll` is Windows'
    "redetermine *all* menu checks", serviced by `RedoMenu()` in
    wdriver.cpp. So does the macro handler (`cmdMacro01`), so does
    `DlgGraphics`, and so does `cmdWinRedraw`. Four routes, each one a
    way for an arbitrary switch to move a setting without going through
    the menu item that owns it.

    This port had the routes and not the resync. Typing `-Xr` into Enter
    Command Line inverted the chart and left **Reverse Background**
    unchecked for the rest of the session; a macro that set `-s` left
    **Sidereal Zodiac** unticked while the chart was sidereal; an exact
    `-Xs 250` typed into Graphics Settings left **Character Scale /
    Medium** ticked at a scale that was no longer 200. The qtdialog.cpp
    note above Graphics Settings had said as much in writing --
    "Windows' own DlgGraphics leans on a full `RedoMenu()` for that,
    which this port deliberately doesn't have" -- so this was a known
    shortfall rather than a discovery, recorded and then left.

    **Windows' `RedoMenu()` is sixty hand written `CheckMenu()` calls,
    and a hand written list is exactly the thing that falls behind the
    menus.** This one cannot: each checkable item registers a predicate
    that re-reads its own setting (`PaRegisterCheckQt()`), and
    `RedoMenuQt()` is the loop over them. The two general helpers,
    `AddToggleAction()` and `AddSelectAction()`, register for free --
    every item built through them is covered with no per-item work and
    no way to add a 36th and forget. The one-off checkable items
    register a line each, and each predicate is the expression that
    item's own toggle already used, so there is nothing to transcribe.

    The chart type radio is deliberately excluded: it has its own
    machinery (`SnapChartModeQt`/`SyncChartModeFromFlagsQt`), which the
    two arbitrary-switch callers already run either side of the
    switches, and putting it in the registry too would mean two
    mechanisms for one radio.

    **`RedoMenuQt()` is a pure read, and the first draft was not.** It
    began by calling `SyncRestrictMenuQt()` for the seven "Include
    <category>" items, which looked like reuse and was a behaviour
    change: that function re-derives each `us.f*` category flag from
    `ignore[]` and *writes it back*. Right after a restriction dialog,
    where `ignore[]` is what the user just edited. Wrong after a command
    line, where `-u -YR 76 82 1` would set `us.fUranian` and restrict the
    range, and the menus catching up would then switch the flag off
    again -- and `us.fUranian` is a calculation input (matrix.cpp reads
    it to decide how far the object loop runs), not just a check mark.
    Windows' `RedoMenu()` reads those flags and nothing more --
    `CheckMenu(cmdResUranian, us.fUranian)`, with `!ignore[oChi]` for
    Minors, the one category with no flag of its own -- so this reads
    them too, through the same predicate registry as everything else.
    The `menu-resync` group pins both halves: `RedoMenuQt()` leaves the
    flag alone, and `SyncRestrictMenuQt()` still clears it, so the
    difference between them can't be quietly collapsed later.

    Item 9's rule is unchanged and this doesn't loosen it: `RedoMenuQt()`
    is called from four places and no others, because Windows calls
    `RedoMenu()` from four places and no others. A dialog that Windows
    leaves stale is still left stale here.

    The `menu-resync` group covers six items, one per registration kind
    -- a plain flag, a value out of a set, a derived condition
    (`nAppSep == 1`, not "non-zero", which is the detail Windows is
    specific about), an inverted one, a non-flag value, and a sign test.
    Each case flips the setting the way `FProcessCommandLine()` does,
    requires the check mark to be **stale** until `RedoMenuQt()` runs,
    and correct straight after. The stale leg is the falsification built
    in: with a `RedoMenuQt()` that did nothing, every "RedoMenuQt() does"
    assertion fails, and no sabotage is needed to know that.

184. **Two holes in the resource audits, both about what a lookup is
    rather than where it points.** Reviewing the dialog layer turned up
    118 casts of this shape:

        QComboBox *pcb = (QComboBox *)PwRcFindQt(rgbuilt, "dcGr_Xs");

    `PwRcFindQt()` returns `QWidget *`, and that is a C style cast, so
    neither the compiler nor Qt checks it. Let a COMBOBOX become an
    EDITTEXT in astrolog.rc, regenerate, and the pointer is still real
    and still non-NULL -- and the next line calls `currentText()` on a
    `QLineEdit`. Undefined behaviour whose symptom is a crash somewhere
    else, or silent nonsense. Four audits already read these tables and
    none of them looks at the type on the left of the assignment:
    `rc_lookup_audit` asks whether the id resolves, `rc_field_audit`
    which setting it drives, `rc_flagtype_audit` whether a flag-bound id
    is a checkbox.

    `tools/rc_casttype_audit.py` is the fifth. `RcBuildDialogQt()` maps
    each `ctl*` kind to exactly one widget class, so the correct type is
    a lookup, not a judgement. Per dialog, for the reason
    `rc_lookup_audit.py` sets out at length -- qtrcdlg.h holds all 24
    concatenated and the ids recur. Casts to `QWidget *` or
    `QAbstractButton *` are legal for anything and are not counted
    against. **119 lookups, all correct**, so this found no bug; it was
    falsified from both sides instead, on copies in a scratch directory
    rather than in the tree -- retype one lookup and it names the
    function, the id and both types; change that control's kind in the
    generated table instead and it says the same thing the other way
    round.

    The second hole was in an audit that already existed, and it was
    real coverage missing rather than a net that could not exist.
    `rc_field_audit` read Windows' bindings with a regex requiring the
    argument to start with `us.` or `gs.`:

        SetCheck(dxFi_XI0, !gs.fBackDraw);

    A leading `!` doesn't match, so the binding was not wrong here --
    it was **absent**. Four controls, all inverted on Windows: "Don't
    Draw Background", "Skip PostScript Header", "Expressions Off" and
    one eclipse box. None of the four had any field check at all, and
    the audit's own count said 65 where it should have said 69.

    Polarity is part of the wiring: a box bound to the right flag the
    wrong way round shows the reverse of the truth, silently, and no
    other check here would notice. Both sides are read for it now --
    Windows' `!`, and Qt's two spellings, the RCFLAG table's fourth
    column (which `RcLoadFlagsQt()` XORs the flag with) and a `!` in a
    hand written `setChecked()`. **All four were already right.** What
    was missing was anything that would have said so, and a mismatch
    now reads as `windows=!gs.fBackDraw qt=gs.fBackDraw`. Falsified in
    both spellings.

185. **A settings file this program saved would not load back.** Found
    by asking a question no group here had asked: *does pressing OK
    twice differ from pressing it once?* A dialog normalises what it
    shows -- with seconds off, 5:47:55pm displays as "5:47pm" and comes
    back parsed as 5:47:00, from the same `SzTim()`/`RParseSz()` pair
    Windows uses -- so the first OK legitimately moves settings. The
    second must not.

    Three things moved on a first OK and all three were **upstream
    behaviour, not defects**, which is the half of this worth recording:
    `ciMain.tim` losing its seconds (the round trip above; with
    `us.fSeconds` on it survives to within a last bit); `gs.yWin`, the
    canvas telling the chart its size in "window resizes chart" mode;
    and `us.szADB`, which `FCloneSz()` reallocates on every OK whether
    the box changed or not -- `wdialog.cpp` does the identical
    `GetEdit`/`FCloneSz` pair. Measured, checked against the oracle, and
    left alone.

    The real find was in `FOutputSettings()` (io.cpp), shared core with
    no `QT` in it, so **the Windows build has it too**:

        for (i = 1; i <= 10; i++)
          sprintf2(S(sz), "-YJ %.3s %.3s %.3s\n", szObjName[i],
            szSignName[ruler1[OBJT(i)]],
            ruler2[OBJT(i)] <= 0 ? "0" : szSignName[ruler2[OBJT(i)]]);

    The *second* rulership is guarded against zero and the first is not.
    `szSignName[0]` is the empty string, so an object with no primary
    ruler wrote `-YJ Ura  0` -- two arguments where the switch takes
    three. Load that file and Astrolog stops:

        $ astrolog -n -YJ Ura 0 0 -od saved.as
        $ astrolog -i saved.as -n
        Astrolog: Too few parameters to switch -YJ (2 given, 3 required)

    Not a corner: `astrolog.as` ships a macro (`M0 41`) whose text
    contains `-YJ Ura 0 0`, so running the program's own macro and then
    File / Save Program Settings produces a settings file the program
    refuses to read. One-line fix, the same guard the neighbouring line
    already had.

    **A fixture already covered `-YJ` and covered the wrong half.**
    `tools/settings-fixture.as` had `-YJ Mar Cap 0`, which exercises a
    zero *second* ruler -- the guarded one. A zero first ruler is a
    different line and now has one. That is the shape to watch for in
    the other fixtures: a sentinel that exercises the branch which was
    always right.

    The check itself is the `ok-settles` group: for each of the 25
    dialogs, OK it, save the settings, OK it again, save again, and
    require the two files to be identical, with `ciMain`'s eight numeric
    fields compared beside them because chart info is not in that file.
    Comparing saved files rather than `memcmp`ing `us` and `gs` is what
    makes it need no per-dialog exception table -- those structs carry
    `char *` fields that are reallocated on every OK, so their bytes
    differ while nothing about the settings does. It also removes a
    hazard: a struct copy taken before an OK holds pointers the OK has
    since freed, so putting it back is a use-after-free, and the first
    draft of this did exactly that.

    Its own detector is falsified inside the group rather than by
    sabotage: before the 25 dialogs it runs the same two-pass comparison
    over something that provably drifts (a scale that changes every
    pass) and requires the comparison to catch it and name the line.
    Every other assertion in the group is "no difference", and a
    comparison that cannot find one would pass all 25 while proving
    nothing.

    **It runs last, and the runner asserts it stays last.** It opens
    every dialog and OKs each twice, which is the point of it, and not
    all of what a dialog's OK re-applies lives in a settings file --
    reloading one puts most of the state back but not the drawing
    tables. Run before `midpoint-glyph` it left Chiron's slot carrying a
    glyph again, and that group, which pins ten globals by hand and
    inherits the eleventh, failed on the leftovers rather than on its
    own subject. The ordering is a comment in three places and a runtime
    check in one, because a comment alone had already cost the time it
    was meant to save.

186. **The one probe the watchdog never reached, and the reason it
    mattered.** Found while chasing the group above: two
    `astrolog-qt-test` processes still running, one of them **93 minutes**
    after the run that started it had reported "ok" and exited. Both were
    blocked in `unix_stream_data_wait` with fd 0 a socket -- reading
    stdin, forever.

    `run-qt-tests.sh` already documents this exact failure at the top of
    the file: a probe read through command substitution waits for the
    *pipe*, not for the process, so one that writes its answer and fails
    to exit is left running while the script says "ok" and moves on.
    `QTRUN="timeout 60 $QTENV"` was added to bound it. Two gaps:

    * **The last probe used `$QTENV`, not `$QTRUN`.** It is the one that
      copies the binary to a bare temp directory, and it was the only
      probe with nothing bounding it at all -- which is why it was the
      one still alive an hour and a half later.
    * **No probe closed stdin.** Astrolog prompts for chart info it was
      not given, and these probes hand it deliberately broken input, so
      a probe asking a question is not hypothetical. With stdin inherited
      from whatever started the script, the question goes to a live
      socket that never answers. Measured both ways: the
      `-Yi1 <nonexistent>` probe blocks indefinitely as the script ran
      it, and finishes instantly with `</dev/null`. The "Pager with no
      reader" section already redirected, for its own reasons; the rest
      now do too.

    Worth stating plainly because the symptom is misleading: the script
    reports every check "ok" and exits 0 while leaving a process behind,
    so the leak is invisible from the run that caused it and only shows
    up as a machine that has slowly filled with orphans.
    `REFACTORING.md` lists "kill orphaned astrolog-qt processes left by
    interrupted suite runs" as a standing house habit -- that habit is
    the symptom, and this is one more piece of the cause.

187. **"(null)" written into a data file.** Reviewing the export
    formats by round-tripping each one through the console build --
    save a chart, read it back, look at what came out -- the
    Quick\*Chart file read:

        (null)                 JUN 15, 199012:34:00 PM ...  (null)

    `FOutputQuickFile()` (io.cpp) hands `pci->nam` and `pci->loc`
    straight to `fprintf("%-23.23s", ...)`, and both are NULL on a chart
    that was never named -- which is the *default* state, not a corner:
    `-qa` sets a time and place and no name. Passing NULL to a `%s` is
    undefined behaviour; glibc's "(null)" extension is the friendly
    outcome, and the unfriendly one is a crash on a libc that does not
    have it. Even on glibc it writes six characters of C library
    internals into a file another program is meant to parse.

    **This fork has fixed this exact class twice already**, and the
    comment left behind by the second one says so: io.cpp:1382 reads
    "Guard the unset name/location that chart slots 3-6 start life with,
    the same way the chart info writer above already does." Every other
    writer in the file guards -- the chart info writer and the positions
    writer walk the string only inside `if (FSzSet(...))`, AAF does the
    same, iCalendar substitutes "Astrolog chart" and "Default location".
    `FOutputQuickFile()` was the one missed. Upstream's defect, shared
    core, so the Windows build has it too.

    Two neighbours were checked and left alone, which is the other half
    of a review: `charts1.cpp`'s `PrintWheelCenter()` has the same
    unguarded `sprintf2("%s", ciMain.nam)` at case 1 and `.loc` at case
    3, but the row index arithmetic above the switch bumps `irow` past
    those cases when the string is unset, so they are unreachable. And
    `-ol` round-tripping into an interactive prompt is a chart *list*
    load, which sets the list rather than the current chart -- the same
    in both builds, since the code is shared.

    **The net that existed asked the wrong question.** The
    `chart-export` group already wrote all five formats with
    `ciMain.nam` and `.loc` set to NULL -- it was written after the AAF
    writer took the process down on exactly that input -- and then
    asserted the file was *not empty*. Not empty is not the same as not
    garbage. It now also reads each file back and requires that no field
    reached it as "(null)", which is one line per format and covers the
    whole class rather than the one writer.

188. **Eleven image writers, checked against their formats instead of
    against yesterday's build.** A review of the graphics export surface,
    driven from the console build: write every format, then actually look
    at what came out. All eleven were correct -- 24-bit and 4-bit BMP,
    PNG, three XBM variants, ASCII, encapsulated and complete PostScript,
    SVG and the Daedalus wireframe, at sizes from the 180 minimum to the
    4096 maximum. Two things that looked wrong were not:

    * `-Xw 900 700` produces an 860x700 picture, and `-Xw 180 180` a
      340x180 one. Not a clamp and not a rounding bug: the chart is
      squared to the smaller of the two arguments and a 160-pixel sidebar
      is added to the width. The shipped default, 760x600, is exactly
      that -- 600 square plus 160.
    * `-Xbv` is an X10-style XBM with `short` elements rather than
      `char`, which PIL reports as truncated. The writer packs 16 pixels
      per element, LSB first, and steps `x` by 16; both correct.

    What was missing is any check that they *stay* right.
    `graphics-matrix.sh` renders through all of these and checksums each,
    which is a **differential**: it says the bytes did not change, and
    says nothing about whether they were ever right. A writer that has
    always emitted a wrong Adler-32, a short row, or a header length that
    disagrees with the data behind it diffs to zero every single time.
    This is the same gap work log item 141 opened for the numbers, one
    surface over.

    `tools/image_audit.py` asks the other question, against the format
    specifications: BMP's size field against the real file size and its
    4-byte row padding at both depths, every PNG chunk's CRC-32 and an
    IDAT that inflates -- which makes zlib check the Adler-32 on the way
    -- to exactly `h*(w*3+1)`, the XBM element count against
    `h*ceil(w/bits)`, one ASCII row per pixel row at the right width, and
    the structural markers of PostScript and SVG.

    And one check no single format can make: **all eleven must agree on
    how big the picture is.** That number is deliberately not written
    down here -- the squaring rule above lives in the program, and
    transcribing it would make this audit wrong the day the rule
    changed. Two writers are excluded from the exact match with a reason
    each, not because they were awkward: complete PostScript's
    `%%BoundingBox` is the page rather than the image, and the SVG
    carries a viewBox at a fixed multiple of the pixel size -- so the SVG
    is checked on the shape that multiple cannot change.

    **Its falsification is a check, not a memory.** `--selftest` renders
    five formats, corrupts each in the one way its checker is supposed to
    notice -- an untrue BMP size field, a flipped byte inside an IDAT, an
    XBM one element short, an ASCII row a character short, an SVG that is
    no longer XML -- and requires the complaint. Every assertion in the
    audit is "this file is well formed", and a checker that cannot
    recognise a malformed file passes all eleven while proving nothing.
    Both run in `make check`, after the build step because they need
    `./astrolog`.

    Writing it also cost three false alarms, all of them the audit's own,
    and they are worth naming because each looked exactly like a program
    bug: `\w*` in the XBM regex did not match the hyphen this audit's own
    temp filenames put in the array name; complete PostScript's page-sized
    bounding box read as a size disagreement; and the SVG has no
    width/height attributes at all. Ask what the measurement cannot see,
    every time.

189. **The time zone engine was right and nothing said so.** A review of
    the atlas and timezone surface, driven from the console build against
    facts about the world rather than against a previous build. Six
    cities across five continents came back at the right coordinates, and
    the DST engine was correct on every date tried -- including three
    that a naive implementation gets wrong:

    * 15 March **2006** is standard time in Seattle and 15 March **2007**
      is daylight time, because the United States moved the start from
      the first Sunday in April to the second Sunday in March effective
      2007.
    * 15 January **1974** is *daylight* time. The Emergency Daylight
      Saving Time Energy Conservation Act put the country on year-round
      DST from 6 January that year.
    * 7 March 2020 standard, 8 March 2020 daylight -- the transition day
      itself.

    Sydney is on daylight time in January and standard in July; Mumbai,
    Kathmandu and Adelaide sit on half and quarter hour offsets. All
    correct. The chart list was checked in the same pass -- it grows by
    500 and copies properly, round-trips byte-identically through `-ol`,
    and all six `-5` sorts order correctly, the AstroExpression one
    included.

    **What was missing is that none of it was tested.** There was no
    assertion anywhere about a coordinate or a DST rule, and this is a
    surface where correctness is checkable from *outside the repository*
    -- the answers are facts about the world. That is the same argument
    work log item 141 made for the ephemeris numbers, and the same kind
    of net: the `atlas-zone` group, six cities within a tenth of a degree
    and thirteen zone rules exactly.

    Two notes on how it is written, both learned by getting them wrong
    first. Coordinates are compared **numerically with a tolerance**, not
    as the string `SzLocation()` produces: the string form pads longitude
    to three columns, and two of the six expectations failed on a leading
    space. And a tenth of a degree is about 11 km -- inside a metro area,
    nowhere near another city -- so a GeoNames refresh does not break it
    while a wrong city does. The signed value is compared rather than the
    absolute one, so a longitude sign flip fails here instead of quietly
    relocating every chart to the opposite hemisphere.

    **The table falsifies itself**, which matters because every assertion
    in it is an equality: it holds both answers for the same city on
    different dates and four different zone offsets, so no constant reply
    passes -- not "always standard", not "always daylight", not "always a
    whole hour". The coordinate half was falsified in the writing, three
    of six expectations wrong on the first run and all three named.

    One thing that looked like a bug and was not: `-5s` left the chart
    list in its original order. That sort is by AstroExpression
    (`us.szExpListS`), and with none set the sort key is the index, so
    the order is unchanged by design -- `~5s "Lat"` orders by latitude
    and `~5s "Sub 0 Lat"` reverses it. The first probe used `@Lat`, which
    is not the syntax, and the engine reports real errors clearly
    ("Unknown function: 'NoSuchFunction'") but had nothing to say about
    that one.

190. **Which eclipses happened, and what kind each was.** The same
    argument as item 189, on a harder surface: eclipse dates and types
    are recorded outside this repository, and Astrolog works the type out
    itself from the angular sizes and separation of two discs. Agreement
    with NASA's canon is a check on that arithmetic; a differential over
    the same output would only say it had not moved.

    Ten solar and five lunar eclipses over 2017-2024, all correct,
    including every total and every annular one. The `eclipses` group
    pins them.

    **One thing looked exactly like a bug and was not**, and the shape of
    it is worth keeping. With `=Yu` on the command line, every solar
    eclipse in ten years reads "Partial" -- 2017-08-21 and 2024-04-08
    included, which are the two most famous totalities of the period.
    Three things had to be established before that meant anything:

    * The type does not vary with the chart's location, so it is being
      decided geocentrically rather than from where the reader stands.
    * With `us.fEclipseAny` set instead, every one of the ten is right:
      Total for 2017-08-21, Annular for 2019-12-26, Total for 2021-12-04.
      A different code path, `NCheckEclipseSolar()`, which asks whether
      the eclipse is total or annular *anywhere on Earth*.
    * `astrolog.as` ships `=Yu0`, so `fEclipseAny` is on by default and a
      normal user sees the correct answers. `=Yu` on its own deliberately
      clears it -- `NSwYu()` says so in a comment, because a settings file
      packs `fEclipseAny` into the "0" suffix (work log item 66).

    So the geocentric reading is the honest answer to a different
    question: at the moment of ecliptic conjunction, seen from the
    Earth's centre, the Moon's disc almost never covers the Sun's
    completely. The group pins **both** modes -- the ten canon types with
    `fEclipseAny` set, and 2017-08-21 reading partial without it -- so the
    distinction cannot be quietly collapsed into one later.

    Like the atlas table, this one falsifies itself: it holds three
    different expected types for solar eclipses, so no constant reply
    passes, and the final assertion requires the *opposite* answer for an
    eclipse already asserted total, so a checker that ignored the mode
    fails it. Both were confirmed by observation rather than by sabotage
    -- the all-partial mode is what the console prints today.

    **And it failed the first full run, on inherited state**, which is
    item 111's lesson arriving again in a new group. Alone it passed; in
    the suite the five annular eclipses came back total and all five
    lunar ones came back `etUndefined`, which `NCheckEclipseLunar()`
    returns when the centre body *is* the Sun. `TestAllMenuActionsQt()`
    fires every menu item and leaves the program where that lands:
    measured, this group inherited a **relationship chart** (`nRel` -7),
    a dwad, a navamsa, a solar chart, flipped and geodetic houses,
    sidereal, decans, 3D houses, an Indian wheel and house system 22.
    All of those are pinned now, and restored field by field rather than
    by assigning a saved `US` back -- that struct carries `char *` fields
    other code frees, so putting a stale copy back is a use-after-free.

    **One of them took measuring rather than listing, and is worth
    knowing on its own.** Pinning the obvious eleven did not fix it: the
    lunar eclipses still read `etNone`. Printing the actual positions
    showed the Sun at latitude 0.000 and the Moon at 12.276 -- and the
    Moon's ecliptic latitude cannot exceed 5.3 degrees, so that was not
    an ecliptic latitude at all. `CastChart()` converts ecliptic to
    equatorial under `-sr`, and the loop is
    `for (i...) if (!ignore[i])`, so **a restricted object keeps its
    ecliptic coordinates while everything else becomes equatorial**. The
    inherited state had a restricted Sun, so the separation between Sun
    and Moon was being measured across two different coordinate systems.
    Astrolog does not appear to read a restricted object's position
    anywhere, so this is recorded as an observation rather than a
    reported defect -- but it is exactly what a test that pins nothing
    walks into, and the debugging lesson is the one this project keeps
    relearning: print the number, do not reason about which flag it
    might be.

191. **An animation frame could start inside another one.** A review of
    the Qt-specific network path turned this up one layer above it.
    `StartAnimTimerQt()` connected the timer straight to
    `Animate(); RecastAndRedrawQt();` with nothing stopping that from
    running *inside itself* -- and casting a chart can enter a nested
    event loop, which is exactly where this timer keeps firing.

    Two routes reach it, and the first is the reason it matters:

    * A `j<n>` custom object is fetched from JPL Horizons, and
      `FGetUrlQt()` runs a nested `QEventLoop` while it waits. The tick
      fires inside that loop, advances the chart, and casts it at a
      **new time** -- which misses the reply cache, because io.cpp keys
      that cache on the URL and the time is part of the URL. So it
      starts another fetch inside the first. A public web service
      answering in 400 ms against a 100 ms frame interval nests four
      deep per frame and does not stop: a stack of progress dialogs,
      each Cancel button aborting only its own level.
    * Any modal a cast puts up, a warning box among them. Same shape,
      no network involved.

    The fix is one flag in the tick rather than stopping the timer for
    the duration of the cast. A stopped timer has to be restarted on
    every path out, including the ones that throw a dialog, and a missed
    restart leaves the animation dead with no way back short of toggling
    it off and on.

    The contract is testable with no network and no nested loop, which
    is why the test is three lines rather than a harness: while a tick
    is in progress, another tick does nothing at all. Both halves are
    asserted -- a tick advances the chart, and a tick fired while the
    guard is set does not -- because "does nothing" passes just as well
    on a tick that never worked. The two are the same call with only the
    flag differing and demand opposite outcomes, so no constant
    behaviour passes both.

    **And this group failed the full run too, for the third time in a
    week**, on state `TestAllMenuActionsQt()` leaves behind. Here the
    inherited `us.nRel` of -7 sent `RecastAndRedrawQt()` down
    `CastRelation()`, which rewrites `ciMain` from the two charts being
    compared and puts back the very date the tick had just moved -- so
    "a tick advances the chart" failed while passing on its own. Three
    times is a pattern rather than an accident, so the measured leftover
    list is now written down above `TestAllMenuActionsQt()` itself:
    `nRel`, `objCenter`, `fEquator`, a restricted Sun, sidereal, dwad,
    navamsa, solar chart, flip, geodetic, decan, 3D houses, Indian
    wheel, house system 22, monochrome and double scale. A new group
    asserting on positions, dates or rendering pins what it needs from
    that list rather than bisecting for it.

    The rest of `FGetUrlQt()` was read in the same pass and is sound:
    the timeout aborts the reply rather than the loop, the three failure
    kinds are distinguished, `close()` is checked because it is where a
    flush failure surfaces, and a half-written file is removed rather
    than left for the parser. The progress dialog is `WindowModal` on the
    main window, so the menu routes into a second fetch are already
    blocked; the timer was the one that was not.

192. **Two lockdown switches that did nothing in this build.** The `-0`
    family is one-way by design -- `_0` does nothing, so a settings file
    or a command line can lock the program down and nothing can unlock
    it. That is the point of it, and it means a backend that fails to
    enforce one does not merely differ: it has a switch that silently
    does nothing at all.

    Found by counting each flag's uses in the two GUI backends side by
    side, which is the sweep CLAUDE.md prescribes for exactly this shape:

        us.fNoQuit      wdriver 1   qtdriver 0   qtdialog 0
        us.fNoGraphics  wdriver 1   qtdriver 0   qtdialog 0

    * **`-0q`, "do not allow quitting."** Windows refuses `WM_CLOSE`
      outright with "Program exiting is not allowed now."
      (wdriver.cpp:1130). This port referenced the flag nowhere, so File
      / Exit closed the window, the Alt+F4 macro closed it, and so did
      the window manager's own button. Fixed with an event filter on
      `gi.qwind` rather than a `QMainWindow` subclass -- the window is a
      plain `QMainWindow`, and a filter catches all three routes where
      guarding the two menu handlers would have missed the third.
    * **`-0X`, "do not allow graphics."** Windows forces
      `us.fGraphics` off at the end of every command and corrects the
      menu check mark in the same breath (wdriver.cpp:2507). This port
      did neither, so the View menu turned graphics straight back on.
      Fixed at the top of `RedrawQt()`, which is the same point: after
      whatever the user asked for, before the chart is drawn.

    A third was already enforced and deeper than either GUI:
    `BeginFileX()` refuses to open an output file under `us.fNoWrite`,
    so `-0o` blocks `-os` and `-Xb` without either backend saying
    anything. Measured both ways rather than assumed.

    **One gap remains open on purpose and one was the test's fault.**
    `CopyChartVectorQt()` now carries the `FNoWriteQt()` check Windows
    has on the same commands; without it a locked-down build still
    created the temp file before failing deeper in. Nothing survived
    that failure, so there is no separately observable difference and no
    test for it -- the point is that a switch meaning "no file output"
    should not reach a file creation. And the first draft of the test
    asserted that `CaptureTextToFileQt()` refuses under `-0o`. It does
    not, and neither does Windows: `cmdCopyText` sits *above* the
    `if (us.fNoWrite) break;` that gates the bitmap and the four vector
    copies, so Copy Chart Text writes its temp file under `-0o` in both
    builds, and so does printing a text chart. The test was wrong, not
    the program.

    The `lockdown` group asserts all three switches with both answers
    each -- graphics stay on without `-0X` and go off with it, a close is
    accepted without `-0q` and refused with it, the settings writer
    writes without `-0o` and refuses with it. The close is sent as an
    event rather than by calling `close()`, so the half that is supposed
    to succeed does not end the test run.

193. **`-N` stapled an atlas listing to every chart afterwards.** The
    sweep that found item 192's two lockdown switches was worth turning
    into a standing check, and doing that found a third bug -- a
    different one, from a second question the same script can ask.

    `tools/backend_parity_audit.py` compares the `us.*` and `gs.*` fields
    the Windows GUI acts on against the ones the Qt GUI acts on. It is
    the other half of `rc_field_audit`, which sees only what a dialog
    control binds; command handlers and enforcement points live outside
    that. **Comments are stripped first**, and that is not tidiness: its
    own first run reported a field as "no longer missing" because a
    comment in qtdriver.cpp had just started explaining what that field
    does. An audit a comment can satisfy is not an audit.

    Its second check is the one that found the bug, and it derives its
    expectation from the oracle rather than transcribing it. Windows
    clears the chart-type flags by zeroing two raw byte ranges of the US
    struct -- `us.fListing` through `us.fVelocity`, and `us.fCredit`
    through `us.fLoop`. `SetChartModeQt()` instead walks `rgchartmode[]`
    and clears each flag it names, which is the better shape and is
    **not the same set**: a flag inside one of those ranges with no table
    row is cleared on Windows and was not cleared here.

    Two were. `us.fAtlasLook` (`-N`) and `us.fZoneChange` (`-Nz`) are
    additive text listings -- charts1.cpp *appends* each to whatever the
    chart already printed, which is measured, not assumed: `-N -v`
    prints the wheel listing and then the atlas listing. So with `-N`
    set from a settings file, a macro or Enter Command Line, every chart
    the user picked from then on carried an atlas dump on the end, for
    the rest of the session -- **and this port has no menu item for
    either flag**, so there was no way to turn it back off short of
    another command line. Windows clears both the moment a chart type is
    picked.

    The audit reads the two range bounds out of the struct, so a flag
    added upstream between them fails this rather than going quietly
    missing. Falsified by removing the fix on a scratch copy, where it
    names both flags.

    Two things checked in the same sweep and left alone. `us.fLoop` and
    `us.nScrollRow`/`us.nCharsetOut` are not gaps: the first appears in
    Windows only as the upper *address bound* of that `ClearB`, and the
    other two are a Win32 text pager and a Win32 clipboard format, both
    of which Qt does differently. The eleven "List Signs"/"List Objects"
    flags are reached through `rgchartmode[]` by `SetChartModeQt()` and
    so never named in the Qt sources. All fourteen are allowlisted with
    the reason, the way `inert_option_audit.py` requires.

    **And one small thing fixed along the way.** Astrolog writes a UTF-8
    byte order mark at the head of the file when `us.nCharsetOut` is
    `ccUTF8` (`-Yao3`). That is right for a file and wrong for a capture
    into memory: `QString::fromUtf8()` does not strip it, so it reached
    the clipboard as an invisible U+FEFF first character for Copy Chart
    Text Output, and reached `QTextDocument::setHtml()` as a stray one
    before `<html>` when printing a text chart. The file export path
    keeps its BOM, which is what a file wants. The test asserts both
    ends -- that the file it captures from *does* begin with a BOM, and
    that the clipboard does not -- because "no BOM" passes just as well
    on an empty clipboard. It also had to pin the chart type, for the
    fourth time in this run of items: whatever an earlier group left
    selected decides what the listing says, so asserting on the word
    "Astrolog" passed alone and failed in the suite.

194. **"Recall" handed back the compiled defaults, not the user's.** The
    parity sweep from item 193 was run again on a different axis --
    shared-core *functions* the Windows GUI calls and the Qt GUI never
    does -- and 72 names came back. All but a handful are Win32 by
    nature: `Dlg*`, `SetEdit*`, `WndProc`, `RedoMenu`,
    `FCreateProgramGroup`. One was not.

    `InitRestrictions(fTrue)` stores the current restrictions into
    `ignoreMem[]` and friends. That set is what the **"Recall" push
    button** in the Object Restrictions dialog restores from --
    `dbRe_YRi` in astrolog.rc, present in both builds, and wired here
    already.

    `InitProgram()` stores it once, at startup, **before** `astrolog.as`
    or the command line have been read. Windows then stores it *again*
    right after `FProcessCommandLine()` (wdriver.cpp:711), so Recall
    hands back the restrictions the user's settings file set up. This
    port never repeated the call, so Recall handed back the compiled-in
    defaults and threw away whatever the settings file had restricted --
    for a user whose `astrolog.as` restricts the Uranians and the
    asteroids, one press of Recall un-restricted the lot.

    Fixed at the point Windows does it, guarded with `#ifdef QT` rather
    than moved into `InitProgram()`: the console build has no such
    button and keeps upstream's behaviour.

    **Testing it needed the startup diagnostics, which is what they are
    for.** The suite runs after its own event loop is up, and by then
    startup is over -- so the runner snapshots `ignore[]` and
    `ignoreMem[]` before any group runs, and `TestRestrictRecallQt()`
    compares the snapshots. That also makes the check independent of
    where the group sits in the table, which is worth something given
    how many assertions here have failed on another group's leftovers.

    In a plain run the two agree either way, because `astrolog.as`
    restricts nothing the defaults do not -- `defaults_audit.py` is what
    keeps that true. So `run-qt-tests.sh` runs the group a second time
    with **`-R Sun`** on the command line, where the compiled default
    leaves the Sun unrestricted, so the remembered set can only agree if
    the store really happened after the switches. And the probe asserts
    that the switch *took* before asserting what it implies: the first
    spelling tried was `-YR 0 0 1`, which restricted nothing, and would
    have passed while proving nothing -- the same trap
    `CReplaySettingsQt()` documents, where a filter matching no lines
    reports that the program lost a setting.

195. **The chart list's filter was never made permanent.** Plan item 42
    ran this same axis by hand in 2026-08 -- shared functions
    `wdialog.cpp` calls that `qtdialog.cpp` does not -- and found the
    chart list ignoring its AstroExpression filter. It ported the
    *display* half. `FilterCIList()` was still on the list, and this is
    what it does.

    Windows' `DlgList` narrows what the list SHOWS when Filter is
    pressed, and then, on OK **with no chart selected**, calls
    `FilterCIList()` to drop the charts that do not match out of
    `is.rgci[]` for good. Its own comment says so: *"Only permanently
    filter on OK if no chart is selected."* The Qt dialog refilled the
    display and threw the narrowing away when it closed, so a user with
    four hundred charts could preview a filter but never apply it.

    Ported with the same condition, including the Windows detail that a
    selected chart means "load this one" rather than "narrow the list".

    **The axis is now audited rather than swept by hand.** Two filters
    take it from 72 names to 17: only functions declared in `extern.h`
    count, and functions *defined* in wdriver.cpp or wdialog.cpp are
    excluded as Win32 by construction -- which is what removes `Dlg*`,
    `SetEdit*`, `WndProc` and `RedoMenu`. The remaining seventeen are
    allowlisted with a reason each, and one of those reasons is a
    finding in itself: **`EnsureRay()` is not a gap.** Windows calls it
    when the ray restriction is lifted, but every consumer of the table
    it derives already calls it first -- charts0, charts1, xcharts2 and
    intrpret all do -- so the dialog call is belt and braces. Checked
    rather than assumed, and written down so the next sweep does not
    re-open it.

    That makes three axes in one script, and between them they have now
    found five bugs: `-0q` and `-0X` doing nothing, `-N`/`-Nz` surviving
    a chart-type change, "Recall" handing back compiled defaults, and
    this. Falsified the same way as the others, by removing the fix on a
    scratch copy and watching it name the function.

196. **Every box edge of a copied text wheel arrived as U+FFFD.** A
    fourth parity axis, and the one CLAUDE.md describes without anything
    checking it: `#ifdef WIN` blocks in *shared core* with no `QT`
    counterpart -- the shape work log items 39 and 54 came from. Four
    files have such blocks and no mention of `QT` at all. Three were
    fine (a `GetModuleFileName`, a Win32 scroll offset, an antialiasing
    variant). The fourth pointed at something real, though not at
    itself.

    charts1.cpp guards a `PrintChart()` block with `#ifdef WIN`: *"Turn
    off IBM line characters if displaying in font other than
    Terminal."* Astrolog draws its text wheels and grids out of code
    page 437 line characters when `us.fAnsiChar` is on, and the **View
    menu's "Colored Text" turns that on** -- it flips `fAnsiColor` and
    `fAnsiChar` together, in both builds.

    The guard itself is *correctly* absent here. `TextCharQt()` maps
    every high byte through `WchFromChIBM()` before drawing it, so the
    canvas shows proper box drawing rather than suppressing it -- a
    better answer than Windows', and the reason this file has no `QT` in
    it. But the **capture** path does not go through `TextCharQt()`: Copy
    Chart Text Output and printing a text chart both write a file and
    read it back, and that read was `QString::fromUtf8()`. Raw byte 0xB3
    is not UTF-8. Measured: the captured file fails to decode at position
    4, and every box edge came back U+FFFD.

    Windows has no such gap, which is exactly why it was invisible from
    the Windows side: `cmdCopyText` hands the bytes to the clipboard as
    **CF_OEMTEXT** when `us.nCharsetOut` says IBM and lets the paste
    target convert. A Qt clipboard carries a QString, so the conversion
    has to happen in the port. `CaptureTextChartQt()` decodes by the
    codepage the file was written in now -- UTF-8, Latin-1, or the same
    `WchFromChIBM()` mapping the canvas has always used.

    **And this closed a hole in the audit that found it.** `us.nCharsetOut`
    was on `backend_parity_audit.py`'s allowlist, with the reason "picks
    a Win32 clipboard format; Qt's is Unicode" -- which is true and was
    the wrong conclusion, because "Qt's clipboard is Unicode" means the
    conversion moves into the port rather than disappearing. The field is
    named in live Qt code now, so the entry went stale and the audit
    said so. That stale check was written on general principle; this is
    the first time it earned its keep.

    Two traps in the test, both costing a run. `rgchartmode[]` maps
    **`gHouse` to `us.fWheel` and `gWheel` to `us.fListing`**
    (xscreen.cpp:1392 and 1409), so the obvious reading of those two
    names is the wrong way round, and pinning `gWheel` asked about a
    listing -- which has degree signs and no box edges. And the pin has
    to be repeated immediately before the assertion, because each Copy
    runs `Action()` and leaves the chart on the listing again.

197. **Printing could hand you a blank page while the screen showed a
    chart.** `DrawChartX()` switches on `gi.nMode` and has **no default
    case**, and mode 0 is not a chart -- `gWheel` is 1. Every route into
    it guards against that: `RedrawQt()` with its own
    `if (gi.nMode == 0) gi.nMode = DetectGraphicsChartMode();`, and every
    export through `FActionX()` (xscreen.cpp:1471). `PrintChartQt()`
    calls `DrawChartX()` directly and was the only one without it.

    That is reachable *while the canvas still shows a chart*, which is
    what makes it worth guarding rather than shrugging at. The View
    menu's "Show Graphics" handler sets `gi.nMode = 0` and then calls
    `RedrawQt()` -- which returns at its first line when "Don't
    Automatically Redraw Screen" is on. The old picture stays on the
    canvas, the mode stays zero, and Print renders nothing.

    **Print had no coverage of any kind before this**, because
    `PrintChartQt()` opens a `QPrintDialog` and a headless run has nobody
    to answer it. The render is split into `PrintChartToQt(QPrinter *)`
    now, so a `QPrinter` set to `PdfFormat` goes through every line of
    it, and the `printing` group prints three PDFs: a wheel, a wheel with
    the mode deliberately unset, and a text chart.

    The measurement is what makes it convincing rather than plausible.
    A chart is rendered into an image and embedded, so a page with a
    chart on it is enormous next to a page with a uniform background,
    which compresses to nothing. Measured: **923,363 bytes for the wheel
    and 923,363 for the wheel with the mode unset -- byte for byte the
    same chart** -- against 12,250 for the text page. And the premise is
    asserted directly rather than inferred: `DrawChartX()` with
    `gi.nMode` at zero fills a 400x400 image with **at most two colours**,
    where a real mode gives more than four. Without that second pair the
    first would pass on a build where mode 0 happened to be fine and the
    guard was doing nothing, with no way to tell which.

198. **"Open Charts in Folder" read an empty folder in old style
    format.** Found the same way as item 197: two pieces of code doing
    one job, diffed. `ShowOpenChartDirDialogQt()` walks the folder with
    `QDir` rather than calling shared core's `OpenDir()`, and a
    reimplementation drifts.

    Three of its differences are deliberate improvements and worth
    keeping, which is why the fix is not "just call `OpenDir()`":

    * `OpenDir()`'s POSIX branch matches `.as` **case sensitively**
      (`pch[-2] == 'a' && pch[-1] == 's'`), so a folder of `.AS` files
      copied from a Windows install reads as empty on Linux.
    * It does not sort, so the chart list comes back in whatever order
      `readdir()` hands back.
    * It says nothing at all when a folder yields no charts.

    The fourth was a gap. `us.fWriteOld` -- the **"Save Chart Info Files
    in Old Style Format"** box in File Settings, `dxFi_Yo`, present in
    both builds -- widens the walk to *every* file in the folder and
    stops excluding astrolog.as, atlas.as and timezone.as. Windows
    advertises it in its own dialog title, "Astrolog *.as" against
    "Astrolog *.*". The Qt version always filtered `*.as`, so with that
    box ticked a folder of old style chart files -- which have no
    extension of their own to filter on -- read as empty.

    **The command had no coverage either**, for the same reason printing
    had none: it opens a directory picker. The walk is split into
    `COpenChartDirQt()` now and the `open-dir` group drives it over a
    scratch folder of four files, **every one of them a loadable chart**
    so that a skip is a decision rather than a parse failure: two `.as`
    (one of them `.AS`), one named astrolog.as, one `.txt`. Two load with
    the box clear, all four with it ticked. Before the fix the second
    answer was two, so the pair is discriminating by construction.

199. **A chart saved as "mychart" was a file called "mychart".** Windows'
    `OPENFILENAME` appends `lpstrDefExt` when the typed name carries no
    extension of its own, and `DlgSaveChart` sets one for **every** format
    it writes: `as`, `aaf`, `qck`, `ics`, `txt` or `htm`, `bmp` or `png`,
    `wmf`, `eps`, `svg`, `dw`. The Qt build set none anywhere --
    `QFileDialog`'s `defaultSuffix` is empty and the static
    `getSaveFileName()` does not expose it -- so a name typed without one
    was saved exactly as typed.

    Not merely untidy, and this is what makes it worth fixing rather than
    shrugging at: **"Open Charts in Folder" filters on `.as`**, so a chart
    saved without an extension is invisible to the command whose whole job
    is to find it. Work log item 198 is the other half of the same story.

    Done in code rather than through a `QFileDialog` property, for a
    reason: the native pickers do not agree with each other about this,
    and a rule written here is the same on Linux, on macOS and in the
    Windows Qt build. Thirteen call sites, with the format's extension at
    each -- including the two Windows itself decides at runtime, `txt`
    against `htm` on `us.fTextHTML` and `bmp` against `png` on
    `gs.chBmpMode`.

    The rule is "a dot in the **last path component**", which is what
    `lpstrDefExt` tests too, and the test says why: a folder named
    `charts.old` holding a file typed as `june` still gets its suffix,
    which a naive `lastIndexOf('.')` gets wrong. Nine cases, and the ones
    that matter are the negatives -- a name that already ends in `.dat`
    keeps it, because a user who typed that meant it.

200. **A setting the dialog offers and the writer drops, again.** A
    review of the Set Colors dialog. It edits five things -- `kMainA[]`,
    `kRainbowA[]`, `kElemA[]`, `kRayA[]`, `gi.kiPen` and `gs.kiDeca` --
    and `FOutputSettings()` writes every one of them except the pen
    colour. So a colour picked there, or from the sixteen-item Pen Color
    menu, was gone on the next launch.

    The tempting explanation is that `gi` holds runtime state and only
    `gs` is persisted. Two things rule it out: the writer already emits
    `gi.fBmp` and `gi.nScaleText`, and `gs.kiDeca` is set by the **same
    switch** (`-Xk` against `-Xkv`) and edited in the **same dialog**,
    and has always been saved. An asymmetry that sharp is an oversight,
    not a policy. `-Xk` is also documented in `-H`, which is the line
    this project treats as the promise to the user.

    Shared core, so both builds gain it. Verified by round trip rather
    than by reading: `-Xk Red` then `-od` now writes `:Xk Red`, and
    loading that file back reproduces it. The fixture line is what leg 3b
    of `settings-round-trip.sh` demands as soon as the save contains a
    value switch, so this cannot regress quietly.

    The rest of the dialog is sound: the validate-everything-then-store
    order is right, `FValidColorA()` gates each entry, `kDeca` correctly
    also accepts `kMax`, and the KV/QRgb byte orders are kept apart by
    the proper accessors.

201. **The same question, asked mechanically: five more settings the
    writer dropped.** Item 200 found the pen colour by reading one
    dialog. The generalisation is a sweep -- every `us.*`/`gs.*`/`gi.*`
    field a Qt dialog *assigns*, against every field
    `FOutputSettings()` names -- which returned 68 candidates.

    Most are false positives, and knowing why matters: leg 2 of
    `settings-round-trip.sh` already flips every registry flag and
    requires it to survive, so the `f*` entries are covered by a path the
    sweep cannot see. Rather than reason about the rest, they were tested
    end to end: set each through its switch, save, and **diff against a
    default save**.

    Of six tried, only side effects reached the file. `-Un` moved the
    star restrictions and `-XL` set its flag; the colouring choice, and
    `-P`, `-L`, `-Yb` and `-N` entirely, left no trace. Five settings,
    all offered in Chart Settings or Graphics Settings -- dialogs
    generated from `astrolog.rc`, so both builds lost them.

    **Four of the five need the `:` prefix**, and getting that wrong
    would have been worse than the bug: each of those switches toggles a
    chart type flag as well as setting its value, so a saved file spelt
    with "-" would change the chart on load. That is the defect fixed
    once already for `:a` and `:m`. Verified by a byte-identical
    save/reload/save, not by reading.

    Five fixture lines keep them, because leg 3b demands a sentinel for
    every value switch the save contains. The sweep is worth re-running
    on the remaining 60-odd candidates, one dialog at a time; what it
    cannot do on its own is tell a setting from a transient, which is why
    each has to be tested rather than listed.

202. **The sweep made a check, and it named 24 more.** Item 201 left the
    sweep as something to re-run by hand. It is
    `tools/settings_coverage_audit.py` now: every `us.*`/`gs.*` field a
    *settings* dialog sets, against every field `FOutputSettings()`
    names, with the chart-casting dialogs (Transits, Progressions, Set
    Chart Info, Chart List) excluded by name and reason. 116 fields
    across 13 dialogs.

    Its first draft read assignments only and missed every checkbox,
    because most of them are not assigned in code at all -- they are
    `RCFLAG` rows, `{"<control>", <index>, &us.fWhatever, <invert>}`,
    that `RcLoadFlagsQt()` drives both ways. It reported `us.fSolarWhole`
    as set by no dialog, which is how that was noticed. Reading the
    tables as well took the finding from 6 fields to 30.

    Twenty-four were real. Eleven values -- the harmonic factor, the dwad
    level, the 3D houses plane, the solar chart object and its "start of
    sign", the required aspect object, the star sort order, the star dot
    and name bits, the wheel rotation object, moons orbiting the central
    object, moons in wheels -- and thirteen flags, from 3D aspects and
    atmospheric refraction to HTML text export and the barycentre.

    **The bitmap file type was never saved at all.** `":Xb%c"` read
    `gi.fBmp` first, and that is true by default, so all seven spellings
    came back as `w`: the PNG box in File Settings, and the four text
    modes with it. `gs.chBmpMode` distinguishes them and `gi.fBmp` only
    separates `w` from `b`.

    **And a saved settings file did not load under `-0o`.** `NSwXb()`
    refused outright when `us.fNoWrite` was set -- "The switch -Xb is not
    allowed now", from a default save, and one refusal stops the whole
    load. The lockdown gates *selecting* an output file, which `":Xb"`
    provably cannot do (`FSwitchF2()` leaves `gs.ft` where it was), and
    the write itself is gated in `BeginFileX()`. Narrowed to the prefixes
    that would actually select one; `-Xb <file>` is still refused.

    **Twenty-seven fields cannot be written, and thirteen of those are
    one finding.** A display preference spelt as a sub-letter of a chart
    type switch -- `-w0`, `-g0`, `-gm`, `-a0`, `-m0`, `-Z0`, `-L0`,
    `-P0`, `-Ky`, `-j0`, `-l0`, `-XW0`, the `0` suffix on the globe
    switches -- is toggled by the same prefix that selects the chart, and
    `":"` carries neither. There is no spelling that saves the preference
    alone. The settings format *is* the command line, and the command
    line was never asked to separate a preference from a chart type.
    Each is in the audit's allowlist with its handler named.

    The others are measured too: fonts carried inside `gs.nFontAll`, a
    ratio whose switch wants two chart files, three globe fields whose
    switches zero `gi.nMode`, an ephemeris year count whose switch
    refuses the value 0, and a background flag whose bitmap file name is
    not saved either.

203. **Ask about every field at once, and 206 were lost.** Items 200-202
    each asked about the settings somebody had thought to ask about, and
    each found more. The generalisation is to stop choosing: generate the
    vocabulary from the struct.

    `tools/gen_settings_fields.py` reads `astrolog.h` and emits
    `settingsfields.h`, every scalar member of `US` and `GS` with its
    offset, its type, the section comment it sits under and the switch its
    own trailing comment names -- 342 fields, checked in `make check` like
    the three tables generated from `astrolog.rc`. The `settings-fields`
    group then saves the settings, poisons every field it can, replays the
    file and names what did not come back.

    **206 lost on the first run.** The largest group by far was the 46
    AstroExpression hooks: `-~Q1`, `-~O`, `-~Xt` and the rest were written
    by nobody, so a user who kept expressions in `astrolog.as` lost every
    one of them the first time they used "Save Program Settings". They are
    written from `rgswtilde[]` itself now, through a new
    `FSwitchTildeRow()` accessor, so a hook added to the registry is
    written without anyone remembering to.

    Beside those: 13 obscure `-Y` flags from the barycentre to atmospheric
    refraction, 12 graphics flags from object labels to the equator line,
    the five chart transformations (`-3 -9 -f -G -J`), the central object
    `-h`, interpretation `-I`, Delta-T, the two position additions, the
    rotation objects, the rising gradient, the sign divisions, the output
    character set, the sidereal offset applied to every object, the decan
    type, the ephemeris step, the asteroid range, the orbit trail depth,
    the wireframe triangle count, the sidebar text, the star link lists,
    and five file-name settings.

    **Three bugs the sweep turned up that are not omissions.**

    The window size shrank on every save. `FOutputSettings()` wrote `:Xw`
    with the sidebar width subtracted and `NSwXw()` added it back, and the
    pair only agrees when `fSidebar` reads the same at both ends -- which
    it cannot, because that macro tests `gi.nMode` and the chart mode is
    not a saved setting. Written and read verbatim now, and the suite
    asserts it from both sides of `fSidebar`, since agreeing with itself in
    one state is exactly what the old pair did.

    Setting a progression parameter reset the progression method. `NSwp()`
    assigned `us.nProgress` for every `-p*` spelling, so `-pd`, `-pC`,
    `-pO` and `-pc` -- each of which only sets a parameter -- silently
    reset it to secondary, and the writer emits three of those. Plain
    `-p`, `-pt` and `-pn` still do, which is what they have always done.

    And a settings file did not load under `-0o`, which item 202 had
    already narrowed once. The narrowing was still wrong: it tested the
    prefix rather than the result, so a `":Xb"` line was refused whenever
    `gs.ft` already held that type. The test is on the result now -- a
    switch that leaves `gs.ft` where it was selects nothing.

    **Two traps in writing the strings, both measured rather than
    reasoned.** `sz` is `cchSzMax`, which is 255, and an AstroExpression or
    a star list runs to hundreds of characters; a value formatted through
    `sprintf2()` does not merely lose its tail but loses its closing quote,
    and the next word on the line is read as a switch. Every string setting
    is printed in pieces now, the way the `-M0` macro writer always was,
    and the group's marker is 300 characters so a regression is caught by
    the truncation rather than by luck. And the quote character is chosen
    per value -- whichever of `'` and `"` the value itself does not
    contain -- with a value holding both refused out loud rather than
    corrupted.

    **The group has to leave the world as it found it**, and getting that
    wrong cost a debugging pass: it rewrites nearly every setting there is,
    and two caches are computed from fields it touches. Leaving the Swiss
    ephemeris path stale pointed every later group at a marker directory
    and 63 of 78 bodies stopped resolving. `gs.szStarsLin` was worse: the
    count of names in it sizes `gi.rges`, which `FProcessYXU()` allocates
    in the same breath, so writing it directly left that array smaller than
    the list indexing it and the heap went down a few groups later.

    Seven fields cannot be poisoned -- the `-0` lockdown family and three
    others, since poisoning them changes what the reader will accept rather
    than what it remembers -- and 34 are expected not to survive, each with
    its reason in the group's ledger. The largest category there is still
    the one item 202 named: a display preference spelt as a sub-letter of a
    chart type switch cannot be written at all.

204. **And the settings that are not fields.** A struct sweep cannot see
    the configuration that lives in global arrays -- the restrictions, the
    per-object settings, the aspect and house influence tables, the
    rulerships, the palette -- which is what the Restrictions, Object
    Settings, Aspect Settings and Set Colors dialogs edit, and where the
    only assertions were at a handful of sample indices somebody had
    picked. `settings-arrays` asks the same question of all 24 of them,
    reporting by array and by the first index that differs.

    It found one thing, and it is a good one: **the aspect restrictions
    were never saved.** `us.nAsp` is written, but `AdjustAspectCount()`
    *derives* that count from `ignorea[]` -- it walks down from `cAspect`
    to the first unrestricted aspect -- so the count carries only the
    contiguous case. An aspect switched off in the Aspect Restrictions
    dialog with a later one left on was lost entirely. `-RA1` followed by
    the restricted numbers carries the array, and the `-A` count moved to
    *after* it, because every `-RA` ends in `AdjustAspectCount()` and would
    otherwise undo the line above it.

    Three of the twelve first-run failures were the check's own fault, and
    each is worth knowing. Every one of them was at index 0, which in the
    aspect, sign and rulership tables is unused padding, so the table
    carries the range the writer's own loop reaches. Two arrays are written
    only where they differ from a default -- `force[]` and `rAspAngle[]` --
    so an element left at its default round trips through a writer that
    skips it, and both are filled with non-defaults first, as are the
    aspect restrictions whose line carries a list. And `rAspAngle` was
    filled with "the default plus one", which for a default of 360/7 has
    more decimals than the writer's six: it came back a few bits out and
    read as a loss it was not.

    Same trap as item 203's, in the same place: the snapshot for the
    *restore* has to be taken before the fill, or every later group
    inherits every object forced to a position and every aspect at a
    made-up angle. Four assertions in the eclipse search failed exactly
    that way before the two snapshots were separated.

205. **And the last of it: the strings in arrays, and the Qt side's own.**
    Two surfaces the first two sweeps structurally cannot reach.

    `settings-strings` covers the user text held in arrays -- renamed
    objects, custom star names, and the 96 macros -- 280 strings, each set
    and put back through the accessor that owns it, because `szObjDisp[]`
    is the object's own name when it is not custom and only `SetObjDisp()`
    knows that. Nothing was lost, but `-YD` and `-YU` were formatting user
    text through `sz` and are printed in pieces now, like everything else
    that carries a value a user typed.

    `interface-settings` gains the rest of `qi`: the animation delay, the
    antialiasing level, and the names the Macro menu and its submenus have
    been given. Those live neither in `us` nor in `gs`, so no sweep can
    see them, and the macro names are the only user text the port stores of
    its own. `-WM`/`-WM0` were formatting through `sz` too.

    With that the configuration is covered end to end: 342 scalar fields,
    24 numeric arrays, 280 strings in arrays, and the Qt side's five. What
    is not carried is carried by a ledger entry saying why.

206. **One packed field for the sixteen that could not be spelled.** To-do
    item 15 put three options to the maintainer and the packed field was
    chosen. `-Y2 #<hex>` carries all sixteen chart sub-option flags:
    `rgpfSubopt[]` in `switch.cpp` is the one table, `NSuboptFlags()` packs
    it and `SetSuboptFlags()` unpacks it, so the reader and the writer
    cannot drift apart.

    **The order of that table is the file format**, which is the one thing
    a later change can get wrong quietly: a row inserted rather than
    appended reinterprets every settings file already written, so the
    comment says so beside the table.

    `-Y2` is a settings-only switch and touches no chart type, which is the
    whole point; verified by saving with three of the flags flipped and
    checking no chart-type line appears in the file. Sixteen ledger entries
    left the `settings-fields` group and one left
    `tools/settings_coverage_audit.py`, whose `writer_names()` reads the
    table too -- these fields are written, just not by name in `io.cpp`.

    Falsified by pointing one table row at the wrong field and watching the
    sweep name `us.fGridConfig`.

207. **The redraw hook never fired for a text chart.** Found reviewing
    `RedrawQt()`, which is the port's most-executed function and had not
    been read end to end since it was written.

    `-~Q3` is the AstroExpression that runs once the screen has been
    repainted. Windows fires it after the whole paint and in **both**
    modes -- `wdriver.cpp:2929`, outside the `if (!us.fGraphics)` block
    above it -- while `RedrawQt()`'s text branch returns before ever
    reaching it. So a hook set while a text chart was on screen simply did
    not run, and the `AstroExpression hooks` group had never asked: it
    called `RedrawQt()` in whatever mode the suite happened to be in, which
    is graphics.

    `NotifyRedrawQt()` now, called from the two places `RedrawQt()`
    finishes. Measured before the fix -- `@z` read 0 where the hook sets it
    to 4242 -- and falsified after by removing the text branch's call.

    Two divergences in `PasteChartQt()` were checked in the same pass and
    are correct, but were undocumented, which is the same thing as being
    unverified for the next person to diff this against `wdriver.cpp`.
    `FLoadBmp()`'s `fNoHeader` is `fTrue` on Windows because `CF_DIB`
    hands over a bitmap with no file header, and `fFalse` here because
    `QImage::save()` writes a real `.bmp`. And this build sets `gi.fBmp`
    on a paste where Windows sets it only in `cmdOpenBackground` -- the
    same slot, loaded the same way. Both now say so beside the code.

208. **The `-W` argument counts, and a check that took three goes to
    become one.** The arity of the interface switches is written out three
    times -- `NProcessSwitchesQt()` acts on them, `NProcessSwitchesNullW()`
    and `NProcessSwitchesW()` consume them so a shared `astrolog.as` still
    loads -- and nothing compared the three. The Qt consumer had five
    spellings checked by the `interface-settings` group and the Win32 one
    five by `tools/scenarios/win-switch-arity.txt`;
    **`NProcessSwitchesNullW()` had none**, and it is the one of the three
    with no behaviour at all to notice a wrong count by: a bare table of
    numbers, wrong until somebody's settings file stops loading.

    All three agree, measured rather than read. `tools/w-switch-arity.sh`
    keeps them that way over all 22 spellings, on one command line, for
    two of the three consumers.

    **It passed twice with three arities deliberately broken**, and both
    reasons are worth carrying:

    - A leftover argument only gives a too-few count away if it *fails to
      resolve*, and most tokens resolve. `1`, `10`, `20`, `50` and `0` are
      registry rows, and any WORD matches a prefix row -- `Monospace`
      resolves as `-M`, `ProbeName` as `-P`. The first draft used exactly
      those. Every argument is a number measured to be an unknown switch
      on its own now.
    - It did not remove the settings file between runs. A refused parse
      writes nothing, so the grep found the *previous* run's sentinel.
      That is this project's own stale-artifact trap, in a check written
      to catch a different one.

    `-WI` is the one spelling whose too-few direction this cannot cover:
    it takes 0, 1 or 2 and all three resolve as switches. The Qt suite
    asserts that one by its effect instead.

209. **Filtering the chart list dumped core on a chart with no name.**
    Found reviewing the Chart List dialog against `wdialog.cpp`.

    The filter walks the name string a character at a time --
    `for (j = 0; pci->nam[j]; j++)` -- in three places: `FilterCIList()`
    in `general.cpp`, `RcFillChartListQt()` here, and `DlgList()` in
    `wdialog.cpp`. **None of the three asked whether the name was there.**
    Everywhere else in the program these two fields are read through
    `FSzSet()`, which is the program's own statement that they can be
    NULL; the list filters were the outliers.

    And NULL is not hypothetical. `ciDefa.nam` starts NULL and only
    `astrolog.as`'s `-zj` line sets it, so **a run started where that file
    is not found has a NULL name on every chart**. Reproduced end to end
    by copying the binary to an empty directory: the Chart List's "Copy
    From slot" appends such a chart, and Filter dumps core. Both builds,
    since the loop is the same in all three.

    Guarded in all three, with the same reading the loop already has --
    a chart with no name cannot contain the name being searched for, so it
    filters out. Falsified by removing one guard and watching the group
    segfault.

    The Chart List had one more divergence, left to item 210 rather than
    folded into a crash fix.

210. **The chart list lost its selection after every action.** Windows
    remembers the row, refills, clamps to the new length and re-selects
    (`LB_SETCURSEL`, `wdialog.cpp:1019`); this port refilled and left the
    highlight nowhere, so deleting three charts meant selecting three
    times.

    Which four actions restore it is not a judgement call, and reading
    `wdialog.cpp` closely is what settles it: Sort, Delete All, Filter and
    Remove Filter fall outside the block that computes the row, and do NOT
    restore. Set To Slot changes nothing about the list and returns
    without refilling at all. Copy From slot highlights the chart it just
    appended, `is.cci-1`. Edit Chart and Delete Chart restore the row they
    started on, clamped. All five behaviours are matched, including the
    one that is "do nothing".

    A row of -1 means nothing was selected, and Windows leaves that alone
    rather than inventing a selection, so this does too.

    Asserted by driving the real dialog: select row 1, click Delete, read
    `currentRow()` back before the dialog closes. Falsified by putting the
    plain refill back -- the row reads -1.

    One more line in the same function, found while reading it: the list
    text passed `pci->nam` and `pci->loc` straight to `%s`, which is
    undefined for the NULL these two can hold and which item 209 showed is
    reachable. glibc prints "(null)" and so does MSVC, so this was a wart
    rather than a crash; `SzSet()` on both now, as everywhere else.

211. **Export Chart Bitmap could never write a PNG.** Found reading the
    file save paths against `wdialog.cpp`.

    `ShowExportBitmapDialogQt()` began with `gs.chBmpMode = 'B'`. That is
    the field File Settings' "Export Bitmaps in PNG Format" box edits, and
    both the extension the dialog offers and the writer that produces the
    file read it -- so forcing it meant the command always wrote a Windows
    `.bmp`, **and silently turned that box off on the way past**, which
    "Save Program Settings" then recorded.

    Windows sets that field in exactly one place, `cmdCopyBitmap`
    (`wdriver.cpp:1353`), because a bitmap going onto the Windows
    clipboard has to be a real one. Its `cmdSaveBitmap` leaves the setting
    alone and switches title, filter and extension on it in three branches
    (`wdialog.cpp:499`). This port's copy path hands the `QImage` straight
    to the clipboard and needs no such field, so the line had simply
    landed on the wrong command. It is gone, and the title and filter
    follow the setting the way Windows' do.

    Asserted on the MAGIC BYTES, not the extension: the dialog chooses the
    extension and the writer chooses the content, and it was the content
    that was wrong. `FExportChartToFileTestQt()` reaches the export
    without a file picker, the way `PrintChartToFileTestQt()` reaches
    printing without a printer.

212. **Every animation frame cast the chart twice.** Found reading the
    animation path against Windows' `WM_TIMER`.

    `Animate()` (xscreen.cpp) casts the chart **itself** -- its last two
    lines are `CastRelation()`/`CastChart(0)` -- and returns early without
    casting at all when it only rotated a map or a globe. Windows' timer
    handler therefore does `Animate(); wi.fRedraw = fTrue;
    ProcessState();` and nothing more. `AnimTickQt()` called
    `RecastAndRedrawQt()`, so it cast a **second** time on every frame
    that moved the time, and cast **gratuitously** on every frame that
    only turned a map.

    Measured rather than reasoned: `-~q1` fires from inside `CastChart()`,
    so counting it counts casts. Two per tick and one per map tick before;
    one and zero after, which is what Windows does.

    `ciMain` is already right on every path out of `Animate()` -- it
    assigns it for a plain chart and restores `ciCore` from it for the
    relationship and transit ones -- which is the whole of what
    `RecastAndRedrawQt()` did before casting again.

    The existing assertions that a tick *advances* the chart stay, and are
    what stops this from being satisfied by a tick that casts nothing.

    **There is no assertion on the count, and that was a decision rather
    than an omission.** The hook does not fire once per call: a sector
    chart casts once per division and fired it 228 times for a single
    cast, a relationship chart casts one per ring, and several chart types
    cast again while drawing. Pinning all three -- and measuring the unit
    in the same breath rather than assuming it was 1 -- still left the
    count reading the same with the bug present and without it inside the
    full suite, while biting cleanly when the group ran alone. A net that
    works only sometimes is worse than none, so the three drafts went in
    the bin and the reason is written where the assertion would have been.

    One of those drafts also took the suite down. Calling `Animate()` a
    second time to get a baseline advances the chart and re-casts, and the
    suite segfaulted several groups later -- which is worth knowing on its
    own: `Animate()` is not a function a test can call speculatively.

213. **The Help menu opened every file with `-0i` set.** Found sweeping
    the two GUI backends for `us.fNo*` site counts -- the same shape as
    item 192, one level down: the *field* was enforced somewhere in the
    Qt build, so `backend_parity_audit.py` was satisfied, but the
    individual *sites* were not.

    Windows funnels twelve commands through one function,
    `BootExternal()` (wdriver.cpp:241), and its first act is to refuse
    when `us.fNoRead` is set: "File reading is disabled." The Qt build had
    no such funnel. Each of the nine Help menu document and data openers,
    the two `.url` shortcuts and F1's help called `FileOpen()` inline and
    handed the result to `QDesktopServices::openUrl()`, so a copy locked
    down with `-0i` still opened `astrolog.htm`, `astrolog.as`,
    `seorbel.txt`, `sefstars.txt`, the atlas, the time zone table, the
    exoplanet list and both websites.

    Twelve call sites became one, `FBootPathQt()`, which does the refusal
    and the path resolution and hands back the path.

    Two smaller things fell out of the funnel. The not-found message is
    `PrintWarning()` now rather than a direct `QMessageBox::warning()`,
    which is both Windows' own route for it and the only one **"Don't
    Show Popup Messages"** (`qi.fNoPopup`) can suppress -- a box called
    directly ignores the setting the user just ticked. And the wording is
    Windows' wording, "not found!" rather than "not found.".

    Asserted in the `lockdown` group, both ways, and falsified by
    removing the guard: 11 passed, 1 failed. The "without" half matters
    -- a helper that resolved nothing would pass the refusal on its own.

    **`us.fNoWrite` was checked in the same sweep and is fine.** Windows'
    other five sites are the four `WSETUP` program-group commands, which
    have no Qt equivalent at all, and the clipboard copies, where the
    vector ones already refuse (`CopyChartVectorQt()`) and Copy Chart
    Bitmap needs no guard because it copies `gi.qim` straight to the
    clipboard without writing anything.

214. **File / Open Chart was a second copy of Open Chart #2's code,
    missing a line.** Windows has one `DlgOpenChart()` for all six slots,
    branching once inside: slot 1 does `cp1 = cp0`, slots 2-6 store into
    `rgpci[]`/`rgpcp[]` and put `ciCore` back. The port had
    `FOpenChartIntoQt()`, a faithful copy of that with **both** branches,
    and a separate `ShowOpenChartDialogQt()` for slot 1 that duplicated
    the seven-row filter list and had neither branch -- so it skipped the
    `cp1 = cp0` and did not restore `ciCore` when the read failed.

    The observable half is the failed read: `FInputData()` can leave
    `ciCore` partly overwritten, and Windows puts the old chart back.
    The `cp1` half is close to unobservable -- every consumer of `cp1`
    (`CastRelation()`, `ChartTransit()`, the list filter) sets it itself
    immediately before use, so only an AstroExpression reading
    `ObjLon1` and friends outside a relationship chart could see the
    difference. It is written down as the reason the divergence was
    fixed rather than as a bug report, because it is not one.

    `ShowOpenChartDialogQt()` is now three lines calling
    `ShowOpenChartIntoDialogQt(1)`, and there is one filter list.

215. **An exported text chart was full of `ESC[1;31m`.** "Export Text and
    Print in Intuitive Manner" (`us.fSmartSave`, `-YO`) is **on by
    default** -- `astrolog.as` line 46 says `=YO` -- and this build had
    never looked at it for text. Found the same way as item 213, one axis
    over: comparing shared-core *call counts* between the two GUI
    backends rather than which names appear. `InitColorPalette` read
    three on Windows against one here.

    Windows wraps all three of its text captures -- Save Text, Copy Text
    and printing a text chart (wdriver.cpp:2777 and 2852) -- in one of two
    shapes:

    - **plain text**: `us.fAnsiColor` and `us.fAnsiChar` off, so an
      exported `.txt` is text rather than a file of ANSI escapes and code
      page 437 box edges. **"Colored Text" in the View menu turns both of
      those on**, which is what makes this reachable at all.
    - **HTML**: `gs.fInverse` on and `InitColorPalette(1)`, so the chart
      is coloured for the white page Astrolog's HTML actually has --
      `SzColorHTML()` reads `rgbbmp[]`, which is the table that call
      swaps. `us.fAnsiChar` off here too.

    All three of this port's captures already funnel through
    `CaptureTextToFileQt()`, and Windows chooses between the two shapes on
    exactly the argument that funnel already takes, so the whole of it is
    seven lines there. The graphics print path keeps its own
    `us.fSmartSave` handling, which is what Windows' `DlgPrint()` does and
    is a different thing.

    **The existing regression test for item 196 had to be told to turn
    Smart Save off.** It asserts that IBM line characters survive the trip
    to the clipboard, and with the default on there are no line characters
    to survive -- Windows strips them too. It now pins the flag off, says
    why, and is followed by the other half: with Smart Save on, no box
    drawing and no escapes.

    **The HTML assertion needed two goes.** "The two captures differ" is
    satisfied by `gs.fInverse` alone, because the chart header's colour
    follows it (charts0.cpp:109) -- so the first draft passed with the
    palette swap deliberately broken. It asks about the palette directly
    now: bright green, which the two tables disagree about (`0x00ff00`
    against `0x009f00`), must appear in the file as the white-page value
    and must not appear in the file captured without Smart Save. That one
    fails when the swap is removed.

216. **Enter Command Line cut everything past 254 characters, silently.**
    Third finding from the same call-count sweep as 213 and 215:
    `FProcessCommandLine` reads three on Windows against one here, and the
    site that is missing is the Command Line dialog -- which does the same
    job open-coded, with a buffer of the wrong size.

    Windows reads its box with `GetDlgItemText(hdlg, deCo, sz, cchSzLine)`
    and comments the size: "Longer cchSzLine string", 1020 characters.
    This copied into `cchSzMax`, 255.

    Silent is the whole of it. `FProcessCommandLine()` **refuses** a line
    longer than its own buffer, with a message, and its comment says why:
    "half a command line is a different command line, not a shorter one:
    cutting `-Yi1 "/some/path"` in the middle leaves a switch pointing
    somewhere else entirely". Truncating one layer above it defeated
    exactly that reasoning -- and worse than the case it was written for,
    because a person typing into a box does not know 254 is a limit.

    The body is `FRunCommandLineQt()` now, split out the way
    `COpenChartDirQt()` is, so the assertion can drive it with no modal
    dialog in front of it. A line of 275 characters with `-YQ 137` at the
    end of it: the switch has to still run.

    **The first draft of that line was padded with `-n `, and failed with
    the fix in place.** `NParseCommandLine()` stops at `MAXSWITCHES` (100)
    parameters and warns, and 275 characters of `-n ` is 92 of them plus
    the sentinel's two -- close enough that the drop had nothing to do
    with the buffer. Padding with `-YQ 0 ` is two tokens per six
    characters and stays well clear. Falsified by putting `cchSzMax` back:
    7 passed, 1 failed.

217. **The atlas's "Apply Info" button never set Daylight Saving.** Fourth
    from the same sweep -- `DisplayTimezoneChanges` two on Windows against
    one here, `DisplayAtlasLookup` three against two -- and the worst of
    the four, because it is a **wrong number in a cast chart** rather than
    a missing refusal or a truncated string.

    Windows' `dbInAppl` resolves the city, then asks
    `DisplayTimezoneChanges(is.rgae[i].izn, fFalse, &ci)` for the chart's
    own date and writes **both** `ci.dst` and `ci.zon` into the dialog.
    This port wrote the zone from `ZondefFromIzn()` -- the zone area's
    *latest* offset, today's, with no history in it -- and **never touched
    the Daylight Saving field at all**. So picking a city for a summer
    birthday left Daylight on whatever it happened to say, and the chart
    was cast an hour out by the button whose entire purpose is to get that
    right.

    Two smaller things were missing with it: the date comes from the
    **dialog** now rather than from the last cast chart, since that is
    what the user is in the middle of typing (Windows reads its four edits
    for anything but the Defaults dialog), and pressing Apply Info with a
    city *typed* rather than *picked* falls back to looking up the
    Location field instead of doing nothing.

    Measured through the probe before anything was written, rather than
    assumed: Seattle is atlas entry 32493, zone area 135, and reads
    `dst 1.00` on 1 July 1990 against `0.00` on 1 January, zone 8 either
    way. So the *zone* half of the bug is invisible for Seattle and the
    *daylight* half is a clean hour.

    Asserted by driving the real dialog -- type "Seattle", click Lookup
    City, take row 0, click Apply Info, read the Daylight field -- because
    the bug was in the **wiring**: the computation it now calls was always
    there and always right. **Both directions**, with a sentinel in the
    field first, since a fix that simply wrote "Yes" would pass a July
    check on its own and "No" in January is also what the field already
    said. Falsified twice: not writing the field fails both (1 passed, 2
    failed), and not reading the date from the dialog fails the January
    one (2 passed, 1 failed).

218. **`./run-qt-tests.sh` failed three assertions and `make check` could
    not see it.** Found while running the documented bare command rather
    than the one `make check` runs.

    The two are not the same run. `make check` passes `-Yi1 ephem`;
    `run-qt-tests.sh` with no arguments defaults to `-i nrvate.as`, which
    is what CLAUDE.md's hard rule says to test with and what a person
    typing the command gets. Three object-customization assertions
    depended on a custom-object slot still holding its **compiled**
    definition, and went about it by picking a row the maintainer had not
    customised yet -- the comments say so out loud: "row 1 still holds its
    own body", "Hades: pristine under nrvate.as".

    That is a race with a file the suite is required to load, and it was
    lost: `nrvate.as` now carries `-Yeb 35 10199`, which is row 1. The
    slot already held Chariklo, so the dialog re-asserting Chariklo
    deliberately **kept** the glyph (which is `ObjDefSet()`'s documented
    rule) and the assertion that it dropped failed.

    `ResetCustomSlotQt()` establishes the state instead of hoping for it:
    both glyph pointers back to the shared constant, freeing any clone,
    and the definition back to `rgTypSwissDef[]`/`rgObjSwissDef[]` --
    which is the same meaning of "default" the settings writer already
    uses to decide which slots to save. The three groups call it, and each
    assertion now also says the body it is about to store is not the one
    already there, so the same trap cannot be walked into again.

    Chasing rows was always going to lose. The maintainer customises more
    slots over time and the suite has no say in which.

219. **"Chart for Now" on a transit chart threw the natal chart away.**
    Fifth from the call-count sweep: `Animate` reads four sites on Windows
    against three here, and the missing one is `cmdNow`.

    Windows' Info menu command is `Animate(iAnimNow, 0)` and a redraw, and
    the whole of the difference is **which chart** the present moment
    lands in. `Animate()` chooses: the twin slot for a comparison chart or
    a transit (`us.nRel == rcDual || us.nRel <= rcTransit`), the transit
    slot and `is.JDp` with it for a progression, and the main chart only
    otherwise.

    This port called `FInputData(szNowCore)` and `RecastAndRedrawQt()`,
    which assigns `ciMain` unconditionally. So on a transit chart -- the
    obvious place to want "now" -- pressing `n` **replaced the natal chart
    with today** rather than moving the transits to it, and the chart the
    user had been looking at was simply gone.

    `RedrawQt()` and not `RecastAndRedrawQt()`, for work log item 212's
    reason: `Animate()` casts the chart itself, and Windows' `cmdNow` sets
    `wi.fRedraw` without `wi.fCast`, so nothing casts twice there either.

    Asserted in both shapes -- the plain chart always worked, and a fix
    that broke it would be worse than the bug. The transit half is pinned
    with sentinel years in `ciMain` and `ciTwin`, so it says which chart
    moved and which did not. Falsified by putting the two old lines back:
    3 passed, 2 failed, with the natal chart reading 2026.

    The group forces a wheel first, deliberately. `Animate()` returns
    after rotating and casts nothing at all when the chart on screen is an
    astro-graph or a globe with map animation on, so without that the
    assertion would be asking its question of a path that never runs.

220. **The suite's intermittent abort, third hunt, caught in one
    backtrace -- and then made impossible to have again.** `make check`
    failed twice in four runs with `free(): invalid pointer` and a
    segfault, both ending on `Writing wireframe to file.` That is the
    same signature item 164 chased into the wireframe writer and item 165
    exonerated it from, and it is the same class CLAUDE.md records under
    "a regression test can be the regression".

    **The instrument was the thing.** In a normal build a freed `FILE`
    often still looks usable, so the abort is roughly one run in three and
    the *last unbuffered line* is a red herring. Under AddressSanitizer
    the freed object is poisoned, its vtable reads NULL, and glibc's
    `_IO_vtable_check` fires **every run**. One `gdb -batch` over the ASan
    build gave the whole thing:

        #9  __GI___overflow (f=0x515002921180, ch=27)
        #10 PrintSz (sz="\033[")            general.cpp:1274
        #11 AnsiColor (k=11)                 general.cpp:1668
        #12 PrintProgress ("Creating graphics chart in memory.")
        #13 DrawChartX()                     xcharts0.cpp:2486
        #15 FExportChartQt(...)              qtdialog.cpp:1240
        #17 TestChartExportQt()              qttest.cpp:1716

    `is.S` is opened by `Action()` and by nothing else, and `Action()`
    `fclose()`s it on the way out **without putting the caller's back**.
    `TestSharedCoreFixesQt` points `is.szFileScreen` at a file and calls
    `Action()` twice, so every group after it ran with `is.S` on a closed
    stream; `PrintProgress()` goes through `AnsiColor()`, which writes an
    escape sequence to `is.S` before its own message reaches stderr, and
    that is the `putc` that aborts.

    **The fix is not the interesting half.** `NRunQtTestTableQt()` now
    remembers `is.S` before the table and, after every group, says **which
    group** moved it and puts it back. That turns a crash three groups
    downstream into a named assertion, and one leak no longer takes the
    rest of the run with it.

    Its first run found a **second** leak the hunt had not been looking
    for: `TestLineDrawingQt`, same shape, `Action()` in a loop with
    `is.szFileScreen` set. Two groups, one of which nobody had suspected
    in three hunts across two sessions.

    **Nets**: suite 4987/0 with `-Yi1 ephem` and with `-i nrvate.as`; the
    ASan run, which aborted on the first attempt before this, completes.

    The general lesson is the one item 165 reached for and this makes
    structural: a class of bug that has cost three hunts should end up
    with a **detector**, not a third fix. And when a bug is intermittent,
    ask which build makes it deterministic before spending a run on
    guessing -- ASan was the difference between "1 in 3, ends near the
    wireframe writer" and a backtrace naming the function.

221. **"Now" in the Transit and Progression dialogs filled in four of six
    fields.** The same shape as item 217, found by looking for it once
    that one was understood: a button that fills a form and leaves one box
    holding the *previous* chart's value.

    Windows sets the date, the time, **and** the Daylight and Zone boxes
    in one `SetEditSZOA()` call from `ciDefa` (wdialog.cpp:2585 and 2718).
    This port set the four date and time boxes and stopped.

    It is a wrong answer rather than a missing convenience.
    `GetTimeNow(&mon, &day, &yea, &tim, ciDefa.dst, ciDefa.zon)` returns
    the present moment **expressed in ciDefa's zone and daylight
    setting**, and OK reads the zone back out of those two boxes. Left
    holding the old chart's zone, "Now" produced a transit chart that was
    not now -- out by the difference between the two zones, silently, in
    the button whose only job is to say when now is.

    Both dialogs, because the two are copies of each other; the fix had to
    be made twice and so does the assertion. Sentinels go in both boxes
    first, or a field that happened to agree with `ciDefa` would pass on
    its own. The expected zone is `ciDefa.zon` put through the same
    formatting the dialog uses when it loads, not a literal -- the first
    draft asserted `"5"` and the box says `"5W"`, which is `SzZone()`'s
    business and not the subject. Falsified by disabling the Daylight
    write: 3 passed, 2 failed, both reading "sentinelD".

    **And the Chart Info dialog's "Now" has the opposite problem**, found
    in the same read: it wrote two fields it should have left alone.
    Windows' `dbInNow` assigns date, time, zone, daylight and coordinates
    into its working copy and **nothing else**, so the name and location
    survive the button. This port built a fresh `CI` -- which meant every
    field had to be assigned something -- and took the name and location
    from `ciDefa`. `ciDefa.nam` is "Current moment now", so typing a
    name and pressing "Now" replaced it. They come from the dialog's own
    working copy now. Falsified by putting `ciDefa` back: the field reads
    "Current moment now".

222. **Two settings the Graphics Settings dialog edited and then didn't
    finish.** A new axis on the same method: comparing how many times each
    backend touches each `is.` and `gi.` field, rather than each
    shared-core function. `gi.rgspace` read three on Windows against
    **zero** here; `gi.nFontPrev` two against one.

    **The orbit trail buffer is a heap overflow.** `gi.rgspace` is
    allocated once, as `oNorm1*gs.cspace` entries, and every allocation
    site guards on the pointer being NULL (xdevice.cpp:2608,
    xcharts1.cpp:2810) -- so whoever changes the count has to free it.
    The `-YXj` switch handler does (switch.cpp:1277) and so does Windows'
    dialog (wdialog.cpp:3014). This one assigned `gs.cspace` and nothing
    else, and `xcharts1.cpp:2693` then writes at `gi.ispace*oNorm1` with
    `gi.ispace` cycling modulo the **new** count: raise it from 4 to 16 in
    the dialog, draw an orbit chart, and it writes four times past the end
    of the allocation. Asserted **both** ways -- freeing unconditionally
    would throw away the trail the user is watching on every unrelated OK
    -- and each direction falsified separately.

    **`gs.nFontAll` is not a cache.** The dialog stored the six
    `gs.nFont*` fields and never repacked them, and that value is what
    "Save Program Settings" writes as `:YXf #%06x` (io.cpp:2572), what the
    metafile writer sizes its object table from (xdevice.cpp:1808 and
    1866), and what File Settings' "Use Astrolog Font" box reads. So a
    font picked in the dialog was **saved wrong**, and a metafile could
    declare an object count out of step with the fonts the drawing then
    selected. `gi.nFontPrev` with it, which is what File Settings
    multiplies by when the box is re-ticked -- nothing here had ever
    written it, so unticking and re-ticking restored whatever
    `astrolog.as` had rather than what the user had just chosen.

    The assertion sets **all six** combo boxes rather than one, and that
    is not thoroughness: `rc2qt.py` splits the trailing digit off a
    resource symbol into an index, so all six carry the object name
    `dcGr_Xf` and `findChild()` cannot tell them apart. The first draft
    asked for `dcGr_Xf1`, got nothing, and failed on the wrong thing.

223. **A chart size typed into Graphics Settings came back smaller than
    it was typed.** Third from the field sweep --
    `ResizeWindowToChart` reads one on Windows against zero here.

    The dialog resized the **window** to the chart's size. A window is
    bigger than its chart viewport by the menu bar and the frame, and with
    "Window Resizes Chart" on -- the default -- the viewport's size is
    written straight back into `gs.xWin`/`gs.yWin` by the canvas's paint
    handler. So 640 by 480 became 640 by **455**, silently, and reopening
    the dialog showed the reduced number. `ResizeWindowToChartQt()`
    measures the chrome and adds it; that is what it exists for, and
    Windows calls its equivalent at the same point, guarded on the same
    flag (wdialog.cpp:3006).

    **The assertion took three goes, and both failures are the interesting
    part.**

    The first asserted `gs.yWin`. That is written back by a *paint*, and
    whether the paint has run by the time the check reads it depends on
    what the previous group left the window doing -- so it bit when the
    group ran alone and was silent in the full suite. Asking about the
    viewport instead measures the same claim without a paint round trip.

    The second **did not run at all**. It skipped itself with a message
    when "Window Resizes Chart" was off, and in the full suite an earlier
    group had left it off: `0 assertions`, reported as a pass. The group
    turns the flag on now rather than declining to test.

    The third still passed in the full suite with the bug deliberately
    present. Measured rather than guessed: the same sabotaged build gave
    window 640x505 alone and 640x480 in the suite, because an earlier
    group leaves **"Chart Resizes Window"** on, and `RedrawQt()` then fits
    the window around the chart at the end of the dialog and quietly
    corrects the mistake. The group pins that flag to its default too.

    Three drafts, three different ways for a test to be silent, all of
    them in the same group. The lesson is the one this project keeps
    relearning: run the new assertion **in the full suite with the bug put
    back**, not only on its own.

224. **Menu items that change a setting another item displays, and the one
    place that closes the class.** Found by listing every Windows handler
    that calls `WiCheckMenu(cmdOther, ...)` -- a check mark for a command
    other than the one being handled -- and looking for the Qt
    counterpart. Ten such sites in `wdriver.cpp`; this port had matched
    some and missed four.

    - "Show Constellation Lines" turns on `gs.fAllStar`, which is "Show
      Full Star List" two items up the menu.
    - "Show Info Sidebar" turns on `gs.fText`, which is "Show Chart Info".
    - "Draw South Indian", "Draw North Indian" and "Draw East Indian" all
      turn on `gs.fIndianWheel` ("Show Indian Wheels"), and two of them
      also set `gs.fHouseExtra` ("Show House Details").

    In each case the other item went on displaying the opposite of what
    the program was doing, and `RedoMenuQt()` -- which re-derives every
    check mark from its own setting -- was called from only three places
    in the whole build, none of them a menu action.

    **Fixed in `ConnectMenuQt()`, once**, rather than at the four sites:
    every menu action re-derives every registered check mark after its
    handler returns. That is safe by construction and not by review --
    each entry in `rgmcheckQt` was registered with a predicate that
    *reads* the setting behind it, so re-deriving can only ever agree with
    the program's own state, and `RedoMenuQt()` is a pure read that
    already excludes the chart-type radio. Windows needs its ten by-hand
    calls because Win32 menus have no such predicate; this port does not.

    **And the same handlers hid a second bug.** Character Scale's
    "Decrease" and "Increase" left `gs.fAutoScale` alone. With "Autoscale
    Glyphs" (`-XQ0`) on, `FActionX()` recomputes `gs.nScale` from the
    window size for the duration of the draw (xscreen.cpp:1495) -- so on a
    wheel, a house wheel or a sector chart those two menu items **had no
    visible effect at all**. Windows clears the flag, and the two "Text"
    items beside them in the same submenu already did, which is what makes
    this an oversight rather than a decision.

    Falsified three ways: removing the central re-derive fails three
    assertions (alone and in the full suite), and removing the
    `gs.fAutoScale` line fails the fourth.

    The group's own first run in the full suite failed for a fourth
    reason, and it is worth recording beside item 223's three: "Show
    Constellation Lines" is a **toggle**, over `qi.fStarLine`, which has
    no accessor outside `qtdriver.cpp` -- and `menu-actions` leaves it
    **on**, so triggering it once turned the lines off and took the
    branch that sets nothing. The group reads the state off the item's own
    check mark now, which is exactly what the fix above makes
    trustworthy, and asserts the starting state rather than assuming it.

225. **Five unvalidated fields in Graphics Settings, and one of them
    segfaults.** Found by a fifth sweep of the same kind: which
    `FValid*` macros `wdialog.cpp` uses that `qtdialog.cpp` does not.
    `FValidScale`, `FValidScaleText`, `FValidTelescope` and `FValidZoom`
    appeared **zero** times here, and `FItem` one time fewer.

    All five are in the same dialog, all five are editable (the two scale
    controls are `setEditable(fTrue)` combo boxes, so none of them is a
    menu of safe choices), and `QString::toInt()` answers 0 for anything
    it cannot parse.

    Two are memory safety rather than a strange picture. `gs.objTrack`
    (telescope planet) and `gs.objLeft` (rotation planet) both come from
    `NParseSz()`, which hands back whatever number was typed, and both are
    used to **index `planet[]`** -- xcharts1.cpp:1680, 2321 and 3113.
    `cObj` is 133.

    **Measured, and it is not theoretical**: with the checks disabled and
    "9999" typed into the telescope planet box, the assertion run does not
    fail, it **dumps core**. That is the falsification for that row, and
    it is the reason this is a fix rather than a tidy-up.

    The other three are the character scale (must be 100-`MAXSCALE` and a
    multiple of 100), the text scale (a multiple of 50) and the telescope
    zoom (0.0001 to 360, or exactly 0).

    `graphics-fields` covered the animation delay and printed "the dialog
    validates what the switches validate", which was a larger claim than
    it tested. It now tests all six, each one both ways.

    **Two drafts of that group were vacuous, both in the familiar way.**
    The rotation planet row asked `findChildren("deGr_X")[1]`, and there
    is exactly one control of that name -- `PwRcFindIdxQt()` looks it up
    by the *resource* index, which is 1 because the symbol is `deGr_X1`,
    while `rc2qt.py` splits that digit off and names the widget plain
    `deGr_X`. Nothing was typed, so the refusal passed because nothing had
    changed. And the "accepts a good value" half was written as "the value
    changed", which failed in the full suite because an earlier group had
    already left the text scale at the good value. Every row now sets a
    known starting value and names the exact result the good input must
    produce.

226. **Three switches the Qt build implements, edits in a dialog, and
    writes into the user's file -- and does not document.** CLAUDE.md
    names this exact hazard and says nothing checks it: *"`-H` documents
    what a build IMPLEMENTS, not what it accepts... Nothing checks this
    split either -- it was got wrong on the first attempt."* It was wrong
    again, in the other direction.

    `-Wn` (buffer redraws), `-Wt` (don't show popup messages) and `-Wb`
    (export bitmaps from window content) each set a `qi` flag here, are
    edited by three File Settings check boxes, and are written by
    `FOutputSettings()`. Their help lines sat inside `DisplaySwitchesW()`'s
    `#ifdef WIN` -- correct while the Qt build merely consumed them as
    no-ops, and left there when it stopped. So a Linux user's own
    `astrolog.as` carried `=Wn`, `_Wt` and `=Wb` lines the program's own
    help did not mention.

    The three lines are `#if defined(WIN) || defined(QT)` now, which is
    the shape CLAUDE.md prescribes for widening a `WIN` branch this port
    wants too; `-W`, `-WB`, `-Wo*`, `-WS*` and `-WZ` stay Win32-only,
    because those really are no-ops here. Verified by `strings` on all
    three builds rather than by reading: the Qt binary gained the three
    lines and still lacks "Run given Windows menu command internally", the
    Windows binary has all of them, and the console build has none.

    **And the check that was missing.** `registry_audit.py` asked whether
    every documented or written spelling resolves to a registry row; it
    could not see a spelling that is *written and not documented*.
    `w_switch_gap()` closes that for the `-W` family, which is the family
    where the two builds diverge: every `-W` the Qt arm of
    `FOutputSettings()` writes must be documented by `DisplaySwitchesW()`
    on a line a Qt build actually compiles.

    That needs a small `#if` walker, since the whole question is which
    lines each build sees. It knows the four shapes these two functions
    use and errs toward *including* a line it does not understand, so a
    new guard makes the audit noisier rather than blinder. Falsified by
    deleting the `-Wt` line again: one failure, naming it.

227. **The one `-W` value this build did not check.** Same family as 226,
    the other half of the handler. Comparing `FErrorValN` calls between
    `NProcessSwitchesW()` and `NProcessSwitchesQt()`: `-WN`, `-WM`,
    `-WM0`, `-WI`, `-WF` and `-WG` all check their argument in both, and
    **`-Wx` checked it in only one**. The comment above the Qt case said
    "so just validate and remember the value"; it remembered.

    Nothing here reads the number -- Qt's antialiasing is a render hint,
    not a supersample factor -- so the harm is entirely in what gets
    written down. This build's **own File Settings dialog** refuses
    anything outside 1-12, so the switch was the only way to get a value
    the dialog would then display back at you; and `wdriver.cpp:168`
    refuses the same range, so a settings file written here could carry a
    value the Win32 build rejects, when one `astrolog.as` is meant to load
    everywhere.

    **That second consequence is read, not measured, and the attempt to
    measure it is worth recording.** `astrolog-wcli.exe` accepts `-Wx 0`
    and `-Wx 13` under Wine without complaint -- not because Windows
    allows them, but because the console Windows build routes `-W` through
    `NProcessSwitchesNullW()`, the consuming stub, and never reaches
    `wdriver.cpp`'s handler at all. Only the real `astrolog.exe` would
    answer, and that needs a display. The claim in the comment says which
    half is which.

    Falsified alone and in the full suite: four assertions, `-Wx 0` and
    `-Wx 13` both stored.

228. **Nineteen context menu entries with the mnemonic on the wrong
    letter, in 18 of the 42 menus.** The right-click menus were derived
    from `astrolog.rc` by hand and nothing kept them in step; the suite's
    own group says so out loud -- it checks that every entry **resolves**
    to a menu bar item and "deliberately says nothing about *what* is in
    these menus".

    The mistake is one Windows sets a trap for: it gives a single command
    **different labels in different menus**. `cmdSecond` is "Print
    &Nearest Second" on the menu bar and "Print Nearest &Second" in every
    text chart's popup. The port reused the menu bar spelling in all 16 of
    those popups, plus "Show Info &Sidebar" for `menuV2`'s "Show &Info
    Sidebar" and two more in the Telescope menu. A mnemonic is functional
    in a Qt popup, so the letter that works on Windows did nothing here
    and another one did.

    **The audit had to be split, not just added.** `rc_mnemonic_audit.py`
    scans every string literal in `qtdriver.cpp` and requires anything
    matching a menu bar label to carry the menu bar's mnemonic -- which is
    exactly the assumption that produced the bug, and it duly failed on
    the fix. A `CTXITEM` row is *{what this popup calls the command, which
    menu bar item to act through}*: the second field belongs to the menu
    bar and stays where it was, the first belongs to the resource's own
    menu, and `tools/rc_context_audit.py` now compares all 234 of them
    entry for entry. The mnemonic audit masks the first field before its
    scan -- by rewriting the text, so it stays "every string literal" and
    cannot be fooled by a label that also appears somewhere ordinary.

    Falsified both ways: moving one popup label back fails the context
    audit and not the mnemonic one; moving one *action* field fails the
    mnemonic audit and not the context one.

229. **Every font offered in every slot, and "Astro" selecting
    Astronomicon.** Found looking for the *other* hand-copied tables after
    item 228 -- the six combo box lists `qtdialog.cpp` duplicates from
    `wdialog.cpp` because that file is Win32 only. All six contents match
    exactly (city colour, wheel corner, deca fill, aspect sort, the two
    progression lists); what did not match was **how the font lists are
    built and read back**.

    `rgszFontAllow[6][cFont+1]` says which of the 14 fonts can draw each
    kind of glyph, and Windows uses it twice: to filter what each combo
    offers (wdialog.cpp:2956) and to filter again when reading the box
    back (3051). The chart text slot allows **5** of the 14. This offered
    all 14 in all six.

    Picking one of the other nine drew the chart with a font that has no
    glyphs for that slot -- and the choice then vanished on the next save
    and reload, because `-YXf` zeroes a font its slot does not allow
    (switch.cpp:1438). Silently reverting is the part that makes it a bug
    rather than a rough edge.

    **And the read-back had its own bug.** Windows scans the table in the
    order **2, 0, 1, 3, 4, ...** with a comment saying why: "Astro font in
    slot #2 gets checked first, since it's a substring". `FMatchSz()`
    matches a prefix of three characters or more, so the typed word
    "Astro" matches "Astrolog", "Astro" **and** "Astronomicon". This
    scanned 0 upward and kept the **last** match, so "Astro" selected
    Astronomicon. It also had no fallback, so a name matching nothing left
    the previous font instead of Windows' "default to Astrolog", which is
    what makes a typo visible.

    Ported whole, loop order and all. Falsified by putting the old two
    loops back: four assertions, reading 14 offered, "Astro" as 5, a
    forbidden font stored, and a typo silently ignored.

    The existing `font-pack` group had to change with it: it set all six
    combos to Wingdings, which three of the six slots refuse. It uses
    Consolas now, one of the three fonts allowed everywhere, and says why.

230. **Clicking "Region" set "Region+State", and "Rays 1" set "Rays
    12345".** Item 229 found one instance of a shape; this is the sweep
    for the rest of it -- every `FMatchSz()` loop in `qtdialog.cpp`
    against the Windows loop it came from.

    Windows reads these three Graphics Settings combos with `FEqSzI()`,
    breaking on the **first exact** match and defaulting to 0
    (wdialog.cpp:3038, 3044, 3080). This port used `FMatchSz()`, which
    matches a **prefix of three characters or more**, and kept the
    **last** match.

    Two of the three lists contain entries that are prefixes of other
    entries: "Region" of "Region+State", and "Rays 1" of both "Rays 1,2"
    and "Rays 12345". So picking either of those rows **from the
    dropdown** stored a different row. That is what separates this from a
    typing nicety: no partial input is involved, the exact string the
    combo itself supplies selects the wrong setting.

    The third list, the deca fill, has no prefix pairs and was unaffected
    -- it is in the group anyway, as the control that says the change did
    not break the ordinary case.

    **Two of the loops in that dialog are NOT changed and that was
    checked, not assumed.** The aspect sort uses `FMatchSz`, last match,
    and starts at index 1 -- and so does Windows, exactly, so index 0 is
    unreachable in both and that is upstream's business. The decan list
    already broke on the first match with Windows' fallback.

    Falsified by restoring the two loops: two assertions, reading 5 for
    "Rays 1" and 2 for "Region".

    **Also swept and clean in the same pass:** the other five combo lists
    `qtdialog.cpp` copies from `wdialog.cpp` are identical string for
    string, every radio group's `(first, count)` range and its value
    mapping match Windows -- including the six glyph runs, `nHouse3D`'s
    one-based offset and the PostScript orientation's three-way -- and the
    Chart Settings dialog's two sort radios go through the same ranges by
    a different spelling.

231. **Forty numeric fields that could not take hex, binary, or an
    AstroExpression.** The other direction of items 229-230: not what the
    dialogs write, but how they READ.

    Windows reads every numeric field through `GetEditN()`/`GetEditR()`
    (wdialog.cpp:194 and 205), which are `NFromSz()` and `RFromSz()` --
    Astrolog's own parsers, and they take more than a plain decimal. A
    leading `#` makes an integer hexadecimal and `##` makes it binary, and
    **either kind may be an AstroExpression** when it starts with `~`,
    evaluated on the spot. This port used `QString::toInt()` and
    `toDouble()`, which accept none of that and answer **0**.

    So `#18`, `##11000` and `~Add 20 4` all worked on Windows and silently
    became zero here, in about forty fields -- which is every number this
    port's dialogs read. Two helpers, `NFieldQt()` and `RFieldQt()`, and
    38 call sites.

    Asserted through Graphics Settings because it has both an integer
    field and a real one, and because zero in either is refused by the
    validation item 225 added -- so "became zero" fails visibly rather
    than quietly. Falsified by putting `toInt()`/`toDouble()` back inside
    the two helpers: four assertions, every alternative spelling reading
    0.

    **The assertion's own first draft was wrong about the syntax**, and
    the way it failed is worth keeping: `~ 20 4 +` returned **4**, not 24
    and not 0, because AstroExpressions are prefix and not postfix -- the
    parser read the last token it understood. A test asserting `== 24`
    caught it; one asserting "not zero" would have passed on a wrong
    answer.

232. **Four orb-and-colour grids that stored whatever was typed, and a
    colour box that indexes `rgbbmp[]` unbounded.** The write side of the
    same read/write pass. Windows validates every row of these dialogs
    **before storing any of them** -- its `for (j = 0; j <= 1; j++)`
    two-pass loop, once to check and once to store -- so one bad value
    refuses the dialog instead of half-applying it. Aspect Settings,
    Object Settings, More Object Settings and Moon Object Settings all
    stored straight through here.

    Orbs and orb additions outside +/-360 make a nonsense chart; the
    **colour is memory safety**. `KvFromKi(ki)` is
    `ki >= 0 ? rgbbmp[ki] : -ki` and `rgbbmp[]` holds `cColor2` (26)
    entries, so a number typed into a colour box is an unbounded index
    into it on every redraw. Same shape as item 225's telescope planet.

    Windows uses a different validator per dialog and each is ported as
    it stands: `FValidColorA`, `FValidColor2A`, `FValidColorMA`, and for
    More Object Settings the conditional
    `i < starLo ? FValidColor2A : FValidColorSA`, since the stars row
    accepts `kStar` and the ranges before it do not.

    **Also checked in the same pass and clean:** all 23 of Windows'
    `SetEditR()` calls have a Qt counterpart at the *same precision*
    -- the orb grids at -2, the influences at 2, the zodiac offset and
    the wheel ratio at 6, and so on -- so no real field is written with
    `QString::number()`'s full precision.

    The assertion drives Aspect Settings and says why only that one: the
    four store loops are copies of each other and the colour reader is
    shared, so a grid apiece would be four tests of one function. Its own
    first draft was weak in the way this project keeps rediscovering --
    the "good value" half re-entered the *starting* value, so it would
    have passed on a dialog that applied nothing. Each row now names a
    different value that must land. Falsified by disabling the three
    checks: three assertions, reading 400.0, -400.0 and 999.

233. **"Reverse Background" and "Monochrome" did nothing on screen.**
    Found by the sweep CLAUDE.md prescribes for exactly this -- a `WIN`
    branch in shared core with no `QT` in it -- run mechanically over
    every shared file. 93 such blocks; most are GDI calls, and the short
    ones with no Win32 API in them are the ones worth reading.

    `InitColorsX()` (xscreen.cpp:124) is what turns `gs.fInverse` and
    `gs.fColor` into the colours the drawing code actually reads:
    `gi.kiOn`, `kiOff`, `kiLite`, `kiGray`, and the whole `*B` family --
    `kMainB`, `kRainbowB`, `kElemB`, `kAspB`, `kObjB`, `kRayB`.
    `FActionX()` calls it before every render to a **file**
    (xscreen.cpp:1672). `RedrawQt()` never did, and filled its buffer with
    a hardcoded `Qt::black`. So both View menu items worked when exporting
    a chart and were **inert on screen**, which is where a user looks.

    Measured before anything was changed: with reverse on, the commonest
    pixel of a wheel stayed black and `kiOn`/`kiOff` stayed 15/0; with
    monochrome on, the render still had **14** distinct colours. After:
    white background, and 3.

    `backend_parity_audit.py` could not see it, and the reason is
    structural -- it asks whether the Qt GUI *acts on* each `us.`/`gs.`
    field, and both menu handlers do assign their flag. What was missing
    was the derivation downstream of the assignment. The assertion is on
    the RENDER for the same reason.

    **The fix broke 23 assertions in `menu-actions`, and that was the
    check being blind rather than the chart.** It counted samples
    differing from `pixel(0, 0)` -- and that corner holds the border, which
    in monochrome is the same colour as everything else, so a telescope
    chart whose disc fills the frame read as blank. It compares against
    `KvFromKi(gi.kiOff)` now, the colour `RedrawQt()` actually filled with,
    which is what "did anything get drawn" has to mean. Nothing had ever
    exercised it with monochrome working.

    **And the new assertion's own first form was wrong in the full suite
    for the same family of reason.** It counted distinct colours and
    wanted four or fewer; a monochrome wheel with **antialiasing** on --
    which an earlier group leaves on -- has 57 shades between its
    background and its ink. All of them grey, which is the actual subject:
    it counts grey PIXELS now (`R == G == B`) and requires 99% of a
    monochrome render and under 90% of a colour one. That passes alone and
    in the full suite for the same reason rather than by a wider bound.

234. **The third kind of message had no Qt branch at all.**
    `PrintWarning()` and `PrintError()` have routed to `PrintWarningQt()`
    since the port began; **`PrintNotice()` did not**, so it fell through
    to the plain non-Windows path and wrote to **stderr** -- which a
    window has nobody reading. Windows shows an information box
    (general.cpp:1470).

    Two things reach it: the `-YYT` switch, and an AstroExpression asking
    to show a value (express.cpp:2753). And `PrintSzFormat()`'s choice
    between the popup and plain text was itself `#ifdef WIN`, correctly so
    while there was no Qt notice to show -- both are widened together.

    `PrintNoticeQt()` is `PrintWarningQt()`'s shape on purpose: the same
    `qi.fNoPopup` suppression, the same no-`QApplication`-yet fallback to
    stderr, the same title format. Windows' own icon and wording carry
    over as `QMessageBox::information` and "Astrolog Notice".

    **Two false starts, and both are the same lesson from opposite
    sides.** The assertion first captured the text *after* running the
    switch -- but the printing happens *during* it, so a later capture saw
    nothing either way and the check passed with the fix removed. And once
    it redirected `is.S` around the switch itself, the `-YYt` half wrote
    **0 bytes**: that switch is a no-op in graphics mode
    (`if (!us.fGraphics)`, switch.cpp:729) and the suite leaves graphics
    on. `-YYT` has no such guard, which is exactly the asymmetry the group
    is about. Falsified by narrowing the guard back: the popup switch's
    16 bytes land in the text stream.

235. **The transit graph showed its first screenful and no more.** Still
    the same sweep. Shared core reads a scrollbar position in exactly one
    place that is not panning: xcharts2.cpp:1404, where the transit graph
    picks **which** aspect rows to draw when there are more than fit --
    `cRow = (cRow - rows that fit) * wi.yScroll / nScrollDiv` on Windows,
    and `cRow = 0` on everything else.

    Rows past the bottom of the window are **not drawn at all**, so the
    scroll area could never reach them: there is nothing there for it to
    scroll to. The four Scroll menu items moved the viewport, which for a
    chart the size of its own window does nothing.

    `qi.nScrollChart` is this build's `wi.yScroll`, 0 to `nScrollDiv`,
    moved by those same four items and read back through
    `NScrollChartQt()`. `nScrollDiv` and `nScrollPage` move out of
    `#ifdef WIN` in astrolog.h, since both GUI builds now need the
    constant and neither is a Win32 type. `ScrollChartQt()` redraws now
    too -- it never had to before, because moving a scroll bar repaints
    itself.

    Asserted on the render: a 700 by 220 window, scroll to the beginning,
    scroll to the end, and the two images have to differ. Falsified by
    putting `cRow = 0` back.

    **Three neighbours in the same sweep were checked and left alone**, and
    the reasons are worth keeping so the next pass does not re-open them.
    `ChDeg()`'s and `ChartTransitGraph()`'s `gs.nFontTxt` branches assume
    Windows draws text charts in an Astrolog font; this port draws them in
    the `-WF` console font and the `line-drawing` group asserts that
    deliberate divergence. `FActionX()`'s two `gs.fAutoScale` blocks fit
    the chart to `wi.xClient`, and this port's screen path does not go
    through `FActionX()` at all. And `AnsiColor()`'s `SetTextColor` block
    only looked unmatched because the detector reads one `#if` at a time:
    the Qt branch sits immediately above it and is identical.

236. **Two more help lines documented to Windows only.** `DisplayKeysX()`
    described the right button's drag and context menu, the left button's
    scribble, and `Press 'B'` to resize the chart to the window -- all
    behind `#ifdef WIN`/`WINANY`. This port does all three: the mouse
    handling is a line-for-line port of `wdriver.cpp:836-1030`, and
    Shift+B is in the hotkey table. Same class as item 226, found by the
    same sweep -- taught, for this pass, that a `WIN` block is matched
    when a `QT` branch sits within eight lines either side of it, which is
    how the `AnsiColor()` pair above is written. That took the list from
    93 blocks to 70 and made the remainder worth reading.

    `Press 'B'` is Shift+B, and that is not a guess: an accelerator is
    case sensitive in this program, `astrolog.rc:3220` binds `"B"` with
    `SHIFT` to `cmdSizeChartToWindow`, and `rghotkeyQt` spells it
    `Shift+B`. X11 keeps its own `'B'` line -- there it saves the window
    to the root background, a different command with its own line already.

    Verified with `strings` on all three builds: the Qt binary gained both
    lines, the Windows one still has them, the console build has neither.
    The assertion checks that the commands those lines describe exist
    here, since the help itself is a run of `PrintS()` calls with no state
    to read back -- and it reads the **hotkey** table rather than the
    accelerator TEXT table, which carries the resource's own `"B"`
    verbatim and would have failed for the wrong reason. It did, on the
    first draft.

    **One candidate from the same list was dropped rather than fixed.**
    `FPrintTables()` returns early in graphics mode on Windows, and the
    reasoning that this port would therefore print a table and skip
    drawing the chart did not survive contact: `./astrolog-qt -H` opens
    its window and draws normally. No measured defect, so no change; the
    hypothesis is recorded so the next sweep does not spend the same hour
    on it.

    **A postscript on item 235's own cost.** Its group put a transit graph
    on screen three times, and after `menu-actions` -- which lifts every
    restriction and leaves a dozen calculation flags set -- each render
    took **five seconds** rather than a tenth of one. 42 s for one group.

    Pinning did not fix it, and the bisection is worth recording because
    it is all negative: restricting `ignore[]`, then `ignore2[]` as well,
    then the fixed stars, the house system, `nEphemYears` and the
    in-day/in-year range flags, took 42 s to 41. Whatever dominates is
    none of those.

    Moving the group **before** `menu-actions` in the table did fix it, to
    0.5 s. That is the better answer anyway: a group about which rows a
    chart draws should not have its inputs chosen by the group before it.
    The object-set pin stays, for that reason rather than for speed.

237. **The text pager froze the window.** The same sweep run the other
    way round -- `#ifndef WIN` rather than `#ifdef WIN`, which is where a
    behaviour Windows deliberately *removes* for its GUI would be
    inherited here.

    `-YQ <rows>` stops a text chart after that many rows and asks the
    reader to press return. In the Qt GUI `is.S == stdout` means the chart
    is being drawn into the **canvas**, so the prompt went somewhere
    nobody could answer and `InputString()` blocked the whole event loop.

    Measured, with a stdin that stays open: `RedrawQt()` on a text chart
    with `-YQ 3` **never returned** -- killed at 25 seconds, having drawn
    nothing. With stdin at `/dev/null`, which is what a desktop launcher
    gives, it instead ate one silent read per chart and then carried on.
    And `-YQ` is a setting `FOutputSettings()` writes, so anyone who had
    ever set it owned a GUI that hung on text charts.

    Windows takes the whole block out with `#ifndef WIN`. This build
    cannot: with graphics off (`_X`) it is a console program, and there
    the pager is right -- `run-qt-tests.sh` has two probes that exercise
    it. `gi.qwind` is the difference, NULL until `BeginQt()` has made a
    window, so that is the guard.

    **A regression here is a hang, not a failure**, which is why the
    assertion is on the row count reaching the far side of the limit: the
    pager resets `is.cchRow` at every prompt, so a build that paged and
    somehow returned would come back short too. Falsified with stdin at
    `/dev/null` so it could not hang: the guard removed, the run does not
    fail, it **exits 2** in the middle of that group, because the prompt
    reads EOF and `Terminate(tcForce)` ends the process.

    Three earlier measurements pointed away from this and are worth
    recording as such: `./astrolog-qt -YQ 5 -v` from a shell stays up,
    `wchan` reads `do_poll` rather than a read on stdin, and the same run
    with `_X` exits 2 -- which is console mode behaving correctly, not the
    GUI. Only driving `RedrawQt()` directly, with a fifo held open, showed
    it.

238. **"Store Chart Info" stored nothing, and a text midpoint chart walked
    toward its twin.** Both from one line, and from the same `#ifndef WIN`
    sweep that produced item 237.

    `ciSave` has two jobs in a GUI. It is the slot the Chart menu's
    **Store Chart Info** fills and **Recall Chart Info** reads. And it is
    where `SetRel()`/`SetRelQt()` park the chart a Time Space Midpoint
    mode has to return to -- `charts2.cpp:252` reads it on every recast so
    the midpoint is taken from the chart as *loaded* rather than from the
    previous midpoint, which is what stops the chart drifting toward the
    twin a little further on each redraw.

    `Action()` ended with `ciSave = ciMain`, guarded only by `#ifndef WIN`.
    In the console builds that is deliberate and load bearing: they cast
    once and exit, and it is what makes `charts3.cpp`'s event lists
    inherit the chart just cast. A GUI runs `Action()` again for **every
    redraw of a text chart** (`RedrawQt()`, `qtdriver.cpp`) and for every
    text capture behind Save Text, Copy Text and printing
    (`CaptureTextToFileQt()`). So both jobs failed, and only down the text
    path -- a graphics redraw goes to `DrawChartX()` and never calls
    `Action()`, which is why this survived every graphics net in the tree.

    Measured with the scratch probe, chart stored at 1990 and the screen
    moved to 2000:

    ```
    after store:            ciSave.yea=1990
    after text redraw:      ciSave.yea=2000
    after Save Text:        ciSave.yea=2000
    after graphics redraw:  ciSave.yea=1990
    ```

    And a midpoint chart between 1990 and 2010, redrawn as text four
    times:

    ```
    midpoint text:      2000-01-01 2004-12-31 2007-07-02 2008-10-01
    midpoint graphics:  2000-01-01 2000-01-01 2000-01-01 2000-01-01
    ```

    That is the exact bug `charts2.cpp:250`'s comment describes as fixed,
    still live down the path nobody had looked at. Leaving midpoint mode
    then handed back 2007 instead of 1990.

    The guard is now `#if !defined(WIN) && !defined(QT)`.

    **A second write had to go with it.** `ShowChartInfoForQt()` ended
    `*pci = ci; ciSave = ci;`. Windows' `DlgInfo` OK handler
    (`wdialog.cpp:1238`) writes `rgpci[]` and nothing else. The extra line
    arrived with the dialog's Recall button (commit `aaff872`) and made
    Recall hand back *the last info OK'd* rather than the last info
    **stored** -- and, with the fix above in place, it would still have
    lost the chart a midpoint mode was meant to return to, every time the
    dialog was closed with OK.

    New group `chart-store`, eight assertions, both halves falsified
    separately: putting `#ifndef WIN` back fails five of them, putting
    `ciSave = ci` back fails exactly the one about the dialog. It sits
    before `menu-actions` in the table for the reason item 236 records.

239. **`-YB` beeped into a terminal nobody was reading.** From the same
    sweep. `NSwYB()` in `switch.cpp` called `MessageBeep()` on Windows and
    `putchar(chBell)` everywhere else. The switch exists to be put in a
    **macro**, so a chart can ring the bell; in the Qt GUI `putchar` goes
    to the process's stdout, which is the terminal it was launched from
    if there was one and nowhere at all from a desktop launcher.
    `BeepQt()` (`qtdriver.cpp`) asks Qt for the same system sound, and
    falls back to `putchar` when there is no `QApplication` yet -- the
    shape `PrintNoticeQt()` already settled.

    **Not asserted, deliberately.** Testing it means capturing file
    descriptor 1, which needs `dup`/`dup2` and so an unguarded
    `<unistd.h>` in `qttest.cpp` -- exactly what `qt_srcs_audit.py`
    exists to stop. A test that could not fail would be worth less than
    saying so here.

240. **The credits box lost a line under Reverse Background.** The sweep
    run the *other* way -- `#ifdef WIN` in shared core with no `QT` in the
    block, the direction that finds a correction Windows makes for its GUI
    and this build never got. 54 hits, nearly all Win32 GDI internals; two
    were behavioural.

    `DisplayCredits()` draws its version line -- `** Astrolog version
    8.00 **` -- in `kWhiteA`, and everything else in the box in red, grey,
    cyan, green or yellow. Windows picks `kBlackA` instead when
    `gs.fInverse` is on, because both GUIs paint the text canvas in
    `gi.kiOff`, which "Reverse Background" makes **white**. This build had
    upstream's non-Windows branch, so the line went white on white.

    Measured on the rendered chart, by ink per scanline: on black,
    rows 31-49 carry 9 to 183 pixels each; on white the same rows carry
    **6**, which is the box's two vertical edges and nothing else. 19
    pixel rows of a 1600x1360 image, gone.

    **The assertion took five attempts, and four of them passed with the
    bug present.** Worth recording in full, because every one of them
    looked reasonable:

    * *ink colour* -- "is there any pure black on the white render".
      Other lines in the box already put about a thousand pure-black
      pixels there, and most of the missing line's own ink is antialiased
      rather than pure: 162 pure-black pixels against 1,456 of ink.
    * *ink presence per row* -- "every row with ink on black has ink on
      white". The box's two vertical edges put six pixels on every row
      inside it, so no row ever reaches zero.
    * *text bands* -- count maximal runs of rows above the bare-edge
      floor, and require the same count on both. The floor was measured
      as the smallest non-zero row in the image, which a stray antialiased
      pixel somewhere else pushes to 1.
    * *total ink across the image* -- the two backgrounds antialiase
      differently, and at the size the full suite renders this at, that
      drift (261 pixels) is the same size as the missing line (about 470).
    * **the biggest single-row difference in ink** works, and pinning
      `us.fAnsiColor` is what makes it work at all. `AnsiColor()` maps
      every colour to `kLtGrayA` when Ansi colour is off -- "Colored Text"
      in the View menu, which is off in a run with no settings file -- so
      the version line came out grey, visible on either background, and
      the group produced **identical numbers with the bug present and
      absent**, to the pixel. That is the fourth measurement in this
      document that could not see the thing it was measuring. With the pin
      in, and the render size pinned too (at 760x600 the box does not
      fit): 9 and 13 with the fix, 162 and 120 without, across the two
      configurations the suite runs in. The bound is 50.

241. **Four transit chart modes drew no chart at all.** The second
    behavioural hit from the same sweep.

    `DrawChartX()` has `case gTraTraTim: case gTraTraInf:` and
    `case gTraNatTim: case gTraNatInf:` falling into the two transit graph
    cases -- behind `#ifdef WIN`. Those four modes are the transit
    *lists*, and both builds' Transits dialog turns graphics off when it
    selects one. Nothing turns it back off again: pick a list, then View /
    Graphics Chart, and `gi.nMode` is still the list mode. Windows draws
    the graph. Here the switch matched nothing and drew **no chart body at
    all** -- the frame, the sidebar and the footer, and inside them
    nothing.

    Measured: with the four modes rendered as graphics, `gTraTraTim` and
    `gTraTraInf` came out **byte-identical to each other** and differed
    from a plain wheel by only 84,452 pixels, all of it the sidebar. After
    the fix, 663,595. And `gTraTraTim` still differs from `gTraTraGra`,
    which is not a bug and is worth writing down: `FProper()`
    (`xcharts2.cpp:95`) applies `FProperGraph()` only when `gi.nMode` is
    one of the two *graph* modes, so a list mode drawn as graphics shows
    more bodies. Windows does exactly the same. Confirmed by rendering
    with the list mode's flags and the graph mode's `gi.nMode`: **0
    differing pixels**.

    The baseline the assertion uses is `gCredit` -- a mode `DrawChartX()`
    genuinely has no case for, drawn through the same clear, frame and
    footer code. Two such modes render **identically**, so the floor a
    missing case leaves is not "small", it is zero: the group asserts that
    too, which is what makes its 1,000 pixel bound mean anything.
    Falsified with `#ifdef WIN` put back: all four report 0 changed
    pixels.


242. **The file pickers, read against `DlgOpenChart` and `DlgSaveChart`.**
    A different axis from the `#ifdef` sweeps: the eleven
    `QFileDialog::get*FileName()` calls in `qtdialog.cpp` against the
    `ofn.lpstrTitle` / `lpstrFilter` / `lpstrDefExt` each one is a port
    of. Nothing checks these -- the suite proves the 25 *modal* dialogs
    open with the right titles, and a native file picker is neither.

    The Open Chart filter was already Windows' seven rows verbatim. Three
    things were not:

    * **"Export Chart Text" ignored HTML.** Windows switches the title to
      "Export Chart HTML Text" and the filter to `HTML Files (*.htm)` on
      `us.fTextHTML` (`wdialog.cpp`, `cmdSaveText`); only the extension
      did so here. So turning on "Export as HTML" in File Settings opened
      a picker titled for plain text and filtered to `*.txt`, which hides
      the `.htm` files already in the folder from the command about to
      write one. Now three accessors, `SzExportTextTitleQt()` /
      `SzExportTextFilterQt()` / `SzExportTextExtQt()`, so the suite can
      ask; falsified by pinning the filter to the text one, which fails
      the HTML half and leaves the plain half passing.
    * **"Save Chart iCalendar Format"** -- Windows titles it "Save Chart
      Calendar Format".
    * **"Astrolog Chart Files (*.as)"** in the four `.as` savers, where
      Windows says "Astrolog Files (*.as)" -- as this port's own Open
      Chart dialog already did, two hundred lines away.


243. **Display Settings destroyed a font setting it could not display.**
    Found by asking a question no audit here asks: **which combo boxes
    are not editable?** All 202 `COMBOBOX` entries in `astrolog.rc` are
    `CBS_DROPDOWN` -- there is not one `CBS_DROPDOWNLIST` in the file --
    so every ported combo takes typed text. A probe that opened all 25
    dialogs and listed the non-editable ones found exactly four, all in
    Display Settings, all unnamed: the two font family pickers and the
    two font size pickers, which are this fork's own additions and so
    have no resource entry and no oracle.

    That is not a cosmetic difference. `-WF` and `-WG` take **any family
    name** and **any size from 6 to 48** (or 0 for "no preference"). The
    dialog offers the machine's **fixed pitch** families and about twenty
    round sizes. Anything outside either had nowhere to be shown, so
    `findText()` / `findData()` returned -1, `Max(-1, 0)` selected the
    first entry, and OK wrote *that* back.

    Measured, opening the dialog and pressing OK with nothing touched:

    ```
    before    console "Liberation Mono" 21   menu "Liberation Sans" 15
    after OK  console "Liberation Mono" 0    menu "Liberation Sans" 0
    ```

    and a proportional console face came back as whichever fixed-pitch
    family sorted first. Both are reachable by hand-editing `astrolog.as`,
    which is the documented way these are set.

    All four are editable now, the current value is shown whether or not
    the list carries it, and the size is read back from the **text**
    rather than from `currentData()` -- an editable combo whose text was
    typed has no current index, so its data is empty and `toInt()` reads
    0, which is the same bug wearing a different hat. `FValidFontSizeQt()`
    is what `-WF` already validates against, so the dialog and the switch
    now accept the same thing, and an out-of-range typed size is refused
    through this dialog's own `ErrorEnsureQt()` rather than clamped.

    Four cases in the `interface-settings` group, falsified in two halves:
    putting the index-based size selection back fails two of them, putting
    the index-based family selection back fails the fourth.

    Also fixed while there: a comment claiming these live in `QSettings`
    rather than `astrolog.as`, two days out of date since the maintainer
    had them merged back.

    Run against **Qt6** as well as Qt5, which this one warranted: it is the
    only change in a while that turns on Qt widget behaviour rather than
    on Astrolog's own state, and `setEditable()` changes which of
    `currentText()` and `currentData()` means anything. 5,083 assertions,
    no failures, on both.


244. **A window dragged small wrote a settings file that stopped loading
    halfway.** Windows clamps its chart window to 180..4096 in both axes
    with `WM_GETMINMAXINFO` (`ptMinTrackSize` / `ptMaxTrackSize`,
    `wdriver.cpp`). This port set no limit at all -- the Qt window's own
    floor was 69x100 -- and with "Window Resizes Chart" on, which is the
    default, the canvas size **is** `gs.xWin`/`gs.yWin`.

    "Save Program Settings" writes those as `:Xw <x> <y>`, and `NSwXw()`
    refuses anything outside 180..4096. A refused line in a settings file
    does not merely lose that line: `FProcessSwitchFile()` does
    `goto LDone` on the first failure, so **everything after it is never
    read** -- and `:Xw` sits about three quarters of the way through, so
    what goes is every graphics default, every object and aspect setting,
    every colour and every macro.

    Measured: a window at 220x200 left `gs.yWin` at 169, and the file that
    produced stopped at that line. The other end matters too and is easier
    to reach by accident -- maximising on a display wider than 4096 wrote
    a `:Xw` just as unreadable.

    The clamp is on the **canvas**, not the window: a window dragged
    smaller now scrolls over a 180 pixel chart rather than refusing to
    move, which the scroll area is already there for. Measured after:
    220x200 gives 206x180, 100x100 gives 180x180, 5200x4600 gives
    4096x4096, and 900x700 passes through untouched.

    **Two false starts, both worth recording**, because each looked
    exactly like a bigger bug:

    * A hand-written three line file "proved" that one bad `:Xw` discards
      the settings **before** it as well as after. It does not.
      `FProcessSwitchFile()` refuses any file whose first character is not
      `@`, and the hand-written file had no header, so nothing in it was
      ever read. The real answer -- lines before the failure are applied,
      lines after it are not -- only appears with a file
      `FOutputSettings()` actually wrote.
    * The round-trip assertion then failed with the fix in place, which
      read as the fix not working. The test was writing `gs.nScale = 250`,
      and `FValidScale()` wants a multiple of 100. The assertion was
      failing on its own bad input at a line 30 past the one under test.

    New group `window-size`: three sizes that must leave a chart size the
    switches accept, plus the round trip end to end -- shrink, save,
    poison `gs.nScaleText`, replay, and require the value back, because
    `:XS` is the line written immediately after `:Xw` and so the first
    thing an abort there costs. Falsified by removing the two lines: five
    of the eight assertions fail.

    **Windows very likely has a narrower version of this, and the oracle
    is left alone.** Its clamp is on the WINDOW, but `WM_SIZE` assigns
    `gs.xWin = wi.xClient` -- the CLIENT area, which is the window less
    caption, menu bar and borders, call it 50 pixels. So at its own
    minimum window size Windows should be writing a `:Xw` of about
    172x130, which `NSwXw()` refuses just the same. That is reasoning from
    the code, not a measurement: driving the real `astrolog.exe` to its
    minimum size under Wine and reading back what it saves is a scenario
    nobody has written, and the fix would be a line in `wdriver.cpp` that
    nothing here can run. Recorded rather than guessed at.


245. **Three combo boxes read past the start of their name tables.** Found
    by running `tools/ubsan-sweep.sh qt` -- the surface CLAUDE.md says is
    worth a second sanitizer, and which nothing had run in a while. Three
    reports, all in `ShowGraphicsSettingsDialogQt()`:

    ```
    qtdialog.cpp:1705: index -1 out of bounds for type 'char *[7]'
    qtdialog.cpp:1711: index -1 out of bounds for type 'char *[8]'
    qtdialog.cpp:1717: index -1 out of bounds for type 'char *[6]'
    ```

    Wheel corner style, deca fill and city colour each display their
    setting by using it as an **index into a name table**, and none of the
    three checked the index.

    **No user can reach it**, and that is worth stating plainly rather than
    dressing the finding up: `-YXv` validates against `FValidDecaType`,
    `-Xv` against `FValidDecaFill`, `-XL[1-5]` can only produce 1 to 5,
    and the dialog's own store side bounds all three (`i < 7 ? i : 0` and
    friends). What reaches it is the suite: `combo-pick` poisons each
    setting to -1 before opening the dialog, which is this project's own
    discipline for not letting a test pass on the value it started with.
    So the reports were the harness finding a real defect through a door
    only the harness opens.

    Real all the same, and measured rather than argued: with the settings
    at -1 the fill combo displayed **"Tertiary1"**, which is
    `rgszProgQt[3]` -- a string from the *Progressions* dialog's rate list,
    read from before the start of the array -- and the other two displayed
    nothing, having read a NULL pointer that `QString` happened to
    tolerate. Pressing OK on that then falls through the store loop and
    silently rewrites the setting to 0.

    Bounded with the switches' own predicates, so the dialog and the
    switch agree about what is in range -- the same principle as
    `FValidFontSizeQt()` in item 243. Three assertions in `combo-pick`
    require the first entry ("None") when the setting is out of range;
    removing the guards fails all three, with exactly the strings above.

    **Windows has the identical unguarded read** (`wdialog.cpp:2949`,
    `2953`, `2974`). This is upstream's shape, corrected on the side that
    can be tested here.


246. **Text charts bigger than the window were cut off with nothing able
    to reach the rest.** The worst defect found in a while, and reachable
    at the compiled default window size with no settings changed at all.

    A text chart is as big as it prints. `is.cchColMax` and `is.cchRow`
    come from the chart and from `us.fClip80`/`us.nScreenWidth` -- not from
    the window. This port drew them into a buffer sized `gs.xWin` by
    `gs.yWin`, so anything past the edge was simply gone. Measured at
    600x600, which is what `xdata.cpp` starts with:

    ```
    wheel       23 rows x  78 cols      (75 columns fit)
    ephemeris   31 rows x  99 cols      (75 fit)
    grid        56 rows x  69 cols      (40 rows fit)
    ```

    So the aspect grid lost 16 of its 56 rows and the ephemeris listing a
    quarter of its width, with no scrollbar, no menu command and no window
    size able to bring them back on an ordinary screen.

    Windows loses nothing: `PrintSz()`'s `WIN` branch draws each character
    at `(is.cchCol - 1 - wi.xScroll * 10) * wi.xChar` by
    `(is.cchRow - wi.yScroll * 10) * wi.yChar`, so the fixed window scrolls
    over a virtual area. **That mechanism was tried here first and put
    back**: porting the vertical half made Page Down move `nScrollPage`
    units of ten rows -- sixty rows -- which for a 56 row chart scrolls the
    whole thing off the top. That is faithful, and on Windows the usable
    control for a chart that size is the scrollbar rather than the menu.
    A Qt text canvas sized to the viewport has no scrollbar to offer.

    The fix is the one this document already describes as the port's
    design (see "The canvas lives in a `QScrollArea`"): make the canvas the
    size of the chart and let the scroll area do the rest. Three parts:

    * The text branch of `RedrawQt()` measures what the chart printed, and
      when it did not fit, reallocates the buffer to `Max(text, window)`
      -- bounded by `BITMAPX`/`BITMAPY`, since the canvas carries that
      maximum and a buffer past it would put the excess back out of reach.
      The second pass is `PrintChart()`, not `Action()`: the chart is
      already cast, and repeating `Action()` would cast it again and fire
      the `-~Q1`/`-~Q2` display hooks twice. `is.fMult` is borrowed around
      it, because `PrintChart()` reads it to decide on a separator.
    * The canvas is then sized to the buffer, with
      `setWidgetResizable(fFalse)`; the graphics path calls
      `ApplySizeModeQt()`, which puts the scroll area back to what "Window
      Resizes Chart" says.
    * `paintEvent()` no longer chases the canvas size in text mode. It
      would otherwise write the *text's* width into `gs.xWin`, and "Save
      Program Settings" would record that as the chart size. Nothing is
      lost by not chasing, for the reason at the top: a text chart's layout
      does not depend on `gs.xWin`.

    New group `text-extent`, and the invariant is **ink, not rows**: the
    same characters are drawn either way, so a 600x600 window and a
    1400x1400 one must produce exactly the same number of non-background
    pixels. Measured at a difference of **0** over three charts. Falsified
    by disabling the reallocation: the grid loses 11,858 pixels of ink, the
    ephemeris 27,426, the wheel 2,193.

    **Two things this broke on the way, both caught by running the suite in
    BOTH configurations**, which is the only reason they were seen:

    * The second pass was `PrintChart()` alone at first. Eleven chart types
      -- the credits, the sign and object lists, the keystroke list, every
      Help menu listing -- are printed by `FPrintTables()`, not by
      `PrintChart()`, so those redrew the ordinary chart in their place.
      Only `credit-colors` under `-i nrvate.as` caught it, because only
      there is the box big enough to need a second pass at all.
    * `credit-colors` itself then failed for a different reason, and its
      metric had to be replaced. Both of its earlier forms -- total ink,
      and the biggest per-row difference in ink -- worked only while the
      box was being **clipped**. With the whole box visible, the two
      "Special thanks" lines at the bottom came into view; they are drawn
      in `kBlueA`, and blue antialiases against black and against white
      differently enough to move one row by **309 pixels**, twice what the
      version line itself is worth. It counts the ink COLOUR in the top
      eighth of the box now -- the region that holds the border and the
      version line and nothing else -- which is a zero tolerance test: the
      same glyphs either way, so 295 white pixels on black and 295 black
      on white, and 22 against 22 in the other configuration. With the bug
      the white render has **0**.

      That is the third metric this one assertion has been through, and the
      lesson is the one item 240 already recorded, arriving from a new
      direction: a whole-image statistic is hostage to everything else in
      the image.

    And the payoff, which the group also asserts: with the canvas the size
    of the chart, the scroll area finally has something to scroll. On a 56
    row aspect grid in a 700x700 window the vertical scrollbar reads
    **0..180** where it had no range at all, and "Scroll to End" reaches
    180 -- so the four Scroll commands, the scrollbar and the mouse wheel
    all work on text charts now. Falsified with the rest: the bar reads
    0..0.


247. **"Timed Exposure" did nothing on screen.** `gs.fJetTrail` -- the
    `-Xj` switch, Graphics / Chart Effects -- draws each chart over the
    last so an animation leaves trails. Windows implements it inside
    `DrawClearScreen()` (`xgeneral.cpp:639`), which simply **returns
    without erasing**. `RedrawQt()` allocated a fresh `QImage` and filled
    it on every redraw, so that early return had nothing left to protect
    and the menu item was inert.

    Measured before touching anything: two renders of a globe at
    rotations 0 and 90 left **151,650 pixels of ink with the option on and
    151,650 with it off**, to the pixel.

    The buffer is kept and left unfilled now when the option is on, the
    chart is a graphics one, and the buffer is still the right size. Text
    charts always reallocate -- their buffer is the size of the text (item
    246) -- and a resized window has nothing to carry over. "Clear Screen"
    still clears, as it does on Windows, which forces the flag off around
    its own erase (`wdriver.cpp:1393`).

    **Invisible to every other net here, on purpose.**
    `tools/graphics-matrix.sh` renders `-Xj` and
    `tools/inert_option_audit.py` carries it on the allowlist with the
    reason "draws trails BETWEEN chart updates -- animation only, not one
    render". Two renders are the smallest thing that can see it, and no
    harness did two until now.

    New group `jet-trail`, and the bound is **strictly more ink**, not a
    threshold: the second render adds whatever the first drew and the
    second does not cover, so the counts cannot be equal unless the buffer
    was cleared. 158,527 against 151,633, and exactly equal with the fix
    disabled.

    Found while reading `wdriver.cpp`'s View menu handlers for something
    else -- `cmdWinClear` saves and restores `gs.fJetTrail` around its
    erase, which is only worth doing if the flag otherwise stops one.

    **It took five assertions in two other groups down first**, which is
    the interesting part. `menu-actions` fires every menu item, "Timed
    Exposure" among them, and leaves whatever it toggled for the groups
    after it -- deliberately, because those pin what they need. That was
    safe while this flag did nothing. Now it changes how every redraw in
    the process works, so `screen-colors` read a plain wheel's background
    as **white**: the white background of the previous group's render was
    still in the buffer. `menu-actions` restores this one flag now, and
    the comment there says why this one and not the others: every other
    flag it leaves behind changes what a later chart CONTAINS, and this
    one changes what drawing MEANS.


248. **A standing net for the surface item 247 came out of.** Three
    findings of the same shape have now been made by hand -- "Reverse
    Background" and "Monochrome" doing nothing on screen while working
    perfectly in an exported file, and "Timed Exposure" the same. Each
    was found by someone happening to look.

    `tools/inert_option_audit.py` asks exactly the right question --
    "does this option move at least one render, or say why it cannot" --
    and has caught a real one (`-XE 1 20` rendering byte-identically to no
    `-XE` at all). It **cannot see this surface**: it runs `./astrolog`,
    whose renders all go through a file writer, and the Qt screen path is
    `RedrawQt()` -> `DrawChartX()` with no writer in it.

    New group `screen-options` closes that. Every graphics toggle the
    menus offer -- fourteen of them -- must move at least one screen
    render, or carry a reason here why it cannot. First mode that moves
    wins, out of a wheel, a globe, a world map, a sphere and an orbit
    chart, so most flags cost one comparison rather than five: 15
    assertions in 0.7 s.

    One allowlist entry, `gs.fJetTrail`, and its reason is structural
    rather than an excuse: it draws one chart over the LAST one, so two
    renders of the *same* chart are identical either way. The `jet-trail`
    group is what sees that, by rendering two *different* charts.

    Falsified by making one option inert the way the three real ones were
    -- pinning `QPainter::Antialiasing` off instead of following
    `gs.fAntialias` -- which fails the group at "0 pixels".

    **Widened to the six FONT slots**, which are values rather than
    toggles and a fork-specific surface of their own -- `rgszFontAllow[]`,
    `FValidFont()`, the dialog's filtering -- and which reach the font
    five different ways (`DrawSz()`, `DrawSign()`, `DrawHouse()`,
    `DrawObject()`, `DrawAspect()`). Each must change the screen when set
    to a face the allow table permits. Falsified by pinning `fFontQt` off
    in `DrawSz()`, which fails "Text font" at 0 pixels and leaves the
    other four passing -- they draw glyph characters by their own routes,
    which is the point of testing them separately.

    `gGrid` earns its place in the mode list for the same reason: the
    aspect font is drawn nowhere else, and the first draft left it out and
    failed on exactly that.

    One more allowlist entry, `gs.nFontNak`. Nakshatras are drawn only in
    the 27 division decan ring (`us.nDecanType = dd27`), which no chart in
    the mode list shows; and `DrawNakshatra()` ends by borrowing
    `gs.nFontTxt` and calling `DrawSz()`, so the Text font entry is what
    proves that path wired. Verified by reading `xgeneral.cpp:2157`, not
    assumed.

    A note for whoever writes the next one of these: **`FValidFont(n, i)`
    is `(slot, font)`**, and the macro bounds only its SECOND argument.
    The probe that produced this group had them the other way round and
    was reading `rgszFontAllow[]` out of bounds; every shipped call site
    passes a literal 0 to 5 or the dialog's own bounded index, so nothing
    real was at risk, but the swap is silent.

    **Two things the sweep raised and neither is a port bug**, recorded so
    the next reader does not re-chase them:

    * `gs.fAllStar` ("Show Full Star List") moves only the **orbit** chart
      on screen, through a scale factor at `xdevice.cpp:2566`, and only
      while the fixed stars are restricted -- with `us.fStar` already on,
      that `||` is already true and the flag changes nothing. It is in the
      group because the orbit chart is in the mode list.
    * Its **text** half prints nothing at all. `ChartListing()` and
      `ChartOrbit()` both have a `if (gs.fAllStar)` block that calls
      `SwissComputeStarSort()`, and that yields no stars even with
      `/swe` and its `sefstars.txt` present. Measured in the CONSOLE
      build, which is the point: `./astrolog -v =XU _X` prints exactly one
      more line than `./astrolog -v`, and that line is the `PrintL()`
      before the list. Both builds behave identically, so whatever this
      is, it is not the port's.


249. **The three chart export formats, round tripped.** Astrological
    Exchange (`.aaf`), Quick*Chart (`.qck`) and iCalendar (`.ics`) are one
    File menu item each, and **nothing tested those writers at all** --
    `image_audit.py` validates the picture formats and there was no
    equivalent for these. New group `export-roundtrip`: write each, read
    it back with `FInputData()`, and require the chart to come back.

    No bug found, which is worth saying plainly. What the group is really
    worth is the two things it took to write it, both recorded because
    each looked like a bug for a while:

    * **The writers read `ciMain`, not `ciCore`.** `Mon`/`Day`/`Yea`/`Tim`
      are `ciMain` members (`extern.h:96`) and `FOutputAAFFile()` names
      `ciMain.nam` directly. The first two drafts set `ciCore` alone and
      compared against a file holding whatever `ciMain` still had -- the
      startup chart -- which reads exactly like the writers ignoring their
      input. In the GUI the two agree, because every recast assigns one to
      the other; in a probe they do not.
    * **`FInputData()` on these formats APPENDS to the chart list**, and
      sets `ciCore` from the last record read. So a loop over the three
      formats that does not reset `is.cci` writes each file with the
      previous format's read-back still in the list, and compares against
      the wrong record. The first draft's `.qck` file had two rows in it
      for that reason.

    The expectations say what each format can carry rather than working
    around what it cannot. `.aaf` and `.qck` return the date, time, zone,
    daylight flag, coordinates, name and location. `.ics` is one UTC
    timestamp and no place, so the time comes back shifted to UTC with the
    zone and daylight flag zero and the location defaulted -- asserted in
    that shape, so a writer that stopped converting to UTC would fail.
    And `.aaf` returns the location with a trailing `, *`, its own empty
    state field, which is why that comparison is `FMatchSz` and not
    `FEqSz`.

    Falsified by adding one to the day the Quick*Chart writer emits, which
    fails at "3/15/1959".


250. **"Charts #3 Through #6" printed `(null)(null)`.** A CI's `nam` and
    `loc` are NULL until something sets them -- `ciThre` through `ciSixt`
    start that way (`data.cpp:160`), and `ciDefa`'s stay NULL through a run
    that never found an `astrolog.as` to take `-zj` from. The slot dialog
    printed both with `%s`, which is undefined behaviour on a NULL and
    which glibc answers by printing the word. Measured: all six slot labels
    read `(null)(null)`.

    **The fourth site of this exact shape found here.** The other three
    are the chart list's name, location and AstroExpression filters, and
    the comment above them already says "the rest of the program tests
    these two with `FSzSet()`; only the three list filters did not". This
    one was the exception to that sentence.

    `SzSet()` on both, which is what `RcFillChartListQt()` twenty lines
    away already does. Windows has the identical unguarded form
    (`wdialog.cpp:1343`), so this is upstream's shape corrected on the side
    that can be tested here -- the same call the three filters got.

    New group `null-names`: null every ring slot's name and location, open
    the slot dialog and the chart list, and require no label or row to
    contain "null". Falsified by putting both back: six labels and one row
    reading `(null)(null)`.

    Reachability is thin and worth stating rather than overselling. The
    GUI cannot produce a NULL name -- the Chart Info dialog stores
    `SzClone(text)`, which is never NULL -- so what reaches it is a run
    with no settings file, which is the same source the chart list comment
    records as having "dumped core in both builds" for the filters. Fixed
    because it is undefined behaviour with a two-call fix and a visible
    symptom, not because a user is likely to be looking at it.


### A knowing divergence found in the same sweep, and left alone

`BeginFileX()` (`xdevice.cpp`) returns `fFalse` immediately on Windows
when `gi.szFileOut` is `NULL`; every other build prints a filename
recommendation and then **prompts on stdin** for one. So
`astrolog-qt -Xb` with no `-Xo` asks "Enter name of file to write bitmap
to" on the terminal, where Windows would ignore the request and open the
window. Measured: with stdin at `/dev/null` the Qt build exits 2 and
never opens a window at all.

It is left as it is. The prompt is a working console affordance on the
platform this is developed on, `FActionX()` is reached only at startup
and from `FExportChartQt()` (which always sets the name), so no running
event loop can block on it, and `-Xb` without `-Xo` produces no bitmap
either way. Worth knowing about if the Windows package ever grows a
shortcut that passes `-Xb`.


### A third one, measured and left alone

`KiCity()` (`xgeneral.cpp`) colours atlas cities by their **current** time
zone offset -- Graphics Settings' "Show Cities: Current Zone", which this
port offers -- and to do it, loops `DisplayTimezoneChanges()` over every
one of the time zone areas. Windows wraps that loop in
`wi.fNoPopup = fTrue`, because the function can `PrintWarning()` on a
malformed zone rule, and in a GUI that is a modal box **per zone, inside a
paint**. This build has `SetNoPopupQt()` and no such guard.

Measured before deciding: a world map rendered with `-XW -XA -XL4` over
the whole atlas, against the shipped `astrolog.tzc`, produces **zero**
"Zone rule warning" lines. The condition the guard protects against does
not arise with today's data, so adding the guard would mean shipping six
lines of code that no assertion in this tree can exercise. Recorded here
instead. If `astrolog.tzc` is ever replaced with a file that does trip it,
this is the note that explains the wall of dialogs.


251. **`-XU` drew no stars and `-XE` never finished, from a refactor that
    said "no control flow change".** Commit `8dc0a6c` turned three `goto`
    sites in `calc.cpp` into `for(;;)` + `continue`. In two of the three the new
    loop's closing brace landed *before* the function's trailing
    `return fTrue;` rather than after it, so the success path -- reached by
    falling off the end of the body, as it had been by falling out of the
    label -- looped instead of returning.

    `SwissComputeStar()`: the only exits left were the three
    `return fFalse` paths, so the first call ran the whole of
    `sefstars.txt` and reported failure. Measured: `-XG -XU` inked 165,197
    pixels, which is exactly what `-XG` alone inks. Not "fewer stars" --
    none, in the graphics render and in the `-v` text listing both.

    `SwissComputeAsteroid()`: worse, because `iast += (fBack ? -1 : 1)`
    rode out of the loop with the `return`. The success path recomputed the
    same body forever. Every `-XE` entry in `tools/graphics-matrix.sh` sat
    until its `timeout 120` and reported `MISSING`.

    **Why it got in, which is the part worth keeping.** The commit
    verified itself against `switch-matrix.sh`, `chart-matrix.sh` and the
    suite, and all three were genuinely byte-identical -- the switch matrix
    renders no chart, and the chart matrix renders no stars. The harness
    that moves is `graphics-matrix.sh`, and that one needs a baseline
    binary nobody builds for a routine commit. CLAUDE.md already says these
    three surfaces are disjoint; this is what that costs when the disjoint
    one is skipped.

    **Two nets, because one of them cannot exist.**
    `tools/inert_option_audit.py` asks whether an option still *moves* a
    render, which is exactly this failure, and it named all six affected
    entries in one run against the broken build. It had been living in the
    push differential, and from the day that lane was removed it ran
    nowhere -- so it is a `make check` step now, ten seconds after the
    build. The suite gets `swiss-enumerate`, which calls
    `SwissComputeStar()` forty times and requires forty stars and forward
    motion; falsified by moving the return back out (0 of 40, both Checks
    fail). The asteroid half deliberately has no suite assertion: with the
    bug that call *hangs* rather than returning wrong, and a suite that
    hangs is worse than one that fails, so its net is the audit, whose
    renders are under a timeout by construction.

    Verified after the fix: `graphics-matrix.sh` byte-identical to the
    pre-window baseline, 0 `MISSING`; all eight `-U` sort modes over both
    `-XU` and `-XE 1 20`, 8,952 listing rows, byte-identical -- which also
    covers `cea600b`'s consolidation of the two duplicate insertion sorts
    into `SortESArray()`, a path no harness had reached either.


252. **The Qt flood fill was bounded by the window, not by the image it
    was filling.** `DrawFill()`'s `#ifdef QT` branch guarded each
    neighbour with `FOnWin()`, which measures `gs.xWin` by `gs.yWin`. The
    bitmap branch above it can do that, because there the buffer *is*
    those dimensions. `gi.qim` is whatever the caller allocated, and since
    item 197 printing allocates it at the printer page size while
    `gs.xWin` still holds the window's -- so `FOnWin()` said yes on
    coordinates the image did not have, and the seed read had no bound at
    all.

    **The warning is not the defect.** Qt answers an out-of-range
    `pixel()` with 0 and a line on stderr, and the suite was printing 538
    of them a run. But `gi.kiOff` is black in these renders, so `qrgbB` is
    0 and that returned 0 *equals the background the fill is looking
    for*: the point passes the test, `setPixel()` is called on a pixel
    that does not exist, and it goes onto a queue of fixed size
    `iFillMax` that wraps when full. The fill spends its budget outside
    the picture. No crash, no sanitizer report -- QImage guards both ends
    -- which is why this survived an ASan sweep, a UBSan sweep and a
    byte-identical graphics differential in the same session.

    Bounded by `gi.qim->rect()` now, on the seed and on every neighbour,
    with `FOnWin()` kept beside it because the window clip is still the
    drawing code's own.

    **Dated by its own noise.** `/nvm/work` holds suite logs from either
    side of it: 0 warnings at 20:19 and 20:45 on 2026-09-06, 10 at 22:17,
    538 by 01:38 -- so it arrived with item 197, which is what first
    rendered through this path at a size of its own.

    New group `fill-bounds`, which is the only shape that can see it: a
    Qt message handler counting "out of range", around three chart modes
    drawn into a 400x400 buffer with `gs.xWin`/`gs.yWin` at 700. 283
    accesses with the bug, 0 without. `TestPrintQt()`'s image comparison
    also asserts the two renders are the same size now -- it was walking
    one image's bounds and reading the other, which would have counted
    every out-of-range read as a difference.


253. **The startup probes had not run on macOS for as long as they have
    existed.** `run-qt-tests.sh` prefixed each with `timeout 60`. macOS
    ships no `timeout` -- GNU coreutils installs it as `gtimeout`, and
    Homebrew's coreutils is not on a runner by default -- so every probe
    exited 127, "command not found".

    127 is nonzero, and the two probes that ask only for a nonzero exit
    printed `ok` for a binary that never ran. The release job went green
    on macOS on that basis for as long as no probe needed a real answer.
    The first one that did -- item 251's restriction-recall probe, added
    the same day -- failed there and nowhere else, which is what exposed
    the rest.

    Two changes. The watchdog resolves to `timeout`, then `gtimeout`,
    then nothing, and says so when it is nothing. And before reporting on
    any binary the script runs one known-good chart through the same
    prefix and refuses outright if that fails -- the cheap half of the
    lesson, since a probe that never executed cannot fail, and a section
    of them reads exactly like a section that passed.

    Found by the `publish=false` dispatch that CLAUDE.md's release recipe
    calls optional. It is not: Linux and Windows were green in the same
    run.


254. **The `.dmg` step failed silently, and it is the flaky one.** The
    `v8.00-qt.15` release job died at `== dmg` with nothing printed after
    it. `hdiutil create` had `-quiet`, which suppresses its *error* as
    well as its progress, so under `set -e` the step's whole diagnostic
    was its own heading.

    The cause is in the job's cleanup line rather than its output:
    `Terminate orphan process: (diskimages-help)`. `hdiutil` drives
    `diskimages-helper`, and on a shared runner that helper can still be
    holding the previous attach when the next create asks for a device.
    The identical commit had packaged cleanly in a `publish=false`
    dispatch eight minutes earlier, which is what rules out the code.

    Three attempts with a five-second pause, the error kept and printed
    on each, and the whole log printed if the third fails. Only the
    progress meter is gone now. The loop's three paths -- always fails,
    fails once then succeeds, succeeds first time -- were run against a
    stub on Linux, since `hdiutil` cannot be.


255. **The transit restrictions dialog lied about its copy button, and
    its Recall read the wrong set.** Reported by the maintainer from
    daily use, which is plan item 7 working exactly as it is supposed to:
    both halves were invisible to 5,148 assertions and seventeen audits.

    `astrolog.rc` has ONE dialog, `dlgRestrict`, serving two commands.
    Object Restrictions edits `ignore[]`; Transit Object Restrictions
    edits `ignore2[]`. Three things must differ between them, and two
    were wrong here.

    **The label.** `dbRT` reads "Copy &from Transit Restriction Set" in
    the resource, which is correct in the dialog that edits `ignore[]`
    and exactly backwards in the one that edits `ignore2[]`, where the
    button copies the standard set *in*. Windows overrides the text at
    `WM_INITDIALOG` -- `SetDlgItemText(hdlg, dbRT, "Copy &From Standard
    Restriction Set")`, `wdialog.cpp:2028` -- and this build did not, so
    it announced the opposite of what it does. The copy itself was
    right; only the text lied.

    **Recall.** `dbRe_YRi` sourced `ignoreMem`, the remembered STANDARD
    set, in the dialog that edits the transit one. Windows reads
    `ignore2Mem` (`wdialog.cpp:2067`) and `InitRestrictions()`
    (`astrolog.cpp:523`) stores both. This is the worse half and the one
    nobody would report: the dialog looks correct while it does it, the
    boxes just come back holding another set's answer.

    `RCRESBUT` gains an optional `szLabel`, which is the same mechanism
    Windows uses and costs nothing at the other call sites -- rows that
    do not relabel simply leave it off.

    New group `transit-restrict`. Four sources are set to four different
    answers for Mars and Jupiter, so no assertion can pass by reading the
    wrong array, and it checks that the STANDARD dialog is *not*
    relabelled with it -- which is the way a fix for this goes wrong.
    Falsified by restoring both bugs: the label check reports the
    resource's text, and Recall reports "Mars 0 Jupiter 1", which is
    `ignoreMem`'s pair exactly.

    **A process note worth more than the bug.** The first revert of that
    sabotage hit an ambiguous match and aborted *before writing*, so
    `make check` ran against the still-broken tree and failed with the
    same two assertions. The match-count rule did its job; what did not
    happen was reading the revert's own output before trusting a run
    built on it.

256. **Every launch followed by "Save Program Settings" saved a chart 25
    pixels shorter.** `BeginQt()` sized the whole window, menu bar
    included, to `gs.xWin`/`gs.yWin`; with "Window Resizes Chart" on the
    canvas wrote the smaller viewport back, and the next launch loaded
    it. `:Xw 760 600` became 760 by 575, then 735 by 550, then 710 by 525
    over three real launches (the width follows under `=XQ`); 29 pixels a
    time under `nrvate.as`'s larger menu font. Square Screen had the same
    bare resize and left a chart that was not square. Windows sizes the
    window around the chart in both places (`ResizeWindowToChart()`,
    `xscreen.cpp`), and the port already had `ResizeWindowToChartQt()`;
    both now call it, startup **after** `show()` -- measured before it,
    a hidden scroll area's viewport is not laid out and the chrome came
    back 122 by 25. New group `startup-chart-size`, and a "Chart size at startup"
    section in `run-qt-tests.sh` because startup is only visible from a
    fresh process; both failed before the fix. Found while tracing it and
    left open: the core adds the sidebar's width to `gs.xWin` on the way
    into `BeginX()`, so under `nrvate.as` the width grows 80 a launch --
    and measured under Wine, Windows grows it at launch as well, sidebar
    on or off, so that half is left for the maintainer.
    QTTEST_REVIEW_IMPLEM.md, second batch, N-C.

257. **A vector Copy Chart left a deleted temporary file's name as the
    output file name.** `CopyChartVectorQt()` exports to a
    `QTemporaryFile` through `FExportChartQt()`, which cloned the name
    into `is.szFileOut` as well as `gi.szFileOut`; the file is deleted as
    soon as its contents are on the clipboard. Windows' copy case
    (`cmdCopyBitmap` through `cmdCopyWire`) sets `gi.szFileOut` only,
    while its Save and Export dialog sets both. `FExportChartQt()` takes
    an `fFileOut` flag now: Export passes it, Copy does not. Found by the
    suite's canary as a change `menu-actions` left behind. New group
    `copy-chart-name` puts a marker in `is.szFileOut`, triggers Copy Chart
    SVG, requires the SVG source on the clipboard so the copy provably ran,
    and requires the marker back; it failed before the fix with the
    temporary name.

258. **The chart width grew by the sidebar at every launch followed by a
    save, in both builds.** The fork made `:Xw` verbatim and removed
    upstream's sidebar subtraction from the writer, but two startup adds
    survived: Windows' `ResizeWindowToChart()` added the sidebar whenever
    `gi.nMode == 0`, and the Qt path's `ISG` branch added it before
    `BeginX()`. Both removed (the `ISG` add kept for X11); and the
    squaring branch now sets the sidebar aside under Qt as under Windows,
    which the Qt add had been hiding. Qt probe 920 -> 760 wide; Windows
    under Wine 936 -> 776, the 160 exactly. QTTEST_REVIEW_IMPLEM.md.

259. **Changing the interface font moved the chart size.** The menu bar's
    height follows the font (15 to 42 px measured) and the window kept its
    size, so the chart viewport -- and, with "Window Resizes Chart" on,
    `gs.yWin` -- took the difference. `ApplyUiFontQt()` now lays the window
    out at once and calls `ResizeWindowToChartQt()`, so the window resizes
    instead. New group `ui-font-chart-size` failed 2 of 6 before, passes
    after; the `layout()->activate()` is falsified as required.
    QTTEST_REVIEW_IMPLEM.md.

260. **A saved setting holding a double quote broke the settings file.**
    Every string setting -- paths, star and exoplanet lists, object and
    star names, the sidebar text, the default chart name, macros, menu
    names and font names -- was written between bare double quotes, so
    a `"` followed by a space ended the parameter early and the refused
    line stopped the rest of the file loading. `PrintQuotedParamSz()`
    quotes with `'` when the text holds a `"`, as the AstroExpression
    writer did, and only text holding both loses anything. Found by
    putting `" ` into the settings sweeps' markers, which failed on the
    old writer and pass now. QTTEST_REVIEW_IMPLEM.md, third batch.

261. **Animated GIFs, a fork feature.** Animate / Generate Animation...
    and `-Xg`/`-Xg0`/`-Xgb` write the chart stepping between two dates as
    an animated GIF; the full description is "Animated GIFs" under
    "Features this fork adds to both builds". What it turned out to need
    in shared core: `Animate()`'s choice of which chart moves became
    `PciAnimate()` and `AnimateCommit()`, so a GIF cannot move a
    different chart from the one the live animation moves; steps over
    nine units go nine at a time, because `AddTime()` carries one
    overflow per call; and back and forth replays the recorded dates
    rather than stepping backward, because a calendar month does not
    always undo. The GIF writer is new in xdevice.cpp and every frame goes
    through `FActionX()`, the path Export Chart Bitmap takes. New group
    `generate-gif`, 42 assertions, reads the output with its own decoder
    and requires frames pixel-identical to the bitmap export; the console
    build's `-Xg` was compared with `-Xo` exports by PIL as well, first
    and last frames identical in `-Xb` and `-Xbp`.

    Falsified by 15 sabotages, one at a time (LZW code width, table
    reset, both palette paths, which chart moves, steps over nine units,
    back-and-forth order, cancel, chart restore, the menu grey-out, the
    About line, the chart header, the -YkA writer, the Enter Command Line
    refusal, and the console `-Xg` hook): 14 caught on the first run. The
    step check was the miss -- a 25 hour step carries the day once, which
    a single `AddTime()` call also gets right -- and it is a 49 hour step
    now, caught. The full suite then found a real writer bug the group
    alone could not: the end code of a frame written one bit narrow when
    the last code's table entry reached a width boundary. It depends on
    picture content, so the group now also round-trips 4816 generated
    strings (1 to 65535 pixels, 2 to 256 colours, across the first table
    clear) through the LZW coder; with the fix removed, 9 fail.

262. **The settings writer dropped the colours of aspects 19 to 24.**
    `FOutputSettings()` wrote `-YkA 1 5`, `-YkA 6 11` and `-YkA 12 18`, and
    nothing for Decile and the five user-defined aspects (`aDc3`,
    `aUd1`-`aUd5`), though `cAspect` is 24 and the parser has always
    accepted 1 to `cAspect`. The `settings-arrays` sweep could not see it:
    its range for `kAspA` was 1 to 18, copied from the writer, so it asked
    only about what the writer already wrote -- the blind spot was exactly
    where the answer was. The maintainer found it by counting. The writer
    now writes `-YkA 19 24`, `astrolog.as` carries the line
    (`DkC DkG DkG DkG DkG DkG`), and the sweep's range is `cAspect`. An
    agent audit of the writer for the same shape found more -- `-YjA`
    19-24, `-Y7O`, `-YJ`, `-YJ7`, and `-YS`/`-YE`/`-YAD`/`-YI*` -- which
    were fixed on branch `writerfix`, which landed right after this.

263. **The About box showed upstream's version, not the fork's.** Its
    version line used `szVersionCore`, "8.00". It uses `szVersionQt` now:
    "Astrolog version 8.00-qt.20 (Qt)" and the commit in brackets.
    `about-version` updated to require it.

264. **Chart headers say "Astrolog 8.00 Qt" in the Qt build.** The
    maintainer's reason: a screenshot should show which program drew it.
    The text chart header and wheel centre (charts1.cpp) and the graphics
    sidebar (xcharts0.cpp) use a new `szVersionChart`, which is
    `szVersionCore " Qt"` under `QT` and `szVersionCore` everywhere else.
    `szVersionCore` itself is untouched, because the banner, `-H` and
    express.cpp's `atof()` read it (QT_CI_PLAN.md Q2). Nets in
    `chart-header-qt`: an SVG export with a text font contains
    "Astrolog 8.00 Qt", and so does a text listing written through
    `is.szFileScreen`.

265. **The Linux taskbar showed a rocket for the port, and the port was
    right.** Measured on the running window: `WM_CLASS` "astrolog" and
    `_NET_WM_ICON` at 16, 32 and 48. Cinnamon's window tracker, queried
    through `org.Cinnamon.Eval`, had matched the window to app id
    "Astrolog.desktop" -- the maintainer's own launcher in
    `~/.local/share/applications`, whose `Icon=` is
    `cinnamon-panel-launcher`, the rocket. Not a code bug. Found beside it,
    and a bug of ours: `~/.local/share/applications/wine/Programs/Astrolog/Astrolog.desktop`,
    left by `tools/ci-verify-windows-installer.sh`. A throwaway
    `WINEPREFIX` does not stop winemenubuilder writing the installer's
    Start Menu shortcut into the real home, where it outlives the prefix.
    The script sets `WINEDLLOVERRIDES=winemenubuilder.exe=d` now.

266. **Progressions: two shared-core errors, and the directions Solar Fire
    offers.** An audit against upstream Swiss Ephemeris (pyswisseph
    2.10.03) of the chart of 19 Nov 1971 Seattle found two real errors.
    `=pc` converted the directed MC to a RAMC with `is.OB`, which is
    SwissHouse's *mean* obliquity, then cast houses with the true one, so
    the MC came back 0.37" short of itself and the Ascendant 0.013' off;
    `RObliquityTrue()` fixed it. And the `-p` target moment was 0:00 in the
    *default* zone and Daylight field, so with `-z0 1` every winter target
    was an hour early -- 2.3' on a quotidian MC. It is resolved in
    CastChart() now, against the natal chart. Then `-pa` and `-pv` added
    right ascension, Naibod and converse directions; see "Features this
    fork adds to both builds". The `progressions` group pins 22 charts and
    two target dates against the pyswisseph script, and every piece was
    sabotaged to a named failure.

267. **Animated GIFs through the vendored cgif, and 1.8 times faster.**
    The maintainer found thousands of frames too slow. The hand-written
    LZW coder (`FWriteGifLzw()`) is gone; `FWriteGifFrame()` hands cgif
    v0.5.4's indexed API one frame at a time, marks unchanged pixels
    transparent itself and lets cgif crop to the changed rectangle. See
    "Animated GIFs" under "Features this fork adds to both builds" for the
    five decisions, of which the one worth remembering is measured: cgif's
    own transparency pass made the benchmark slower, 11.1 s against 8.5,
    because it compares through the palettes a pixel at a time. 337 frames
    of 1600x1360: 8.46 s and 29.2 MB before, 4.79 s and 19.7 MB after, with
    frames decoded by PIL identical to the old writer's in 16 colour and 24
    bit modes. `DrawBlock()`'s 24 bit fill copies its first row rather
    than setting each pixel, byte-identical over all 571 renders of
    `tools/graphics-matrix.sh` against the old binary; one pixel off, 198
    of them move. The Qt progress bar updates at most every 50 ms.

    cgif compiles as C++ (renamed `.cpp`, casts and one pair of braces,
    recorded in each header) inside `SRC_GRAPHICS`, so the makefiles,
    `tools/qt-srcs.py`, `tools/msvc-build-qt.cmd` and the audits needed
    nothing; `Astrolog.vcxproj` gained the two files. `cgif-license.txt`
    ships in the Windows zip, installer and macOS bundle.

    The `generate-gif` group's decoder now composites frames at their
    offsets over the frame before, honouring the transparent index, and
    refuses disposal 2 and 3. New or changed nets, each sabotaged to a
    named failure: frames 2 and 3 draw under half the screen from a
    smaller rectangle (transparency and cropping both off: exactly those
    two checks fail, every frame still exact; cropping alone off: the same
    two); frames rendered narrower and wider keep the first screen, the
    narrower showing frame 1 beside it (skip re-indexing those pixels in
    24 bit: that check fails); and the LZW round trip now drives cgif over
    8124 one-row GIFs (code width one code late in `cgif_raw.cpp`: 7735
    fail).

268. **Animated GIFs compressed on worker threads, and a setting for how
    many.** The maintainer asked for it and for a box to choose the cores.
    Rendering stays on the main thread; workers map, crop and LZW-encode
    each frame into a buffer, and the main thread writes them in order.
    What made it hard is that a frame's delta depends on the frame before:
    workers rebuild what is showing from the previous render on a guess
    about quantization and redo the frame when the guess was wrong, wait
    where a smaller frame is involved, and take the predecessor's screen
    outright when it is ready. Output is byte-identical at 1 to 4 threads
    and to bc8f622's writer, on the 337-frame benchmark in both modes.
    337 frames of 1600x1360: 4.72 s before, 4.66 s on one thread, 2.33 s
    on two, 1.64 s on four, peaking at about 600 MB because rendering
    outruns the workers until the queue's budget stops it. The queue is
    bounded by 512 MB rather than a frame count, at the maintainer's
    request, so short animations render first and compress after; the
    progress callback reports both counts, on the main thread,
    and the Qt progress box has two bars. `-YXgt` (`gs.nGifThread`, 0 for
    every core) is written by Save Program Settings and is the Threads box
    in Generate Animation. cgif's `cgif_raw_addframe()` was split so its
    encoding writes through any callback. The Win32 oracle stays on one
    thread: mingw's win32 thread model has no `std::thread`. Found and
    fixed on the way: a frame giving up at its 256th changed colour mapped
    its top left corner's run with a stale palette index when that was the
    corner's colour. 16 new assertions in `generate-gif`, nine sabotages
    caught; see "Animated GIFs" under "Features this fork adds to both
    builds".

269. **The text console highlights every instance of a clicked or hovered
    word.** The maintainer asked whether the text layer was interactive
    enough to click "Jupiter" in the aspect list and light every Jupiter
    aspect, and whether hover could work too; both can. The render already
    walked every character through `TextCharQt()`, so retaining them in a
    cell grid as they draw costs almost nothing -- before this, the text
    existed only as pixels once the render returned, which is why there
    was nothing to hit-test. The mouse hit-tests words out of the grid
    (the maximal run of non-space cells along a row, read back through the
    same pixel math the draw uses), and two washes paint in `paintEvent()`:
    one pinned by a click until a second click or an empty one takes it
    back, one soft under the cursor. The washes are the ink's own colour
    at low alpha, not a tint, so they fight none of the colours a listing
    already prints, and they come from `gi.kiOn` so that Reverse
    Background washes dark on white instead of invisible. A pinned word is
    looked up again in every new grid, so it re-lights in whatever listing
    is up after a chart change. Matching is whole words, so "Moo" lights
    nothing inside "Moon", and the 4-letter forms of the object listing
    are their own words. Object names that CONTAIN a space -- "North
    Node", "East Point", a customised name -- are one unit: the hovered
    word extends across a gap of exactly one space cell only when the
    joined text equals an entry of `szObjDisp[]`, the same table the
    listings print, so hovering either half of "North Node" lights the
    whole of it while "Sun (Gem) Con (Gem)" (single spaces throughout the
    aspect list) never falsely fuses. `PrintAspect()` caps names at 7
    characters ("%7.7s"), so a truncated instance ("North N") is no name
    and stays on the word fallback. The overlay paints on the canvas
    rather than into `gi.qim`, which is why the pixel-exact nets
    (chart-render, the export matrices) see none of it. The suite group's
    first draft pinned its object set by writing `ignore[]` alone and
    calling `RedoRestrictions()`, which read the untouched `ignore2[]`
    half and turned every category back on -- 800 rows of moons and
    uranians, canvas capped, highlight below the fold; the pin restricts
    both sets and names its keep-set explicitly. 24 assertions in
    `text-word-highlight`, four sabotages caught (recorder off, boundary
    check off, overlay off, name table off); the full suite is clean
    under ASan.

270. **The text aspect list has a header row the mouse clicks to sort.**
    The maintainer asked for it with the columns named -- obj1, asp,
    obj2, orb, power, and Shift+click chaining several of them. The
    structured keys behind the rows now reach the GUI through a new
    `pfnAspectRow` sink in `ChartAspectCore()`, the `pfnAtlasRow` pattern:
    NULL by default, so Windows and the console print byte-identically to
    before. The text grid records each cell's palette index alongside its
    character, and the aspect list re-renders from those cells: a header
    row above the data -- each label sitting over the column its first
    data row's own tokens define, so it lands right whatever the degree,
    seconds and distance formats are doing -- the rows in sort-key order,
    renumbered, and everything else in place. A click sets the column as
    the sole key, or reverses it if it already is the primary; Shift+click
    adds it to the chain, up to four. Power defaults to descending,
    strongest first, the rest to ascending; the active keys show their
    direction in the header ("Obj1^"). The sort is a stable insertion
    sort -- `std::stable_sort` on ints drags a libstdc++
    temporary-buffer path in that the clang gate flags -- and it sorts
    the VIEW only: the pristine recording never changes, so a fresh
    render forgets the keys and prints in the chart's own power order
    again. Found on the way: mid-rebuild, the header-position token scan
    must read the PRISTINE grid -- through the previous view it re-read
    the old header as the first data row and every re-sort silently kept
    the old order. 14 assertions in `aspect-sort`, a dead-comparator
    sabotage caught; the full suite is clean under ASan.

271. **The aspect list's labels center over their fields, and the object
    columns sort by object number.** Both are follow-ups to item 270.
    The labels anchor by SEARCHING the first data row for the exact
    strings it prints -- the truncated object names, the aspect
    abbreviation, the core's own "orb:"/"power:" -- rather than by
    counting word runs, which is what slid every label a field left when
    a multi-word name ("North N") opened the row; each label then centers
    over its field's extent (the 7-cell first name box, the abbrev, the
    10-cell second name box), so a short first name's label no longer
    tracks where that name happens to start. The object columns sort by
    object number -- the ephemeris's own order, matching the rest of the
    program's object lists -- with alphabetical order behind the "=WA"
    switch and a radio pair in Display Settings, stored in astrolog.as
    like the interface settings around it (the Windows `-W` handler
    consumes the flag so one file loads everywhere). The multi-word net
    is a keep-set of just the two nodes: their opposition is the whole
    listing, and its row is fully known -- though the leg pins
    `fSmartCusp` off, whose duplicate-suppression would otherwise remove
    that very row.

272. **The text console drag-selects, and Copy copies the selection.**
    The press anchors a selection, a drag past the anchor cell grows it
    over whole rows (full-width in between, each row's trailing blanks
    stripped off the copy), and the release keeps it -- or, when the
    press never became a drag, it is the plain click that pins a word or
    sorts a header, which therefore moved from button-down to button-up.
    "Copy Chart Text Output" (now Ctrl+C too) copies the selection while
    one exists and the whole listing when it does not. The selection
    reads the same retained grid the word highlight does, through the
    view-or-pristine dimensions -- not `cchView`, which is zero when no
    aspect view is built, and which silently refused every gesture on
    every other chart until the clamp learned the fallback. Any
    re-render drops the selection, in both places a view can change
    (the redraw and the sort re-render). 10 assertions in `text-select`
    covering the aspect list and the grid chart alike, a dropped-
    trailing-blank sabotage caught three ways; the full suite is clean
    under ASan.

273. **Object Selections tabs down its columns, and the file pickers
    size to the window.** Both from daily use. The dialog's rows are
    definition box, name, show box, and the resource order tabs across
    each row -- so typing body numbers into successive rows meant
    wading through the other two fields each time; Tab now walks the
    definition column first, then the names, then the show boxes. A
    `setTabOrder()` chain measurably does not hold -- an editable
    combo's focus lives in its line-edit proxy, and the chain stayed in
    creation order through every variant -- so the keys are answered
    directly instead, one small event filter per column, each handing
    off at its bottom to the top of the next. The file pickers built
    through the static QFileDialog helpers were their default-sized
    peepholes, sidebar truncated; all five (open chart, open into,
    background, world map, save family, open folder) now size to the
    window they belong to -- a fraction of it, floors a small window
    cannot pull below, the screen's cap above.

274. **Object Selections' tab order is the grid, cycling, with Tab
    selecting.** Follow-up to item 273, from holding the keys down:
    Tab lands with the next box's text selected (a tab focus reason --
    that is what makes an edit select-all on focus-in), leaving a
    typed-over definition checks its row's show box ("entered" means
    changed, not merely filled -- the rows open showing the bodies they
    already hold, so wading through untouched ones shows nothing),
    Shift+Tab retraces the forward path exactly, and the grid cycles:
    off the bottom of the show column, back to the top of the
    definitions, with Lookup Names, OK and Cancel out of the tab order
    altogether -- Enter still activates the default OK and Esc still
    cancels. The walking net drives a full cycle and the wrap.

275. **Chart files always write '/', on every platform.** The chart
    info, positions and list writers formatted their switch lines with
    `chSwitch`, the platform's own prefix — so a file written on a Unix
    started "-qb" while the format's decades-old prefix, and the only
    one external parsers of the files (ephem file tools in the wild)
    look for, is "/". Reading never cared: FChSwitch() accepts every
    prefix. The writers now emit `chSwitchFile` ('/' everywhere, new in
    astrolog.h), so files are byte-identical however they were written;
    prompts, banners and switch help keep `chSwitch`, where the
    platform's prefix is what the user types. A byte-level pin in the
    export round trip group reads @AI, @AP and @AL files back and
    asserts /qb, /zi, /YF and /qcl.

276. **The scribble pen color can change mid-scribble, in both builds.**
    Picking a color from Graphics / Scribble Color called RedrawQt(),
    which rebuilds gi.qim and erased every mark already on it -- so only
    the newest color could ever show, and multi-color scribbles were
    impossible. The Qt pen menu now selects without redrawing
    (AddSelectActionNoRedraw), matching Windows' own pen commands, whose
    NWmCommand cases never set a redraw flag. Windows needed the other
    half: the pen command does not redraw, but the popup menu closing
    over the chart triggers a WM_PAINT that reran the whole chart, so a
    "keep" bitmap now holds the window's last fully drawn screen --
    refreshed on every real redraw (charts invalidate only through
    ProcessState, which raises fRedrawNow) and blitted back for exposure
    repaints, with each stroke syncing its rectangle in. Marks still
    clear on a real redraw, resize reestablishes the bitmap, text and
    printing never touch it. Pinned by a scribble-pen suite group that
    strokes in red, changes color through the real menu action, strokes
    again, and asserts three colors coexist -- falsified by reverting
    the menu to redraw.

277. **Every file writer gets a byte-level look at what it wrote.** The
    round trip group proves our readers accept what our writers
    produced; a lenient reader and a drifting writer agree all the way
    down, and the tools in the wild parsing these formats do not. A
    save-formats group reads each scratch file's raw bytes back: @AD
    settings, AAF's "#: Astrolog" + "#A93", Quick*Chart's name-led
    101-character rows, the iCalendar VCALENDAR envelope, the -Yo
    bare-number format, PostScript's %!PS-Adobe, SVG's element pair, the
    Daedalus "DW#" header, and the WMF placeable key 0x9AC6CDD7; GIF
    magic stays pinned by the decoder. Two needles were wrong as first
    written -- Quick*Chart uppercases the month ("JUN", ChCap), and the
    chart list leg had forgotten to seed a chart -- which is the group
    doing its job.

278. **The file pickers stop wasting CPU, remember their folders, and
    fit their columns.** Three picker nits in one pass, all landing in
    SizeFileDlgQt() which every picker already goes through. The
    filename box's completer completed against every entry of the
    directory being typed into -- "/tmp/" on a busy tmp stopped the
    keystrokes on a model of thousands of files -- so it completes
    against a directories-only twin of the dialog's model, kept in step
    with navigation by the dialog's directoryEntered signal; a path's
    folders are the part worth completing, and they are few. Each
    picker family remembers the folder it was last used in, for the
    run, keyed by the picker's title -- Save Chart and Open Chart keep
    different places, because they are different errands -- and a run
    starts fresh (deliberately not a setting). And the detail view's
    Name column stretches while Size/Type/Date fit their contents, the
    sidebar sized from its own labels' text, both overriding whatever
    Interactive narrow widths a picker arrives with -- the reported
    symptom was "Fo...er" and "Date Modi..." in a larger font, where
    the header's sections had been sized to an empty model: the
    directory model loads asynchronously, after the header's first
    layout. The file-pickers group pins all of it, the columns against
    a picker dressed into the bad state on purpose, the whole shown
    dialog loaded and measured, the completer and last folder
    falsified by sabotage.

279. **The filename completer completes a bounded list: every folder,
    plus the 200 most recently modified files.** Follow-up to item 278's
    directories-only stopgap. The freeze was never the string matching
    -- matching thousands of names is microseconds -- it was the
    QFileSystemModel building a model row and a popup entry for every
    file in the directory. A flat list of a few hundred names is
    instant, and "the 200 files you touched most recently" is the
    working set completion is for. The list is fetched once per
    directory -- one stat per file, on the directory changing either by
    navigation or by a path typed into the box, never per keystroke --
    and a folder's subdirectories need no stat at all. The stock
    completer's typed-path logic ("typing /tmp/a offers files of /tmp")
    only engages for a real QFileSystemModel, so CompleterFileQt
    restores it for the flat list with two virtuals: splitPath
    completes the last component, pathFromIndex rejoins a chosen
    completion with the directory typed in front of it. The
    file-pickers group drives it with real keystrokes (programmatic
    setText does not drive a completer: the prefix comes from
    textEdited, and the first written version of this test proved it by
    matching all four entries of its folder), pins the 200 cap on a
    260-file folder, and pins the rejoin.


280. **The clang gate's cache holds, so a warm `make check` stops
    recompiling under it every run.** Measured 2026-09-16: the gate spent
    18-40 s and 30-110 s of user CPU per run while compiling nothing the
    run needed. Two causes. The cache root was keyed on `$(pwd)`, and
    this checkout answers to two spellings -- `/shares/Astrolog` and,
    through the symlink, `/nvmraid/shares/Astrolog` -- so runs from the
    two spellings in turn each found their own cold cache; `pwd -P`
    (warning_audit.py: `realpath`) makes both spellings one root. And
    clang writes a .d and its .o in the same clock tick, so whenever the
    .d landed even a millisecond later, Makefile.qt's
    `$(OBJS): %.o: %.d` read that object as out of date forever and a
    random subset -- 19 of 33 in one measured run -- recompiled on every
    run; the gate's rule now touches the object on a successful compile.
    g++ writes the .d first, which is why the tree builds and
    warning_audit's cache never saw this. Warm, the gate is now 0.3 s.
    The same run also measured the rest of the fast check: the suite is
    ~90 s and its four costliest groups (graphics-fields, menu-actions,
    orb-grid, ok-settles, ~53 s together) cost the same run alone as in
    the full suite -- real work, not state left by earlier groups, so
    the next cut there means making those groups do less, not
    reordering them.

281. **Enter in a tabbed-into combo wrote the first list row into it,
    in every dialog; and Object Selections' behaviour gone over end to
    end.** Reported 2026-10-10 as "Vulcan appears in name boxes when I
    never typed that". `setEditable()` installs an inline `QCompleter`,
    and `QLineEdit` accepts the completer's current completion on Enter
    whenever the text is selected through to its end -- the state every
    box is in after a Tab into it. The completer had never been given a
    prefix, so its completion was row 0 of the list: the box read
    "Vulcan", the key was swallowed so the dialog stayed open looking
    untouched, and the next OK renamed the slot to match. All 214
    editable combos in the port carried that completer -- the mechanism
    is the widget's, not this dialog's, though only this dialog was
    driven to show it. `TameEditComboQt()`, called from
    `PrepareDialogQt()`, drops the completer and the insert policy
    (Enter also appended the text to the list) and sets the current
    index from the text -- it sat at 0 under `setEditText()`, so every
    list opened with its first row highlighted and Down on "Sedna" gave
    "Cupido". Windows' CBS_DROPDOWN has no completion, so this is parity
    and not a feature removed. Then six more from driving the dialog by
    key, the first four in both builds through shared calc.cpp code:
    (a) a slot named "S/M" used as half of another midpoint showed as
    "S/M/Mars", which splits at the first slash and is refused, so the
    dialog rejected its own text on every OK -- a half whose name does
    not read back is shown by its stock name (`SzObjSelMidHalf`);
    (b) a slot taken off its midpoint back to its own body kept the
    midpoint's name, neither body number having changed; (c) an emptied
    name box stored an empty label -- it now takes the body's name;
    (d) Lookup Names and a body change respelt Vulkanus "Vulcanus",
    seorbel.txt's spelling, beside a Contains field reading "Vulkanus"
    -- `SzObjSelLabel()` prefers the list's own name; the name policy
    is one function, `SzObjSelRowName()`, where it was a copy a build.
    Qt only: (e) one invalid row closed the dialog and discarded every
    edit in all eighteen, since validation ran after `exec()` -- it
    runs in OK's slot now, the dialog stays open and the bad box takes
    the focus, as Windows' `EnsureN()` does; (f) a typed body was
    auto-shown only when left by Tab (item 274), not by Enter, a click
    or a pick from the list. And the resource put the hint line two
    units into the last row; it and the buttons moved down six.
    `objsel-keys`; five sabotages, each failing it. **Not changed, and
    worth knowing:** Lookup Names rewrites every row's name, a typed
    one included, by design (item 5 under "The Object Selections
    dialog"); the other dialogs still validate after closing, as (e)
    did; and the name boxes sit a few pixels taller than the combos
    beside them, which is `RcBuildDialogQt()` giving a combo Qt's own
    height and an edit the resource's, in every dialog.


282. **Every dialog read against its Windows original, after item 281.**
    2026-10-10. The three things 281 left alone, then what three
    read-only review agents found comparing `qtdialog.cpp` with
    `wdialog.cpp` dialog by dialog.

    *Left alone by 281, now done.* (a) **A bad field no longer closes
    its dialog.** Fifteen dialogs validated after `exec()` had hidden
    them, so one typo cost every other edit; Windows' `EnsureN()`
    returns before `EndDialog()`. `AstroDialogQt` keeps the dialog on
    screen until its function returns, and a refused field says
    `goto LAgain`. Chart Info, Default Info, Set Colors and Object
    Customization also said only "one or more fields are invalid";
    they name the field now. Two dialogs stored settings before a
    later check could refuse (Moon Object Settings' three flags,
    Display Settings' fonts). (b) **Lookup Names keeps the user's
    names**, both builds: a name typed this visit, or their own label
    on a row they did not change, stays (`FObjSelNameKept()`); the
    lookup itself is `ObjSelLookup()` in `calc.cpp`, shared. (c) **A
    combo and a one-line edit on one row are one height**
    (`RcBuildDialogQt`).

    *Found by the review, fixed.* Save pickers were Open dialogs --
    button "Open", **no overwrite question** (`setAcceptMode`). A
    mnemonic two buttons share moved the focus AND pressed, so a bare
    "a" in the chart list pressed Delete All; it only moves the focus
    now, as Windows does. The pin that said otherwise was on the
    Transits dialog's "&Now"/"N&one", which were never ambiguous: the
    radio's letter is o. **The layout-following arrow keys had never
    worked from a keyboard**: the filter sat on the dialog, a button
    takes an arrow itself, and the test sent the key to the dialog; it
    is installed on the buttons and the test sends to the focus
    widget. "Set Info" on chart #1 in the Charts dialog wrote `ciMain`
    alone and the recast overwrote it. Ephemeris Settings' Browse was
    dead on any row hidden when the dialog opened. Chart Info's Now
    and Recall put the stored name back over a typed one, and each
    press appended every combo's list again. Colour lists offered
    Element/Ray/Star to fields whose OK refuses them
    (`FillColorComboQt` lacked `SetEditColor()`'s skip). A list tabbed
    into has a current row and no selected one, and OK, Delete Chart
    and Apply Info acted on it (`NListSelRowQt()`). The combo index is
    resynced before any key or click that steps the list, not only at
    open. Graphics Settings' OK shows the graphics chart;
    Display Settings builds the ray table; Enter Command Line stores
    its checkbox on an empty line and goes through
    `FProcessCommandLine()` (a bare file name opens it); aspect sort
    can be set back to "Power" (both builds, an upstream bug);
    Animated GIF's OK no longer swallows Enter during the recount, and
    its fields ignore a passing wheel; smaller ones in the code.

    *Three more the same day.* `dlgCustom` and `dlgCustomS` each
    marked "Lookup Names" as a second `DEFPUSHBUTTON`, so on Windows
    Enter looked names up where every other dialog closes; it is a
    plain `PUSHBUTTON` now and Enter is OK in both builds. A day the
    month does not have is shown as 1 in Chart Info, as
    `SetEditMDYT()` shows it. An arrow off the end of a radio group
    wraps to the other end and selects it.

    *Not changed, with the reason.* Chart Info shows "Autodetect" for
    daylight where Windows shows the resolved Yes or No: deliberate
    (see `RgstrDstQt`), because Windows' way turns an Autodetect chart
    into a fixed one on any OK. A chart name holding
    non-UTF-8 bytes was left "open" here, which is not a state a
    finding may be in; it is item 283. Orb fields round to two decimals on any OK,
    as Windows' do.

    Nets: `dialog-bad-field` (eleven dialogs, sabotaged),
    `dialog-quirks` (seven, each sabotaged), `objsel-keys`,
    `mnemonics`, `arrow-keys` (failed 5 of 11 before the fix).

283. **What item 282 swept under the rug.** 2026-10-10, the same day,
    after the maintainer asked why a finding was still "open". An
    audit of the three reviewers' reports against the tree found six
    findings neither fixed nor recorded, seventeen fixes with no test,
    and three admissions the work log did not carry.

    *Dialog text follows `-Ya`, both ways.* Text went into a dialog as
    UTF-8 and came out through `toLocal8Bit()`. Those are the same on
    Linux and different on Windows, **which is the shipped Windows
    product**: an accented chart name was stored in the ANSI code
    page, shown back as a replacement character, and written as "?"
    by the next OK. `StrSzQt()` and `BaStrQt()` in `qtdriver.cpp`
    convert by `us.nCharset` through the core's own tables: UTF-8,
    Windows-1252 or IBM 437 as set, and for `-Ya0` ("never convert")
    the system's encoding -- the ANSI code page on Windows, which is
    what the Win32 build's edit controls store, UTF-8 elsewhere, which
    is what the console build reads off a command line. Bytes that are
    not valid UTF-8 are read as Windows-1252, so a chart file from the
    Win32 build shows its name and an untouched OK keeps it. 74 encode
    sites and some thirty decode sites; the atlas and chart list rows
    were `fromLatin1()`, wrong under `-Ya3`. **File names are not
    text**: they stay on `toLocal8Bit()`, since `fopen()` takes the
    system's encoding whatever `-Ya` says, and the two places that
    loaded one as UTF-8 (the ADB path, the ephemeris parameters) load
    it the way they store it now. Font names are UTF-8 both ways.
    Net: `text-charset`, six encodings through Chart Info; sabotaged
    on each side.

    *Not changed, with the reason.* Under `-Ya0` on a UTF-8 system a
    non-ASCII name still DRAWS one glyph per byte, in text and
    graphics charts alike. That is the core's reading of `-Ya0`, the
    console build does the same, and the text screen cannot guess: a
    box corner in IBM 437 is the bytes C4 BF, which is also valid
    UTF-8. `-Ya3` is the setting for it. Whether the Qt build should
    default to `-Ya3` off Windows is the maintainer's call and was
    put to them.

    *The six dropped findings.* Animated GIF's spin boxes and unit
    list still took a passing wheel (282 said "its fields", true of 8
    of 13). The Display Settings mnemonic clash was moved from Alt+O
    to Alt+E, which "Menu Font" already had: the radio is "Object
    o&rder". A paper size nobody touched was re-read from its two
    decimals, so in centimetres it drifted on every OK; only a changed
    field is parsed (Windows still drifts). **An object used as a
    custom definition was written as its first three letters and read
    back as something else** (`calc.cpp`, both builds): "Asc", "Apo"
    and "Adm" as Arabic parts, "Tit" as Titan for Titania, "2nd" as
    the number 2. `SzObjDefFormat()` writes the shortest abbreviation
    that reads back as the object, and `FObjDefParse()` takes a type
    letter only before a digit and a number only when nothing but
    flags follows it. A static label's `&` is its field's shortcut
    again (`RcBuildDialogQt` sets the buddy; the resource has two,
    both in Ephemeris Settings). A stale comment on Moon Restrictions.

    *Tests the fixes of 282 did not have.* The four dialogs
    `dialog-bad-field` skipped (Chart Info, Default Chart Info, Set
    Colors, Object Customization); Set Info on chart #1; February 31st
    shown as 1; the aspect sort back to its first entry; Graphics
    Settings' OK; Delete Chart with no row selected. Ten of these and
    the new ones were each broken on purpose and failed. **Two default
    buttons in one dialog** is a check in `tools/rc_audit.py` now, and
    `tools/scenarios/win-custom-enter.txt` drives Enter in both
    customization dialogs under Wine.

    *Still not measured, said plainly.* That a mnemonic two buttons
    share only moves the focus on Windows is documented Win32
    behaviour and was not run: the one dialog with such a pair shows
    nothing a scenario can read. The Windows glue for Lookup Names
    and the aspect sort is compiled and its logic is the shared
    functions the Qt suite tests; neither was driven, for the same
    reason.

    *And one more the last test found.* A bare file name in Enter
    Command Line opened the file only when the name was relative:
    `FChSwitch()` counts "/" as a switch character, so every absolute
    path off Windows was read as an unknown switch.
    `FProcessCommandLine()` tries a line that starts with "/" as a
    file first (shared core, every build; no switch line names a file
    that exists).

284. **About names the Swiss Ephemeris it runs, and where from.**
    2026-10-24. A line under "Released": "Swiss Ephemeris 2.10.03,
    built into /path/to/astrolog-qt", from `swe_version()` and
    `swe_get_library_path()`, or "..., from <path>" if the library were
    ever linked as a .so or .dll. **The library's path is not a path
    here**: it comes from `dladdr()`, which for code in the executable
    gives argv[0] -- "./astrolog-qt-test" under the runner, a bare name
    when launched off PATH. So the two are compared canonically and,
    when they are one file, the line names
    `QCoreApplication::applicationFilePath()` instead. Also found:
    `swe_get_library_path()` terminates a path of `AS_MAXCH` bytes at
    `s[AS_MAXCH]`, one past the buffer size swephexp.h documents, so
    both callers give it `AS_MAXCH + 1`. Net: `about-swiss`, which finds
    the label by its object name (the credits say "Swiss Ephemeris"
    too) and requires the "built into" form; comparing the raw strings
    instead failed it, with "from ./astrolog-qt-test". The "from"
    branch cannot be reached by this build and is not tested.
    **Corrected the same day by item 285**: the line told the truth
    about a build that was itself the bug.

285. **The Linux Qt builds run the installed Swiss Ephemeris, and About
    says so.** **Undone on 2026-10-25 by item 288**: every build compiles
    the vendored copy again. 2026-10-24, after the maintainer read item 284's line
    and asked why it said "2.10.03, built into ..." on a machine whose
    Swiss Ephemeris is the thread-safe fork, 2.10.03-ts.19, installed
    as `/usr/local/lib/libswe.so`. The line was not lying: every build
    here compiled the vendored `SRC_SWISS` copy into the executable, so
    `swe_version()` was upstream's string and `dladdr()` named the
    executable. The installed library was never used.

    *The build.* `SWE=system|bundled` at the end of `Makefile.srcs`,
    read by the four Linux Qt makefiles only (console, Windows and
    ephsrv are untouched). `system` compiles none of `SRC_SWISS` and
    links `pkg-config --libs swe`; `bundled` is the old build. **The
    default is `system` wherever it can work and `bundled` elsewhere**,
    so a stock checkout, CI and macOS build as before; `SWE=system`
    where it cannot work stops with the reason, and a machine with a
    `swe.pc` that is not usable gets a warning naming why instead of a
    quiet fall back -- the quiet fall back being what this item is
    about. Every object depends on `$(OBJDIR)/.swe-stamp`, rewritten only
    when the choice (or the installed version, or `SWE_FALLBACK`)
    changes, so a flip rebuilds the dir. Not `prometheia-stamp`'s
    delete at parse time: the first draft did that, and
    `tools/warning_audit.py`, which reads `Makefile.qt` for its flags
    with no `OBJDIR` under `SWE=bundled`, emptied `obj-qt/` every run.

    *What "can work" means, which is more than a .so.* calc.cpp and the
    shared `ephsrv/ephsidplane.h`, `ephstarorb.h`, `ephnodrate.h` use
    Swiss internals: `swi_precess()`, `swi_epsiln()`, `swi_nutation()`,
    `swi_bias()`, `swi_precess_speed()` and sweph.h's `J2000` and
    `SSY_PLANE_*`. The fork exports those from libswe.so, but they take
    a context first, and it installs only the public headers. So the
    internal headers come from the fork's checkout, `SWE_HOME`
    (default `/shares/swisseph`, as for `Makefile.ephsrv`), and the
    checkout's `SE_VERSION` must equal the installed
    `swe_full_version` exactly -- otherwise a prototype would not
    match the library it links, and that compiles, links, and reads
    the wrong arguments. calc.cpp includes them in `extern "C"`, as
    eph_srv.cpp does, and gives the five context-taking functions
    overloads with the vendored spelling on `swi_default_ctx()`, the
    context every legacy `swe_X()` resolves to; the shared headers are
    unchanged.

    *The header, which no include path can reach.* `#include
    "swephexp.h"` finds the vendored `./swephexp.h` first from every
    root file (the quote form searches the includer's directory before
    any `-I`), and gcc ignores `-I /usr/local/include` because it is a
    system directory. So the system build names the installed header by
    absolute path with `-include`; it shares the vendored one's include
    guard, and every later include of it is a no-op. calc.o's `.d`
    lists `/usr/local/include/swephexp.h` and `/shares/swisseph/sweph.h`.
    `tools/system-header-check.sh` still holds -- it guards the search
    order, which the system build does not use -- and its header says
    so.

    *A behaviour the fork changed, kept as Astrolog expects it.* The
    fork does not substitute Moshier for a missing `.se1` file unless
    asked; it returns an error where upstream answers from Moshier and
    says so ("... not found in PATH ..."). The first suite run against
    it failed `run-qt-tests.sh`'s ephemeris-path probe for exactly
    that: no such line, and an error in its place. `SwissEnsurePath()`
    calls `swe_set_ephe_fallback(SWE_EPHE_FALLBACK)`, 1 by default;
    `SWE_FALLBACK=0` at make time keeps the fork's refusal.

    *The About line.* The version is `swe_version()`'s runtime answer,
    the library's full string. A path from a shared library is the
    name the loader opened, which can be a symlink (`libswe.so` ->
    `libswe.so.2.10.3` in a packaged install), so the line names the
    file it resolves to -- the file actually mapped, the one
    `/proc/self/maps` lists -- and the raw name only if that no longer
    resolves. Here: "Swiss Ephemeris 2.10.03-ts.19, from
    /usr/local/lib/libswe.so" (not a symlink on this machine). `bundled`
    still shows "built into <executable>".

    *Net.* `about-swiss` requires the form the binary was built for:
    linked, `swe_version()` carries "-ts.", `/proc/self/maps` lists
    exactly one libswe file, `swe_get_library_path()` resolves to it,
    it is not the executable, and the label is exactly "Swiss
    Ephemeris <version>, from <that file>"; compiled in, the item 284
    checks. `tools/warning_audit.py`, `tools/clang-gate.sh` and the
    coverage report's suite build pin `SWE=bundled`, because they
    must read the same on every machine and CI compiles the vendored
    files. Measured: `about-swiss` 9 of 9 linked (also under
    `astrolog-qt-asan`), and the whole suite 6387 passed, 0 failed,
    against the bundled build's 6384 -- the three are the linked
    form's extra checks. One run of the linked suite failed an
    Object Selections Tab-order check while two builds ran beside it;
    alone and in a quiet rerun it passed. `-v =b0` text charts for
    1971, 1600, 2090, -500 and 1776 are identical to the second
    between the two builds; the fork's sub-arcsecond changes do not
    reach a printed digit there. `ldd astrolog-qt`: `libswe.so =>
    /usr/local/lib/libswe.so`.

286. **Ephemeris Settings: pick one ephemeris, set it up, Test it.**
    2026-10-24, from the maintainer: "I'd expect I could select one
    ephemeris, and when I select it from the list, I get the options for
    that ephemeris plus a button to test it ... i dont need a fallback
    order." The dialog had been built around the chain instead, and a
    review against that expectation found four things wrong with it, in
    both builds:

    - *Two controls for one setting.* The list and a comma-separated
      "Fallback Order" field both wrote `-bE`; a pick only rewrote the
      field's first token, and the dialog opened with the focus in the
      field. **The field is gone.** OK writes the one source picked; a
      settings file with a chain is pointed out on open ("OK keeps only
      the ephemeris selected here"). `-bE a,b` itself is unchanged.
    - *Connect tested nothing.* Every local source's `State()` is a
      constant "ready", and "available" means compiled in, so it said
      `swiss: ready` with no ephemeris on disk. It also read the settings
      in force rather than the ones typed, and never started anything.
      **Test** (`dbEp_ct`, same id) calls `FEphTestSource()` in ephem.cpp,
      shared by both builds: the picked source ALONE, through the chain
      walk with a one-source chain, for the Sun, Moon and Chiron at the
      chart's moment, with the values on screen put into force around the
      call and restored after (the server connection is dropped on both
      sides, so it connects to the address typed and the next cast to the
      one in force). Warnings raised meanwhile go into the result through
      `SetWarningCapture()` (general.cpp) instead of a box per body.
    - *A pass that is not one.* With no files the Swiss library still
      answers the Sun and Moon -- from Moshier, successfully (upstream,
      and the fork with `SWE_FALLBACK=1`) -- so "did positions come back"
      passes a selection with nothing on disk. `FSwissPlanet()` now
      notes when the ephemeris that answered is not the one asked
      (`FSwissEphSubstituted()`), and Test calls that "Does not work".
      Chiron is reported but not required: Moshier has no asteroids.
    - *Swiss had nothing to configure.* Its one setting -- where its
      files are -- was in no dialog on either build. `CEphDialogRowsOf()`
      gives Swiss and JPL an **Ephemeris Folder** row (`-Yi1`, at
      `iepRowPath`, one past the parameter table) before their own
      parameters. Values typed for one source survive looking at another,
      and OK writes all of them.

    Two messages got their reason on the way: Prometheia's start failure
    reached the walk only as "attempted nothing" (it now calls
    `SetEphSubmitWhy()`), and the server's status said "not connected"
    for a typo and a dead server alike (it now carries the connection's
    own error, which About shows too).

    *Net.* `ephemeris-dialog` rewritten: 35 checks, including Test on a
    folder with no files (with every other `-Yi` set aside) and Test then
    Cancel leaving the settings in force. Falsified: with
    `FSwissEphSubstituted()` never set, the empty folder reads "Works"
    and the check fails; with Test not restoring `-Yi1`, the
    Cancel check fails. Measured by probe against a live `astrolog-ephd`:
    the server's Sun, Moon and Chiron equal the local Swiss files' to the
    printed second.

    *Closed with a reason: the menu letter.* Driving the Windows build
    under Wine (`tools/scenarios/win-ephem.txt`, new) found that
    Setting / "E&phemeris Settings..." shares `p` with "&Planetary
    Moons", so Alt+S, P opens the moons submenu. Not fixable by moving
    the `&`: all thirteen distinct letters of "Ephemeris Settings" are
    already other Setting items' mnemonics, every one of them
    upstream's, and moving one of those breaks a Windows user's muscle
    memory, which is what `rc_mnemonic_audit.py` exists to prevent. The
    item stays reachable by the arrow keys, which is how the scenario
    opens it; under Wine Test reads "Works: Sun 26Sco47,
    Moon 16Sag09, Chiron 9Ari48", the chart's own Sun and Moon.

287. **Ephemeris Settings, every source driven with its real data.**
    2026-10-24/25. The maintainer, on item 286: "the dialog seems broken
    and half baked", and "EVERY OPTION, EVERY VALUE, TESTED IN THE UI AND
    IN CODE AND WITH THE ACTUAL EPHEMERIS". Driving each source against
    its own files -- de431.eph, Prometheia's DE440/DE441 kernels and
    small-body catalogue, a live `astrolog-ephd` with tokens, Horizons --
    found these, each fixed with a net that fails without the fix:

    - *The JPL File field was read by nothing.* `-bP jpl.file` was
      stored, saved and shown, and Swiss never heard of it.
      `SwissEnsurePath()` now hands it to `swe_set_jpl_file()` while JPL
      is in use, with its folder on the search path; a bare name is
      looked for in the folders. Then a second fault behind it (found
      2026-10-25): Swiss keeps the JPL name it was last given across
      casts that never open JPL, and the program's record was updated by
      those casts, so a wrong name once, then any ordinary cast, and the
      right file was never opened again until a restart. The record is
      now kept only while JPL is in use and the name handed over every
      time the path is set up. Net: the real-data leg runs exactly that
      sequence (sabotaged, it reads "de431.eph is not in the folders
      searched" with the file in `-Yi6`).
    - *JPL Horizons cast the nodes at 0Ari00'00"* (the maintainer, 10-25)
      and warned that every body did. Upstream's Horizons selection
      (`nSwissEph` 3) fetched the bodies Horizons has a target for and
      computed the rest -- nodes, Lilith, Uranians, most asteroids --
      with `FSwissPlanet()` under `SEFLG_JPLEPH`; the legacy spelling's
      chain says so ("horizons,jpl"). The dialog writes "horizons" alone,
      and that chain had nothing for the rest. `FEphSubmit()` now leaves
      the geocentric head out of the residue's chain and, with nothing
      after it, asks "jpl" -- which falls back to the Swiss files and
      Moshier as upstream's call did. The warning now needs BOTH halves
      to have answered nothing. Horizons shows the Ephemeris Folder row,
      since the rest comes from there. Net: `JPLCachePutTest()` (io.cpp,
      QTTEST) fills the reply cache for the exact URLs a cast builds, so
      the `horizons` group casts through Horizons alone with no network;
      sabotaged, it reads the node as 0 and reproduces the maintainer's
      warning word for word. The comment there that "no offline test can
      exercise" the routing end to end is no longer true.
    - *The same question of the server, answered no.* The dialog writes
      "server" alone too, where the legacy spelling was "server,swiss",
      and the live-server group only ever cast "server,swiss" -- anything
      the server left unanswered was filled in by Swiss and diffed to zero
      -- with the Uranians and custom slots set aside. A whole chart
      through "server" alone against `astrolog-ephd` is now compared with
      the Swiss files' cast, every object, bit for bit, under nrvate.as
      too: identical. Pointed at a dead port, the same leg reads 11
      objects at zero and 12 differing, so it does see the server.
    - *Every Horizons download read "Download cancelled."* with popups
      on: `QProgressDialog::closeEvent()` emits `canceled()`, so closing
      the progress dialog after a finished fetch cancelled it.
      `FGetUrlQt()` disconnects first. The suite runs with popups off and
      never makes the dialog, so only Test in normal use could see it.
    - *Prometheia failed in silence.* A missing ephemeris left its state
      "connecting", and a cast withholds the "no source could answer"
      warning while a source connects -- so every body read 0Ari00'00"
      with nothing said. `NEphPromState()` now answers ready, closed or
      failed, never connecting. Net in `TestEphNoSourceQt`.
    - *Prometheia's Moon at the year 1000 depended on what ran before it*
      (5.7", the maintainer's report, confirmed with the Swiss fork's
      session): the ΔT hook took whatever tidal term Swiss had last
      loaded. It now sets the term of the DE file the engine opened around
      the one call. Net in the `prometheia` group, which failed 5.7434"
      before.
    - *A mouse click did not pick a source.* `QListWidget` makes the row
      current before it selects it, so the dialog's handler saw the old
      selection; it listens to `itemSelectionChanged` now. Net: a click
      on JPL must show JPL's rows (sabotaged, it shows Swiss's).
    - *Browse on the folder froze for minutes* under nrvate.as: opened
      inside /swe, the picker read all 887,000 entries. It opens on the
      parent with the folder selected, as Windows' folder picker shows
      it, and a picked path is shown from its start.
    - *Moshier had no folder row* though every asteroid under it comes
      from a Swiss file there; with none, Test says "Works, except for
      Chiron". *Matrix* reports its own positions rather than "nothing
      can be missing", computed into the chart's arrays and put back;
      *None* says it computes nothing. An *unavailable* source (the
      Win32 build's server) shows its reason, no rows, and OK disabled.
    - *Test's time read 19:00 for 19:01*: the hours were truncated.
      Rounded to the minute now; the group pins its chart at 19:01 UT.
    - *Words.* Every source's description rewritten to say what it is;
      an empty field greys its default ("empty: de431.eph") with the
      sentence in its tooltip (Windows: the line under the rows while it
      has focus); Swiss's "file not found in PATH" becomes "X is not in
      the folders searched", followed by the folders, by name.
    - *Prometheia's rows read as two names for one thing* (the
      maintainer, 10-25: "ephemeris folder then ephemeris file is
      confusing", and of "empty: a DE440 file in the folders",
      "what??!!?"). The folder row was the Swiss folder and only fed a
      search the dialog never showed. Prometheia now has no folder row;
      its files are labelled by what they supply -- "Planets, 1550-2650"
      (DE440), "Planets, Other Years" (DE441), "Asteroid Catalog",
      "Asteroid Perturbers" -- in that order, and an empty field names the
      file the search finds ("empty: uses linux_p1550p2650.440", the full
      path in its tooltip) or what is missing ("empty: none, so 1550-2650
      only"; "empty: asteroids within 100 years", which is what no
      perturber kernel means). The JPL File field says "empty: uses
      de431.eph" or "empty: de431.eph, not found" the same way
      (`FSwissFindFile()`), and Prometheia's failures name the file in the
      same words ("the planets file '...' was not found"). The label
      column is 90 dialog units, from 80, for "Planets, Other Years:".
      The Win32 build draws no cue banner at all -- it has no common
      controls 6 manifest -- so there the text is the line under the rows
      while the field has focus, as before.
    - *Where the settings file put it* (the maintainer, 10-25: "gets
      shoved in a weird place"). `-bE` sat among the display flags with
      its comment on the line after it, the `-bP` lines between that and
      a second comment, and the folders it reads 70 lines further down.
      It is a section of its own now, "EPHEMERIS (Setting / Ephemeris
      Settings)", just above FILE PATHS: `-bE` with the keys this build
      has beside it, then each set file, server or token with the
      dialog's own label as its comment, in the dialog's order -- and,
      last, any parameter for a source compiled out of this build, which
      is written back rather than dropped. Proven by a save, a reload of
      that file alone casting 1700 (catalog and perturbers both needed),
      and a second save byte-identical, with a path holding a space and a
      token holding a ";".
    - *Bare mnemonic letters.* Windows acts on an underlined letter
      without Alt in a dialog whose focus is on a button; the port did
      only for buttons, so "e" did not reach the list. Labels with a
      buddy now do too.

    - *Two faults in the suite itself, found on the way.* The new folder
      Browse leg raced Qt's deferred preselection -- the picker writes the
      selected folder's name into the name field when the folder has
      loaded, over a path typed before that, one run in eight; the leg
      now waits for the preselection and asserts it (sabotaged, it
      fails). And one full run under nrvate.as segfaulted in
      `file-pickers`, inside `QFileSystemModel::parent()` during a queued
      row removal, in Save Chart's warning box: the group's probe picker
      lived on across the deletion of the folders typed into it and that
      box's event loop, on a box another session's build was churning
      /tmp on. Not reproduced -- 32 targeted runs, with and without a
      churned private TMPDIR, and 120 probe rounds of delete-under-a-live-
      model -- so the fix removes the precondition rather than claiming a
      cause: the probe picker is deleted before the folders and before
      Save Chart.

    The Win32 dialog was rewritten to match: five rows, cue banners, a
    folder picker opening at the folder, double-click on a source as OK,
    the dialog held still during Test. Driven under Wine
    (`tools/scenarios/win-ephem.txt`) and the Qt one through a real X
    server (`tools/scenarios/ephem-keys.txt`, new: Alt+T, Alt+E, Down,
    Escape). `ephemeris-dialog` runs every source's rows, placeholders and
    Test, the keys, the mouse, Browse, and what OK writes surviving the
    settings writer; its real-data legs skip, saying so, without the
    files, and `-Yi4`/`-Yi5`/`-Yi6` on the command line bring them in.

288. **One Swiss Ephemeris again: the vendored copy, in every build.**
    2026-10-25. Item 285 is undone. The maintainer is coupling this fork
    to Ephemeris Prometheia (the default source, a required checkout) and
    keeping Swiss as a selectable source only. A second Swiss -- the
    installed thread-safe fork, linked by the four Linux Qt makefiles when
    it was usable -- bought nothing in that arrangement and cost two
    things that had already bitten:

    - *It was never the build you thought.* "Usable" needed the fork's
      INTERNAL headers (calc.cpp and the shared sidereal-plane, star-orbit
      and node-rate headers call `swi_precess()` and four more, which the
      fork exports with a context argument), and the fork installs only
      its public ones, so they came from its checkout, whose version had
      to equal the installed one. On 10-24 the fork was installed as ts.20
      with the checkout still at ts.19: every Linux Qt build dropped back
      to the vendored copy with a one-line make warning, and every binary
      in the tree was bundled -- `ldd` showed no libswe -- while the plan
      said they linked it.
    - *Two Swisses on one machine.* The console `astrolog` was always the
      vendored copy, so the two Linux binaries could compute with
      different code, and neither was what the Windows and macOS releases
      ship (always vendored: no fork on those runners).

    Installing the internal headers from the fork was weighed and dropped
    (the fork's main takes changes by PR; its session was told and holds
    nothing for it). Reverted as the exact reverse of da9a57c's diff for
    the nine build and tool files, none of them touched since; calc.cpp,
    qttest.cpp and qtdialog.cpp by hand where later commits had moved
    them. *Net:* calc.cpp preprocessed under the test build's flags is
    identical, line for line, to what the bundled build compiled before
    (the `#else` branch is the new text), so the shipped arithmetic did
    not move; `about-swiss` (back to "built into <executable>"),
    `about-version` and `oracle` 603 passed, 0 failed, under nrvate.as;
    the warning gate, clang gate, stale-object and system-header checks
    clean; `ldd astrolog-qt-test` names no libswe.

289. **The Swiss server goes; every route into a v4 engine asks one
    question.** 2026-10-25, the maintainer: "jettison the astrolog-ephe
    server, we now have promethia support", and of the two routes into
    Prometheia, "we want the library calls to take the same path right?".

    *What went.* `astrolog-ephd` (`ephsrv/eph_srv.cpp`, 4,300 lines), its
    cache header, the vendored uWebSockets and uSockets, `ephsrv/deploy/`,
    the smoke test, `Makefile.ephsrv` and `make ephsrv`, and the 25 tools
    that only made sense against it -- golden, soak, cache, bench, robust,
    tls, ops, limits, rates, image, blindspots, load, fork, serve, houses,
    the app demo, the sidereal-plane and node-frame probes and fits, and
    the two-daemon star-rate grader -- with their `ci-selftest.sh` and
    `check.sh` lines. Their plans carry a retirement banner and are history.
    *What stays*, because something still reads it: the `server` source;
    `ephsrv/ephproto.h`, `conformance/`, `registries.json` and
    `houses-rows.tsv`, at the same paths, since Prometheia's scheduled
    checks read them from this tree; the shared sidereal-plane, star-orbit
    and node-rate headers calc.cpp compiles; `eph_wsclient`, a v4 client
    for any server, now `make eph_wsclient`; `tools/ephsrv-prometheia.sh`,
    `tools/crosstest-prom.sh` and the house-point grader.

    *The live tests, against prometheiad.* `ephem-server-live` and the
    Ephemeris Settings token leg started this tree's server and compared
    bytes with the local Swiss cast, Swiss being on both sides of the wire.
    They start `prometheiad` now (`FPromdArgsQt`: the checkout
    `PROMETHEIA_HOME` names, compiled into the test builds, over its own
    kernels), and every cast has two oracles: the local Swiss cast to the
    cross-engine bounds, and Prometheia's library on the daemon's own
    three files to the BIT. The second was measured before it was trusted
    -- tropical and sidereal 1990 casts bit-identical over every served
    body -- and it is what the client's own legs needed: the nested cast,
    the window cache, animation, reconnecting and wss had been skipped
    against any foreign server, and now run. The ephemeris-edge leg
    stages the daemon's own edge, read from its declared coverage
    (`JdCoverageMinSrvTestQt()`), not the bundled Swiss files' 1800.

    *What that found, the day it first ran* -- none of it visible before,
    because nothing had held one route into Prometheia to the other's bits:

    - **A Mars-centred chart, 6-18" apart.** The library route had its own
      Swiss-to-v4 translation, which asked a planet-centred chart for
      every correction; Swiss's `swe_calc_pctr()`, reached with the
      heliocentric bit set, applies light time alone, and the server route
      (`ProfileFromSwiss()`) asked that. The 6-18" was the aberration of
      Mars's own motion. Prometheia's session confirmed their library and
      server agree with each other for the same question.
    - **Vulcan, refused on every cast.** The server route named a
      fictitious body by its A.15 token, which prometheiad does not define
      for Vulcan; the library route sent its elements. Every cast warned,
      re-asked, and missed the window cache -- 20 of the client legs'
      failures under `-i nrvate.as`, which enables Vulcan.
    - **Delta T before 1955.** The server route stated a Delta T paired
      with the LOCAL Swiss's lunar tidal term (DE431's -25.80"/cy^2), the
      library route with the engine's own (DE441's -25.936): 0.0375 s at
      1900, 0.022" on the Moon, quadratic back from 1955. Prometheia's
      session agreed in principle to an optional WELCOME value per
      coverage span naming the term; no primary source states one for
      DE440/441 (Park et al. 2021 calls it implicit), so their daemon will
      send it absent, and the client ASSUMES DE441's term for a server,
      recorded as an assumption in `JdeSrvQt()`.
    - **A scenario that never asked what it said.** The custom-object
      scenario put Jupiter's perihelion in custom slot 0, which IS Vulcan's
      index; under `-i nrvate.as` seorbel.txt names Vulcan, so the
      perihelion never went on the wire there. Under `-Yi1 ephem` it did,
      and the MEAN perihelion was 587.6" apart -- Swiss's mean elements
      against Prometheia's DE440 fit, a definitional difference. The
      scenario asks the OSCULATING one now, to its own bound (0.97"
      measured, 1.3" held), the exact oracle holding it to the bit.
    - **A settings test 3c8f294 broke.** `ephem-server`'s settings-file leg
      compared whole lines, and since that commit every ephemeris line
      carries its label as a comment. Not run in that commit's
      verification; it compares what comes before the comment now.
    - **The folder Browse check, one run in seven of the combined set.**
      Item 287's fix waited for the picker's preselection before typing;
      the selection can write the name field a second time, and the accept
      in the same tick then returned the preselected folder. The helper
      types on one tick and accepts on a later one, once the typing has
      stayed (`FEphBrowseQt`). Ten runs of the Browse groups and two of the
      combined set clean after it.
    - **On Prometheia's side, reported with a C reproduction:** a catalog
      body asked within about 115 days of the planets file's start fails
      (the integrator reaches 2.8 days before it), and after that the body
      fails at EVERY instant for the engine's life -- Chiron, Pholus and
      Ceres alike at 1990 and 2100. The edge leg triggers it, and under
      `-i nrvate.as`, which casts the catalog asteroids, the library then
      fell back to Swiss for Chiron while a freshly restarted daemon did
      not: the 0.19" in the reconnect, five-objects and wss legs. Open on
      their side, then fixed there the same evening (f94fd56): the
      perturber tables were one per engine with a sticky failure flag, so
      it was every catalog body, not one. Against it the four checks pass.

    *One translation.* `ephreq.h` was already documented as "the one
    translation, shared by every transport", and two transports bypassed
    it. It holds `FEphV4FromSwiss()` now -- one Swiss call as a v4 profile
    and object, a fictitious body as its ELEMENTS (kind 4, the ones Swiss
    reads: seorbel.txt, else the stock set), so a user's edited file is
    the body every engine computes -- and `RDeltaTV4Sec()`, the one Delta
    T. The query translation, the server route's own cast loop and the
    library all call them; the library builds its question with
    `CEphRequestFromQuery()` and computes from that `eph::Request`, so the
    only difference between the two routes is the transport. The element
    code moved out of the plugin's `#ifdef PROMETHEIA` (it uses nothing of
    the library) behind `FEphElemGet()`. The Hamburg points go on the wire
    as elements too; they were bit-identical either way.

    *Net.* `ephem-server-live` 151 passed, 0 failed under both `-Yi1
    ephem` and `-i nrvate.as`, the 1900 scenario to the bit, against
    Prometheia f94fd56. The ephemeris groups together (horizons,
    ephem-server, ephem-server-live, ephem-registry, ephem-no-source,
    prometheia, oracle, ephemeris-dialog, about-swiss): 1336 and 1335
    passed, 0 failed. Sabotaged and seen to fail, each reverted by its
    exact string: a 1e-13 degree error in the library's row (22 checks,
    every one the exact oracle's -- the bounds cannot see it); the server
    route's Delta T back on Swiss's own term (the 1900 scenario and the
    1550 edge); a fictitious body back to its token (Vulcan's warning,
    the window cache, animation). `make check` clean, the suite 6484
    passed. Console, Qt, Win32, wcli, Qt6, `eph_wsclient` and
    `ephproto_test` build with no warning.

290. **Prometheia is a submodule, compiled into every product build**
    (2026-10-25). The first step of coupling this fork to Prometheia,
    the maintainer's decision of the same day: a required checkout, then
    the default source, then its data shipped in the tree and the
    installers. This is the first.
    - **What it was.** The plugin was an optional pkg-config dependency,
      found on this machine (the sibling checkout's `build/prometheia.pc`)
      and nowhere else, and on Linux only. Every build anyone else made,
      and every release, had no Prometheia in it at all.
    - **What it is.** `prometheia/` is a submodule
      (`https://github.com/nrvate/ephemeris-prometheia.git`, branch
      `initial`, which is where Prometheia works; GitHub's `main` is an
      older commit). `Makefile.prometheia` includes the library's own
      makefile fragment (`embed/prometheia.mk`, embed contract 1), which
      reads `embed/sources.txt` and compiles it with the flags its numbers
      depend on (C++20, `-ffp-contract=off`) and never with this tree's.
      It stops, naming `git submodule update --init`, when the checkout
      is missing, and refuses a contract it does not know.
      - Each product makefile builds its own copy under
        `$(OBJDIR)/prometheia` (`obj-prometheia` for the console build).
        The object names are generic, two makefiles under one
        `make -j4` would race on a shared archive, and the sanitizer
        builds instrument theirs. 6.3 s at `-j4`.
      - `PROMETHEIA_HOME` stays, for a different thing: a full checkout,
        with the daemon built and the kernels fetched, which the live
        server legs start `prometheiad` from. The submodule has neither.
    - **`override` on both additions, and what that found.** A variable
      on make's command line silently beats a makefile's `+=`, and
      `tools/asan-sweep.sh`, `ubsan-sweep.sh` and `coverage-report.sh`
      pass `CPPFLAGS=` and `LIBS=`, and `tools/warning_audit.py`
      `CPPFLAGS=`. Each of those builds had compiled the plugin out. The
      first warning audit with it in named `NNaifFromSwiss()` unused:
      dead since item 289 sent every route through `ephreq.h`. Its
      comment recorded a fix (an upper bound that made Eris and Haumea
      fall back to Swiss), so the live mapping (`NaifFromSwissBody()`)
      was checked first: it maps every number up to about 21 million.
      Removed.
    - **Windows.** `tools/msvc-build-qt.cmd` reads the same source list
      and compiles it as C++20 under MSVC's default `/fp:precise`, which
      makes no contractions from Visual Studio 2022 on. zstd comes from
      the runner's vcpkg, `x64-windows-static-md`, named by `ZSTD_DIR`, so
      no DLL ships. Prometheia's `EMBEDDING.md` says it has **never** been
      built with MSVC or Apple clang, so the release dry run is that
      library's first build on both.
    - **macOS.** `tools/ci-macos-zstd.sh` builds zstd 1.5.7 from the
      release tarball, SHA-256 written in the script, for the job's
      deployment target, as a static archive. Homebrew's is built for the
      runner's own macOS. Proven on Linux first: 6 s.
    - **Linux.** `libzstd-dev` or each distribution's name for it, in
      README.md and `tools/build-check.sh`, whose README cross-check
      agrees. `git archive` leaves a submodule out, so `build-check.sh`
      and `ci-differential.sh` extract it from the commit the tree
      records. The differential fetches a base's older pin if it must.
    - **The catalog's name.** The same day Prometheia refreshed its catalog
      (`sbdb-full-20260916.epm` replaced, and removed, by
      `sbdb-20260916-refresh-20261025.epm`), and four places here named
      the old file. The suite and `tools/ephsrv-prometheia.sh` take the
      newest `sbdb-*.epm` in the checkout now (`StrPromCatalogQt()`).
    - **Unchanged:** the default source is still Swiss, and nothing is
      shipped yet. The Win32 oracle (`Makefile.win`, `Makefile.wcli`) stays
      Swiss-only by design, and `ephprom.cpp` compiles to nothing there.
    - **What the first release dry run found** (run 40248892354, at
      0ab1cb5). All three platforms failed, and each failure was real:
      - *Linux: the console build compiled `ephprom.cpp` against an
        installed Swiss header.* `ephsrv/ephswiss.h` said `"swephexp.h"`,
        and the console build passes no `-I`. So the search went past
        `ephsrv/` to `/usr/local/include`, where this machine has the
        thread-safe fork. The runner has none, and failed. The same class
        as the qt.25 dry run's, by a road `tools/system-header-check.sh`
        never walked: it checked only makefiles adding `-I ephsrv`. The
        include is `"../swephexp.h"` now, which no `-I` order can redirect.
        The check gained a leg preprocessing `ephprom.cpp` under the
        console's flags, with a selftest decoy. Put back to the old
        include, the leg fails naming `/usr/local/include/swephexp.h`.
      - *Linux: Prometheia's `src/frames.cpp` uses `uint8_t` without
        `<cstdint>`.* GCC 11's library includes it transitively and GCC 13's
        (ubuntu-24.04) does not. Reproduced in an `ubuntu:24.04` container:
        15 errors in that file, none in the other 13. Reported to their
        session; the pin moves when their fix is pushed.
      - *Windows: a zero-size array.* `rgszEphSrcFuture[]` in `ephem.cpp`
        lists the keys of sources not compiled in, and with both JPLWEB and
        PROMETHEIA it is empty. GCC accepts that as an extension; MSVC
        refuses it (C2466). It ends in NULL now, as does the suite's copy,
        which the Windows test build would have hit next. **MSVC compiled
        all 14 Prometheia sources**, the library's first build with that
        compiler, with only C4996 deprecation warnings.
      - *macOS: `tools/ci-macos-zstd.sh` did not parse.* macOS's `/bin/sh`
        is bash 3.2, which read an apostrophe inside a `${VAR:?message}` as
        an opening quote. It is a plain `if` now.
    - **And one found by counting.** After those fixes the suite ran 6,329
      checks, green, against 6,484 before. Once a make variable has been
      modified with `override`, every later plain `+=` to it is ignored.
      So the three test makefiles' `CPPFLAGS += $(PROMETHEIA_TEST_FLAGS)`,
      after `Makefile.prometheia`, had done nothing. With no
      `PROMETHEIA_HOME_DIR` the live server group skipped: "no prometheiad
      to start ("")", 151 checks. The earlier 6,484 had passed only because
      `qttest.o` predated the change. Those lines are `override` too, and
      `make check` now requires the path in the built test binary ("test
      build has PROMETHEIA_HOME"): 0 occurrences in the broken binary, 1 in
      the fixed one.
    - **The third dry run was green on all three platforms** (run
      40252873055, at fae7d99), after two more fixes. The Windows test link
      needed `JPLCachePutTest()`, which `io.cpp` defined under QTTEST
      while the Windows build compiles the core once, without it. And
      `tools/ci-deps.sh` now bounds apt: the second run's Linux job sat 24
      minutes in one stalled download and was cancelled.

291. **Prometheia is the default source, and its data ships in `ephem/`**
    (2026-10-25). The second and third steps of item 290's coupling.
    - **What ships.** The maintainer's choices, made over the day:
      - JPL's DE441 cut to 1900-2100 (`linux_p1900p2100.441`, 18.6 MB),
        not DE440. The two are practically identical for the planets
        there, and DE441's longer span is what further cuts come from.
      - Its 16-asteroid kernel SB441-N16, cut to the same years
        (`sb441-p1900p2100.bsp`, 7.6 MB). It was named `sb441-n16-...` until
        "empty: uses" plus that name measured 421 px in a 408 px field at
        the maintainer's font.
      - `astrolog-bodies.epm`, 13,808 bodies in 1.3 MB:
        - every numbered asteroid 1-10000;
        - everything JPL lists with aphelion beyond 7.5 AU and orbit
          condition code U <= 4;
        - cut from Prometheia's refreshed catalog,
          `sbdb-20260916-refresh-20261025.epm`.
      - The U cut was measured, not assumed. Prometheia propagated the full
        covariance of 56 bodies across U 0-7 (1-sigma, worse end of
        1900-2100):
        - U 3 at most 3.8';
        - U 4 at 2'-7', with one centaur at 51';
        - U 5 at 7'-89';
        - U 6 from 35' to 32 degrees.
      - The cheap estimate, sigma_n times the time from the arc, was within
        2x for U <= 4 and up to 9x low beyond it, so it could not decide the
        cut on its own.
      - Left out by rule: bodies with no U (the near-parabolic A/ objects),
        Pluto (DE441's), and 16 MPC-orbit bodies newer than the catalog.
        Their soln_date is null, so Prometheia's refresh cannot select them.
      - `ephem/astrolog-bodies-*.txt` list the four groups by H, largest
        first: the main belt, and the named, numbered and unnumbered distant
        bodies. Sizes are Johnston's measured values where he has them,
        attributed in each header. JPL's diameters for these bodies are
        mostly from 1998-2002 (Varuna 900 km, against 668 since Herschel).
      - Names are JPL's only. astromcp's tables carry the maintainer's own
        unofficial names (Apsu for 523671, Triptolemus, Philyra, Maat,
        Pylenor); a word-bounded search finds none of them in the tree.
    - **Proved before it went in.**
      - Every one of the 13,808 designations and 9,148 names resolves in the
        shipped files to the same SPK-ID as in the full data, Geyagugv's
        2026-10-19 name included.
      - Every 20th body answers bit-identically at 1901, 2026 and 2099:
        2,073 answers.
      - The same check run against the 09-16 cut of the named group fails,
        on Quaoar's re-solved orbit and on Geyagugv's missing name.
    - **The tools.**
      - `tools/bundle-bodies.py` rebuilds the catalog and its listings from
        two SBDB queries and Johnston's list, and `--research` writes every
        distant body.
      - `tools/cut-ephemeris.sh` cuts other spans. It recreated the shipped
        pair byte for byte.
      - `tools/prometheia-tool.sh` builds Prometheia's own cutters from the
        submodule against `obj-prometheia/libprometheia.a`, so neither tool
        needs a Prometheia checkout.
    - **The plugin finds the files with nothing set.**
      - Each empty field has a default list, widest first and ending with
        the shipped file:
        - planets: `linux_p1550p2650.440`, `de440s.bsp`, then the cut;
        - perturbers: `sb441-n16.bsp`, `-de440span`, then the cut;
        - catalog: `astrolog-bodies.epm`.
      - The search covers the program's own `ephem/` after the `-Yi`
        folders, whatever `-Yi` says. `nrvate.as` names `/swe` three times,
        and under it the engine found no planets file at all.
      - The planets field is "Planets", not "Planets, 1550-2650". Each empty
        field names the file it found, and each short text fits the field
        at the maintainer's font, which the suite measures.
    - **The default chain is `prometheia,swiss`** (`SzEphSourceDefault()`,
      PROMETHEIA builds; the Win32 oracle keeps `swiss`), and
      `astrolog.as` says so. Swiss answers what Prometheia cannot: a date
      outside 1900-2100, a body the catalog lacks, a moon.
    - **`=b` used to replace any chain with `swiss`.** Every legacy `-b`
      spelling re-derived the chain from a three-field shadow, and that
      shadow says {files, 0, -} for `prometheia,swiss`, `swiss` and
      `swiss,moshier` alike. So the `=b` every settings file carries
      (`nrvate.as` included) cast from Swiss alone, and an explicit
      `-bE swiss,moshier` read before it lost its fallback. Two fixes:
      - a spelling that leaves the shadow where the chain already had it
        changes nothing;
      - "files on, no backend" means the default chain, not the literal
        `swiss`.
      Five checks in `ephem-registry` cover it. Put back to the old
      behaviour, four of them fail. Their first draft read
      `us.szEphemSource` in the same argument list as the call that frees
      it, and printed freed memory; the call comes first now.
    - **A leg that could no longer be set up.** "Ceres from a catalog with
      no perturbers is refused" relied on an empty perturbers field meaning
      none. With the kernel shipped and always found, no configuration
      Astrolog has can lack it. The leg now asks the case that is real:
      Ceres in 1850, before the shipped years, is refused as outside the
      coverage, and the chain hands it to Swiss.
    - **Packaging.** Both installers already copy all of `ephem/`.
      `ci-verify-package.sh`, `qt_windows_dist_audit.py` and
      `package-macos.sh` counted `.se1` files, so a package missing the DE441
      cut would have passed all three. Each requires ephem/ file by file
      now, and `ci-selftest.sh` gained "the Prometheia body catalog
      missing", which must fail. `.441`, `.440`, `.bsp` and `.epm` are
      binary in `.gitattributes` and in `line_endings_audit.py`'s SKIP.
    - **Counts.** The suite runs 6,621 checks, against 6,484 before. The
      `prometheia` group's engine legs, which skipped under both
      configurations all along (no DE440 on either search path), run on the
      shipped files now.

292. **`make install` is a real install** (2026-10-25). The maintainer
    wanted the bundled data "put in the right place by make install on
    unix-like systems". Until now the target wrote two wrappers that ran
    the checkout's binaries by absolute path, and those stopped working the
    day the checkout moved.
    - **The layout.** Binaries go to `$PREFIX/bin`. The data goes to
      `$PREFIX/share/astrolog`, the same list the Windows package ships
      (`ephem/`, `font/`, `icons/`, the `.as` files, the help, the icons).
      The desktop entry and hicolor icons stay where they were. A
      reinstall replaces `share/astrolog` whole, so a file a newer version
      renamed does not linger beside its replacement. Uninstall removes it,
      behind a guard that the path ends in `/share/astrolog`.
    - **`GetDataDir()`** (io.cpp) is how the binary finds that directory:
      - its own directory when that holds `ephem/`: the checkout, the
        Windows package, the macOS app;
      - otherwise `../share/astrolog/` when that holds `ephem/`;
      - otherwise its own directory again, so a stray copy behaves as it
        always did.

      Relative `-Yi` paths resolve against it, and so do Prometheia's
      `ephem/` search, Swiss's path, the Qt fonts, the icons and the
      dialog icon (`StrDataDirQt()`). `FileOpen()` looks there LAST, after
      the working directory and the `-Yi` paths, so a user's own
      `astrolog.as` (the Save dialog offers the working directory, which
      is `$HOME` for a menu launch) beats the shipped one, which only root
      can edit.
    - **A bare name on PATH had no directory at all.** `GetExeDir()` took
      `argv[0]`, and for an `astrolog` typed at a prompt that is the bare
      name, so the directory came back `""` and an installed binary could
      find none of its data. The wrappers had hidden it: they ran the
      binary by absolute path. Non-PC builds now look the name up on PATH
      the way the shell did. The two Windows builds without `WIN` (the Qt
      product and WCLI, both `PC`) ask Windows for the module's own path
      instead, as `WIN` always has. An `astrolog` typed in a terminal
      elsewhere gave them no directory either. Every Windows run we have
      starts in the exe's own directory (the CI steps, and the Start Menu
      shortcut's "Start in"), so nothing could have shown it.
      `win-console-checks.sh` still passes, and WCLI run by bare name
      through `WINEPATH` from an unrelated directory computes Chiron.
    - **`astrlog3.ico` was in no package.** It is the planet every Qt
      dialog shows beside its title (`PixAstrologIconQt()`). Win32
      compiles it into the `.exe`, so the oracle never missed it, but the
      Qt build reads the file, and the Windows zip, the installer and the
      `.dmg` all shipped without it. All three ship it now, and
      `qt_windows_dist_audit.py` and `ci-verify-package.sh` require it.
    - **The nets.** `ci-assert-installed.sh` refuses a script outright,
      since every other check passes for the old wrapper while the
      checkout exists. It runs the binary from `/` by path and by bare
      name, and asks for Chiron twice: on the default chain, and of
      Prometheia alone (`-bE prometheia`). Each form was measured to fail
      for its own reason:
      - the old wrapper: "is a script";
      - the binary copied out with no data beside it: Chiron `0Ari00`;
      - the install with `astrolog-bodies.epm` removed: passes on the
        default chain, because Swiss answers Chiron, and fails on the
        Prometheia-only leg, which is why that leg exists.

      `ci-assert-uninstalled.sh` requires `share/astrolog` gone and
      `share` kept. `ci-selftest.sh` feeds both scripts those inputs. By
      hand, the Qt test build was installed and probed from `/`: data
      directory `…/share/astrolog`, all three icon sizes, the Astro font,
      Chiron computed by Prometheia alone. The same binary copied to a
      prefix with no data read none of them.
    - **A reason cut at 80 bytes**, found while doing this. A chain that
      cannot answer names why, and the reason travelled through
      `szEphSubmitWhy` and the chain walk's `szWhy`, both `cchSzDef`.
      Prometheia's "no planets file" text is about 150 characters, so the
      warning stopped at `linux_p1900p2100`, losing the `.441`, "was
      looked for" and the remedy. Those two buffers are `cchSzMax` now,
      and the composed reason, the warning and the Test's copy of the
      reason are `cchSzLine`, since two reasons can each run that long (the
      warning audit named the Test's 765 bytes on the first `make check`). `ephem-no-source` gives its missing
      file a path past 80 characters and requires "was not found" and the
      warning's tail. Put back to 80 bytes, it fails, showing the cut
      text.
    - **Seen, not caused: the planetary moons.** Under `-R1` the 27 moons
      and five planet centres read `0Ari00`, with one "sepm9401.se1 not
      found". Neither `ephem/` nor `/swe` has ever held a `sepm` file. The
      v4 codec already sends them to Prometheia as NAIF IDs (401…905,
      599…999), and Prometheia refuses them because it has no satellite
      data. JPL's satellite kernels are all type 2, which its SPK reader
      handles. Trimmed to 1900–2100 at native precision they come to about
      944 MB: Proteus 292 MB, Phobos 117 MB. Prometheia has been asked for
      engine support and a refit judged by geocentric angular error. The
      maintainer set the limit: **5 MB for all the moons over the 200
      years**, or they do not ship.
    - **Prometheia measured it, and they do not ship.** It refit all 32
      objects in each moon's mean orbital plane, held to the error at the
      planet's nearest approach, and extrapolated from two years of JPL
      records. 1900–2100 comes to 169 MB at 0.1" and 51 MB at 1", against
      the 5 MB limit, so there is no moon file and no satellite loading. The
      planet centres would fit if each were answered as its barycentre:
      599–899 lie within 0.1" of theirs, and 999 is 2,132 km out. That would
      be a different body under the centre's name, so it is not done.

293. **What dry run 4 found** (2026-10-25, run 40255500296, on ad278f5).
    The macOS and Windows suites failed the same two `prometheia` checks:
    "a designation with no catalog is error 1" and "no catalog, no
    Chiron". The group set `fCat` from the catalog PARAMETER, filled in
    only when Prometheia's full `sbdb-*.epm` turned up through
    `PROMETHEIA_HOME`. That is true here and false on a runner. Since item
    291 an empty parameter means the shipped `astrolog-bodies.epm`, so the
    runner loaded a catalog while the test asserted it had none.
    - **The fix asks the engine.** `SzEphPromCatalogUsed()` (ephprom.h)
      names the catalog it resolved when it opened. The group, and the
      oracle's Chiron leg, which had the same read, set `fCat` from it
      after the engine opens. A local run with the checkout's catalog
      hidden reproduced both failures before the fix and passes after it.
    - **Three legs that skipped on every runner now run there:**
      - the Object Selections leg: every numbered body it offers, from
        Prometheia alone, to 1" of Swiss;
      - the oracle's Chiron, 0.034" from Swiss's file against the shipped
        catalog;
      - the Ephemeris Settings dialog's whole Prometheia block. That one
        had required the DE440 cut, which neither `make check` nor any
        runner has, so it was skipped on both. It is gated on the
        plugin's own default order now, so the shipped 1900–2100 cut
        qualifies. Its "no catalog: works, except for Chiron" leg became
        "an empty catalog field uses the shipped catalog, and Chiron
        works", since no configuration of this tree lacks a catalog.

294. **OK in Ephemeris Settings dropped the Swiss fallback, and dry run 5's
    audit crash** (2026-10-25).
    - **The dialog.** The maintainer opened Ephemeris Settings on an
      installed copy and read "Your settings name more than one source
      (prometheia,swiss). OK keeps only the ephemeris selected here." The
      dialog meant it: OK wrote `prometheia` alone, so years outside
      1900–2100 lost their Swiss answer. The default chain is no list the
      user made. `SzEphSourceForKey()` (ephem.cpp) writes the default chain
      whole when its head is the source picked, and
      `FEphChainBeyondDialog()` limits the note to a chain that is neither
      one source nor the default. Both dialogs use them; in Win32 they
      change nothing, since its default is `swiss` alone. Three
      `ephemeris-dialog` checks cover it, two of which fail on the old code
      quoting the very message the maintainer saw. The third, a user's own
      chain still being reported, passes on both.
    - **The audit.** Dry run 5 passed the whole Windows suite (6,469, with
      the Prometheia legs running on the shipped data) and then failed in
      `qt_windows_dist_audit.py`. The pass line still named `there`, a
      variable item 291's rewrite removed, so the script raised NameError
      exactly when nothing was missing. No local check had ever run its
      passing path. `ci-selftest.sh` now stages a complete Windows tree,
      which must pass, and the same tree without the body catalog, which
      must fail. Put back to the old line, the first case fails.

295. **Ephemeris Settings' Debug window** (2026-10-25, the maintainer: "a
    debug 'stats for nerds' sort of button ... on the prometheia page ...
    impress me"). A **Debug...** button beside Test, shown only on the
    Prometheia page, opens a live text report. `SzEphPromDebug()` in
    ephprom.cpp writes it, and the window refreshes it every second,
    keeping the scroll position. It covers:
    - the library version and ABI, the engine's state, and how long it
      took to open;
    - the built-in stars, the hypotheticals and where the fictitious
      bodies' elements came from;
    - each file in use, with its path, size and date, and whether the
      setting named it or the shipped default was used;
    - the years the planets files answer, from the library's own spans;
    - the search path in the order a bare file name is looked for, each
      folder marked if it is missing;
    - the chain, with the positions each source answered and how many of
      those were fallbacks (a tally added to `FEphSubmitChain()`);
    - the Delta T at the current chart, with the tidal term paired to it;
    - statistics since the start or the last reset:
      - casts and positions, the outcomes with declines by reason, and
        objects with no v4 form;
      - mean and slowest time per position and per cast, and positions a
        second;
      - counts and mean time by kind;
      - a catalog body's first position, which integrates its orbit,
        against later ones, which reuse the cached trajectory (about
        0.8 ms against 3.6 us);
      - p50/p90/p99 and a log2 histogram of time per position.
    - the last cast object by object: NAIF id, kind (planet, catalog, moon,
      centre, node/apse, hypothetical, star), time, 1-sigma, and which
      file answered, with sources as lettered references.

    The 1-sigma is asked for by the window itself, once per catalog body
    of the cast it shows, since a cast does not ask (it costs the library
    twelve extra integrations a body). Neither the shipped catalog nor
    Prometheia's full one carries covariance, so it reads "n/a" with a
    footnote saying why. Getting it would mean fetching JPL's `cov=mat`
    per body.

    Opened while the modal dialog is up, the window is that dialog's
    child, the only kind of window the user can then touch. When the
    dialog closes it moves to the main window and stays. It has Copy for a
    bug report and Reset Statistics. Five `ephemeris-dialog` checks cover
    it:
    - the button is on the Prometheia page and not on Swiss;
    - the window names the planets file in use;
    - it outlives the dialog;
    - a cast is counted, and the last cast names the Sun;
    - Reset zeroes the count.

    With the move to the main window disabled, the last three fail.

    The first version said "9290 named fixed stars", and the maintainer
    read it as the asteroid count. That number is the library's whole star
    namespace: 9,096 Bright Star Catalogue stars, 84 IAU-named stars
    beyond it, and the 110 Messier objects (Prometheia's docs/STARS.md).
    Most of them have no name, and the Messier entries are not stars. It
    now reads "stars and deep sky: 9290 built in: the Bright Star
    Catalogue, the IAU-named stars and the Messier objects". The asteroid
    catalog's own count is on its line under FILES, as "13,808 records"
    and then "13,808 distinct bodies". Those two differ when several
    catalogs are loaded, because a later catalog wins for a body two carry.
    The counts come from the C API's `prometheia_engine_catalog_count`,
    `_info` and `_bodies`, which Prometheia added at this window's request
    (653cd50; the submodule is pinned there now). The first version read
    the number out of a result's description with sscanf. The suite's
    window check requires the new label and both counts.

296. **An unnumbered body never reached Prometheia** (2026-12-12, the
    maintainer: "why does astrolog use swisseph instead of promethiea for
    SPK ID objects like 54667839?"). `NaifFromSwissBody()` (ephswiss.h)
    added 20000000 to every asteroid number and refused what passed
    Swiss's `ipl` bound, so a body whose number is already its SPK-ID had
    no version 4 form. Swiss answered it if it had an `.se1`, and it read
    0Ari00 otherwise, including the 2,559 unnumbered bodies of the shipped
    catalog. A number over 20000000 now goes as it is, on the library and
    server routes alike. Checks in `ephproto_test` and the `prometheia`
    group.

    2026 ED138 itself (54667839) is not in the shipped catalog, so it
    still needs a fuller one (`-bP prometheia.catalog`) to come from
    Prometheia; with the shipped one Swiss answers it, from its file.

297. **What five reviews of the Prometheia integration found** (2026-12-12,
    the maintainer: "any other holes?", then "verify all findings, fix what
    is obviously needing to be fixed").

    - **Planets ignored the zodiac offset** (`-s`, `-Ys`) from item 291 on,
      while cusps and stars had it, so every ayanamsa Astrolog spells as an
      offset from Fagan-Bradley was wrong. `FSubmitProm()` set the rows
      without it. No check saw it: the ones with the shipped data set the
      offsets to zero, and the live server group needs another project's
      checkout. `prometheia-casts` now casts 14 whole charts, each with
      different settings, and holds every column to Swiss.
    - Also in positions: M31 seen from a node or Lilith, natural Lilith,
      Pluto as 134340, mean nodes of small bodies.
    - **An optional file that would not open took the engine with it.** It
      costs what it holds now, and is said. A replaced file is reopened.
    - **A fallback was silent.** `EphNoticeCast()` and `FEphNoticeWalk()`
      (ephem.cpp) say it once per cause: the source selected could not be
      used and another answered, or it runs without one of its files. A date
      or body handed down the chain is normal and stays silent.
    - **"2010 KZ39" was asteroid 2010**: the parsers took the digits a text
      starts with. `FObjSelAsteroid()` looks names and designations up, and
      refuses what it cannot find. A body without an `.se1` was "???", was
      saved so, or kept the previous body's name. Star magnitude, the `-XE`
      date range and `-Z` had the same cause: shared core asked Swiss about
      a body Swiss had not answered.
    - **Packages** lacked the licences of what Prometheia brings
      (`third-party-licenses.txt`), `ephem/` was checked by count, and
      Chiron was asked of the default chain, where Swiss answers for a dead
      Prometheia. The settings round trip had been failing unseen.
    - **Nothing depends on a file outside the repository**:
      `tools/test-settings.as` replaces `nrvate.as` as the suite's second
      configuration.
    - The test build opens on no desktop unless `QT_QPA_PLATFORM` is named:
      an agent's run put the whole suite on the maintainer's screen.

298. **Ephemeris Settings, reviewed by driving it** (2026-12-12, the
    maintainer: "is everything working?"). Sources, fields and saving were
    right. Fixed:

    - A saved server address that does not parse hid the fields needed to
      correct it and disabled OK. The rows hide only for a source the build
      lacks (`FEphSourceBuilt()`), and OK refuses the address.
    - A changed address or token was ignored while connected, and waited out
      the old one's retry, up to a minute, when not (`EphSrvSettingsQt()`).
    - An empty Ephemeris Folder meant "the program's own" and did not find
      the shipped files, in `ephem/` inside it. `SwissEnsurePath()` always
      searches there, in both builds, so a `-Yi` naming an empty folder no
      longer costs Chiron either.
    - JPL with no file named looked only for `de431.eph`; the shipped DE441
      cut is found now. A damaged file was reported as not found, and JPL
      with no file said "In use".
    - A dead network cost Horizons 30 seconds and a box for every body.
    - Once a failure had been said, a different one after OK was not.
    - The fallback chain is no longer put to the user, and OK without a new
      pick leaves it alone. It cut "server,swiss" to "server".
    - Browse offers the file types its row reads; pasted paths are trimmed.

    Not changed: `-Yi0`, `-Yi2` to `-Yi9`, `-Yz0` and `-bU` have no control,
    as on Windows. A path holding both quote characters still does not
    survive a save. The server test cannot be cancelled in its ten seconds.

299. **A second round of review** (2026-12-12, the maintainer: "lets kick
    off another round"): the calculation path, the windows, a sweep of charts
    against Swiss, and what ships. Two of its findings were from items 297
    and 298. Fixed:

    - **JPL outside its file's years** gave 0Ari00 for stars, the
      barycentric Sun and the nodes: Swiss retries the planets with its own
      files and nothing else. `FSwissJplMissed()` does the rest. A file that
      is not a JPL one crashed the library; `FJplFileHead()` looks first.
    - **A server address corrected in the dialog left the planets at
      0Ari00.** `SrvPrefetchQt()` made its plan and then dropped the old
      connection, which clears plans (item 298's change).
    - **A message box could crash a drawing.** Graphic ephemerides cast while
      they draw, a box runs the event loop, and a resize or the server coming
      back then drew over the first drawing, or copied a chart with its time
      zone folded in and moved it by the zone. Ephemeris messages wait for
      the cast and drawing to end (`FWarnLaterQt()`), a redraw inside a
      drawing is owed, and a server's recast waits too (`FCastBusyQt()`).
    - A server not there at startup was silent, and otherwise said up to
      three times in different words. The chain says it, once, with the
      address and the reason. `http://host` was taken as a host "http".
    - **Names.** The dialogs read "O'Connor" and "L'Aquila" as the points O
      and L, and "Sedna" as the custom slot of that name, which has no
      position when a slot names another. Every name shipped is asked now.
      Seven star names mean different stars in the two catalogs; the
      designation is sent instead.
    - Andromeda's distance, and the brightness Astrolog scales by it. Lunar
      nodes had latitude crossings from rounding noise.
    - The licences of the Swiss Ephemeris (AGPL) and, in the Windows and
      macOS packages, Qt were not shipped. README's update line left
      `prometheia/` behind.

    Not changed: barycentric apparent positions differ from Swiss by the
    Sun's light bending, and JPL Horizons sides with Prometheia
    (EPHEMERIS_ACCURACY_REGISTRY.md 4.6). A planets file cut short or
    zeroed is reported and Swiss answers; one filled with garbage under a
    good header can still hang or crash inside Prometheia, and that is
    closed as not worth a guard (the packages check ephem/ by digest).

300. **Prometheia 1.0.0** (2026-12-13, the maintainer: "we released
    1.0.0"). The pin was 431205a, the tip of `initial`, which still called
    itself 0.7.3, and 8.00-qt.29 shipped with that name in its credits. The
    release is three commits later, on `main`, and changes no source the
    library is built from: the version, the documentation and the headers'
    comments. So the numbers are those of 8.00-qt.29. The submodule follows
    `main` now: `initial` stopped at 431205a, so watching it would never
    have shown the release.

301. **Prometheia 1.0.1** (2026-12-17, the maintainer: "pin to 1.0.1").
    One fix: asteroid 134340, asked by its SPK-ID 20134340 or as "1930 BM",
    was integrated from its catalog orbit under Pluto's own pull and came
    out hundreds of AU away; it is now the planetary ephemeris's Pluto.
    The shipped `astrolog-bodies.epm` leaves 134340 out, so the default
    data never reached it; a full catalog named in Ephemeris Settings
    could (not tried here).
    No source file was added or removed and the C ABI is still 6.

302. **The shipped bodies, cut again** (2026-12-17, the maintainer: "lets
    update the catalog"). `astrolog-bodies.epm` came from Prometheia's
    2026-10-25 catalog; it is now cut from `sbdb-20261217.epm`
    (`catalog-20261217`, a full SBDB pull) by `tools/bundle-bodies.py`,
    with a fresh fetch of its three inputs.
    - 13,846 bodies, 1,390,366 bytes: 38 more distant unnumbered bodies,
      none gone and none moved between groups. None was left out for
      want of a record (item 291 left out 16 MPC-orbit bodies newer than
      its catalog).
    - It grew 8.6% for 0.3% more bodies because the catalog now carries a
      numbered body's provisional designation: "1998 SL92" finds 887120,
      which the old cut did not.
    - Checked against the full catalog with Prometheia's `ephem`: all
      13,846 designations and 9,148 names resolve to the same SPK-ID in
      both and to SBDB's; every 20th body (693) answers bit-identically at
      1901, 2026 and 2099, 2,079 answers. The same check against the 11-02
      catalog finds 3 of 500 main-belt answers changed, so it can fail.
    - The tool now sends a generic User-Agent (`b49a859`): it named the
      project and its GitHub repository to JPL and Johnston's archive.

303. **Prometheia 1.1.2** (2026-12-28). Near-Earth asteroids are integrated
    with the thrust terms of JPL's orbit solutions; 34 of the
    13,846 shipped bodies have them. The pin is v1.1.2 and
    `astrolog-bodies.epm` is cut from `sbdb-20261228.epm`.
    The two go together: reading that catalog needs 1.1.0.
    - Against JPL Horizons (apparent, geocentric), Hathor, Nereus, Apollo
      and 8014 are within 0.7" in 1901. In 2099 they are within 2.5",
      except Hathor at 13.2": it passes 0.006 AU from the Earth in October
      2086, and JPL's own uncertainty for it is far larger after that
      (Prometheia's docs/VALIDATION.md).

304. **A file picker over a busy folder could crash** (2026-12-28, in
    8.00-qt.24 to qt.29). Opening one sorts the folder's files by time for
    the name field's completer, and `FillCompleterQt()` compared
    `QFileInfo`s, which ask the disk again for a file that was missing.
    A file replaced during the sort gave two answers, and `std::sort()` ran
    off the front of the list. The times are read once now. Found by the
    qt.30 checks, as a segfault under Save Chart while other suites wrote
    to `/tmp`; the `file-pickers` group replaces files during the fill and
    dies in 3 runs of 3 with the old sort.
    - `DriveModalQt()`'s 3 second net timed the whole step, so on a busy
      machine it closed the second of two pickers before it was answered.
      It times each dialog now.

## Features this fork adds to both builds

Everything else in this document is about reaching parity with Windows.
This section is the exception: work that goes *into* the Windows build as
well, because the user whose fork this is decided a good idea should not
be Linux only. It is deliberately shaped so it could be offered to
CruiserOne — no `#ifdef QT` anywhere in the shared or Windows files, and
the Swiss dependent parts guarded with `#ifdef SWISS` the way `DlgCustom`
already guards its own.

### The aspect count can be raised again

Display Settings' "Number of Aspects to Include" could be lowered but
never raised, in **both** builds, for different reasons. Windows'
`DlgDisplay` assigns `us.nAsp = na` before the loop that un-restricts
the newly included aspects, so that loop runs zero times. This port had
lost the loop entirely to a transcription pass. Either way
`AdjustAspectCount()` then recomputed the count straight back down from
the restrictions, so the control silently did nothing and the only way
back up was ticking boxes in Aspect Settings one aspect at a time.

Both fixed 2026-08-30 by putting the assignment after both loops
(`wdialog.cpp`, `qtdialog.cpp`), which is all it takes — the ordering is
the whole bug. Upstream's half carries no `QT` guard, like the rest of
this section.

`TestAspectCountQt()` (`aspect-count`) drives the real dialog up from 11
to 20 and back down to 3. It is falsified two ways: deleting the
un-restrict loop fails all five assertions, and reproducing Windows'
statement order fails all five too — the second is what proves it guards
the ordering rather than the mere presence of a loop. The Windows half
has no equivalent test; `wdialog.cpp` is Windows-only code the Qt suite
cannot reach, and `tools/windrive.sh` cannot read a control's value
(there is no AT-SPI under Wine), so it rests on the shared behavioural
claim and inspection. Said plainly here rather than left to look
covered.

### Five more settings the dialogs offer and the writer dropped

Found by sweeping the fields the Qt dialogs ASSIGN against the fields
`FOutputSettings()` names, then testing the survivors end to end rather
than trusting the sweep. Verified by diffing a save with the settings
applied against a default save -- of six tried, only side effects reached
the file:

    -XL3   the "=XL" flag was written, the colouring choice 3 was not
    -P 12  no trace at all
    -L 5   no trace at all
    -Yb 7  no trace at all
    -N 5   no trace at all

All five are offered in Chart Settings or Graphics Settings, dialogs
generated from `astrolog.rc` and therefore present in both builds, so
both lost them.

**The `:` prefix is load-bearing on four of the five.** `NSwN` ends in
`SwitchF(us.fAtlasLook)`, `NSwP` in `SwitchF(us.fArabic)`, `NSwL` in
`SwitchF(us.fAstroGraph)` and `NSwXL` in `SwitchF(gs.fLabelCity)` -- so
writing them with "-" would make a saved file change the chart type on
load, which is the defect fixed once already for `:a` and `:m`. `:` sets
neither, since `FSwitchF()` returns the flag unchanged when none of
`fOr`, `fAnd` and `fNot` is set, while the value still lands.

Five fixture lines, so leg 3b of the round trip -- "every value switch
the save contains has a sentinel" -- keeps them. 81 sentinels now.

### The pen scribble colour was set but never saved

`-Xk` is a documented switch ("Set current pen scribble color"), reached
from the Set Colors dialog and from a sixteen-item Pen Color menu in both
builds. `FOutputSettings()` did not write it, so it went back to the
default on every launch.

Two things rule out "`gi` is deliberately not persisted": the writer
already emits `gi.fBmp` and `gi.nScaleText`, and the neighbouring
`gs.kiDeca` -- set by the *same switch* and edited in the *same dialog* --
has always been written, as `:Xkv`. One line beside it, and a fixture in
`tools/settings-fixture.as`, which is what leg 3b of the round trip
requires now that the save contains the switch.

### The Quick*Chart writer put "(null)" in the file

`FOutputQuickFile()` hands `pci->nam` and `pci->loc` to
`fprintf("%-23.23s", ...)` unguarded, and both are NULL on a chart that
was never named -- the default state. Passing NULL to a `%s` is
undefined behaviour; where it does not crash it writes the literal text
"(null)" into a file another program parses. Every other writer in
io.cpp guards, two of them because this fork fixed them; `SzSet()` is
the idiom and is what these use now. Upstream's defect, shared core.

### A settings file with a ruler-less object would not load back

`FOutputSettings()` guarded the *second* rulership against zero and not
the first:

    sprintf2(S(sz), "-YJ %.3s %.3s %.3s\n", szObjName[i],
      szSignName[ruler1[OBJT(i)]],
      ruler2[OBJT(i)] <= 0 ? "0" : szSignName[ruler2[OBJT(i)]]);

`szSignName[0]` is the empty string, so an object with no primary ruler
wrote `-YJ Ura  0`: two arguments where the switch takes three. Saving
settings then produced a file this program refuses to read --

    Astrolog: Too few parameters to switch -YJ (2 given, 3 required)

-- which is a hard startup failure, not a warning. Reachable from the
program's own shipped macro: `astrolog.as`'s `M0 41` contains
`-YJ Ura 0 0`. Upstream's defect, in shared core with no `QT` in it, so
the Windows build has it too; the fix is the guard the neighbouring line
already had, and is its own commit so it can be offered separately.
`tools/settings-fixture.as` gained a line for it -- it already had
`-YJ Mar Cap 0`, which exercises the half that was always right.

### Forced object positions are saved

`FOutputSettings()` (io.cpp) had no `-F`/`-Fm` section at all — the only
match for "force" in the whole file was a comment about `=XQ`. So File /
Save Program Settings wrote a settings file with every forced object
position missing, on Windows as much as here. A user with

    -Fm 19 1 2  ; POF = Sun/Moon midpoint

hand written in their `astrolog.as` lost it the first time they saved
settings from the GUI, silently.

This is upstream's defect and is kept as its own commit so it can be
offered separately. The section writes both forms, decoding what the
parse encoded: `force[i] = ZD(sign, deg) + rDegMax` for `-F`, and
`force[i] = -(o1*objMax + o2 + 1)` for `-Fm`. Degrees go through
`FormatR()` rather than a fixed `%f` so an exact value survives, and the
sign is written abbreviated, which `FMatchSz()` reads back on a three
character prefix.

**The loop covers every object from 0 to `cObj`, not the range any one
dialog shows, and that is the point.** A forced position can sit on
anything; a dialog showing a subset must never be able to drop the rest.
`TestForcedPositionsQt()` asserts exactly that.

### The Object Selections dialog

Setting / Object Selections (**Ctrl+T**), `dlgObjectSel` in astrolog.rc,
`DlgObjectSel` in wdialog.cpp, `ShowObjectSelDialogQt()` in qtdialog.cpp.
18 rows, one per Uranian and Dwarf slot, three columns and a button:

| column | is | backed by |
|---|---|---|
| Show | whether the slot appears in the chart | `ignore[]` |
| Contains | what the slot holds | `-Ye<x>` or `-Fm` |
| Name | what it is called | `szObjDisp[]`, i.e. `-YD` |

**Contains answers one question per row, and that is the point.** It first
had a Body column *and* a "Midpoint of"/"and" pair, which could both be
set, with the midpoint silently winning on position — a state no user
could be expected to infer. Now a row holds either a body or a midpoint,
and a midpoint is written the way astrologers write one:

    Nessus          a name from the offered list, or one already seen
    7066            an ephemeris number
    Sun/Moo         a midpoint, either half in any of these spellings
    7066/90482      the Nessus/Orcus midpoint
    h5              the raw -Ye definition text, as Object Customization

It is a task shaped view over two mechanisms that existed and had never
been reachable together: the `-Ye<x>` pair in `rgTypSwiss[]`/`rgObjSwiss[]`
that Object Customization edits as raw definition text, and `force[]`, the
`-Fm` switch, which no dialog on either platform had ever exposed. Show
sits beside them because selecting a body into a restricted slot changes
nothing visible, which otherwise reads as the dialog being broken.

Five things that are easy to get wrong later:

1. **The dialog's range is narrower than either switch's.** `-Yeb` reaches
   `custLo`..`custHi`, i.e. 34-83, the moons and body centers included,
   since `custLo` is `uranLo` and `custHi` is `cobHi`. `-Fm` reaches every
   object there is. The dialog shows 34-51 as a deliberate scoping. Every
   write is bounded to `uranLo`..`dwarfHi` and nothing is cleared
   wholesale, because `force[]`, `ignore[]` and `szObjDisp[]` are all full
   range globals being edited from a partial range dialog. A
   clear-then-refill loop would delete a forced midpoint on the Part of
   Fortune the first time someone opened this.
2. **A midpoint overrides the position but not the identity.** The force
   loop in `CastChart()` (calc.cpp) runs after positions are computed, so
   `-Fm` always wins for the same slot — but only for where it sits. The
   slot keeps its body, and so its name. Hence the Name column, and hence
   Lookup Names offering `Sun/Moo` for a midpoint row.
   - **The glyph is the one part that does not keep**, since 2026-08-28.
     A slot forced to a midpoint kept drawing the glyph of the body it
     used to be, so a point the position list, the sidebar and this
     dialog all called `Sun/Moo` still had Chiron's glyph on the wheel.
     `DrawObject()` (xgeneral.cpp) now draws the three letter
     abbreviation for a slot with `force[obj] < 0.0`, the same fallback
     objects with no glyph of their own already use. Above the font
     paths, so it applies to every output format and not only the turtle
     vector one. Both builds, like the rest of this dialog.
   - Checked by rendering rather than by reading: change only the name
     and see whether the picture moves. **The sidebar has to be off for
     that to mean anything** -- it prints object names into the same
     image, so with it on a plain rename changes the picture too and the
     control proves nothing.
3. **There is no name-to-number catalog, and there cannot be one.** A
   `.se1` file maps its own number to a name; nothing maps back, and the
   full collection is on the order of 887,000 files, so enumerating them
   at startup is not an option — it would stall for minutes. What is cheap
   is remembering: `ObjSelRemember()`/`FObjSelRecall()` (calc.cpp) record
   every name the ephemeris returns, so once the program has shown someone
   that 52872 is Okyrhoe, "Okyrhoe" is accepted back. Showing a name and
   then refusing it is indefensible, and that is the whole reason this
   exists. A fixed table rather than an allocated one, so it cannot grow
   without bound or reach the unfreed-allocation count at exit.
4. **`NParseSz()` matches `szObjName[]`, never `szObjDisp[]`.** So a slot
   renamed by `-YD` was refused under the name the dialog was itself
   displaying. `NObjSelMid()` covers all four spellings a midpoint operand
   can take: stock name, object index, a slot's display name, and an
   ephemeris number resolved to whichever slot holds that body. An index
   is read as an index before it is read as an ephemeris number, since
   that is what `-Fm` means by one.
5. **Lookup Names fills the body field too, as number and name.** A
   looked-up row used to keep a bare catalogue number in Contains while
   the Name box beside it filled in, so the two columns disagreed about
   what the row was. The button now writes `10199 Chariklo` into the body
   field as well, for a plain MPC number with no point or flag suffix --
   the other definition forms have no number to pair a name with, and a
   suffix already occupies the space after it. Both builds.
   - **The parse had to learn that first.** A trailing run of letters
     after a space was always read as point/flag letters, so `Chariklo`
     would set the apsis marker off its own `a` -- measured, before the
     fix, as `pnt=4`. `FObjSelFlagRun()` makes a run count as flags only
     when *every* letter in it is one, so `10199 nH` still reads its
     suffix and `10199 Chariklo nH` reads both.

6. **The definition parse exists once.** Windows open coded it twice and
   this port had a third copy; `FObjSelParse()` in calc.cpp is the single
   one, and it keeps Windows' `if (pch > sz)` guard. Without that guard an
   all alphabetic definition reads its own letters as flags, so `Ven` sets
   the north node off its own `n`. `TestObjSelParseQt()` fails if it is
   removed.

**Testing it needs the real config.** `-i nrvate.as` sets `-Yi1 "/swe"`,
and `SwissEnsurePath()` caches the ephemeris search path on first use, so
a `-Yi` set afterwards does nothing. Without it every esoteric body reads
`???` and the dialog looks broken when it is not.

### HTTP without shelling out to wget

Astrolog needs to fetch exactly one thing: a body's positions from JPL
Horizons, for the `j<n>` custom object definition. Upstream does it by
`sprintf`ing a command line and handing it to `system()`:

    wget -q -O <file> "<url>"

which means an undeclared dependency on wget being installed, a shell
string assembled around a URL, no timeout, and a window frozen solid for
however long the network takes. `GetURL()` (io.cpp) has a proper
`URLDownloadToFile()` on Windows and that shell-out everywhere else.

The Qt build now uses **Qt Network**. That is not a new dependency: it is
the same Qt this build already requires, the same licence as the modules
already linked, and Qt is LGPLv3 against Astrolog's GPLv2-*or-later*, so
compatible. It matters that it speaks TLS — the Horizons URL is `https`,
so a plain-HTTP client would not have done, and vendoring a TLS stack for
one feature would be thousands of lines to maintain forever.

`FGetUrlQt()` (qtdriver.cpp) fixes each of the four problems: no shell, a
30 second timeout, a Cancel button, and an error that says *which* thing
went wrong rather than one "Failed to download" for all of them. It looks
synchronous to its caller because it has to — one caller is inside
`ComputeEphem()` and a chart genuinely cannot be drawn without the
position — but it runs a nested event loop, which is the difference
between a window that keeps painting and one the desktop offers to kill.
The progress dialog is suppressed when popups are off, so an unattended
run does not put up a box nobody is there to dismiss.

**The bigger win is the cache.** `GetJPLHorizons()` is called once per
object per chart cast, and nothing was cached, so a chart with three JPL
bodies hit a public NASA service three times on *every redraw* and
animating one hammered it continuously. Measured before: three identical
lookups cost 469ms, 367ms, 451ms. After: 473ms then 0ms, 0ms, 0ms, 0ms.

The key is the exact URL, which already encodes everything the answer
depends on — body, the three instants, center, topocentric or not — so
changing the chart changes the key and staleness is impossible. What is
cached is the **raw** reply rather than the finished numbers, because
`us.fTruePos` adjusts those afterwards and is not in the URL; verified
that toggling it still changes the answer (152.910217 against 152.925690)
rather than the cache flattening the two. A fixed 64-entry ring, so it
cannot grow without bound or reach the unfreed-allocation count at exit.

**The endpoint is the documented modern one**,
`https://ssd.jpl.nasa.gov/api/horizons.api?format=text&...`, rather than
the older `horizons_batch.cgi` upstream uses. The parameter names are
identical and `format=text` returns the same plain text, so the parse is
unchanged — verified by fetching both with identical parameters and
comparing: same target line, same CSV rows, same `$$SOE` marker.

**One connection, not one per body.** `QNetworkAccessManager` pools and
keeps connections alive *per manager*, so the manager is a session-long
singleton (`s_pnamQt`, torn down in `FinalizeQt()`). It was a local at
first, which threw that away and paid a fresh TCP connect and TLS
handshake for every object. `ASTROLOG_QT_NETLOG=1` prints where the time
goes, and answers it categorically rather than by stopwatch, because
Qt's `encrypted()` signal fires only when a handshake really happens:

    body 1  connect+TLS 130ms   done 1086ms
    body 2  connect+TLS reused  done  892ms
    body 4  reused                    919ms
    body 5  reused                    920ms

**Horizons is simply slow, and that is not something this end can fix.**
Look at where the time goes in those numbers: headers, first byte and
done are all the *same* timestamp. The reply is about 7KB, so the
transfer is instantaneous; the whole ~900ms is the server thinking before
it says anything at all. That is Horizons computing an ephemeris, and no
amount of client work touches it. The 130ms handshake — the only part
that was ever ours — is now paid once per session rather than once per
body, and the reply cache means a question already asked costs 0ms. Those
were the two available levers and both have been pulled. A first lookup
taking about a second is the service, not the program, and it is worth
knowing that before someone goes looking for a bug in this code.

**It is also a lesson in measurement.** An earlier attempt to demonstrate
the connection reuse by comparing wall-clock times across two runs showed
nothing at all — it even showed the reuse run's first call as *more*
expensive, which reuse cannot explain. With a 130ms effect sitting inside
a ~900ms server wait that varies run to run, and the run ordering
confounding what was left, the timings were noise. The signal, not the
stopwatch, is what settles it.

**One target per call is a hard limit**, confirmed in JPL's own API
documentation: `COMMAND` takes a single target, and when it matches
several things it returns a disambiguation list rather than several
ephemerides. There is no batching to be had. The server offers no HTTP/2
either — its ALPN advertises `http/1.1` only — and pipelining would not
help regardless, since each fetch completes before the next begins so
there is never more than one request in flight. Astrolog does already get
its three instants from one request rather than three, by asking for a
range with `STEP_SIZE`; that part was always right.

The console/X11 build still shells out, and the comment there now says
plainly what that costs. Windows keeps `URLDownloadToFile`, which at
least is not a shell, though it has no timeout either.

### The -W settings this build stores are written back

*(Corrected 2026-08-26. This section first said ten switch families were
dropped and all were "equally pre existing". Two of them were not: they
were this fork's own gap, and they were the two that lost the most.)*

Running the real user config through both GUIs and diffing what came back
splits cleanly in two:

| switch | what it is | Qt saved | Windows saved |
|---|---|---|---|
| `-WM` | macro menu names, 13 in that config | **no** | yes |
| `-WN` | animation update delay | **no** | yes |
| `-Aa` | changed aspect angles | **no** | **no** |
| `-ao` | aspect list sort order | **no** | **no** |
| `-ma` | aspects to midpoints as well | **no** | **no** |
| `-YXv` | wheel corner decoration (the Spider Web of item 30) | **no** | **no** |
| `-YXa` | dashedness limit in aspect lines | **no** | **no** |
| `-Am`, `-Ao` | per-object and per-aspect maximum orbs | yes | yes |

**The first two were fixed.** `io.cpp` has the code that writes them, at
what is now the WINDOWS MENUS / WINDOWS DEFAULTS block, and it was
`#ifdef WIN`. So this build read `-WM`/`-WN` through
`NProcessSwitchesQt()` — which is why a user's macro names showed up in
the Edit menu — and then dropped them on every save, while Windows kept
them. The exact structural mirror of the `FinalizeQt()` bug in item 29:
half a Windows mechanism implemented.

There is now a `#ifdef QT` block beside the Windows one. **The rule it
follows is: write what this build can load.** `NProcessSwitchesQt()`
genuinely stores `-WM`, `-WM0`, `-WN`, `-Wx` and `-Wh`, so those are
written; it accepts `-Wn`, `-Wt` and `-Wb` as no-ops, so writing them
would claim a round trip that doesn't happen. Note `-Wx`'s own comment
there already said it kept the value "so it survives a settings round
trip", which it could not, because nothing wrote it.

**The other five were fixed too**, and are genuinely shared rather than
Qt only — neither build wrote them. `-Am` and `-Ao` turned out never to
have been lost at all: they set `rObjOrb[]`/`rAspOrb[]`, which the
`-YAm`/`-YAo` tables already write, so only the spelling differed. Check
the variable before believing a switch is dropped.

Two of the five are editable from a dialog, which made them the worst of
the set: aspect sort order in Chart Settings and the wheel decoration in
Graphics Settings could both be changed in the GUI and lost on save.

Two things worth knowing about the fix. `rAspAngle[]` had no defaults
array to compare against, so `rAspAngleDef[]` was added beside it in
data.cpp, the same shape `rgObjSwissDef[]` uses, and only changed angles
are written. And `us.nAspectSort` is an *index*, not the switch letter
that set it, so it maps back through `"jonOPACDM"` — writing `%c` of the
index puts a control character in the settings file.

**A trap that used to come with those, now closed.** `case 'W':` in
astrolog.cpp was guarded by `#if defined(WIN) || defined(QT)`, so the
console build rejected that whole family as an unknown switch — which, as
the comment there says, stops it reading the rest of the file. The `-WM`
lines this change restores made that bite: a settings file saved from Qt
or Windows was not readable by the console build. The case is now
unconditional, the GUI-less branch consuming each switch's arguments and
discarding it, so a saved file loads everywhere. Item 32 is the story of
mistaking the old behaviour for a hang.

### Animated GIFs

Asked for by the maintainer, 2026-09-13. **Animate / Generate
Animation...** writes the chart as an animated GIF, stepping it from one
date and time to another. The core and the switch are in every build; the
dialog is Qt only. The Win32 oracle build gets `-Xg` and no dialog, by
the maintainer's choice.

**The dialog** asks for Start and Stop (month, day, year and time fields,
as the chart info dialogs have them), a Step as a count and a unit (the
Animate menu's units: seconds to millennia, and 1/10, 1/100 and 1/1000
of a second), the Frame delay in milliseconds (default: the animation
delay), the Size (default: the chart's), Loop forever, Back and forth (on
by default, at the maintainer's request, 2026-09-14), and
Threads, which is the saved setting `-YXgt` rather than a choice for the
session: 0, shown as "All cores", up to the machine's core count.
A line under the fields gives the frame count live, and OK is disabled
while the request is invalid. OK then asks for a file and shows a
progress box with Cancel, 120 ms on: a bar for the charts rendered and one
for the frames compressed and written, each with its "N of M". The first
time in a session it opens at the moving chart's current date with 30
steps of the Animate menu's current rate and factor; after an OK it
reopens exactly as it was OKed, the dates included, for the rest of the
session. The menu
item is greyed out for text charts and for map charts whose animation
spins the map rather than moving time (`FAnimateRotates()`), re-tested
each time the menu opens.

**Which chart moves is Animate()'s own choice, not a copy of it.** That
choice was split out of `Animate()` as `PciAnimate()` and
`AnimateCommit()` in xscreen.cpp, and `FGenerateGif()` calls both, so a
GIF moves exactly the chart the running animation moves: the second wheel
of a bi-wheel or transit chart (`rcDual`, `rcTransit`), `ciTran` for a
transit or progression listing, and `ciMain` otherwise -- which means a
tri- or quad-wheel moves `ciMain`, as `Animate()` does. Three details
that are not obvious from the dialog:

- **A step over nine units goes nine at a time.** `AddTime()` carries
  only one overflow per call, which is why the Animate menus stop at
  nine; `StepAnimateCi()` loops.
- **The frame count** (`NGifFrameCount()`) is the start date, then each
  step that does not pass the stop, with a tolerance of 2e-9 day (under a
  fifth of a millisecond). A step that does not move the chart is
  refused, and so is a count over `cGifFrameMax`, 5000.
- **Back and forth renders the forward dates in reverse**, as recorded,
  rather than stepping backward -- a calendar month step does not always
  undo, since 31 January plus a month minus a month is not 31 January. It
  stops one short of the first frame so a looping GIF has no doubled
  frame at either end: three dates make four frames.

The delay is stored in hundredths of a second, with a minimum of 2,
because browsers show a delay of 0 or 1 as a tenth of a second.

**The GIF writer** is `FWriteGifFrame()` in xdevice.cpp, on top of the
vendored **cgif** library (v0.5.4, MIT, `cgif.cpp`/`cgif_raw.cpp`, licence
in `cgif-license.txt`) since 2026-09-14, when generating thousands of
frames proved too slow with the hand-written LZW coder it replaced (work
log item 267). GIF89a, lossless, and a local palette per frame -- the
chart's 16 colours exactly, the two of a monochrome chart, or up to 256
exact colours from a 24 bit bitmap. Only a frame with more than 256, which
takes a photographic background, falls back to a 3-3-2 cube.
`BeginFileX()` hands each render the open GIF (`gi.fileGif`) instead of a
file of its own, `EndFileX()` appends the render as the next frame, and
`FEndGif()` writes the frames still being compressed and the trailer, so
every frame goes through the same `FActionX()` path as Export Chart Bitmap.
The charts are put back as they were afterward, and a cancelled or failed
GIF is removed.

**Frames are compressed on worker threads** since 2026-09-14 (work log
item 268), `gs.nGifThread` of them: `-YXgt <n>` in `astrolog.as`, the
Threads box in the dialog, 0 for every core. Rendering stays on the main
thread, since it is `FActionX()` over global state. The main thread copies
what the GIF needs of each render and queues it; workers map it to palette
indexes, mark and crop the delta and LZW-encode it into a buffer of their
own; and the main thread writes finished frames strictly in order, between
renders. cgif's raw layer was split for it -- `cgif_raw_encodeframe()`, the
one edit C++ did not force, recorded in `cgif_raw.cpp`'s header -- and the
high-level `cgif.cpp` is used only by the suite's LZW round trip now: its
frame queue compares each frame with the one before, so it cannot run
frames side by side.

The output is the same bytes at every thread count, and the same bytes as
the one-thread writer before it -- the 337-frame benchmark below in both
bitmap modes, at 1 to 4 threads, against a build of bc8f622. That is the
whole design, because a frame's delta depends on the frame before:

- **What is showing before frame N** is frame N-1's render -- unless N-1
  was quantized, when it is that render's 3-3-2 colours, or N-1 or N is
  smaller than the screen, when older pixels show around it. A worker
  rebuilds it from N-1's copied render, guessing whether N-1 was quantized
  (as the last frame written was), and checks the guess once N-1 is
  mapped, redoing the frame when it was wrong. When N-1 is already mapped
  it takes what N-1 left showing instead, which is all the one-thread path
  ever does; when a smaller frame is involved it waits for N-1.
- **Cropping is the writer's own now**, by cgif's rule exactly: a frame
  with a transparent index is cropped to what is not transparent; one with
  none -- 255 or more changed colours, a full palette, a quantized frame --
  to what differs from the screen or was transparent in frame N-1, so such
  a frame waits for N-1's indexes.
- **Memory bounds the queue, not a frame count**: `cbGifQueueMax`, 512 MB
  of copied renders, indexes and encoded frames, and at least two frames a
  thread are always allowed. Rendering runs ahead of the workers until
  then, so a short animation is rendered first and compressed after, and
  the progress box has a bar for each. Unbounded, 5000 frames of 1600x1360
  would be 32 GB, which is why the maintainer's "render everything, then
  compress" became this rather than two passes.
- **The progress callback** takes frames rendered, frames written and the
  total, and is called on the main thread only -- workers never touch Qt:
  once after each render, before writing what the workers have finished,
  so no frame is reported written in the report that first counts it
  rendered; and every 50 ms or less while the queue is full or the last
  frames are compressed. Cancel is honoured in both, and stops the workers
  without waiting for their queue.
- **One thread encodes inline**, with no copy of the render and no thread
  started. So does the Win32 oracle build, always: `Makefile.win`'s mingw-w64
  uses the win32 thread model, which has no `std::thread` before GCC 13, and
  `xdevice.cpp` tests `_GLIBCXX_HAS_GTHREADS` (its `GIFTHREADS`) rather than
  moving that build to the posix-model compiler, which would change the
  oracle's runtime. MSVC, clang and the Linux g++ builds all have threads;
  the Linux makefiles link with `-pthread`, which glibc 2.34 and later do
  not need and older ones do. Checked under Wine: `astrolog-wcli.exe`
  given `-YXgt 4` writes, on its one thread, the same bytes as the Linux
  console build on four (5 frames of a 400x400 wheel).

Found on the way and fixed: a 24 bit frame that gave up on its changed
colours at the 256th carried that colour's cached palette index into the
full pass, which starts the palette over. When the colour was also the top
left corner's, the corner's run was written with an index the new palette
gave another colour. It takes 256 colours, one of them changed onto the
corner's colour, so no chart in the suite drew one; a made-up frame does.

**Frames after the first are deltas.** Every frame is left in place
(disposal 1). A pixel already showing its colour gets a spare transparent
index one past the palette, and the frame is cropped to the rectangle
holding the rest -- by cgif (`CGIF_FRAME_GEN_USE_DIFF_WINDOW`) until the
threads, by the writer to cgif's rule since. Five decisions, each measured
or forced:

- **The transparency is marked by Astrolog, not by cgif's own
  `CGIF_FRAME_GEN_USE_TRANSPARENCY`.** cgif compares frames through their
  palettes one pixel at a time, and with a local palette per frame that
  made the 337-frame benchmark below *slower* than the old coder, 11.1 s
  against 8.5. `FWriteGifFrame()` instead compares each render pixel
  with a buffer of the colours on screen, in the same pass that maps it to
  a palette index, and never looks a pixel up that did not change.
- **`CGIF_GEN_KEEP_IDENT_FRAMES`**: cgif would otherwise fold a frame
  identical to the one before into that frame's delay, and the frame
  count is part of what the user asked for.
- **A frame of a different size** is clipped to the first frame's screen,
  and where it is smaller the rest of the screen keeps what was showing,
  re-indexed into the new frame's palette -- what the old writer's
  smaller image at the origin looked like. cgif needs full-size frames.
- **A frame of 256 colours has no index to spare** and is sent whole
  within its rectangle; so is one that needs the 3-3-2 cube.
- **cgif compiles as C++.** It is renamed `.cpp` and sits in
  `SRC_GRAPHICS`, so no makefile, `tools/qt-srcs.py` or the MSVC script
  needed a C rule or a new group; the only edits are the casts and one
  pair of braces C++ forces, listed in each file's header. It compiles
  without a warning under g++ -Wall, mingw and clang, so it needs no
  exemption like the Swiss files'.

**Speed**, 337 frames of 1600x1360 24 bit wheel stepping an hour at a
time (`-Xw 1600 1360 -Xbw -Xg ... 1 3 50`), console build: **8.46 s, 25
ms a frame, 29.2 MB** with the old coder, **4.79 s, 14 ms a frame, 19.7
MB** now; stepping a day, 8.88 s and 29.0 MB against 4.80 s and 17.2 MB.
The old profile was the LZW coder 59%, colour mapping 21%, `BmpSetXY`
10%, `DrawBlock` 4%. Now it is cgif's LZW 48%, `FWriteGifFrame()` 29%,
memmove 8%, and drawing under 5% -- `DrawBlock` fills a 24 bit block by
setting one row and copying it, and it was clearing the background a
pixel at a time. What limits it now is that a wheel changes somewhere
near every edge in each step: the changed rectangle averages 93% of the
screen, and cgif's LZW walks every pixel of it, transparent runs
included. The Qt dialog's progress bar and event pump run at most every
50 ms.

**Threaded**, the same case, console build (`-YXgt`), peak memory from
`/usr/bin/time`:

| Threads | Wall | User | Peak RSS | Against the old writer |
|---|---|---|---|---|
| old writer (bc8f622) | 4.72 s | 4.66 s | 32 MB | |
| 1 | 4.66 s | 4.61 s | 30 MB | 1.0x |
| 2 | 2.33 s | 5.43 s | 590 MB | 2.0x |
| 3 | 1.90 s | 6.48 s | 593 MB | 2.5x |
| 4 | 1.64 s | 7.32 s | 611 MB | 2.9x |

Two runs each, averaged, and every file byte-identical to the old
writer's. The peak is the queue's budget doing its job: rendering, at
about 3 ms a frame here, outruns even four workers, so a 24 bit run fills
the 512 MB and holds there.

A 16 colour render copies a sixth as much, and only two threads, which it
still outruns, fill the budget: the old writer 6.91 s and 29 MB, then
6.51 s and 25 MB on one thread, 2.96 s and about 500 MB on two, 2.05 s
and 175 MB on three, and 1.88 s and 73 MB on four -- 3.7 times the old
writer, the files again byte-identical. Past four threads nothing was
measured, by the rule of this machine.

**The command line** is

    -Xg <file> <mon1> <day1> <yea1> <tim1> <mon2> <day2> <yea2> <tim2>
        <count> <unit> <delay>

with `-Xg0` playing once and `-Xgb` going back and forth, looping. It is
refused under `-0o` and from Enter Command Line, as `-Xo` is. It stores
the request in `gi.ga`, which runs when `Action()` reaches the graphics
and is then cleared.

**The nets.** Group `generate-gif`, 42 assertions, decodes what it writes
with a textbook GIF decoder of its own in qttest.cpp, written from the
format rather than from the encoder, so the two cannot share a mistake.
It checks the frame count, the loop extension and delay; that frames 1
and 3 are pixel-identical to Export Chart Bitmap for the same dates, in
16-colour and in 24 bit mode; that frames differ; that the charts are
restored afterward; that a transit and a bi-wheel chart move the second
wheel exactly as `Animate(iAnimDay, 5)` does while the natal chart stays;
that a 49-hour step, two day carries, lands on 1:00 and 2:00 two days on;
that frames 2 and 3 draw under half the screen from a rectangle smaller
than it; that frames rendered 100 pixels narrower and then wider keep the
first frame's screen, the narrower showing frame 1 beside it and the wider
clipped, in both bitmap modes; that
play-once writes no loop extension; that Cancel leaves no file; that back
and forth gives 15, 20, 25, 20 June with the last frame equal to the
second; that the menu item is disabled for a text chart and a spinning
map; that the dialog opens on "60 frames" (31 dates, back and forth) and
reopens with the dates and choices it was OKed with; and that `-Xg0` and `-Xgb`
parse and are refused from Enter Command Line. By hand as well: the
console build's `-Xg` output against `-Xo` bitmap exports of the same
dates, compared with PIL -- first and last frames pixel-identical in `-Xb`
and `-Xbp` modes.

Every one of those was falsified by sabotage (work log item 261 lists the
15), and one sabotage slipping through changed a check: the multi-unit
step is 49 hours, because 25 carries the day only once and so passed with
the step done in a single `AddTime()` call. The full suite caught what the
group alone did not, a real bug: a frame's end-of-information code written
one bit narrow when the decoder's last table entry reached a code width
boundary. PIL read those files anyway, which is why the by-hand comparison
missed it; the suite's decoder is strict and refused. Whether a frame hits
that is up to its content, so the group also round-trips generated
strings through the encoder. Since cgif it drives cgif's own API, one-row
GIFs of 8124 strings -- every length to 1200, four long ones, and 900
lengths across the first table clear, in 2, 3, 4, 16, 17 and 256 colours,
since cgif sizes its first code from the table -- and growing the code
width one code late fails 7735 of them.

The decoder composites frames as a viewer does -- each image at its
offset over the one before, skipping its transparent index -- and refuses
disposal methods 2 and 3, which it does not implement, rather than drawing
them as 1.

**The threads** added 16 assertions to the group (92 now). Eight cases
write the same GIF on 1, 2, 3 and 4 threads and require the files byte
for byte the same: 16 colour over 7 dates back and forth (12 frames), 24
bit over 7 dates and back and forth, a 24 bit bi-wheel, 24 bit quantized
on 2 frames in 3, frames narrower and wider in both modes, and two frames
made up whole that give up on their palette at the corner's colour --
which must also decode exact. The workers are held until every frame is
rendered (`fGifWorkerHold`), because frames this small are otherwise each
compressed before the next is rendered and no threaded path runs; frames
are drawn over by `pfnGifFrameHook`. Both are unconditional in the core,
for the reason `FailIndexQt()` is: the MSVC build compiles the core once,
without `QTTEST`. Then: on 2 threads no frame is reported written before it
is reported rendered, and all are reported rendered while one is still to
write; a cancel on 3 threads while frames are compressed stops within a
second, keeping the file it would have replaced and leaving no `.part`;
the progress box shows both bars counted and its Cancel stops a 3-thread
GIF -- over 200 frames each held 3 ms by a frame hook, because without it
the full suite once finished them inside the box's 120 ms delay, a flake
the group alone never showed; the Threads box shows 0 as "All cores",
runs to the core count, and
sets `gs.nGifThread` on OK and not on Cancel; and `:YXgt`, as the settings
writer writes it, reads back. The `settings-fields` sweep asks about the
new field with the rest.

Nine sabotages, one at a time, each caught: frames written out of order (6
fail); one palette scratch shared by the workers (6); a wrong quantization
guess never redone (1); the corner fix removed (1: the corner decoded
#fdc864 against #0a141e); finished frames written before the render is
reported (2); Cancel ignored while compressing (1); the writer's `:YXgt`
line removed (2, the direct assertion and the sweep); the dialog not
applying Threads (2); and the progress box never shown (2). The cancel's
one-second bound is loose: a sabotage that drains the queue before stopping
finishes well inside it on frames this size, so what the net holds is that
a cancel stops and cleans up, not how fast.

**ThreadSanitizer** found nothing, and was shown able to. It has to be
clang's: g++ 11's libtsan has no interceptor for
`pthread_cond_clockwait`, which libstdc++'s `condition_variable::wait_for`
calls, so it never sees the mutex released and reports a "double lock"
and races on fields only ever touched under the lock -- eleven of them, all
false. Built with clang 22 (`-fsanitize=thread`, run under `setarch -R`,
which a 6.8 kernel's address randomisation needs), the `generate-gif` group
passes with no report, and the console build writes a back-and-forth
24 bit and 16 colour GIF on 3 threads with no report and the bytes of 1
thread. With the shared-palette sabotage the same run reports two races, in
`FGifMapFrame()` and `IGifColor()`.

The menu parity test requires every Qt-only menu item to be listed in
`rgqtonlyQt[]` with a reason, and "Generate Animation..." is there.

### Directions in right ascension, by Naibod, and converse

`-pa <0-3>` and `-pv`, in `NSwp()`, saved as `:pa` and `=pv`/`_pv`, and
offered in the Progressions dialog of both builds as "Direction Arc" and
"Converse Progression" (`dcPr_pa`, `dxPr_pv`). Work log item 266.

`-pa` says what `-p0` directs the planets by and what `-p0` and `-p1`
direct the angles by. It has no effect on `-p`, whose angles are quotidian.

| `-pa` | arc | planets (`-p0`) | angles |
|---|---|---|---|
| 0 | true arc of the `-pO` object in longitude (as always) | longitude + arc | MC, cusps + arc; `=pc` casts cusps from the MC |
| 1 | RA(progressed Sun) - RA(natal Sun), each with its moment's true obliquity | RA + arc, same latitude | cast from natal RAMC + arc |
| 2 | Naibod: 360/365.24219 deg per progressed day | longitude + arc | as 0 |
| 3 | Naibod | RA + arc, same latitude | cast from natal RAMC + arc |

**The convention for a planet in right ascension**, since Solar Fire's
manual defines RA progression only for the MC ("The MC's right ascension
is progressed by the same right ascension arc as the Sun", Chart Angle
Progression Type, p. 305): its RA comes from its natal longitude *and*
latitude with the natal true obliquity; the arc is added; the result is
the longitude, at the *same ecliptic latitude*, whose RA that is.
`RDirectRA()` solves it in closed form. RA-directed angles are cast from
the RAMC at the birth latitude, the way `=pc` casts from a directed MC, so
`=pc` is implied there. So `-p1 -pa 3` is secondary progressions with
Naibod-in-RA angles, Solar Fire's other angle types being `-p1 -pa 1`,
`-p1 -pa 2 =pc`, `-p1 =pc` and `-p`.

**Naibod in longitude used to need `-pO -1 -pd X0.9856473`**, which also
changes the rate `-p` and `-p1` progress planets at. `-pa 2` leaves `-pd`
alone.

**`-pv` is converse.** `-p` and `-p1` planets (and `-p`'s quotidian
angles) are cast at birth minus the elapsed time over `-pd`, the standard
converse secondary; every direction subtracts the *forward* arc, rather
than using the arc of the converse-progressed Sun.

`-pa 0` without `-pv` runs the original arc code unchanged; the
`progressions` group pins it along with the new rows.

### A progression target is local to the natal chart

`SetProgressTarget()` keeps the target date (`is.ciProg`); CastChart()
resolves it in the natal chart's zone with Daylight Saving from the time
zone rules of the atlas city nearest its location, on the target date
(`FDstForLocation()`). With no rules for that place in that zone, the
natal chart's own Daylight setting is used. A chart typed in UT is
therefore progressed to 0:00 UT, which is the one intended difference
`tools/chart-matrix.sh` shows. Relationship charts and transit searches
that set `is.JDp` themselves are not touched.

## Known divergences from Windows

Every place this port knowingly *differs* from Windows, so none of it
reads as an oversight later. Things the fork deliberately *adds* to both
builds are not divergences and live in their own section above. Anything
not on either list and not in an 8.x sub-item is unintentional — treat it
as a bug.

**Every behavioural divergence here names the test that holds it, and
that rule is not decoration.** A divergence is the one kind of claim no
audit can check: `rc_audit`, `rc_mnemonic_audit`, `rc_field_audit` and
`rc_lookup_audit` all compare this port *against* `astrolog.rc`, so
anywhere it intends to differ is outside what they can see by
construction. Prose was the only record, and prose does not fail. When
that was tested for the first time on 2026-08-30 (work log item 132),
one of five rows had silently reverted to the Windows bug months
earlier and another described a fix that would have been a bug. Adding
a divergence without a test is how the next one rots. Falsify each one
*against the Windows behaviour specifically* — reproducing Windows'
version must fail the test, or it only proves "something happens here".

**Deliberately different behaviour**

- **Arrow keys in dialogs follow the layout, not the tab order.** Windows
  moves between controls with an arrow by walking the dialog's tab order
  within a group, and Qt does the same by walking its focus chain. Both
  give nonsense on a dialog whose controls are a 2D grid: in Object
  Restrictions the resource lists OK and Cancel before all 52 checkboxes
  and focus starts on OK, so Up wrapped around the whole chain to
  "Recall", at the opposite corner from the Cancel button directly above.
  This port picks the nearest focusable control in the direction pressed
  instead -- `PwArrowTargetQt()` in qtdialog.cpp, scored as distance ahead
  plus four times the sideways drift. Tab order is untouched and still
  matches the resource exactly. Controls that need the arrow keys for
  themselves (combo boxes, lists, text fields) keep them.
  *Held by `TestDialogArrowKeysQt()` (`arrow-keys`).*

- **Animation is one switch, not two, and only the switch moves it.**
  Upstream stores the jump rate and the running state together in
  `gs.nAnim` -- magnitude is the rate, sign is on/off -- with `gi.fPause`
  a second independent stop on top. On Windows that means "Pause
  Animation" does nothing at all from a standing start, the master on/off
  is Shift+N, picking a jump rate can start the chart moving on its own,
  and "Reverse Direction" also starts it
  (`if (gs.nAnim < 0) neg(gs.nAnim)`, wdriver.cpp:2323). All four were
  reported here as bugs, by a user who had to be told which key actually
  starts it.
  - This port has **one** running/not-running state, behind
    `FAnimRunningQt()` and `SetAnimRunningQt()` in qtdriver.cpp. `p`
    starts it and stops it. "Do Animation" is the same switch under its
    Windows name, kept because the menu is checked against `astrolog.rc`.
    Picking a jump rate only picks a rate. Reversing only reverses.
  - The `gs.nAnim` encoding itself is unchanged, because the `-Xn` switch
    and saved settings depend on it (xscreen.cpp:1814). It is written
    down in one place now instead of open-coded at six call sites, which
    is what let three separate bugs through.
  - Stopped is one canonical state -- rate negated, pause clear -- so the
    two upstream stops can't disagree and leave the menu contradicting
    the chart.
  - `TestAnimationStateQt()` covers it (`animation`); reverting the
    change fails ten of its assertions.

- **The IBM line drawing adjustment is not copied, on purpose.**
  charts1.cpp and general.cpp turn off `us.fAnsiChar` and switch the
  degree glyph while a text chart is drawn, whenever `gs.nFontTxt > 0`,
  under `#ifdef WIN`. That exists because Windows lets the text window use
  a font that has no box drawing characters in it. This port draws text
  charts in a fixed Liberation Mono and `gs.nFontTxt` does not change it,
  and that face carries every character involved -- U+2500, U+2502,
  U+250C, U+2510, U+2514, U+2518, U+253C and U+00B0 all report `inFont`
  true. Adding the guard here would strip line drawing from grids that
  render correctly, so it is a divergence that must stay. (The *graphics*
  side of `gs.nFontTxt` is not affected and does work, through `DrawSz()`
  and the Qt `DrawGlyph()`.)
  *Held by `TestLineDrawingQt()` (`line-drawing`), which renders the
  same aspect grid with `gs.nFontTxt` off and on and demands the bytes
  match. It compares two renders rather than hunting for particular
  characters because `-Ya` encodes the same rules as one byte or three,
  and because the grid's size depends on whichever objects the previous
  group left unrestricted — the first two drafts failed in the full run
  while passing alone, once for each of those reasons. Widening the
  `#ifdef WIN` to include QT makes 3,930 bytes differ.*

| Where | Difference | Why | Held by |
|---|---|---|---|
| Chart info dialogs | Daylight shows and offers "Autodetect" | Windows resolves `dstAuto` via `DstReal()` before display, discarding the user's "work it out for me" choice on the next OK. Showing it survives a round trip. | `divergences` — resolving it away on display fails the round trip |
| Command line dialog | Doesn't save/restore `us.fLoop`/`is.fMult` around the call | `CommandLineX()` does. Only matters for a typed line that itself starts a multi-chart sequence. | **nothing yet** — the only observable is a typed line that starts a multi-chart run, which the in-process suite has no way to drive. Recorded as untested rather than left to look covered. |
| Animate menu | Has **Generate Animation...**, which Windows does not | A fork feature the maintainer asked for, 2026-09-13; the Win32 build takes `-Xg` but has no dialog. See "Animated GIFs" under "Features this fork adds to both builds". | `menu-extra`, through its `rgqtonlyQt[]` entry; `generate-gif` for what it does |
| Restriction dialogs | (Since 8.9) checkbox = restricted, matching Windows | Previously "Show X" = visible, i.e. inverted. Flipped *toward* Windows, but it's a visible change to anyone used to the old Qt wording. | not a live divergence — it *matches* Windows now, so it is a historical note about older Qt builds, and `dialog-buttons` already pins the sense through `ignore[]` |

**Two rows left this table on 2026-08-30** (work log item 132), and the
reasons are worth keeping:

- **Display Settings' aspect count** was a divergence — this port
  un-restricted the newly included aspects and Windows didn't — until
  the loop that did it was deleted by a transcription pass and the port
  quietly matched the bug for months. Both builds are fixed now, so it
  is no longer a divergence at all; it moved to "Features this fork
  adds to both builds".
- **Graphics Settings' Atlas City Coloring** claimed the port writes
  `gs.fLabelCity` where Windows writes `gs.fLabelAsp`, calling the
  latter an upstream typo. Writing the test showed the note was wrong,
  not the code: `-H` documents `-XL[1-5]` as setting "how to color
  cities (**when -XA is on**)", and `xcharts0.cpp:2088` and
  `xcharts1.cpp:174` both read `gs.fLabelAsp` for exactly that. `-XL`
  is whether cities are plotted at all, so the "fix" this row proposed
  would have wired the colouring combo to the wrong control. The port
  writes `fLabelAsp`, matching Windows, and `divergences` pins it —
  taking this row's old advice fails two of its assertions.

**Not ported**

| Thing | Why |
|---|---|
| `wi.*` fields in File/Graphics Settings — bitmap-from-window, no-popup, no-auto-redraw | Win32-only `WI` struct. |
| **Antialiasing does nothing to the picture.** `-Wx` and `-Xx0` are accepted, stored in `qi.nAntialias`, shown in Graphics Settings and round-tripped through settings — the *setting* is not skipped. What is skipped is the drawing: `wdriver.cpp:2775` renders the chart at `wi.nAntialias` times the client size and shrinks it back down, and `qtdriver.cpp` says in as many words that "nothing here does that yet". | Measured 2026-09-03 while chasing a slow animation. The consequence is visible in both directions and worth stating: with antialiasing on, the **Windows** build draws every animation frame at 6x linear — 36x the pixels, the shipped default for `-Wx` — while the Qt build draws it once. Qt therefore animates markedly faster and looks slightly rougher. The shipped `astrolog.as` has `_Xx0`, so this only bites someone who turned it on. |
| Wingdings, and the plain text families (Arial, Courier New, Consolas, Lucida Console, Cascadia Mono) | Offered in the font pickers, but not bundled — Wingdings is proprietary and the rest are system fonts. Qt substitutes when absent, as Windows does. |
| Open Charts in Folder skips Astrolog's own data files | Matches Windows, which does the same, since a folder of charts often sits alongside them. |

## Explicitly out of scope (don't implement)

- View > Buffer Redraws (Qt composites off-screen regardless, so the
  toggle would switch nothing — the rest of Window Settings *is* ported,
  see item 18)
- File > Export as Wallpaper, all 5 modes (no portable Linux equivalent)
- Help > Setup submenu (Windows installer actions)
- File > Print Setup (native Windows print dialog)

This list is exactly the 12 items the parity test skips on purpose, so it
and `rgparityQt[]` in qttest.cpp have to agree — change one, change both.

(Right-click context menus used to be listed here. They aren't out of
scope and aren't outstanding either: all 42 are ported, see item 1.)

## Working pattern / verification methodology

- Build with `make qt -j4`; binary is `./astrolog-qt`.
- Compile-check after every change before testing live — this codebase
  has caught real preprocessor/linkage mistakes this way every session.
- **Run the test suite before every commit.** `make qt-test` then
  `./run-qt-tests.sh` — headless, no display needed, exits nonzero on
  failure. Assertions covering dialog titles, the 42 context menus,
  264 shortcuts, 26 chart types rendering non-blank, all 341 menu items
  firing, 258/258 menu parity against `astrolog.rc`, and bad input. The
  suite runs inside the real program from `InteractQt()` after the window
  and menus are up, so it shares live `us`/`gs`/`gi` state — a test that
  changes a setting must put it back.
  - Grep build errors for `: error`, not `^qtdialog.cpp:` — a narrower
    pattern once hid a real failure in a generated header.
- **A test that passes both with and without the fix is worthless.** After
  writing a regression test, put the bug back and confirm the test fails,
  then restore. This project has produced two tests that were confirming
  an invention rather than catching a defect, and one assertion (pixel
  blankness) that looked reasonable and detected nothing. Asserting the
  actual invariant — "this item leaves `us.fGraphics` where Windows leaves
  it" — beat asserting a downstream symptom.
- **Generate from `astrolog.rc` rather than transcribing by hand.** The
  dialogs (`tools/rc2qt.py`), the 42 context menus and the 850 menu
  mnemonics were all derived from the resource script. Every time part of
  it was transcribed by hand instead, it introduced errors — wrong
  mnemonics on 155 labels, and four invented dialog titles that the tests
  then asserted. Where generation isn't practical, audit against the
  resource with a script (`tools/rc_audit.py`,
  `tools/rc_mnemonic_audit.py`) so drift is detectable rather than
  discovered by a user.
- **Build the Windows binary and look, rather than reasoning about what
  Windows does.** `make -f Makefile.win` cross-compiles the real thing
  with mingw-w64 — same `wdriver.cpp`, same `wdialog.cpp`, same
  `astrolog.rc` — and it runs under Wine. This has settled questions that
  code reading got wrong, and it is how the text chart layouts and the
  menu mnemonics were verified rather than guessed. **The workflow, and
  the headless-automation traps that go with it, are in
  `QT_COMPARING_WITH_WINDOWS.md`** — read it before driving either build
  with `xdotool`, because several of the failure modes there are silent
  and look like application bugs rather than harness bugs.
- **Prefer a toggle-free way to reach a known state.** Comparing the two
  builds went wrong first time because `v` is a *toggle*: pressing it
  leaves each build in whatever state it started in, and a graphics chart
  got compared against a text chart, which looks exactly like a rendering
  divergence. `wine ./astrolog.exe _X` starts in text mode
  deterministically, and the Qt side sets `us.fGraphics` in code. The
  general lesson: when a harness needs a known starting state, find the
  way to *assert* it rather than the way to flip it.
- **Answer questions with a probe, not by driving the UI.** `ProbeQt()` in
  qttest.cpp is an empty function whose body you rewrite freely: build,
  run with `ASTROLOG_QT_PROBE=1`, read the answer, rewrite it. About 0.2
  seconds a question, with every global live and no window, display,
  focus or coordinate anywhere in it. Driving a real window costs 60-240
  seconds a run and can miss. This was rediscovered the hard way after a
  session spent building a window driver for questions the probe answers
  instantly -- see item 34 and QT_TESTING.md.
- **Always run with `-i nrvate.as`.** It carries `-Yi1 "/swe"`, and
  `SwissEnsurePath()` caches the ephemeris path on first use, so a `-Yi`
  set after startup does nothing and every esoteric body reads `???`.
  A test against the stock astrolog.as answers a question nobody has.
- **Always verify new interactive behavior live**, not just by code
  review — this project has found multiple genuine pre-existing
  architectural bugs this way (`DrawDash()`'s invisible-solid-lines bug,
  the `gi.nMode` blank-chart bug, the `FBmpDrawMap()` world-map segfault,
  the Colored Text/Show Interpretations no-op bug) that code review alone
  would very plausibly have missed, since they only manifest at runtime.
  Reserve pure code-review confidence for dialogs that are a structural
  copy of an already-proven pattern (e.g. a new object-settings-shaped
  grid dialog when `ShowObjectDialogQt()`/`ShowAspectDialogQt()` already
  prove that exact shape works).
- GUI automation on a shared Linux Mint Cinnamon desktop is unreliable in
  specific, recurring ways: `xdotool getactivewindow`/`getwindowname` can
  reveal focus silently landed on an unrelated window — verify before
  sending keys/clicks. **Both input paths fail here, in different
  situations, so never assume an action landed** — re-check the mapped
  window list before screenshotting. Arrow keys inside an open popup have
  silently no-opped; and mouse clicks *on the menu bar* have silently
  done nothing when the WM placed the window on a secondary monitor, with
  the pointer provably over the right window. What worked reliably for
  menus: `xdotool key alt+<mnemonic>` to open, then `Down` xN + `Return`,
  remembering that Qt pre-highlights the first item (so N is index-1, and
  separators don't count) and that a modal dialog left open swallows the
  next `alt+` entirely, which looks exactly like the keyboard failing. **Never screenshot
  `-window root` or crop from it** — this has leaked unrelated desktop/
  window content into captures multiple times across sessions; always
  `import -window <specific-window-id>`, found via `xdotool search
  --pid <pid>` or `--onlyvisible --pid <pid>`, cross-checked with
  `xdotool getwindowname`/`xwininfo` before trusting an ID.
- **Measuring popup-menu item coordinates from a screenshot is genuinely
  error-prone** — the image you're shown may be displayed at a different
  apparent scale than its true pixel dimensions (check with `identify` on
  the actual PNG file, don't eyeball proportions from the rendered
  image). When repeated pixel-guess clicks miss, fall back to sampling
  actual pixel colors along a vertical strip (`convert img.png -crop
  1x<H>+<x>+0 txt:`) to find real row boundaries by color transition,
  rather than continuing to guess. After any click on a checkable menu
  item, verify you hit the right one (screenshot the menu again showing
  its checked state, or check window title after a dialog opens) before
  assuming success — several coordinate misses this project hit produced
  no error, just silently toggled the wrong thing.
- If a click's effect isn't visually obvious in a screenshot (e.g. window
  hide/show), verify with `xdotool search --onlyvisible --pid <pid>`
  rather than trusting a single screenshot — a screenshot of one window ID
  says nothing about whether a *different* window is still visible on top
  of or behind it.
- **The source is LF**, since 2026-09-01 (work log item 159). It used to
  be split — upstream's sources CRLF, this fork's own LF — and the rule to
  preserve that per file was broken four times before being caught, and
  twice more after (items 145, 158). Nothing in the source needed CRLF:
  converting left all 64 object files byte-identical across both
  toolchains. Binaries, Windows tooling and `font/` are exempt, each for
  a reason `.gitattributes` states; the `.as`/`.csv` data files were held
  back at first and are LF since 2026-09-02 (item 173).
  `tools/line_endings_audit.py` checks the rest. **Never run a
  CR-stripping sweep over the tree** — one did, with a three-extension
  exclusion list, and corrupted 28 binaries.
- **Scripted edits that compute a replacement range by index can eat the
  next thing.** One in this project deleted an entire adjacent plan item
  because its end index overshot, and it went unnoticed for several
  commits. Prefer exact-string replacement; if you must use a range,
  print what you're about to remove, and check the structure afterwards
  (`grep -c` the headings, compare line counts).
- **Verify a diagnosis before acting on it, especially before changing
  shared core.** Two confident wrong diagnoses in this project: the
  "print flood-fill artifact" that turned out to be normal on-screen
  rendering (the confirming test was invalid — with fill off, everything
  is black, so an unfilled region can't be seen), and a combo box read
  from a screenshot taken after wheel-scrolling, which the scroll itself
  had changed. In both cases the honest check was cheap: compare against
  a known-good baseline, or against the value in `astrolog.as` or the
  `GS`/`US` initialisers in xdata.cpp.
- For crash debugging: the release `Makefile.qt` build has no debug
  symbols. Build a throwaway debug variant (`sed` a copy swapping `-O` for
  `-O0 -g`, changing `OBJDIR`/`NAME` to avoid clobbering the release
  build), then `gdb -batch -x script.gdb --args ./astrolog-qt-debug` with
  a script doing `run`/`print <globals>`/`bt`, driving the crash-triggering
  click via `xdotool` in parallel. Delete the debug artifacts afterward —
  not gitignored, not meant to persist.
- Git hygiene for this repo specifically: never put a `Claude-Session:`
  line in commit messages here (existing history was scrubbed of it once
  already at the user's request), and no `Co-Authored-By:` or other
  attribution (2026-12-12). Create new commits, don't amend. *(Corrected 2026-08-25 — this used to say the
  `qt` branch had never been pushed and that `origin` was upstream.
  Neither is true now.)* `origin` is the user's own fork,
  `nrvate/Astrolog` over SSH; the maintainer pushes `qt` to it, and an
  agent only commits (2026-12-12). `upstream` is `CruiserOne/Astrolog` with its push
  URL deliberately set to `DISABLED` — don't try to push there.


