#!/bin/sh
# Every file of a shipped ephem/ is the file this tree committed, to the byte.
#
#   tools/ci-verify-ephem.sh ephem               # this tree's
#   tools/ci-verify-ephem.sh <package>/ephem     # a package's
#   tools/ci-verify-ephem.sh --write             # after changing ephem/ on
#                                                # purpose: rewrite the list
#
# The list is tools/ephem-digests.txt, in sha256sum's format. The .se1 files
# have a check of their own contents (tools/check-ephem.sh); Ephemeris
# Prometheia's do not -- the DE441 cut, its asteroid kernel, the body catalog
# and its listings -- so a truncated one was noticed by nothing: the default
# source chain falls back to the Swiss files and the chart still looks right.
#
# A file in the directory and not in the list fails too: everything in
# ephem/ ships. No sha256sum on macOS, so shasum there.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
list=${EPHEM_DIGESTS:-$here/tools/ephem-digests.txt}   # named by the selftest
if command -v sha256sum >/dev/null 2>&1; then sum="sha256sum"
else sum="shasum -a 256"; fi

if [ "${1:-}" = --write ]; then
  # shellcheck disable=SC2086
  ( cd "$here/ephem" && LC_ALL=C ls | LC_ALL=C sort | xargs $sum ) > "$list.new"
  mv "$list.new" "$list"
  echo "$list: $(wc -l < "$list" | tr -d ' ') files"
  exit 0
fi

dir=${1:?usage: ci-verify-ephem.sh <ephem directory> | --write}
[ -d "$dir" ] || { echo "NO EPHEMERIS: $dir is not a directory"; exit 1; }
[ -s "$list" ] || { echo "no digest list: $list"; exit 1; }
bad=0; n=0
while read -r want f || [ -n "$want" ]; do   # a last line with no newline too
  n=$((n + 1))
  if [ ! -f "$dir/$f" ]; then echo "EPHEMERIS INCOMPLETE: no $dir/$f"; bad=1; continue; fi
  got=$($sum < "$dir/$f" | cut -d' ' -f1)
  [ "$got" = "$want" ] || {
    echo "EPHEMERIS DAMAGED: $dir/$f is not the committed file ($(wc -c < "$dir/$f" | tr -d ' ') bytes)"; bad=1; }
done < "$list"
for p in "$dir"/* "$dir"/.[!.]*; do
  [ -e "$p" ] || continue
  f=${p##*/}
  sed 's/^[0-9a-f]*  //' "$list" | grep -qxF -- "$f" || { echo "NOT IN THE LIST: $p"; bad=1; }
done
[ "$bad" -eq 0 ] || {
  echo "== $dir is not what this tree ships. If ephem/ was changed on purpose,"
  echo "== run tools/ci-verify-ephem.sh --write and commit the list with it."
  exit 1; }
echo "ephem ok: $n files, each the committed one"
