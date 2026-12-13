#!/bin/sh
# Run the Qt GUI test suite with no X display needed.
#
# QT_QPA_PLATFORM=offscreen renders into memory instead of onto a screen.
# QT_QPA_PLATFORMTHEME must be cleared as well: the GTK platform theme
# plugin opens a display of its own and aborts the process without one,
# whatever the platform plugin is set to.
#
# Exits non-zero if any check fails, so it can gate a commit or CI.
cd "$(dirname "$0")" || exit 1
# Which binary to drive. The default is the one "make qt-test" builds;
# the override exists for the Qt6 build ("make qt6-test" leaves
# ./astrolog-qt6-test), which is the same sources against a different
# Qt and wants this same suite run against it.
BIN=${QTTESTBIN:-./astrolog-qt-test}
[ -x "$BIN" ] || { echo "build it first: make qt-test"; exit 1; }

QTENV="env -u DISPLAY QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME="
# The startup probes below run the binary as its own process and read its
# output through command substitution. That waits for the PIPE, not for
# the process, so one that writes its answer and then fails to exit is
# left running while this script reports "ok" and moves on -- and they
# accumulate, one per suite run. REFACTORING.md lists "kill orphaned
# astrolog-qt processes left by interrupted suite runs" as a standing
# house habit, which is the symptom of exactly this.
#
# A watchdog turns that silent leak into a bounded wait. 60s is far above
# what any probe needs (each is one chart) and far below anything a person
# would sit through.
#
# AND IT HAS TO EXIST. macOS ships no "timeout" -- GNU coreutils installs
# it as "gtimeout" there, and Homebrew's coreutils is not on a runner by
# default. Every probe below then died with 127, "command not found", and
# 127 is nonzero: the two checks that ask only for a nonzero exit printed
# "ok" for a binary that never ran, and the release job went green on
# macOS for as long as no probe needed a real answer. The first one that
# did -- the restriction-recall probe added 2026-09-07 -- failed there and
# nowhere else, which is what exposed the rest.
QTTIMEOUT=
for _t in timeout gtimeout; do
  command -v "$_t" >/dev/null 2>&1 && { QTTIMEOUT="$_t 60"; break; }
done
QTRUN="$QTTIMEOUT $QTENV"

# Prove the runner can run the binary before trusting anything it says
# about one. This is the cheap half of the lesson above: a probe that
# never executed cannot fail, and a section of them reads exactly like a
# section that passed.
if ! $QTRUN "$BIN" -Yi1 ephem -qa 6 15 1990 12:00 0 122W19 47N36 -R1 _X \
     </dev/null >/dev/null 2>&1; then
  echo "the startup probes cannot run '$BIN' -- refusing to report on it"
  [ -n "$QTTIMEOUT" ] || echo "  (no timeout(1) or gtimeout(1) on PATH)"
  exit 1
fi
[ -n "$QTTIMEOUT" ] || echo "note: no timeout(1); startup probes run unbounded"

# And every probe reads from /dev/null, which is the other half of the
# same leak. Astrolog prompts for chart info it was not given, and these
# probes hand it deliberately broken input -- so one of them asking a
# question is not a hypothetical. With stdin inherited from whatever
# started this script, a question means a read on a live terminal or
# socket that never answers, and the probe sits there until the watchdog
# above fires. Measured: the "-Yi1 <nonexistent>" probe blocked in
# unix_stream_data_wait with stdin as a socket, and finished instantly
# with "</dev/null". The "Pager with no reader" section already did this,
# for its own reasons; every other probe wants it too.
QTIN=/dev/null

