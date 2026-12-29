#!/bin/bash
# Does this tree build, from a clean checkout, on a popular distribution?
#
#   tools/build-check.sh                 # every image below
#   tools/build-check.sh fedora:44 arch  # just these
#   tools/build-check.sh --list
#
# Linux users build from source: there are no .deb or .rpm packages any
# more (2026-09-05, the maintainer's decision). So the thing that has to
# work is "install these packages, then make" -- on whatever the user
# happens to run. This checks exactly that, in a container of each
# distribution, from a git archive of HEAD rather than the working tree,
# so nothing already built here can make it pass.
#
# It builds ./astrolog and ./astrolog-qt, asks the Qt it built against
# whether TLS works at run time (wss:// needs it), then casts a chart with the
# console one and requires Chiron to be a real position -- 0Ari00 means
# the ephemeris was not found, which is what a broken data path looks
# like rather than a broken build. Twice: from the default source chain, and
# from Ephemeris Prometheia alone, because the Swiss files answer Chiron for
# a Prometheia that was built wrong and the default chain cannot tell.
#
# The package names per distribution are the useful output: they are what
# README.md tells a user to install, and they are wrong often enough that
# guessing them is not good enough.
set -eu
cd "$(dirname "$0")/.."

# image | one shell line installing a compiler, make, pkg-config, X11 and Qt
recipe() {
  case $1 in
    ubuntu:22.04|ubuntu:24.04|debian:12)
      echo 'export DEBIAN_FRONTEND=noninteractive; apt-get update -qq && apt-get install -y -qq --no-install-recommends g++ make pkg-config libx11-dev libzstd-dev qtbase5-dev libqt5websockets5-dev' ;;
    ubuntu:26.04|debian:13)
      echo 'export DEBIAN_FRONTEND=noninteractive; apt-get update -qq && apt-get install -y -qq --no-install-recommends g++ make pkg-config libx11-dev libzstd-dev qt6-base-dev qt6-websockets-dev' ;;
    fedora:*)
      echo 'dnf install -y -q --setopt=install_weak_deps=False gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel qt6-qtbase-devel qt6-qtwebsockets-devel' ;;
    *rockylinux:9)
      echo 'dnf install -y -q dnf-plugins-core >/dev/null 2>&1; (dnf config-manager --set-enabled crb || dnf config-manager --enable crb) >/dev/null 2>&1; dnf install -y -q --setopt=install_weak_deps=False gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel qt5-qtbase-devel qt5-qtwebsockets-devel' ;;
    *rockylinux:10)
      echo 'dnf install -y -q dnf-plugins-core >/dev/null 2>&1; (dnf config-manager --set-enabled crb || dnf config-manager --enable crb) >/dev/null 2>&1; dnf install -y -q --setopt=install_weak_deps=False gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel qt6-qtbase-devel qt6-qtwebsockets-devel' ;;
    archlinux*)
      echo 'pacman -Syu --noconfirm --needed gcc make pkgconf libx11 zstd qt6-base qt6-websockets >/dev/null' ;;
    opensuse/*)
      echo 'zypper -n --gpg-auto-import-keys refresh >/dev/null && zypper -n install -y gcc-c++ make pkgconf-pkg-config libX11-devel libzstd-devel qt6-base-devel qt6-websockets-devel >/dev/null' ;;
    alpine*)
      echo 'apk add --no-cache g++ make pkgconf libx11-dev zstd-dev qt6-qtbase-dev qt6-qtwebsockets-dev >/dev/null' ;;
    *) echo '' ;;
  esac
}

IMAGES='ubuntu:22.04 ubuntu:24.04 ubuntu:26.04 debian:12 debian:13
        fedora:43 fedora:44 quay.io/rockylinux/rockylinux:9
        quay.io/rockylinux/rockylinux:10 archlinux:latest
        opensuse/tumbleweed alpine:3.22'
# Kept whole, because an argument narrows IMAGES and check_readme has to
# see all of them either way. Set here rather than below the early exits,
# where "--readme" would find it empty.
ALL_IMAGES=$IMAGES

# A file's first command starting that way, with its continuation lines.
instruction() {
  awk -v w="$1" 'index($0, w) == 1 { on = 1 } on { c = sub(/ *\\$/, ""); sub(/^ */, "");
    s = s (s == "" ? "" : " ") $0; if (!c) { print s; exit } }' "$2"
}

