#!/bin/sh
# Every CI assertion script, fed input it must refuse -- and, where that
# is cheap, input it must accept.
#
#   tools/ci-selftest.sh              # seconds; needs ./astrolog for two
#                                     # cases and ./astrolog-qt for the
#                                     # install round trip, skips them
#                                     # otherwise and says so
#   SELFTEST_ONLINE=1 tools/ci-selftest.sh   # also the gh-backed scripts
#
# Why this exists. Twenty-two tools/ci-*.sh scripts gate pushes and
# releases, and the record that each was falsified lived in
# QT_CI_PLAN.md prose. On 2026-09-05 ci-assert-green.sh's "no run found"
# path turned out to be wrong the first time it was reached -- a path a
# script takes only when something has already gone wrong is exactly the
# path nobody has watched. This makes the falsification a check that
# runs on every push instead of a memory: for each script, a known-bad
# input must exit nonzero and a known-good one must exit zero. A script
# that accepts the bad input is the finding.
#
# What it cannot cover, and why: the scripts that need Wine
# (ci-verify-windows-installer.sh, ci-verify-windows-starts.sh), a
# network (ci-verify-published-release.sh, and ci-assert-green.sh under
# SELFTEST_ONLINE) or apt (ci-deps.sh). Each is falsified where it runs,
# and their bad paths that need none of that are here.
set -u
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fail=0; n=0; skipped=0

expect() {  # expect <0|fail> <label> <command...>
  want=$1; label=$2; shift 2
  out=$("$@" 2>&1); rc=$?
  n=$((n + 1))
  if [ "$want" = 0 ] && [ "$rc" -eq 0 ]; then echo "ok    $label"
  elif [ "$want" != 0 ] && [ "$rc" -ne 0 ]; then echo "ok    $label (exit $rc)"
  else
    [ "$want" = 0 ] && w="0" || w="nonzero"
    echo "WRONG $label -- exit $rc, expected $w"
    printf '%s\n' "$out" | sed 's/^/      /' | head -6
    fail=1
  fi
}
skip() { echo "skip  $1"; skipped=$((skipped + 1)); }

# ci-assert-version.sh: the tree's own tag passes, any other fails.
ver=$(tools/ci-assert-version.sh 2>/dev/null || true)
if [ -n "$ver" ]; then
  expect 0    "version: accepts the tree's own tag v$ver" tools/ci-assert-version.sh "v$ver"
else
  echo "WRONG version: cannot read the tree's version"; fail=1
fi
expect fail "version: refuses a tag that disagrees with astrolog.h" tools/ci-assert-version.sh v0.00-qt.0
expect fail "version: refuses an empty tag" tools/ci-assert-version.sh v

# ci-assert-fresh.sh: newer than every source passes, older fails.
touch "$T/new"; touch -d 2000-01-01 "$T/old"
expect 0    "fresh: a file newer than every source" tools/ci-assert-fresh.sh "$T/new"
expect fail "fresh: a file older than the sources" tools/ci-assert-fresh.sh "$T/old"
expect fail "fresh: a file that does not exist" tools/ci-assert-fresh.sh "$T/missing"

# ci-assert-distinct.sh: distinct files at the expected count pass.
mkdir -p "$T/d"; echo a > "$T/d/1"; echo b > "$T/d/2"
expect 0    "distinct: two different files, count 2" tools/ci-assert-distinct.sh "$T/d" 2
expect fail "distinct: the wrong count" tools/ci-assert-distinct.sh "$T/d" 3
cp "$T/d/1" "$T/d/3"
expect fail "distinct: two identical files" tools/ci-assert-distinct.sh "$T/d"
expect fail "distinct: a directory that does not exist" tools/ci-assert-distinct.sh "$T/nodir"
mkdir -p "$T/empty"
expect fail "distinct: an empty directory" tools/ci-assert-distinct.sh "$T/empty"

# ci-assert-fortify.sh: the console binary imports *_chk; demanding more
# than any binary has must fail.
if [ -x ./astrolog ]; then
  expect 0    "fortify: ./astrolog imports at least 10 *_chk" tools/ci-assert-fortify.sh ./astrolog 10
  expect fail "fortify: ./astrolog against an impossible minimum" tools/ci-assert-fortify.sh ./astrolog 1000000