# Default to the shipped settings over the shipped ephemeris, which is what
# "make check" runs too. An ephemeris has to be named: SwissEnsurePath()
# caches the search path the first time it is asked, and without one every
# esoteric body resolves to "???" and the checks that compare those names
# skip themselves rather than fail. The second configuration worth running,
# a heavily changed settings file, is "-i tools/test-settings.as -Yi1 /swe"
# (or ephem). Any argument given here overrides this.
[ $# -gt 0 ] || set -- -Yi1 ephem

$QTENV "$BIN" "$@"
rc=$?
[ $rc -eq 0 ] || exit $rc

# Startup diagnostics, which the in-process suite cannot reach.
#
# main() parses astrolog.as and then the command line long before Action()
# gets to InteractQt() and BeginQt() constructs the QApplication, so a
# warning raised from either used to build a QWidget with no application
# alive -- which Qt answers with qFatal() and a core dump. A mistyped file
# name on the command line took the process down instead of printing
# "File not found". TestBadInputQt() cannot catch this: it runs inside the
# program, after the QApplication exists, so it exercises the wrong path.
# These have to be separate processes.
echo
echo "== Startup diagnostics =="
fail=0
for arg in "-i /nonexistent-astrolog-test-file.as" "-t"; do
  out=`$QTRUN "$BIN" $arg <"$QTIN" 2>&1`
  rc=$?
  case $out in
    *"Must construct a QApplication"*)
      echo "  FAIL: '$arg' built a QWidget before the QApplication"; fail=1 ;;
    *)
      if [ $rc -ge 128 ]; then
        echo "  FAIL: '$arg' died on signal `expr $rc - 128`"; fail=1
      else
        echo "  ok: '$arg' reported and exited $rc"
      fi ;;
  esac
done
[ $fail -eq 0 ] || { echo "FAIL: startup diagnostics"; exit 1; }
echo "  a startup warning reaches stderr instead of aborting"

# Paging plus a closed stdin must not eat the stack.
#
# Terminate() prints "Astrolog exited" through PrintSz(); PrintSz() stops
# to page once -YQ rows have gone by; paging asks InputString() to read a
# line; and InputString() calls Terminate() when stdin is at end of file.
# Nothing broke that cycle, so "-YQ 24" with the output piped -- which is
# what astrolog.as's own comment suggests setting, and what every script
# and every harness in this repository does -- recursed about 24,900
# frames deep and died on SIGSEGV.
#
# It hid for so long because this tree's astrolog.as ships "-YQ 0", so no
# harness here had the pager on. The assertion is only that the process
# does not die on a signal: exiting 2 is correct and documented, since an
# end-of-file on stdin is how Control+d is delivered.
#
# In-process tests cannot see this. The stack is gone by the time anything
# could report on it.
echo
echo "== Pager with no reader =="
fail=0
for q in 24 1; do
  $QTRUN "$BIN" -YQ $q -Yi1 ephem -qa 6 15 1990 12:00 0 122W19 47N36 \
    -R1 _X </dev/null >/dev/null 2>&1
  rc=$?
  if [ $rc -ge 128 ]; then
    echo "  FAIL: '-YQ $q' with stdin closed died on signal `expr $rc - 128`"
    echo "        Terminate() -> PrintSz() -> InputString() -> Terminate()"
    echo "        has lost its base case again."
    fail=1
  else
    echo "  ok: '-YQ $q' with stdin closed exited $rc"
  fi
done
[ $fail -eq 0 ] || { echo "FAIL: pager recursion"; exit 1; }

# A -Yi directory the user typed goes into the ephemeris search path even
# if it does not exist. This is a regression test for a real bug: the path
# builder filtered every candidate through stat(), which is right for the
# directories Astrolog GUESSES at and wrong for the ones the user NAMED.
# On Windows stat() fails on a bare drive letter and, per MSVC's own
# documentation, on a trailing backslash -- so "-Yi1 M:\swe\" pointing at
# a real directory disappeared from the path with no message at all, and
# the "not found in PATH" diagnostic listed everything except the thing
# the user had asked for.
#
# A nonexistent directory is the right probe precisely because it is the
# case the filter used to remove. If it survives, an existing one does.
# It must also still be VISIBLE: the whole value of keeping it is that a
# mistyped path shows up in the diagnostic instead of vanishing.
# The Object Restrictions dialog has a "Recall" button, and what it hands
# back is the restrictions InitRestrictions(fTrue) last stored. Windows
# stores that after reading astrolog.as and the command line; this build
# only had InitProgram()'s store, from before either was read, so Recall
# handed back the COMPILED defaults and discarded whatever the settings
# file restricted.
#
# In a plain run the two sets agree either way, because astrolog.as
# restricts nothing the defaults do not. "-R Sun" restricts the Sun on
# the command line, where the compiled default leaves it unrestricted --
# so the remembered set can only agree if the store really did happen
# after the switches. In process, after its own event loop is up, the
# suite cannot see this: by then startup is over.
echo
echo "== Restriction recall at startup =="
out=`ASTROLOG_QT_RECALL_PROBE=1 ASTROLOG_QT_TESTS=restrict-recall \
  $QTRUN "$BIN" -Yi1 ephem -R Sun <"$QTIN" 2>&1`
