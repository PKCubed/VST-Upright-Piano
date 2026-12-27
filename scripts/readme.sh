#!/bin/sh
# readme.sh windows|linux|mac [version]: the read-me for one system = its install steps + packaging/manual.txt
cd "$(dirname "$0")/.."; V=${2:-$(sed -n 's/.*d_version(\([0-9]*\), *\([0-9]*\), *\([0-9]*\)).*/\1.\2.\3/p' src/Plugin.hpp)}
sed "s/@VERSION@/$V/" "packaging/install-$1.txt"; cat packaging/manual.txt