else
  skip "fortify: no ./astrolog here"
fi
expect fail "fortify: a binary that does not exist" tools/ci-assert-fortify.sh "$T/nobinary" 1

# ci-assert-archive-mode.sh: an executable member passes; 644 fails.
mkdir -p "$T/a"; printf 'x' > "$T/a/prog"; chmod 755 "$T/a/prog"
tar czf "$T/ok.tgz" -C "$T" a
chmod 644 "$T/a/prog"; tar czf "$T/bad.tgz" -C "$T" a
expect 0    "archive-mode: an executable member" tools/ci-assert-archive-mode.sh "$T/ok.tgz" a/prog
expect fail "archive-mode: a member without the exec bit" tools/ci-assert-archive-mode.sh "$T/bad.tgz" a/prog
expect fail "archive-mode: a member that is not in the archive" tools/ci-assert-archive-mode.sh "$T/ok.tgz" a/other
expect fail "archive-mode: an archive that does not exist" tools/ci-assert-archive-mode.sh "$T/none.tgz" a/prog

# ci-assert-clang-clean.sh: a warning in our sources fails; one in the
# vendored Swiss files counts and passes; more than expected fails; a
# filename spliced by a parallel build resolves to the real file.
printf 'calc.cpp:12:3: warning: unused variable\n' > "$T/ours.log"
printf 'swemplan.cpp:882:11: warning: sprintf is deprecated\n' > "$T/vendored.log"
printf 'aswemplan.cpp:882:11: warning: sprintf is deprecated\n' > "$T/spliced.log"
expect fail "clang-clean: a warning in calc.cpp" tools/ci-assert-clang-clean.sh "$T/ours.log"
expect 0    "clang-clean: one vendored warning under a bound of 5" tools/ci-assert-clang-clean.sh "$T/vendored.log" 5
expect fail "clang-clean: one vendored warning over a bound of 0" tools/ci-assert-clang-clean.sh "$T/vendored.log" 0
expect 0    "clang-clean: a spliced vendored filename still counts as vendored" tools/ci-assert-clang-clean.sh "$T/spliced.log" 5
expect fail "clang-clean: a log that does not exist" tools/ci-assert-clang-clean.sh "$T/nolog"

# ci-assert-desktop.sh / installed / uninstalled: an empty prefix has no
# entry and nothing to remove; a leftover fails the uninstall check.
# "Uninstalled" means our files are gone and the SHARED directories are
# still there: an uninstall that removed $prefix/bin would be a bug.
mkdir -p "$T/p0/bin" "$T/p0/share/applications" "$T/p0/share/icons/hicolor/48x48/apps"
expect fail "desktop: a prefix with no desktop entry" tools/ci-assert-desktop.sh "$T/p0"
expect fail "installed: a wrapper that does not exist" tools/ci-assert-installed.sh "$T/p0/bin/astrolog"
expect 0    "uninstalled: shared directories present, our files gone" tools/ci-assert-uninstalled.sh "$T/p0"
mkdir -p "$T/p1/bin"; : > "$T/p1/bin/astrolog"
expect fail "uninstalled: a prefix with a leftover binary" tools/ci-assert-uninstalled.sh "$T/p1"
expect fail "uninstalled: a prefix whose shared directories are gone" tools/ci-assert-uninstalled.sh "$T/p2"
mkdir -p "$T/p3/bin" "$T/p3/share/applications" "$T/p3/share/icons/hicolor/48x48/apps" \
  "$T/p3/share/astrolog/ephem"