case $out in
  *"0 failed"*)
    echo "  ok: a command line restriction reaches the remembered set" ;;
  *)
    echo "  FAIL: the restrictions Recall hands back are not the ones"
    echo "        startup ended with. InitRestrictions(fTrue) has to run"
    echo "        after the switches, as it does in wdriver.cpp."
    echo "$out" | sed 's/^/        /'
    exit 1 ;;
esac

# The chart size a settings file asks for is the chart size a launch
# draws. BeginQt() sized the whole WINDOW to it, menu bar included, and
# the canvas then wrote the smaller viewport back into the setting -- so
# every launch followed by "Save Program Settings" saved a chart 25
# pixels shorter than the one it loaded. Only a fresh process has a
# startup to look at.
#
# Nothing but "=X" beside the size. "_Xv0" after it looked like a way to
# keep the sidebar out of the question and instead ended the process at
# once with no output, and "_Xv0 =X" let the tree's square-charts default
# turn 760 by 600 into 600 by 600 -- both measured, both read here as a
# failure of the thing being asserted.
# A settings file the program can load, loads without a word on stderr. The
# post-build review's fix for S-7 made -YRd refuse 0, which the settings
# writer saves, and every launch from a saved settings file printed
# "Value 0 passed to parameter #1 of switch -YRd out of range" -- while this
# script, which ran everything against such a file, passed. The in-process
# suite cannot see its own startup's messages; a separate process can.
#
# A file that is not there is refused here rather than reported by the
# program: which message a missing file prints is another test's business.
echo
echo "== Settings files load cleanly =="
for f in astrolog.as tools/test-settings.as; do
  [ -f "$f" ] || { echo "  FAIL: no $f in this tree to load"; exit 1; }
  err=`ASTROLOG_QT_TESTS=no-such-group $QTRUN "$BIN" -i "$f" <"$QTIN" 2>&1 >/dev/null`
  case $err in
    *"Astrolog:"*)
      echo "  FAIL: loading $f printed an error:"
      echo "$err" | grep "Astrolog:" | sed 's/^/        /'
      exit 1 ;;
    *)
      echo "  ok: $f loads without an error" ;;
  esac
done

echo
echo "== Progress messages stay out of the terminal =="
# PrintProgress() wrote "Creating graphics chart in memory." to stderr in
# every build but Windows, so the Qt build printed two lines per bitmap
# export -- and per frame of an animated GIF -- to whatever terminal it was
# started from. Windows ignores these; so does this build now. The export
# has to have happened, or "nothing printed" is about a run that did nothing.
qdir=`mktemp -d`
err=`ASTROLOG_QT_TESTS=no-such-group $QTRUN "$BIN" -Yi1 ephem \
  -qa 6 15 1990 12:00 0 122W19 47N36 -Xb -Xo "$qdir/q.bmp" <"$QTIN" 2>&1 >/dev/null`
if [ ! -s "$qdir/q.bmp" ]; then
  echo "  FAIL: the command line bitmap export wrote no file, so this proves nothing"
  rm -rf "$qdir"; exit 1
fi
rm -rf "$qdir"
case $err in
  *"graphics chart in memory"*|*"chart bitmap to file"*)
    echo "  FAIL: a bitmap export printed progress messages to the terminal:"
    echo "$err" | grep -E "graphics chart in memory|chart bitmap to file" | sed 's/^/        /'
    exit 1 ;;
  *)
    echo "  ok: a bitmap export prints no progress messages" ;;
