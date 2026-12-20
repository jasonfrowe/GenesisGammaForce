#!/bin/sh
# Build out/rom.bin with SGDK. Needs the toolchain from tools/setup_macos.sh (or GDK + m68k-elf-* on PATH).
#   tools/build.sh [target]   targets: release (default), debug, clean
# Full log: out/build.log. Warnings and errors are echoed.
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ENV=${SGDK_ENV:-$ROOT/../sgdk-env.sh}
[ -z "$GDK" ] && [ -f "$ENV" ] && . "$ENV"
[ -n "$GDK" ] || { echo "GDK not set: source sgdk-env.sh (see tools/setup_macos.sh)"; exit 1; }
cd "$ROOT" && mkdir -p out
# Serial on purpose: with -j, sources can compile before rescomp writes res/resources.h.
make -f "$GDK/makefile.gen" "${1:-release}" > out/build.log 2>&1
status=$?
grep -E 'warning:|error:|Error ' out/build.log
if [ $status -ne 0 ]; then echo "build failed ($status); see out/build.log"; tail -5 out/build.log; exit $status; fi
[ -f out/rom.bin ] && ls -l out/rom.bin | awk '{print "out/rom.bin", $5, "bytes"}'
exit 0