expect fail "uninstalled: a prefix with share/astrolog left behind" tools/ci-assert-uninstalled.sh "$T/p3"
# The two ways an install can look right and not be: the wrapper the old
# "make install" wrote, which computes perfectly while the checkout is
# there, and the binary copied out with no share/astrolog beside it.
if [ -x ./astrolog ]; then
  mkdir -p "$T/pw/bin" "$T/pb/bin"
  printf '#!/bin/sh\nexec "%s/astrolog" "$@"\n' "$PWD" > "$T/pw/bin/astrolog"
  chmod 755 "$T/pw/bin/astrolog"
  expect fail "installed: the old wrapper into the checkout" tools/ci-assert-installed.sh "$T/pw/bin/astrolog"
  cp ./astrolog "$T/pb/bin/astrolog"
  expect fail "installed: the binary with no share/astrolog" tools/ci-assert-installed.sh "$T/pb/bin/astrolog"
else
  skip "installed: the wrapper and no-data cases need ./astrolog"
fi

# The install round trip, when both binaries are here: install into a
# scratch prefix, assert it, uninstall, assert that too.
if [ -x ./astrolog ] && [ -x ./astrolog-qt ]; then
  # A prefix with a space in it, as a home folder can have.
  if make install PREFIX="$T/a b" >/dev/null 2>&1; then
    expect 0 "installed: into a prefix with a space" tools/ci-assert-installed.sh "$T/a b/bin/astrolog"
    expect 0 "desktop: a prefix with a space" tools/ci-assert-desktop.sh "$T/a b"
    make uninstall PREFIX="$T/a b" >/dev/null 2>&1
    expect 0 "uninstalled: a prefix with a space" tools/ci-assert-uninstalled.sh "$T/a b"
  else
    echo "WRONG install: make install into a prefix with a space failed"; fail=1
  fi
  if make install PREFIX="$T/inst" >/dev/null 2>&1; then
    expect 0 "installed: a real install, run from / by path and by name" tools/ci-assert-installed.sh "$T/inst/bin/astrolog"
    expect 0 "desktop: a real install" tools/ci-assert-desktop.sh "$T/inst"
    expect fail "uninstalled: before make uninstall" tools/ci-assert-uninstalled.sh "$T/inst"
    make uninstall PREFIX="$T/inst" >/dev/null 2>&1
    expect 0 "uninstalled: after make uninstall" tools/ci-assert-uninstalled.sh "$T/inst"
  else
    echo "WRONG install: make install PREFIX=$T/inst failed"; fail=1
  fi
else
  skip "install round trip: needs ./astrolog and ./astrolog-qt"
fi

# ci-assert-submodule.sh: the recorded commit passes, another one and an edit
# fail, a pin staged for the next commit passes, and so does a tree with no
# .git. In a repository made here, so this tree's own state does not matter.
G="$T/super"; mkdir -p "$G/prometheia"
g() { git -C "$1" -c user.name=t -c user.email=t@example.invalid -c commit.gpgsign=false "$2" -q "$3" "$4" "$5"; }
git init -q "$G"; git init -q "$G/prometheia"
echo 1 > "$G/prometheia/f"; git -C "$G/prometheia" add f
g "$G/prometheia" commit --no-verify -m one
git -C "$G" add prometheia 2>/dev/null
expect 0    "submodule: at the recorded commit" tools/ci-assert-submodule.sh "$G"
echo 2 > "$G/prometheia/f"
expect fail "submodule: the recorded commit, edited" tools/ci-assert-submodule.sh "$G"
g "$G/prometheia" commit --no-verify -a -mtwo
expect fail "submodule: at another commit" tools/ci-assert-submodule.sh "$G"
git -C "$G" add prometheia 2>/dev/null
expect 0    "submodule: the other commit, recorded" tools/ci-assert-submodule.sh "$G"
git clone -q "$G/prometheia" "$T/other"
expect 0    "submodule: PROMETHEIA_DIR at the recorded commit" env PROMETHEIA_DIR="$T/other" tools/ci-assert-submodule.sh "$G"
git -C "$T/other" checkout -q HEAD~1
expect fail "submodule: PROMETHEIA_DIR at another commit" env PROMETHEIA_DIR="$T/other" tools/ci-assert-submodule.sh "$G"
mv "$G/prometheia/.git" "$T/promgit"
expect fail "submodule: not checked out" tools/ci-assert-submodule.sh "$G"
mv "$G/.git" "$T/supergit"
expect 0    "submodule: a source tree with no .git" tools/ci-assert-submodule.sh "$G"