esac

echo
echo "== -Xg says it ignores -Xo =="
# -Xg writes the animation to its own file, so an -Xo beside it writes
# nothing -- and said nothing about it, leaving the user to look for a
# bitmap that never came. The GIF has to have been written, or the warning
# is about a run that did nothing.
qdir=`mktemp -d`
err=`ASTROLOG_QT_TESTS=no-such-group $QTRUN "$BIN" -Yi1 ephem \
  -qa 6 15 1990 12:00 0 122W19 47N36 -Xb -Xo "$qdir/q.bmp" \
  -Xg "$qdir/q.gif" 6 15 1990 12:00 6 16 1990 12:00 1 4 100 \
  <"$QTIN" 2>&1 >/dev/null`
qgif=0; [ -s "$qdir/q.gif" ] && qgif=1
rm -rf "$qdir"
if [ $qgif -eq 0 ]; then
  echo "  FAIL: -Xg wrote no GIF, so this proves nothing"
  exit 1
fi
case $err in
  *"-Xo is ignored with -Xg"*)
    echo "  ok: -Xg with -Xo writes the GIF and says -Xo is ignored" ;;
  *)
    echo "  FAIL: -Xg with -Xo said nothing about -Xo:"
    echo "$err" | sed 's/^/        /'
    exit 1 ;;
esac

echo
echo "== Chart size at startup =="
out=`ASTROLOG_QT_WINSIZE_PROBE=760x600 ASTROLOG_QT_TESTS=startup-chart-size \
  $QTRUN "$BIN" -Yi1 ephem :Xw 760 600 =X <"$QTIN" 2>&1`
case $out in
  *"PASS: "[1-9]*" passed, 0 failed"*)
    echo "  ok: a launch draws the chart size its settings ask for" ;;
  *)
    echo "  FAIL: \":Xw 760 600\" did not come up as a 760 by 600 chart."
    echo "        The window has to be sized AROUND the chart, as"
    echo "        ResizeWindowToChart() does on Windows."
    echo "$out" | sed 's/^/        /'
    exit 1 ;;
esac

# And with the chart's sidebar showing. The shared core added the sidebar's
# width to gs.xWin on the way into the window, and in this port gs.xWin
# already includes it -- so every launch followed by a save widened the chart
# by 160 pixels. "=Xt =Xv0" is what makes a wheel show its sidebar; "_XQ"
# keeps squaring out of the width.
out=`ASTROLOG_QT_WINSIZE_PROBE=760x600 ASTROLOG_QT_TESTS=startup-chart-size \
  $QTRUN "$BIN" -Yi1 ephem :Xw 760 600 =Xt =Xv0 _XQ =X <"$QTIN" 2>&1`
case $out in
  *"PASS: "[1-9]*" passed, 0 failed"*)
    echo "  ok: and with the sidebar showing, the width is not grown by it" ;;
  *)
    echo "  FAIL: with the sidebar on, \":Xw 760 600\" did not come up 760 wide."
    echo "        gs.xWin already includes the sidebar here; nothing may add it."
    echo "$out" | sed 's/^/        /'
    exit 1 ;;
esac

echo
echo "== Ephemeris search path =="
probe=/nonexistent-astrolog-ephem-probe
out=`$QTRUN "$BIN" -bE swiss -Yi1 "$probe" -qa 6 15 1990 12:00 0 122W19 47N36 -R1 _X \
  <"$QTIN" 2>&1`
# Both assertions read Swiss's own "not found in PATH" line, which is the
# only place the assembled path is observable from outside the process. If
# that line is absent the run proves nothing either way, so say so rather
# than blaming the thing being measured -- this runs on macOS too, where
# nobody working on this can reproduce a failure by hand.
case $out in
  *"not found in PATH"*) ;;
  *)
    echo "  FAIL: no \"not found in PATH\" line to read the path from."
    echo "        The probe cannot see anything; this is a broken check,"
    echo "        not a failed assertion. Run the command by hand:"
    echo "          $BIN -bE swiss -Yi1 $probe -qa 6 15 1990 12:00 0 122W19 47N36 -R1 _X"
    exit 1 ;;
