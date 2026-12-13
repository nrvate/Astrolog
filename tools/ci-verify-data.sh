#!/bin/sh
# The data and the licences beside an installed or packaged Astrolog.
#
#   tools/ci-verify-data.sh <directory>
#
# <directory> is whatever the program reads its files from: a staged Windows
# tree, Contents/MacOS in the .app, share/astrolog of a "make install". One
# list for all three, so a file added here is required everywhere. The macOS
# bundle had a list of its own in the script that makes it, and shipped
# without license.htm, which the About box sends the reader to.
set -eu
dir=${1:?usage: ci-verify-data.sh <directory>}
here=$(cd "$(dirname "$0")/.." && pwd)
[ -d "$dir" ] || { echo "NO DATA: $dir is not a directory"; exit 1; }

# The data files' absence is silent: a missing ephemeris does not stop the
# program, it makes Chiron read 0Ari00 while the Sun looks perfect.
data="astrolog.as atlas.as timezone.as sefstars.txt seorbel.txt astexo.csv
      earth.bmp astrlog3.ico astrolog.htm changes.htm"
# license.htm is the GNU GPL, for Astrolog, the Swiss Ephemeris as used here
# and Ephemeris Prometheia. The others are what is compiled in or shipped
# under terms that ask for their text to come along: the GIF writer's, and
# Prometheia's parts' (zstd, ERFA, the CC BY tables, the JPL data's credit).
licences="license.htm cgif-license.txt third-party-licenses.txt"

bad=0
for f in $data; do
  [ -e "$dir/$f" ] || { echo "MISSING: $f"; bad=1; }
done
for f in $licences; do
  [ -e "$dir/$f" ] || { echo "MISSING LICENCE: $f"; bad=1; }
done
[ -d "$dir/font" ] || { echo "MISSING: font/"; bad=1; }
"$here/tools/ci-verify-ephem.sh" "$dir/ephem" || bad=1
[ "$bad" -eq 0 ] || { echo "== $dir does not hold what Astrolog ships"; exit 1; }
echo "data ok: data files, licences and fonts are in $dir"
