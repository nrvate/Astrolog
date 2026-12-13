# Astrolog 8.00 — with a Qt GUI for Linux, Windows and macOS

This is a fork of Astrolog 8.00 (released May 31, 2026), described at
http://www.astrolog.org/astrolog.htm and originally copied from
http://www.astrolog.org/ftp/ast80src.zip — the changes upstream made in
8.00 are listed at http://www.astrolog.org/ftp/updat800.htm

Everything Astrolog does, and all of its chart calculation and drawing
code, is Walter D. Pullen's work. See license.htm. Two libraries are
vendored: the Swiss Ephemeris (GNU AGPL 3; swisseph-license.txt) and,
for writing animated GIFs, cgif (MIT; cgif-license.txt). A third is a
git submodule, `prometheia/`: [Ephemeris
Prometheia](https://github.com/nrvate/ephemeris-prometheia)
(GPL-2.0-or-later), the ephemeris every chart is computed from by
default -- clone with `--recursive`, or run `git submodule update --init`,
which is also what to run after a `git pull`. What it brings with it, and
the terms of its data, are in third-party-licenses.txt.

## What this fork adds

A **Qt GUI backend**, with the menus and dialogs the Windows build has --
the interface every platform ships: Linux, Windows and macOS. Upstream's
Linux build uses X11 directly and is driven by single-keystroke commands;
this one gives you the same nine menus and the same dialogs a Windows
user would recognise -- 24 of the 25, the 25th being Object Selections,
this fork's own addition.

The port itself changes almost nothing in the shared calculation or
rendering core, and where it must, it does so inside `#ifdef QT`. The new
code lives in two files, `qtdriver.cpp` (main window, canvas, menu bar)
and `qtdialog.cpp` (dialogs), which stand in for the Windows-only
`wdriver.cpp`/`wdialog.cpp`. The backend is selected with `-DQT` on the
compile line, following the same pattern astrolog.h already used for its
`X11`/`WIN`/`WCLI` choice, so the existing builds are unaffected.

Separately, the fork adds an Object Selections dialog and settings-save
fixes, both in the Windows build too.

## Installing

Releases carry the binaries a user cannot easily build themselves:

| | |
|---|---|
| `.exe` | Windows installer — Start Menu entry, uninstaller, Add/Remove Programs. **Windows 10 or later** |
| `.zip` | Windows, the same files — unpack and run, no install needed. The Qt build with its runtime included |
| `.dmg` | macOS 12 or later, Apple Silicon only — read the note below before downloading |

**On Linux, build it.** There are no `.deb` or `.rpm` packages; building
takes two commands and about a minute. `tools/build-check.sh`
verifies the package lists below by building the tree in a container of
each of twelve distributions -- Ubuntu 22.04/24.04/26.04, Debian 12/13,
Fedora 43/44, Rocky 9/10, Arch, openSUSE Tumbleweed and Alpine -- and
casting a chart with the result.

```sh
# Debian, Ubuntu, Mint
sudo apt install g++ make pkg-config libx11-dev libzstd-dev qt6-base-dev \
  qt6-websockets-dev
# qtbase5-dev libqt5websockets5-dev instead on Ubuntu 22.04 and 24.04 and
# on Debian 12 works too -- the makefile builds against whichever
# pkg-config finds
# Fedora
sudo dnf install gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel \
  qt6-qtbase-devel qt6-qtwebsockets-devel
# Rocky / Alma / RHEL 9 and 10 — the Qt package differs, and CRB holds
# libX11-devel on both
sudo dnf config-manager --set-enabled crb
sudo dnf install gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel \
  qt5-qtbase-devel qt5-qtwebsockets-devel   # EL9
# EL10, which has no Qt5: qt6-qtbase-devel qt6-qtwebsockets-devel
# Arch
sudo pacman -S gcc make pkgconf libx11 zstd qt6-base qt6-websockets
# openSUSE
sudo zypper install gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel \
  qt6-base-devel qt6-websockets-devel
# Alpine
doas apk add g++ make pkgconf libx11-dev zstd-dev qt6-qtbase-dev qt6-qtwebsockets-dev

git clone --recursive https://github.com/nrvate/Astrolog && cd Astrolog
make -j4          # ./astrolog (console) and ./astrolog-qt (windowed)
make install      # optional: both on PATH, plus a menu entry and icons
```

`make install` copies both programs to `/usr/local/bin` and their data
— the ephemeris and Prometheia's data, the atlas, the fonts, the shipped
`astrolog.as` — to `/usr/local/share/astrolog`, so the checkout can be
moved or deleted afterwards. `PREFIX=$HOME/.local` needs no root. Your
own settings go where "File / Save Program Settings" puts them, the
working directory by default, and that copy is read before the shipped
one.

Every release stays; nothing is ever pruned.

**Charts are computed by Ephemeris Prometheia by default**, from data the
tree carries in `ephem/` and every installer ships:

- JPL's **DE441**, cut to **1900-2100** (`linux_p1900p2100.441`, 18.6 MB),
  and the paths of the 16 most massive asteroids it was fitted with
  (`sb441-p1900p2100.bsp`, 7.6 MB);
- a catalog of **13,808 small bodies** (`astrolog-bodies.epm`, 1.3 MB):
  every numbered asteroid from 1 to 10000, and every body JPL lists with
  an aphelion beyond 7.5 AU whose orbit is good to a few arcminutes
  across those two centuries -- the named ones, the numbered and the
  unnumbered. `ephem/astrolog-bodies-*.txt` list them, largest first; the
  last column is JPL's SPK-ID, the number to type for a body that has no
  asteroid number.

A date outside 1900-2100, or a body that catalog lacks, falls back to the
**Swiss Ephemeris**, which stays as a selectable source and whose files
sit beside them: the first **29 main-belt asteroids**, Ceres to
Amphitrite, and **39 outer bodies**, Pholus out to Chiminigagua, 1800 to
2400. `tools/cut-ephemeris.sh` cuts other years of DE441 for the
Prometheia source. `tools/bundle-bodies.py --catalog FULL.epm` cuts the
13,808 bodies again from a full Prometheia catalog: `sbdb-YYYYMMDD.epm`,
about 150 MB, from a "Small-body catalog"
[release](https://github.com/nrvate/ephemeris-prometheia/releases) of that
project. The orbits are that catalog's and are as new as it is; what the
tool asks JPL for is only the list of bodies, their names and their sizes.
After changing anything in `ephem/` on purpose, run
`tools/ci-verify-ephem.sh --write`: the files are checked by digest.
A body outside both sets reads `0Ari00'00"` rather than failing,
which is the signature to know: no file had it, and the position is not
zero.

Versions are `8.00-qt.N`: upstream numbers the program, this numbers the
port.

**macOS needs one extra step, once.** The app is ad-hoc signed but not
notarized, so a `.dmg` downloaded through a browser carries Gatekeeper's
quarantine flag and macOS will refuse to open it. Either right-click the
app and choose **Open** (which offers a one-time override the
double-click does not), or:

```sh
xattr -dr com.apple.quarantine /Applications/Astrolog.app
```

A download fetched with `curl` is never quarantined and simply runs.


## Building


```
make qt          # ./astrolog-qt
make install     # on PATH; PREFIX=$HOME/.local if you don't want root
```

**Qt5 and Qt6 are both supported, and one build covers both**: the
makefile asks `pkg-config` which is present and builds against the better
one, so `make qt` is the right command on either. Needs the development
packages (`qtbase5-dev` and `libqt5websockets5-dev`, or `qt6-base-dev`
and `qt6-websockets-dev`, on Debian/Ubuntu/Mint) and `pkg-config` — the
build stops and names the package if they are missing. Object files go to `obj-qt/`, so this can be
built alongside the regular `astrolog` binary without interfering with it:
plain `make` builds the stock X11 version and the Qt port together, and
`make all` builds the five release builds -- the console, the Qt port,
its test binary and the two Windows ones.

To update, `git pull && git submodule update --init`, then `make install`
again. `make uninstall` (same `PREFIX`) removes what it wrote.

## Status

Feature complete against the Windows build. All nine menus, all 258 menu
items, every dialog, all 42 right-click context menus and 264 keyboard
shortcuts are implemented. Menu
mnemonics follow Windows' resource script, with a few dozen deliberate
exceptions recorded in QT_GUI_PLAN.md. Charts animate, print, paste, run all 96 macro slots, and
draw with Astrolog's bundled astrology fonts. Text charts render in the
main window on a character grid, as they do on Windows, rather than in a
separate text box.

It also goes slightly *past* the Windows build in two places: an Object
Selections dialog (Ctrl+T) that puts a chosen body or a midpoint into any
Uranian or Dwarf slot, and Animate / Generate Animation..., which writes
the chart stepping between two dates as an animated GIF (`-Xg` on the
command line, in every build).

A handful of smaller things are either deliberately different from
Windows or deliberately left out — mostly Win32-only settings with no
Linux meaning, and a few places where Windows' own behaviour looks like a
bug and this build does the sensible thing instead. They're all listed
under "Known divergences from Windows" in `QT_GUI_PLAN.md` rather than
left for you to discover.

## Appearance

The Qt build follows the desktop's light/dark setting, reading the
preference from the desktop's own channel: the `org.freedesktop.appearance`
portal first, then GNOME/Cinnamon/MATE via `gsettings`, XFCE via
`xfconf-query`, then `kdeglobals`, `gtk-3.0/settings.ini` and `GTK_THEME`.

Set `ASTROLOG_QT_THEME=dark` or `=light` to override the detection:

```sh
ASTROLOG_QT_THEME=light ./astrolog-qt
```

## Tests

```
make check                 # what to run before a commit: generated
                           # tables, seventeen audits, both builds and
                           # the suite, about a minute and a half
make qt-test && ./run-qt-tests.sh    # just the suite
```

A headless suite of over 3,500 assertions plus startup checks — it prints
its own count, which is the only number that stays right — covering dialogs,
context menus, shortcuts, chart rendering, every menu item, menu parity
against `astrolog.rc`, and bad input. Several groups drive the real
dialogs and assert what they leave behind, rather than calling the code
underneath them. No X display needed; exits nonzero on failure.

One group answers a different kind of question. The **numeric oracle**
asks the Swiss Ephemeris library the same question Astrolog asks it,
through an object mapping written out independently in the test file,
and requires exact agreement over 15 bodies and seven epochs from 1900
to 2080. It also cross-checks Astrolog's built-in planetary formulas
against Swiss, and requires all 40 house systems to divide the circle
once.

Four byte-diff harnesses prove a change to shared code left behaviour
alone, and they cover disjoint surfaces. `tools/chart-matrix.sh` renders
every text chart the console build draws over a pinned date;
`tools/switch-matrix.sh` covers the whole command-line switch surface in
529 invocations; `tools/graphics-matrix.sh` covers the drawing code, which
neither of the others reaches, in 224 renders; `tools/influence-matrix.sh`
covers the influence charts. Run any of them against an older build of the
tree and diff.

It runs the shipped settings over the shipped `ephem/`, as the release
does. `./run-qt-tests.sh -i tools/test-settings.as -Yi1 ephem` runs it
again under a much changed settings file, which `make check-full` does too.

The Windows build has a small suite of its own, driving the real binary
under Wine:

```
tools/win-tests.sh
```

It takes minutes rather than seconds, so it is run when a change ships in
both builds rather than before every commit.

There are also seventeen standing audits, all run by `make check`. The
ones most useful by hand:

```
python3 tools/rc_audit.py          # dialog controls nothing wires up
python3 tools/rc_mnemonic_audit.py # "&" placement vs the .rc
python3 tools/rc_field_audit.py    # a control wired to the wrong setting
python3 tools/rc_lookup_audit.py   # a by-name lookup resolving to nothing
python3 tools/rc_flagtype_audit.py # a dialog flag bound to a control that
                                   # is not a checkbox
python3 tools/rc_casttype_audit.py # a control cast to the wrong Qt class
python3 tools/rc_context_audit.py  # right-click menu entries vs the .rc
python3 tools/backend_parity_audit.py  # every us./gs. setting the Windows
                                   # GUI acts on, this one acts on too
python3 tools/defaults_audit.py    # data.cpp initializers vs astrolog.as
python3 tools/registry_audit.py    # documented switches that resolve nowhere
python3 tools/settings_coverage_audit.py  # a setting a dialog offers that
                                   # Save Program Settings drops
python3 tools/fixture_coverage_audit.py  # ranged switches with no fixture
python3 tools/line_endings_audit.py      # a carriage return in the source
python3 tools/vcxproj_audit.py     # the MSVC project vs Makefile.win
python3 tools/qt_srcs_audit.py     # the Qt build's source groups, and no
                                   # unguarded POSIX header in them
python3 tools/image_audit.py       # every image Astrolog writes is a
                                   # valid file of its format
python3 tools/inert_option_audit.py  # a matrix option that changes nothing
```

And the compiler itself: `tools/warning_audit.py` compiles all five
builds, plus the two Qt6 ones where a Qt6 exists, with `-Wall` against
`tools/warnings.txt` — which is empty, so any warning at all fails. The
two Qt6 legs are checked against a second ledger, `tools/warnings-qt6.txt`,
also empty, holding only what Qt6 warns about and Qt5 does not.

The dialog tables, accelerators and command IDs are *generated* from the
resource script rather than transcribed, and regenerating them into a
`diff` is how you check they are still in sync:

```
python3 tools/rc2qt.py astrolog.rc | diff - qtrcdlg.h
```

## Comparing against the real Windows build

`Makefile.win` cross-compiles the actual Windows binary with mingw-w64 —
same `wdriver.cpp`, same `wdialog.cpp`, same `astrolog.rc` — so it can be
run under Wine and compared side by side rather than reasoned about:

```
make -f Makefile.win
wine ./astrolog.exe
```

There's a scripted comparison too, which captures the same text charts
from both builds and stacks them for a look:

```
tools/text-chart-capture.sh out/win
QTTEXTDIR=out/qt ./run-qt-tests.sh
python3 tools/text-chart-diff.py out/win out/qt out/cmp
```

Needs `g++-mingw-w64-x86-64`, `wine`, `xvfb`, `metacity`, `xdotool`,
`imagemagick` and `python3-pil`. See `QT_COMPARING_WITH_WINDOWS.md`.

## Docs

- **`CLAUDE.md`** — orientation for picking the work up from a fresh
  clone: build and test commands, the audits, the Wine reference build,
  and the rules this repo is worked under.
- **`QT_GUI_PLAN.md`** — read this first if you're picking the work up.
  How the Qt backend fits into Astrolog's architecture, the gotchas worth
  knowing before changing it, a "What to do next" section, per-menu
  status, a log of every item done and what it actually turned out to be,
  and every place this port knowingly differs from Windows.
- **`QT_TESTING.md`** — how to answer a question about the program in
  about a fifth of a second, render any chart to a PNG with no display,
  and the traps that waste hours if you drive a window instead.
- **`QT_COMPARING_WITH_WINDOWS.md`** — how to build the real Windows
  binary, run it under Wine, and diff it against this port.
- **`QT_MENU_MAPPING.md`** — the Windows menu structure extracted from
  `astrolog.rc`, with command IDs. The reference the Qt menu bar is
  built against.
- **`REFACTORING.md`** — the standing architectural review: the designs
  that make this codebase hard to evolve, each with evidence and with the
  incident where it drew blood, plus what has been done about them.
- **`CONVENTIONS.md`** — the conventions the code actually follows,
  verified and written down: naming, index domains and their "none"
  values, the macro families, the buffer and error idioms, and how to add
  a command. Read it before writing new code.