esac
case $out in
  *"$probe"*)
    echo "  FAIL: '-Yi1 $probe' was handed to Swiss Ephemeris."
    echo "        It holds no ephemeris. Swiss keeps the whole path in a"
    echo "        256-byte buffer and DISCARDS ALL OF IT when it does not"
    echo "        fit, so every entry that cannot match costs a real one."
    exit 1 ;;
  *)
    echo "  ok: a -Yi holding no ephemeris is not handed to Swiss" ;;
esac

# The other half, and the one that is easy to lose while fixing the first:
# a -Yi that DOES hold an ephemeris must reach Swiss. Without this, a
# resolver that simply dropped every -Yi would pass the check above. A folder
# of its own rather than ephem/, which is searched whatever -Yi says.
tmpd=`mktemp -d`
cp ephem/seas_18.se1 "$tmpd/"
out2=`$QTRUN "$BIN" -bE swiss -Yi1 "$tmpd" -qa 6 15 1990 12:00 0 122W19 47N36 \
  -R1 _X <"$QTIN" 2>&1`
rm -rf "$tmpd"
case $out2 in
  *"not found in PATH"*) ;;
  *)
    echo "  FAIL: no \"not found in PATH\" line in the second run."
    echo "        Broken check, not a failed assertion."
    exit 1 ;;
esac
case $out2 in
  *"$tmpd"*)
    echo "  ok: a -Yi holding an ephemeris is handed to Swiss" ;;
  *)
    echo "  FAIL: a -Yi1 never reached the ephemeris path, and that"
    echo "        directory has seas_18.se1 in it. A -Yi the user typed"
    echo "        which really does hold an ephemeris must be searched."
    exit 1 ;;
esac

# And the user is told when nothing they named has one. This needs a
# directory with no ephemeris anywhere near it -- the repository root has
# sefstars.txt, and the binary's own directory is always a candidate --
# so the binary is copied somewhere bare and run from there.
tmpd=`mktemp -d`
cp "$BIN" "$tmpd/" 2>/dev/null &&
  out3=`cd "$tmpd" && $QTRUN "./\`basename $BIN\`" -Yi1 "$probe" \
        -qa 6 15 1990 12:00 0 122W19 47N36 -R1 _X <"$QTIN" 2>&1`
rm -rf "$tmpd"
case $out3 in
  *"No ephemeris files in any directory searched"*)
    echo "  ok: naming a directory with no ephemeris in it says so" ;;
  *)
    echo "  FAIL: no ephemeris anywhere and -Yi1 named by the user, and"
    echo "        nothing said so. That silence is what sends people to"
    echo "        read the path in the first place."
    exit 1 ;;
esac

# The entries are joined with ONE character. PATH_SEPARATOR is ";:" here --
# a character class Swiss hands to strchr(), its own comment reading
# "semicolon or colon may be used" -- so joining with the whole string
# works, and spends two bytes per entry rather than one while printing
# diagnostics like ".;:/usr/share/ephem".
#
# The 256-byte buffer this used to be measured against is no longer what
# makes it matter, since Astrolog now hands over only the one or two
# directories that hold an ephemeris. What is left is the diagnostic: a
# path printed with ";:" between entries reads as though something is
# wrong with it, and sends whoever is debugging one in the wrong
# direction.
#
# This assertion lives on Linux specifically. The same check was written
# for tools/win-console-checks.sh first and PASSED under a sabotage that
# reintroduced the bug, because PATH_SEPARATOR is ";" alone on Windows and
# the broken and correct code emit the same character there. Here the two
# differ, so this can actually fail.
case $out in
  *';:'*)
    echo "  FAIL: ephemeris path entries are joined with ';:'."
    echo "        PATH_SEPARATOR is a character class, not a separator."
    exit 1 ;;
  *)
    echo "  ok: path entries are joined with a single character" ;;
esac
exit 0