# The package names here and the ones README.md tells a user to install
# are two copies of one fact, and the second copy was wrong: until
# 2026-09-05 the README told Rocky and Alma users to install
# qt6-qtbase-devel, which EL9 does not have, while this script built EL9
# against qt5-qtbase-devel and passed. So compare the two sets, both
# ways, before running anything -- a name here that the README never
# mentions is an instruction nobody was given, and a name there that no
# recipe installs is an instruction nobody tested.
# Always over EVERY image, never over a narrowed list: run with one
# image and the other eleven distributions' package names would all read
# as "in README.md, installed by nothing here" -- eight lines of alarm
# about nothing, which is what checking one distribution after a release
# produced.
check_readme() {
  ours=$(for i in $ALL_IMAGES; do recipe "$i"; done \
    | tr ' ' '\n' | grep -E '^(g\+\+|gcc|gcc-c\+\+|make|pkg-config|pkgconf|pkgconf-pkg-config|libx11-dev|libX11-devel|libx11|libzstd-dev|libzstd-devel|zstd|zstd-dev|qt6-base|qt6-websockets|qt[56]?-?[a-z-]*dev[a-z]*)$' \
    | sort -u)
  theirs=$(sed -n '/^# Debian, Ubuntu, Mint/,/^git clone/p' README.md \
    | grep -vE '^#' | tr ' ' '\n' \
    | grep -E '^(g\+\+|gcc|gcc-c\+\+|make|pkg-config|pkgconf|pkgconf-pkg-config|libx11-dev|libX11-devel|libx11|libzstd-dev|libzstd-devel|zstd|zstd-dev|qt6-base|qt6-websockets|qt[56]?-?[a-z-]*dev[a-z]*)$' \
    | sort -u)
  # The release notes repeat README.md's Debian line and its clone. They are a
  # third copy: theirs lacked libzstd-dev and --recursive for six weeks.
  for want in 'sudo apt install' 'git clone'; do
    a=$(instruction "$want" README.md); b=$(instruction "$want" "${NOTES:-tools/release-notes.md}")
    [ -n "$a" ] && [ "$a" = "$b" ] || {
      echo "THE RELEASE NOTES' \"$want\" IS NOT README.md's:"
      echo "   README.md:     $a"; echo "   release notes: $b"; return 1; }
  done
  only_here=$(comm -23 <(printf '%s\n' "$ours") <(printf '%s\n' "$theirs"))
  only_there=$(comm -13 <(printf '%s\n' "$ours") <(printf '%s\n' "$theirs"))
  [ -z "$only_here$only_there" ] && { echo "== README package names match this script's"; return 0; }
  [ -z "$only_here" ] || { echo "INSTALLED HERE, NOT IN README.md -- nobody is told to install:"
                           printf '%s\n' "$only_here" | sed 's/^/   /'; }
  [ -z "$only_there" ] || { echo "IN README.md, INSTALLED BY NOTHING HERE -- untested instruction:"
                            printf '%s\n' "$only_there" | sed 's/^/   /'; }
  return 1
}

# What one container printed, graded: one line, and nonzero unless it is ok.
# A function reading stdin so tools/ci-selftest.sh can feed it bad output
# without a container ("--verdict").
verdict() {
  out=$(cat)
  chiron=$(printf '%s\n' "$out" | sed -n 's/^DEFAULT \(Chir.*\)/\1/p' | head -1)
  prom=$(printf '%s\n' "$out" | sed -n 's/^PROMETHEIA \(Chir.*\)/\1/p' | head -1)
  tls=$(printf '%s\n' "$out" | grep -E '^TLS ' | head -1 || true)
  case ${chiron:-none} in
    *0Ari00*|none) echo "BUILT, BAD CHART: ${chiron:-none}"; return 1 ;;
  esac
  case ${prom:-none} in
    *0Ari00*|none) echo "BUILT, PROMETHEIA DOES NOT ANSWER: ${prom:-none}"; return 1 ;;
  esac
  case ${tls:-none} in
    "TLS 1"*) echo "ok   $chiron   ${tls#TLS 1 }" ;;
    *) echo "BUILT, NO TLS AT RUN TIME (${tls:-no probe output}): wss:// cannot connect"; return 1 ;;
  esac
}

