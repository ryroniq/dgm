#!/bin/sh
# Headless tests: builds dgm from this tree with config.def.h, -DDEBUG and
# sanitizers, then runs every tests/scenario-*.sh, each against its own
# private Xvfb server. Needs Xvfb, xdotool, xprop and xwininfo. Scenarios
# assume config.def.h's keys and layouts. Logs and screenshots are kept in
# a temporary directory when something fails. SCENARIOS, a list of scenario
# files, runs just those.
set -e

R=$(cd "$(dirname "$0")/.." && pwd)
OUT=$(mktemp -d "${TMPDIR:-/tmp}/dgm-xtest.XXXXXX")
export R OUT

# dgm.c includes "config.h" from its own directory, so build copies in OUT
mkdir "$OUT/src"
cp "$R"/dgm.c "$R"/drw.c "$R"/util.c "$R"/drw.h "$R"/util.h "$R"/group.h "$OUT/src"
cp "$R/config.def.h" "$OUT/src/config.h"
CFLAGS="-std=c99 -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations -O0 -g -DDEBUG
	-fsanitize=address,undefined -D_DEFAULT_SOURCE -D_BSD_SOURCE
	-D_XOPEN_SOURCE=700L -DVERSION=\"test\" -DXINERAMA
	$(pkg-config --cflags x11 xft fontconfig)"
for f in dgm drw util; do
	cc $CFLAGS -c "$OUT/src/$f.c" -o "$OUT/src/$f.o"
done
cc -fsanitize=address,undefined -o "$OUT/dgm" "$OUT"/src/*.o \
	$(pkg-config --libs x11 xft fontconfig) -lXinerama
cc -o "$OUT/mkwin" "$R/tests/mkwin.c" -lX11

status=0
for t in ${SCENARIOS:-"$R"/tests/scenario-*.sh}; do
	sh "$t" || status=1
done
if [ $status = 0 ]; then
	rm -rf "$OUT"
else
	echo "logs kept in $OUT"
fi
exit $status