# The same question as the builds ask it: a warning with the command to run,
# once, where the record and the checkout differ, and nothing where they do
# not. Asked through an index of its own, so nothing here is touched.
# Without the "said already" a make around this script exports.
pin() { GIT_INDEX_FILE=$1 env -u PROMETHEIA_PIN_ASKED make -n 2>&1 | grep -c "run: git submodule update --init"; }
if [ -e .git ] && tools/ci-assert-submodule.sh >/dev/null 2>&1; then
  cp "$(git rev-parse --git-path index)" "$T/idx"
  expect fail "makefile: prometheia/ as recorded, no warning" pin "$T/idx"
  GIT_INDEX_FILE="$T/idx" git update-index --cacheinfo "160000,$(git rev-parse HEAD),prometheia"
  expect 0    "makefile: prometheia/ at another commit, a warning" pin "$T/idx"
  expect 0    "makefile: and only one" test "$(pin "$T/idx")" = 1
else
  skip "makefile: prometheia/ is not at its recorded commit here"
fi

# qt_windows_dist_audit.py: a complete staged Windows tree passes, and one
# missing a single ephem/ file fails. Nothing ran its PASSING path before
# a Windows runner did, and that path held a NameError -- dry run 5 on
# 2026-10-25 failed there, after the whole Windows suite had passed.
W="$T/windist"
# What every install or package holds, for the staged trees below and their
# one check, tools/ci-verify-data.sh.
LICENCES="license.htm cgif-license.txt swisseph-license.txt third-party-licenses.txt"
SHIPPED="astrolog.as atlas.as timezone.as sefstars.txt seorbel.txt astexo.csv
         earth.bmp astrlog3.ico astrolog.htm changes.htm astrolog.url astrlog2.url
         $LICENCES"
mkdir -p "$W/platforms" "$W/tls" "$W/icons" "$W/font"
# The ephemeris is checked to the byte, so the staged trees need the real
# files: one copy here, and hard links to that copy everywhere below. Break
# one by removing it and writing a new file, never by writing into it.
cp -R ephem "$T/ephem"
cp -Rl "$T/ephem" "$W/ephem"
for f in astrolog.exe Qt6Core.dll Qt6Gui.dll Qt6Widgets.dll Qt6Network.dll \
         Qt6WebSockets.dll vcruntime140.dll msvcp140.dll platforms/qwindows.dll \
         platforms/qoffscreen.dll tls/qschannelbackend.dll icons/astrolog16.png \
         icons/astrolog32.png icons/astrolog48.png astrlog1.ico \
         $SHIPPED qt-licenses.txt SHA256SUMS; do echo x > "$W/$f"; done
expect 0    "windows dist: a complete staged tree" python3 tools/qt_windows_dist_audit.py "$W"
rm "$W/ephem/astrolog-bodies.epm"
expect fail "windows dist: the Prometheia body catalog missing" python3 tools/qt_windows_dist_audit.py "$W"
: > "$W/ephem/astrolog-bodies.epm"
expect fail "windows dist: the body catalog there and empty" python3 tools/qt_windows_dist_audit.py "$W"
rm "$W/ephem/astrolog-bodies.epm"; ln "$T/ephem/astrolog-bodies.epm" "$W/ephem/"
for f in $LICENCES qt-licenses.txt astrolog.url; do
  rm "$W/$f"
  expect fail "windows dist: no $f" python3 tools/qt_windows_dist_audit.py "$W"
  echo x > "$W/$f"
done
: > "$W/ephem/.hidden"
expect fail "windows dist: a hidden file in ephem/" python3 tools/qt_windows_dist_audit.py "$W"
rm "$W/ephem/.hidden"

