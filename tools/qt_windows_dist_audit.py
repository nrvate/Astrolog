#!/usr/bin/env python3
"""The staged Windows tree is complete and runnable.

    python3 tools/qt_windows_dist_audit.py dist          # what ships
    python3 tools/qt_windows_dist_audit.py dist --test   # the suite's copy

tools/package-windows-qt.py assembles the tree with windeployqt, adds two
platform plugins, the compiler runtime and the icons, and this looks at
the result before it leaves the runner. Each addition is there because
its absence already cost a run, and each is recorded in that script:

  * windeployqt ships only the "windows" platform plugin. Without
    "offscreen" the suite exits at once with "Could not find the Qt
    platform plugin"; with only "windows" it blocks forever in a session
    with no desktop. The second was found by a ten-minute hang.

  * The icons were in neither of the two places IconAstrologQt() looks,
    which cost 8 of the 15 failures in the first Windows run of the suite
    -- a packaging gap reported as a port defect.

  * The MSVC runtime is on every runner and not on every user's machine;
    a /MD binary without it exits before main() with no dialog.

Written in Python rather than sh because it runs on a Windows runner. It
checks the STAGED TREE, not the zip; tools/ci-verify-zip.sh checks that
the zip matches the tree, on Linux, afterwards.

--test is for the second artifact, the one tools/win-vm-suite.sh takes
into a VM: the same tree plus astrolog-qt-test.exe, the -DQTTEST build.
The shipped tree must NOT carry it, so without --test its presence fails.
"""
import hashlib
import os, sys

args = [a for a in sys.argv[1:] if not a.startswith("--")]
d = args[0] if args else "dist"
want_test = "--test" in sys.argv
if not os.path.isdir(d):
    print(f"no such directory: {d}")
    sys.exit(2)

bad = []


def need(rel, why):
    if not os.path.exists(os.path.join(d, rel)):
        bad.append(f"{rel}  -- {why}")


need("astrolog.exe", "the program, under the name it ships with")
if want_test:
    need("astrolog-qt-test.exe", "the -DQTTEST build the suite runs")
elif os.path.exists(os.path.join(d, "astrolog-qt-test.exe")):
    bad.append("astrolog-qt-test.exe  -- the test build is in the SHIPPED tree")

# The Qt runtime windeployqt is supposed to have brought.
for dll in ("Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "Qt6Network.dll",
            "Qt6WebSockets.dll"):
    need(dll, "Qt runtime; windeployqt did not run or did not finish")

# The compiler runtime, which the runner has and a user may not.
for dll in ("vcruntime140.dll", "msvcp140.dll"):
    need(dll, "MSVC runtime; without it the program exits before main()")

# Both plugins, and the reason each is here is a run that was lost.
need(os.path.join("platforms", "qwindows.dll"),
     "the only plugin that can show a window on a real desktop")
need(os.path.join("platforms", "qoffscreen.dll"),
     "the suite sets QT_QPA_PLATFORM=offscreen; without this it exits at "
     "once, and with only qwindows it blocks forever with no desktop")

# A TLS backend: Qt 6 loads TLS as a plugin, and without one every wss://
# Ephemeris Server address fails at the handshake with nothing to say why
# (EPHEMERIS_SERVER_PRODUCTION_PLAN.md G13). windeployqt shipped Schannel's
# in v8.00-qt.24 -- verified in the published zip -- and nothing asserted it.
need(os.path.join("tls", "qschannelbackend.dll"),
     "Qt's TLS backend on Windows; without it wss:// cannot connect")

# IconAstrologQt() tries icons/astrolog{16,32,48}.png beside the
# executable, then falls back to astrlog1.ico. The artifact once had
# NEITHER.
for n in (16, 32, 48):
    need(os.path.join("icons", f"astrolog{n}.png"),
         "IconAstrologQt() asserts this exact size rather than a scaled blur")
need("astrlog1.ico", "the fallback when the PNGs are missing")
need("astrlog3.ico", "the planet every dialog shows (PixAstrologIconQt())")

# The data every package ships, and the licences. ci-verify-data.sh checks
# the same list on Linux later; checking it here means a missing file is
# named on the runner that forgot it, not two jobs downstream.
for f in ("astrolog.as", "atlas.as", "timezone.as", "sefstars.txt",
          "seorbel.txt", "astexo.csv", "earth.bmp",
          "astrolog.htm", "changes.htm", "astrolog.url", "astrlog2.url"):
    need(f, "data every package ships")
for f in ("license.htm", "cgif-license.txt", "swisseph-license.txt",
          "third-party-licenses.txt", "qt-licenses.txt"):
    need(f, "a licence that has to come with the program")
need(os.path.join("font"), "the chart fonts")
need("SHA256SUMS", "the manifest tools/package-windows-qt.py writes")
if os.path.exists(os.path.join(d, "nrvate.as")):
    bad.append("nrvate.as  -- the maintainer's personal settings, never shipped")

# The ephemeris, every file to the byte, from the committed list
# (tools/ci-verify-ephem.sh). Chiron alone cannot notice a body's file going
# missing, and with the Swiss files there a chart cannot notice Ephemeris
# Prometheia's going missing or short.
here = {}
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                       "ephem-digests.txt"), encoding="ascii") as fh:
    for line in fh:
        digest, name = line.split()
        here[name] = digest
for f in sorted(here):
    path = os.path.join(d, "ephem", f)
    if not os.path.exists(path):
        bad.append(f"ephem/{f}  -- the tree ships it and the package has not got it")
        continue
    with open(path, "rb") as fh:
        if hashlib.sha256(fh.read()).hexdigest() != here[f]:
            bad.append(f"ephem/{f}  -- not the committed file")
# listdir, where glob's "*" would pass over a hidden file.
for f in os.listdir(os.path.join(d, "ephem")) if os.path.isdir(os.path.join(d, "ephem")) else []:
    if f not in here:
        bad.append(f"ephem/{f}  -- not in tools/ephem-digests.txt")

if bad:
    print(f"THE WINDOWS TREE IS INCOMPLETE ({d}):")
    for b in bad:
        print("  " + b)
    print("== It would upload, download, and fail on someone's desktop.")
    sys.exit(1)
print(f"windows dist ok: astrolog.exe{' + test build' if want_test else ''}, "
      f"Qt runtime, MSVC runtime, platform plugins, icons, data, "
      f"{len(here)} ephemeris files")