[ "${1:-}" != "--verdict" ] || { verdict; exit $?; }
[ "${1:-}" != "--readme" ] || { check_readme; exit $?; }
[ "${1:-}" != "--list" ] || { echo $IMAGES; exit 0; }
[ $# -eq 0 ] || IMAGES="$*"

command -v docker >/dev/null || { echo "docker not found"; exit 2; }
check_readme || fail_readme=1
src=$(mktemp -d); trap 'rm -rf "$src"' EXIT
git archive HEAD | tar -x -C "$src"
# git archive leaves a submodule out -- an empty directory where
# Prometheia should be -- so archive it too, at the commit HEAD records
# rather than whatever the submodule happens to have checked out.
prom=$(git rev-parse HEAD:prometheia)
mkdir -p "$src/prometheia"
git -C prometheia archive "$prom" | tar -x -C "$src/prometheia" || {
  echo "prometheia/ has no commit $prom: run git submodule update --init"; exit 2; }
echo "== source: git archive HEAD ($(git rev-parse --short HEAD), prometheia ${prom:0:7}), $(find "$src" -name '*.cpp' | wc -l) sources"

fail=${fail_readme:-0}
for img in $IMAGES; do
  rec=$(recipe "$img")
  [ -n "$rec" ] || { echo "$img: no recipe -- add one to tools/build-check.sh"; fail=1; continue; }
  printf '%-40s ' "$img"
  out=$(docker run --rm -v "$src":/src:ro -w /work "$img" sh -ec "
      cp -r /src/. /work/
      $rec
      make astrolog -j4 >/tmp/b1.log 2>&1 || { echo CONSOLE_BUILD_FAILED; tail -15 /tmp/b1.log; exit 1; }
      make qt -j4      >/tmp/b2.log 2>&1 || { echo QT_BUILD_FAILED;      tail -15 /tmp/b2.log; exit 1; }
      for src in DEFAULT PROMETHEIA; do
        be=; [ \$src = DEFAULT ] || be='-bE prometheia'
        ./astrolog \$be -qa 6 15 1990 12:00 0 122W19 47N36 -R1 _X -Yi1 ephem </dev/null | sed -n \"s/^Chir/\$src Chir/p\" | head -1
      done
      # TLS at run time: the Ephemeris Server backend reaches a public
      # server over wss://, and Qt finds its TLS support when the program
      # runs -- Qt 6 as a plugin, Qt 5 by loading OpenSSL -- so a build
      # that compiled and cast a chart can still have none. Asked of the
      # same Qt the port was built against, by a probe of five lines.
      m=\$(pkg-config --exists Qt6Network && echo 6 || echo 5)
      printf '%s\\n' '#include <QtCore/QCoreApplication>' '#include <QtNetwork/QSslSocket>' \\
        '#include <cstdio>' 'int main(int c, char **v) { QCoreApplication a(c, v);' \\
        '  printf(\"TLS %d %s\", (int)QSslSocket::supportsSsl(), qPrintable(QSslSocket::sslLibraryVersionString())); }' > /tmp/tls.cpp
      g++ -fPIC -o /tmp/tls /tmp/tls.cpp \$(pkg-config --cflags --libs Qt\${m}Network Qt\${m}Core) >/tmp/b3.log 2>&1 \\
        || { echo TLS_PROBE_BUILD_FAILED; tail -8 /tmp/b3.log; exit 1; }
      QT_QPA_PLATFORM=offscreen /tmp/tls; echo
    " 2>&1) || { echo "FAILED"; printf '%s\n' "$out" | sed 's/^/    /' | tail -16; fail=1; continue; }
  printf '%s\n' "$out" | verdict || fail=1
done
[ $fail -eq 0 ] || { echo "== at least one distribution cannot build this tree, or has no TLS"; exit 1; }
echo "== every distribution built both binaries, computed Chiron from either source, and has TLS"