# ci-verify-ephem.sh: the committed files pass; one short, one missing and one
# extra each fail. The .441 is the file whose damage a chart cannot show.
E="$T/eph"; cp -Rl "$T/ephem" "$E"
expect 0    "verify-ephem: this tree's ephem/" tools/ci-verify-ephem.sh ephem
expect 0    "verify-ephem: a copy of it" tools/ci-verify-ephem.sh "$E"
rm "$E/linux_p1900p2100.441"; head -c 1000000 ephem/linux_p1900p2100.441 > "$E/linux_p1900p2100.441"
expect fail "verify-ephem: a truncated DE441 cut" tools/ci-verify-ephem.sh "$E"
rm "$E/linux_p1900p2100.441"
expect fail "verify-ephem: no DE441 cut" tools/ci-verify-ephem.sh "$E"
ln "$T/ephem/linux_p1900p2100.441" "$E/"; : > "$E/extra.epm"
expect fail "verify-ephem: a file the list does not name" tools/ci-verify-ephem.sh "$E"
rm "$E/extra.epm"; : > "$E/.hidden"
expect fail "verify-ephem: a hidden file" tools/ci-verify-ephem.sh "$E"
rm "$E/.hidden"; echo x > "$E/seas_18xse1"
expect fail "verify-ephem: a name that differs from a listed one by its dot" tools/ci-verify-ephem.sh "$E"
rm "$E/seas_18xse1"
# A list whose last line has no newline still asks for its last file.
printf '%s' "$(cat tools/ephem-digests.txt)" > "$T/list"
expect 0    "verify-ephem: a list with no final newline" env EPHEM_DIGESTS="$T/list" tools/ci-verify-ephem.sh "$E"
last=$(tail -1 tools/ephem-digests.txt | sed 's/^[0-9a-f]*  //'); rm "$E/$last"
expect fail "verify-ephem: and that file missing" env EPHEM_DIGESTS="$T/list" tools/ci-verify-ephem.sh "$E"
expect fail "verify-ephem: no such directory" tools/ci-verify-ephem.sh "$T/nodir"

# ci-verify-data.sh: what tools/package-macos.sh asks of the .app, which no
# machine here can build. Each licence file is asked for by removing it.
D="$T/data"; mkdir -p "$D/font"; cp -Rl "$T/ephem" "$D/ephem"
for f in $SHIPPED; do echo x > "$D/$f"; done
expect 0    "verify-data: the data and the licences" tools/ci-verify-data.sh "$D"
for f in $LICENCES astrolog.as astrolog.url astrlog2.url; do
  rm "$D/$f"
  expect fail "verify-data: no $f" tools/ci-verify-data.sh "$D"
  echo x > "$D/$f"
done
: > "$D/license.htm"
expect fail "verify-data: an empty license.htm" tools/ci-verify-data.sh "$D"
echo x > "$D/license.htm"
# Qt's licence, only where Qt is: Windows' DLLs, then the .app's frameworks.
: > "$D/Qt6Core.dll"
expect fail "verify-data: Qt's DLLs and no qt-licenses.txt" tools/ci-verify-data.sh "$D"
rm "$D/Qt6Core.dll"; mkdir -p "$T/Frameworks/QtCore.framework"
expect fail "verify-data: Qt's frameworks and no qt-licenses.txt" tools/ci-verify-data.sh "$D"
echo x > "$D/qt-licenses.txt"
expect 0    "verify-data: Qt's frameworks and its licence" tools/ci-verify-data.sh "$D"
rmdir "$T/Frameworks/QtCore.framework" "$T/Frameworks"; rm "$D/qt-licenses.txt"
rm "$D/ephem/sb441-p1900p2100.bsp"
expect fail "verify-data: no asteroid kernel" tools/ci-verify-data.sh "$D"

