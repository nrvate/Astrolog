#!/bin/sh
# prometheia/ is checked out at the commit this tree records.
#
#   tools/ci-assert-submodule.sh [tree]     # default: this one
#
# "git pull" moves the recorded commit and leaves the submodule where it was,
# and every build then compiles an engine this tree was never tested with:
# nothing failed, and only the numbers could say so. The same the other way
# round, after trying a newer Prometheia without recording it. Compared with
# the INDEX rather than HEAD, so a pin staged for the next commit passes.
#
# PROMETHEIA_DIR in the environment names the checkout the makefiles compile
# instead of prometheia/, so that is the one asked about.
#
# A tree with no .git (a source archive) records nothing to compare with and
# passes, saying so.
set -eu
cd "${1:-$(dirname "$0")/..}"
[ -e .git ] || { echo "not a git checkout: no recorded commit to compare prometheia/ with"; exit 0; }
want=$(git ls-files -s prometheia | sed -n 's/^160000 \([0-9a-f]*\) .*/\1/p')
[ -n "$want" ] || { echo "this tree records no prometheia submodule"; exit 1; }
d=${PROMETHEIA_DIR:-prometheia}
[ "$d" = prometheia ] || echo "PROMETHEIA_DIR is set: the builds compile $d"
# Asked of its own .git: without one, "git -C prometheia" answers for the
# tree around it.
[ -e "$d/.git" ] || {
  echo "$d/ is not checked out. Run:"
  echo "  git submodule update --init"; exit 1; }
got=$(git -C "$d" rev-parse HEAD)
if [ "$got" != "$want" ]; then
  echo "$d/ is at $got"
  echo "this tree records $want"
  echo "To get the recorded one:    git submodule update --init"
  echo "To record the checked out:  git add prometheia"
  exit 1
fi
if [ -n "$(git -C "$d" status --porcelain --untracked-files=no)" ]; then
  echo "$d/ is at the recorded commit with changes of its own:"
  git -C "$d" status --short --untracked-files=no | head -5
  echo "To undo them:  git submodule update --init --force"
  exit 1
fi
echo "$d/ is at the recorded commit, $want"
