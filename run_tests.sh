#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# All tests, after ./build.sh: the voice, the sequencer, the clock on this computer, then the package's update path.
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host; mkdir -p "$OUT"
CC="${CC:-cc} -O1 -Wall -Wno-unused-function"
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }
run "the firmware on this computer" sh tests/run_host.sh tests/scripts/screens.txt
run "voice" python3 tests/voice_test.py
run "sequencer" python3 tests/seq_test.py
run "HOME and the QR code" python3 tests/home_test.py
run "tap tempo" python3 tests/tap_test.py
run "names and the battery" python3 tests/name_test.py
run "MIDI clock sync" python3 tests/clock_sync_test.py
$CC -Ifirmware/hal -Ifirmware/src -o "$OUT/backup_test" tests/backup_test.c
run "backup over SysEx" "$OUT/backup_test"
if [ -f build/fm-202.fwsc ]; then
    $CC -o "$OUT/ota_test" tests/ota_test.c
    run "update entry" "$OUT/ota_test" build/fm-202.fwsc
    head -c 60000 build/fm202.bin > "$OUT/old_app.bin"
    python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
    $CC -o "$OUT/ldr_test" tests/ldr_test.c
    run "update loader: other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" build/fm-202.fwsc
else echo "(no build/fm-202.fwsc: the update path was not tested)"; fi
[ "$fail" = 0 ] && echo "ALL TESTS PASSED" || echo "SOME TESTS FAILED"
exit "$fail"