# ci-verify-computes.py: the whole program passes; the same program beside
# the Swiss files alone computes Chiron on the default chain and must fail.
if [ -x ./astrolog ]; then
  expect 0    "computes: ./astrolog, from either source" python3 tools/ci-verify-computes.py ./astrolog ephem
  P="$T/noprom"; mkdir -p "$P/ephem"; cp ./astrolog astrolog.as atlas.as timezone.as "$P/"
  ln "$T"/ephem/*.se1 "$P/ephem/"
  expect fail "computes: Swiss files only, so Prometheia is dead" python3 tools/ci-verify-computes.py "$P/astrolog" ephem
else
  skip "computes: no ./astrolog here"
fi
expect fail "computes: a binary that does not exist" python3 tools/ci-verify-computes.py "$T/nobinary" ephem

# build-check.sh's grading of what a container printed, which needs no
# container: Docker builds are by hand, and this is their whole verdict.
bc() { printf "$1" | tools/build-check.sh --verdict; }
expect 0    "build-check: README.md's packages, and the release notes'" tools/build-check.sh --readme
sed 's/ libzstd-dev//' tools/release-notes.md > "$T/notes1"
expect fail "build-check: release notes one package short" env NOTES="$T/notes1" tools/build-check.sh --readme
sed 's/ --recursive//' tools/release-notes.md > "$T/notes2"
expect fail "build-check: release notes that clone no submodule" env NOTES="$T/notes2" tools/build-check.sh --readme
expect 0    "build-check: both sources and TLS" bc 'DEFAULT Chir: 16Can03\nPROMETHEIA Chir: 16Can03\nTLS 1 OpenSSL\n'
expect fail "build-check: Prometheia reads 0Ari00" bc 'DEFAULT Chir: 16Can03\nPROMETHEIA Chir:  0Ari00\nTLS 1 OpenSSL\n'
expect fail "build-check: no Prometheia line at all" bc 'DEFAULT Chir: 16Can03\nTLS 1 OpenSSL\n'
expect fail "build-check: no TLS" bc 'DEFAULT Chir: 16Can03\nPROMETHEIA Chir: 16Can03\nTLS 0 \n'

# ci-verify-package.sh: a tree with every required file and a manifest
# that covers them passes; an empty tree, a missing data file, a
# forbidden file and a stale manifest each fail.
stage() {  # stage <dir>: the required payload as stand-ins, manifest written.
  # The ephemeris files are the real ones, hard links to one copy: the
  # check reads every byte of them.
  mkdir -p "$1/font"; cp -Rl "$T/ephem" "$1/ephem"
  for f in $SHIPPED astrolog.exe; do echo x > "$1/$f"; done
  (cd "$1" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
}
stage "$T/pkg"
expect 0    "verify-package: the required payload with its manifest" tools/ci-verify-package.sh "$T/pkg"
expect fail "verify-package: an empty directory" tools/ci-verify-package.sh "$T/empty"
expect fail "verify-package: not a directory" tools/ci-verify-package.sh "$T/new"
stage "$T/pkg2"; rm "$T/pkg2/ephem/seas_18.se1"
expect fail "verify-package: the Chiron ephemeris missing" tools/ci-verify-package.sh "$T/pkg2"
stage "$T/pkg5"; rm "$T/pkg5/ephem/astrolog-bodies.epm"
expect fail "verify-package: the Prometheia body catalog missing" tools/ci-verify-package.sh "$T/pkg5"
stage "$T/pkg6"; rm "$T/pkg6/license.htm"
expect fail "verify-package: no license.htm" tools/ci-verify-package.sh "$T/pkg6"
stage "$T/pkg3"; : > "$T/pkg3/nrvate.as"
expect fail "verify-package: a forbidden file (nrvate.as) present" tools/ci-verify-package.sh "$T/pkg3"
stage "$T/pkg4"; echo changed > "$T/pkg4/astrolog.as"
expect fail "verify-package: a file changed after the manifest" tools/ci-verify-package.sh "$T/pkg4"

# ci-verify-zip.sh: the archive must unpack to exactly the staged tree.
if command -v zip >/dev/null 2>&1; then
  mkdir -p "$T/z"; stage "$T/z/astrolog-x"
  (cd "$T/z" && zip -qr ../good.zip astrolog-x)
  expect 0    "verify-zip: a zip of the staged tree" tools/ci-verify-zip.sh "$T/good.zip" "$T/z/astrolog-x"
  echo changed > "$T/z/astrolog-x/atlas.as"
  expect fail "verify-zip: the staged tree changed after zipping" tools/ci-verify-zip.sh "$T/good.zip" "$T/z/astrolog-x"
  mkdir -p "$T/z2/one" "$T/z2/two"; : > "$T/z2/one/f"; : > "$T/z2/two/f"
  (cd "$T/z2" && zip -qr ../two.zip one two)
  expect fail "verify-zip: a zip with two top-level directories" tools/ci-verify-zip.sh "$T/two.zip" "$T/z2/one"
  expect fail "verify-zip: a zip that does not exist" tools/ci-verify-zip.sh "$T/none.zip" "$T/z/astrolog-x"
else
  skip "verify-zip: no zip(1) here"
fi

# ci-verify-release-dist.sh: exactly the count, every name carrying the
# tree's version, no strays, no tilde.
vdeb=$(echo "$ver" | sed 's/-qt\./+qt./')
mkdir -p "$T/r"; : > "$T/r/astrolog-$ver.el9.x86_64.rpm"; : > "$T/r/astrolog_$vdeb.noble_amd64.deb"
expect 0    "release-dist: two artifacts of this version, count 2" tools/ci-verify-release-dist.sh "$T/r" 2
expect fail "release-dist: two artifacts, count 3" tools/ci-verify-release-dist.sh "$T/r" 3
: > "$T/r/notes.txt"
expect fail "release-dist: a stray file" tools/ci-verify-release-dist.sh "$T/r" 2
rm -f "$T/r/notes.txt"; : > "$T/r/astrolog_$vdeb~jammy_amd64.deb"
expect fail "release-dist: a tilde in an artifact name" tools/ci-verify-release-dist.sh "$T/r" 3
rm -f "$T/r/astrolog_$vdeb~jammy_amd64.deb"; : > "$T/r/astrolog-0.00-qt.0.el9.x86_64.rpm"
expect fail "release-dist: an artifact from another version" tools/ci-verify-release-dist.sh "$T/r" 3
expect fail "release-dist: a directory that does not exist" tools/ci-verify-release-dist.sh "$T/nodist" 1

# w-switch-arity.sh: a binary that does not exist must be refused, and so
# must one that is not Astrolog -- "true" consumes nothing and writes no
# settings file, which is exactly the shape a wrong argument count makes.
expect fail "w-switch-arity: a binary that is not there" tools/w-switch-arity.sh "$T/nosuch"
if [ -x /bin/true ]; then
  expect fail "w-switch-arity: a binary that writes no settings" tools/w-switch-arity.sh /bin/true
else
  skip "w-switch-arity: no /bin/true to stand in for a broken binary"
fi

# ci-assert-green.sh: a commit no run exists for must fail, once the
# appearance window (0 here) has passed. Needs gh and a network.
if [ "${SELFTEST_ONLINE:-0}" = 1 ]; then
  expect fail "green: a commit CI never saw" env CI_GREEN_APPEAR=0 GITHUB_REPOSITORY=nrvate/Astrolog \
    tools/ci-assert-green.sh 0000000000000000000000000000000000000000
else
  skip "green: SELFTEST_ONLINE=1 to run the gh-backed case"
fi

# The ephemeris gates' own selftests. These are not ci-*.sh scripts and were
# outside this file's remit until 2026-09-20, which is how ephsrv-soak.sh's
# --selftest came to be written, documented, and then RUN BY NOTHING -- the
# same shape as the prose falsifications it was written to replace, one level
# up. Only the ones that need no server belong here. The server gates went
# with astrolog-ephd on 2026-10-25 (the cache, rates and soak selftests with
# them); what is left grades house points, which tools/ephsrv-prometheia.sh
# asks of Prometheia's daemon.
expect 0 "system-header-check: a decoy system header loses only with -I ." tools/system-header-check.sh --selftest
expect 0 "raw-sprintf-check: refuses a bare sprintf, accepts sprintf2 and comments" tools/raw-sprintf-check.sh --selftest
expect 0 "ephsrv_houses: the houses grading's own decisions" python3 tools/ephsrv_houses.py --selftest
expect 0 "houses_ref: the reference implementation's own arithmetic" python3 tools/houses_ref.py --selftest

echo "== $n cases, $skipped skipped"
[ "$fail" -eq 0 ] || { echo "SELFTEST FAILED: a CI assertion script accepted input it must refuse (or refused good input)"; exit 1; }
echo "selftest clean: every assertion script refuses what it must"
